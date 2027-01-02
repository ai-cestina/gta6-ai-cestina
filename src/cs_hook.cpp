// cs_hook - Czech text hook.
//
// Replaces the UTF-8 string the game resolved for a text hash with the one from
// a LAR1 pack. Unknown hashes keep the game's text.
// No registry, no network unless an address is built in or set in cs_hook.ini (check=0 there turns it off). Then:
// - no text file at all: it is downloaded, once;
// - otherwise one small request per game start, and new texts only after the player asks.
// A click on the address in the banner opens the project page in the player's browser. Nothing else is started.
// Files written: the logs if [debug] in cs_hook.ini asks for them and, for such an update, the text file with one backup.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>
#include <bcrypt.h>
#include <delayimp.h>
#include <winhttp.h>
#include <shellapi.h>
#include <objbase.h>
#pragma comment(lib, "user32")
#pragma comment(lib, "gdi32")
#pragma comment(lib, "shell32")
#pragma comment(lib, "ole32")
#pragma comment(lib, "bcrypt")
#pragma comment(lib, "delayimp")
#pragma comment(lib, "winhttp")
#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cctype>
#include <cstring>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

// ----------------------------------------------------------------- game data
// All knowledge about the game is in game_sites.h, which is not part of the repository.
// Patterns are hex bytes, "??" matches any byte. A place counts only if its pattern occurs
// exactly once in the game's code, so on an unknown game version the module does nothing.
struct Site {
    const char* pattern;   // finds the place
    size_t patch, length;  // the 5 to 8 bytes replaced by a jump: offset in the pattern, count
    const char* around;    // recognises the place when another module has already patched it
    size_t aroundPatch;
    const char *before, *after;  // machine code placed around the call of our function
};
struct Game {
    const char* name;
    Site function;  // entry of the function that returns a text for a hash
    Site inside;    // spot inside another function that has just fetched a text
};
struct Image {
    uint8_t* base;
    size_t size;
};

#if __has_include("game_sites.h")
#include "game_sites.h"
#else
#include "game_sites.example.h"
#endif

HMODULE g_self;

// ----------------------------------------------------------------------- log
std::wstring SelfDir() {
    static wchar_t buf[32768];
    DWORD n = GetModuleFileNameW(g_self, buf, ARRAYSIZE(buf));
    std::wstring p(buf, n);
    size_t slash = p.find_last_of(L"\\/");
    return slash == std::wstring::npos ? L"." : p.substr(0, slash);
}

// A switch in [debug] of cs_hook.ini next to the DLL: on only if it is 1.
bool DebugSwitch(const wchar_t* name) {
    return GetPrivateProfileIntW(L"debug", name, 0, (SelfDir() + L"\\cs_hook.ini").c_str()) == 1;
}

// Off unless log=1. The self-test (collisions=1) reports only here, so it turns the log on too.
void Log(const char* fmt, ...) {
    static const HANDLE file = [] {
        if (!DebugSwitch(L"log") && !DebugSwitch(L"collisions")) return INVALID_HANDLE_VALUE;
        auto open = [](const std::wstring& p) {
            return CreateFileW(p.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS,
                               FILE_ATTRIBUTE_NORMAL, nullptr);
        };
        HANDLE h = open(SelfDir() + L"\\cs_hook.log");
        if (h == INVALID_HANDLE_VALUE) {
            wchar_t tmp[MAX_PATH + 1];
            if (GetTempPathW(ARRAYSIZE(tmp), tmp)) h = open(std::wstring(tmp) + L"cs_hook.log");
        }
        return h;
    }();
    if (file == INVALID_HANDLE_VALUE) return;
    char line[1024];
    SYSTEMTIME t;
    GetLocalTime(&t);
    int n = snprintf(line, sizeof line, "[%02d:%02d:%02d.%03d] ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list args;
    va_start(args, fmt);
    int m = vsnprintf(line + n, sizeof line - n - 2, fmt, args);
    va_end(args);
    if (m < 0) return;
    size_t len = strlen(line);
    line[len++] = '\r';
    line[len++] = '\n';
    DWORD written;
    WriteFile(file, line, static_cast<DWORD>(len), &written, nullptr);
}

// ---------------------------------------------------------------- LAR1 pack
struct Entry { uint32_t hash, offset, length; };

struct Pack {
    const Entry* entries = nullptr;
    size_t count = 0;
    char* blob = nullptr;
    const uint8_t* flags = nullptr;  // one bit per entry, starting at firstFlag: changed since the last release
    size_t firstFlag = 0;

    char* Find(uint32_t hash, bool* changed = nullptr) const {
        size_t lo = 0, hi = count;
        while (lo < hi) {
            size_t mid = lo + (hi - lo) / 2;
            if (entries[mid].hash < hash) lo = mid + 1; else hi = mid;
        }
        if (lo == count || entries[lo].hash != hash) return nullptr;
        if (changed) *changed = flags && flags[(firstFlag + lo) / 8] >> (firstFlag + lo) % 8 & 1;
        return blob + entries[lo].offset;
    }
};
struct Texts {
    Pack main;        // key = text hash
    Pack collisions;  // key = CollisionKey(text hash, original text)
};
std::atomic<const Texts*> g_texts;  // the newest ones, or nullptr; older ones stay in memory
Pack g_collisions;  // of the first texts, for the self-test; written before g_texts
std::wstring g_packPath;  // the file they came from
bool g_packFromEnv;
bool g_showHashes;             // [debug] hash=1 in cs_hook.ini; written once, by EnsurePack
bool g_logTexts;               // [debug] logtexts=1, the same
bool g_showChanged;            // [debug] changed=1, the same
std::atomic<bool> g_live;      // downloaded texts were loaded into the running game

// A few hashes exist in two game tables with different texts. The game picks the
// table, so the original text tells which one it is. FNV-1a over hash + text;
// must match build_pack.py.
uint32_t CollisionKey(uint32_t hash, const char* text) {
    uint32_t k = 0x811C9DC5;
    for (int i = 0; i < 4; ++i) k = (k ^ ((hash >> (8 * i)) & 0xFF)) * 0x01000193;
    for (; *text; ++text) k = (k ^ static_cast<uint8_t>(*text)) * 0x01000193;
    return k;
}

// Returns nullptr on success, otherwise the reason. Everything is validated here
// so that Find() can hand out pointers without further checks.
const char* ParsePack(uint8_t* data, size_t size, Pack& out) {
    if (size < 16 || memcmp(data, "LAR1", 4) != 0) return "not a LAR1 file";
    uint32_t version, count;
    memcpy(&version, data + 4, 4);
    memcpy(&count, data + 8, 4);
    if (version != 1) return "unsupported LAR1 version";
    if (count > (size - 16) / sizeof(Entry)) return "truncated index";
    auto* e = reinterpret_cast<const Entry*>(data + 16);
    uint8_t* blob = data + 16 + size_t{count} * sizeof(Entry);
    size_t blobSize = size - 16 - size_t{count} * sizeof(Entry);
    for (uint32_t i = 0; i < count; ++i) {
        if (i && e[i].hash <= e[i - 1].hash) return "index is not sorted by unique hash";
        uint64_t end = uint64_t{e[i].offset} + e[i].length;
        if (end >= blobSize) return "string out of bounds";
        if (blob[end] != 0) return "string is not NUL-terminated";
    }
    out = {e, count, reinterpret_cast<char*>(blob)};  // no flags, see ParseFile
    return nullptr;
}

// Header field 0Ch: 0, or the file offset of a second LAR1 block with the collisions. The same field
// of that block: 0, or the file offset of the change flags (see tools/build_bin.py). They only help
// translators, so a wrong offset means no flags, not a rejected file.
const char* ParseFile(uint8_t* data, size_t size, Pack& main, Pack& collisions) {
    uint32_t extra = 0;
    if (size >= 16) memcpy(&extra, data + 12, 4);
    if (extra > size) return "collision block out of bounds";
    if (const char* error = ParsePack(data, extra ? extra : size, main)) return error;
    if (extra)
        if (ParsePack(data + extra, size - extra, collisions)) return "damaged collision block";
    uint32_t flags = 0;
    if (extra) memcpy(&flags, data + extra + 12, 4);
    if (flags > extra && flags <= size && (main.count + collisions.count + 7) / 8 <= size - flags) {
        main.flags = collisions.flags = data + flags;
        collisions.firstFlag = main.count;
    }
    return nullptr;
}

// Version text written by build_pack.py, or nullptr.
const char* PackVersion(const Pack& collisions = g_collisions) { return collisions.Find(CollisionKey(0, "\x02")); }

bool LoadPackFile(const std::wstring& path) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr,
                           OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (f == INVALID_HANDLE_VALUE) {
        DWORD err = GetLastError();
        if (err != ERROR_FILE_NOT_FOUND && err != ERROR_PATH_NOT_FOUND)
            Log("cannot open %ls (error %lu)", path.c_str(), err);
        return false;
    }
    const char* error = "read error";
    Pack main, collisions;
    uint8_t* data = nullptr;
    LARGE_INTEGER size{};
    if (GetFileSizeEx(f, &size) && size.QuadPart > 0 && size.QuadPart < 0x40000000) {
        // Kept for the life of the process: the game holds on to the pointers.
        data = static_cast<uint8_t*>(
            VirtualAlloc(nullptr, size.QuadPart, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        DWORD got = 0;
        if (data && ReadFile(f, data, size.LowPart, &got, nullptr) && got == size.LowPart)
            error = ParseFile(data, got, main, collisions);
    }
    CloseHandle(f);
    if (error) {
        Log("rejected %ls: %s", path.c_str(), error);
        if (data) VirtualFree(data, 0, MEM_RELEASE);
        return false;
    }
    g_packPath = path;
    Log("loaded %zu strings and %zu collision entries from %ls", main.count, collisions.count, path.c_str());
    if (g_showChanged) Log(main.flags ? "cs_hook.ini: texts changed since the last release show *" : "changed=1: this file does not say which texts changed");
    if (!g_texts.load()) g_collisions = collisions;
    g_texts.store(new Texts{main, collisions}, std::memory_order_release);
    return true;
}

// Next to the DLL, ..\packs, and the parent folder.
bool FindPackFile(const wchar_t* name) {
    const std::wstring dir = SelfDir();
    for (const wchar_t* sub : {L"\\", L"\\..\\packs\\", L"\\..\\"})
        if (LoadPackFile(dir + sub + name)) return true;
    return false;
}

BOOL CALLBACK LoadPackOnce(PINIT_ONCE, PVOID, PVOID*) {
    g_showHashes = DebugSwitch(L"hash");
    g_logTexts = DebugSwitch(L"logtexts");
    g_showChanged = DebugSwitch(L"changed");
    if (g_showHashes) Log("cs_hook.ini: every text shows its hash");
    static wchar_t env[32768];
    DWORD n = GetEnvironmentVariableW(L"CS_HOOK_PACK", env, ARRAYSIZE(env));
    if (n && n < ARRAYSIZE(env)) {
        g_packFromEnv = true;
        if (!LoadPackFile(env)) Log("CS_HOOK_PACK could not be loaded");
        return TRUE;
    }
    if (!FindPackFile(L"cs_ui.bin") && !(kOldPackName && FindPackFile(kOldPackName)))
        Log("no usable cs_ui.bin found, texts stay original");
    return TRUE;
}

// Hooks may fire before the pack is read. Blocking the first caller avoids
// the game caching English text during startup.
void EnsurePack() {
    static INIT_ONCE once = INIT_ONCE_STATIC_INIT;
    InitOnceExecuteOnce(&once, LoadPackOnce, nullptr, nullptr);
}

// The texts this thread uses, nullptr while there are none. When new ones arrive during the game,
// each thread changes to them only after a pause in its lookups: the game may ask for one text
// twice in a row, first for its length, and has to get the same answer.
constexpr LONGLONG kPauseUs = 3000;
const Texts* CurrentTexts() {
    EnsurePack();
    static thread_local const Texts* mine;
    static thread_local LONGLONG last;  // when this thread asked last, 0 = never
    static const LONGLONG pause = [] {
        LARGE_INTEGER frequency;
        QueryPerformanceFrequency(&frequency);
        return frequency.QuadPart * kPauseUs / 1000000;
    }();
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    if (!last || now.QuadPart - last >= pause) mine = g_texts.load(std::memory_order_acquire);
    last = now.QuadPart;
    return mine;
}

// ------------------------------------------------------------------- detours
using GetTextFn = char* (*)(void* ctx, uint32_t hash);
GetTextFn g_origGetText;

// `entry` identifies the collision entry; each one is logged the first time only.
void LogCollisionOnce(const char* entry, const char* result, uint32_t hash, const char* original,
                      const char* site) {
    static std::atomic<const char*> seen[256];
    for (auto& slot : seen) {
        const char* cur = slot.load();
        if (!cur && slot.compare_exchange_strong(cur, entry))
            return Log("collision %08X %s, %s: \"%.80s\"", hash, result, site, original);
        if (cur == entry) return;
    }
}

// For translators: the text with a star in front if it changed since the last release, with its hash,
// or both, "*[1A2B3C4D] text". Tags at the start stay first, they set the timing of the whole line.
// Texts without a letter are left alone. A text gets one copy that is never freed: the game holds
// on to the pointers. `star` is always the same for one text.
char* Marked(uint32_t hash, char* text, bool star) {
    static SRWLOCK lock = SRWLOCK_INIT;
    static auto& copies = *new std::map<std::pair<uint32_t, char*>, char*>;
    const std::pair key{hash, text};
    AcquireSRWLockExclusive(&lock);
    auto found = copies.find(key);
    if (found == copies.end()) {
        const char* at = text;
        while (*at == '~') {
            const char* end = strchr(at + 1, '~');
            if (!end) break;
            at = end + 1;
        }
        bool letter = false, tag = false;
        for (const char* c = at; *c; ++c) {
            if (*c == '~') tag = !tag;
            else if (!tag && (static_cast<uint8_t>(*c) >= 0x80 || isalpha(static_cast<uint8_t>(*c)))) letter = true;
        }
        char* copy = text;
        const size_t size = strlen(text) + 13;  // "*[1A2B3C4D] " and the end
        if (letter)
            if (auto* memory = static_cast<char*>(malloc(size))) {
                char code[12] = "";
                if (g_showHashes) snprintf(code, sizeof code, "[%08X] ", hash);
                snprintf(memory, size, "%.*s%s%s%s", static_cast<int>(at - text), text, star ? "*" : "", code, at);
                copy = memory;
            }
        found = copies.emplace(key, copy).first;
    }
    char* const result = found->second;
    ReleaseSRWLockExclusive(&lock);
    return result;
}

// Also for translators: the texts in the order the game asks for them, one new file per start.
// The game asks for a visible text again and again; it is written once, and again only after
// nobody asked for it for a while. "-" marks a text that is not in our file, "*" a changed one (changed=1).
constexpr ULONGLONG kRepeatMs = 2000;
void LogText(uint32_t hash, const char* text, const char* mark) {
    static SRWLOCK lock = SRWLOCK_INIT;
    static auto& asked = *new std::unordered_map<uint64_t, ULONGLONG>;
    static HANDLE file;
    const uint64_t key = uint64_t{hash} << 32 | CollisionKey(hash, text);  // one hash may have two texts
    AcquireSRWLockExclusive(&lock);
    const ULONGLONG now = GetTickCount64();
    const auto [last, first] = asked.try_emplace(key, now);
    const bool write = first || now - last->second >= kRepeatMs;
    last->second = now;
    if (write) {
        SYSTEMTIME t;
        GetLocalTime(&t);
        if (!file) {
            wchar_t name[64];
            swprintf(name, ARRAYSIZE(name), L"\\cs_texts_%04u-%02u-%02u_%02u-%02u-%02u.log", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
            file = CreateFileW((SelfDir() + name).c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file == INVALID_HANDLE_VALUE) Log("cannot create the text log (error %lu)", GetLastError());
            else Log("cs_hook.ini: texts are logged to %ls", name + 1);
        }
        if (file != INVALID_HANDLE_VALUE) {
            char start[64];
            snprintf(start, sizeof start, "%02u:%02u:%02u.%03u\t%08X\t%s", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, hash, mark);
            std::string line = start;
            for (const char* c = text; *c; ++c) line += static_cast<uint8_t>(*c) < 0x20 ? ' ' : *c;
            line += "\r\n";
            DWORD written;
            WriteFile(file, line.data(), static_cast<DWORD>(line.size()), &written, nullptr);
        }
    }
    ReleaseSRWLockExclusive(&lock);
}

// What the game gets for a text, with the help for translators if it is on.
char* Shown(uint32_t hash, char* text, bool ours, bool changed = false) {
    const bool star = changed && g_showChanged;
    if (g_logTexts && *text) LogText(hash, text, !ours ? "- " : star ? "*" : "");
    return star || (ours && g_showHashes) ? Marked(hash, text, star) : text;
}

char* Translate(uint32_t hash, char* original, std::atomic<bool>& seen, const char* site) {
    if (!original) return nullptr;  // the game has no such text; keep that visible to it
    const Texts* const texts = CurrentTexts();
    if (!texts) return Shown(hash, original, false);
    bool changed = false;
    if (texts->collisions.count) {
        if (char* text = texts->collisions.Find(CollisionKey(hash, original), &changed)) {
            LogCollisionOnce(text, "ok", hash, original, site);
            return Shown(hash, text, true, changed);
        }
        // Every colliding hash also has a marker entry, so a text that should have
        // matched but did not (e.g. game not in English) is visible in the log.
        if (char* marker = texts->collisions.Find(CollisionKey(hash, "\x01")))
            LogCollisionOnce(marker, "NOT MATCHED, main pack used", hash, original, site);
    }
    char* text = texts->main.Find(hash, &changed);
    if (!text) return Shown(hash, original, false);
    if (!seen.load(std::memory_order_relaxed) && !seen.exchange(true))
        Log("first translation via %s: %08X", site, hash);
    return Shown(hash, text, true, changed);
}

// ----------------------------------------------------------- finding the game
bool Readable(const uint8_t* p, size_t len) {
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(p, &mbi, sizeof mbi) || mbi.State != MEM_COMMIT) return false;
    constexpr DWORD kReadable = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ |
                                PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
    if (!(mbi.Protect & kReadable) || (mbi.Protect & PAGE_GUARD)) return false;
    return p + len <= static_cast<uint8_t*>(mbi.BaseAddress) + mbi.RegionSize;
}

struct Pattern {
    std::vector<uint8_t> bytes;
    std::vector<bool> fixed;
    size_t anchor = 0;  // the byte searched for first
};

Pattern ParsePattern(const char* text) {
    Pattern p;
    for (const char* c = text ? text : ""; *c;) {
        if (*c == ' ') { ++c; continue; }
        const bool any = *c == '?';
        const char hex[3] = {c[0], c[1], 0};
        p.bytes.push_back(any ? uint8_t{0} : static_cast<uint8_t>(strtoul(hex, nullptr, 16)));
        p.fixed.push_back(!any);
        c += c[1] ? 2 : 1;
    }
    // Very common bytes make a slow anchor.
    constexpr uint8_t kCommon[] = {0x00, 0x48, 0x8B, 0x89, 0x0F, 0x24, 0xCC, 0xFF, 0xE8, 0x4C, 0x8D, 0x85, 0xC0, 0x01, 0x20, 0x08};
    size_t best = SIZE_MAX;
    for (size_t i = 0; i < p.bytes.size(); ++i) {
        if (!p.fixed[i]) continue;
        size_t rank = 0;
        while (rank < sizeof kCommon && kCommon[rank] != p.bytes[i]) ++rank;
        if (best == SIZE_MAX || rank > best) best = rank, p.anchor = i;
    }
    if (best == SIZE_MAX) p.bytes.clear();  // nothing to look for
    return p;
}

// Readable parts of the image's code sections.
struct Range { uint8_t *from, *to; };
std::vector<Range> CodeRanges(const Image& image) {
    std::vector<Range> out;
    if (!Readable(image.base, 0x1000)) return out;
    auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image.base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew < 0 || dos->e_lfanew > 0x1000 - 0x400) return out;
    auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(image.base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return out;
    const IMAGE_SECTION_HEADER* s = IMAGE_FIRST_SECTION(nt);
    for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++s) {
        if (reinterpret_cast<const uint8_t*>(s + 1) > image.base + 0x1000) break;
        if (!(s->Characteristics & IMAGE_SCN_MEM_EXECUTE) || s->VirtualAddress >= image.size) continue;
        uint8_t* p = image.base + s->VirtualAddress;
        uint8_t* const end = p + (s->Misc.VirtualSize < image.size - s->VirtualAddress ? s->Misc.VirtualSize
                                                                                        : image.size - s->VirtualAddress);
        while (p < end) {
            MEMORY_BASIC_INFORMATION mbi;
            if (!VirtualQuery(p, &mbi, sizeof mbi)) break;
            uint8_t* next = static_cast<uint8_t*>(mbi.BaseAddress) + mbi.RegionSize;
            if (next > end) next = end;
            if (Readable(p, 1)) {
                if (!out.empty() && out.back().to == p) out.back().to = next;
                else out.push_back({p, next});
            }
            p = next;
        }
    }
    return out;
}

// The only match in the code, or nullptr if there is none or more than one.
uint8_t* FindOnly(const std::vector<Range>& code, const char* text) {
    const Pattern p = ParsePattern(text);
    const size_t n = p.bytes.size();
    uint8_t* found = nullptr;
    if (!n) return nullptr;
    for (const Range& r : code) {
        if (static_cast<size_t>(r.to - r.from) < n) continue;
        const uint8_t* const last = r.to - n + p.anchor;  // last possible anchor
        for (const uint8_t* a = r.from + p.anchor; a <= last; ++a) {
            a = static_cast<const uint8_t*>(memchr(a, p.bytes[p.anchor], last - a + 1));
            if (!a) break;
            const uint8_t* at = a - p.anchor;
            size_t i = 0;
            while (i < n && (!p.fixed[i] || at[i] == p.bytes[i])) ++i;
            if (i < n) continue;
            if (found) return nullptr;
            found = const_cast<uint8_t*>(at);
        }
    }
    return found;
}

// Code smaller than this is not the game; saves searching every system DLL.
constexpr size_t kMinCode = 32 << 20;

// Optional self-test of the texts whose hash collides ([debug] collisions=1), only with the real game data.
#define GAME_SELF_TEST
#if __has_include("game_sites.h")
#include "game_sites.h"
#else
#include "game_sites.example.h"
#endif
#undef GAME_SELF_TEST

char* DetourGetText(void* ctx, uint32_t hash) {
    static std::atomic<bool> seen;
    if (SelfTestActive() && CurrentTexts()) SelfTestStep();
    return Translate(hash, g_origGetText(ctx, hash), seen, "hook 1");
}

void HookFunctionLate();
std::atomic<bool> g_late;  // hook 1 waits for the first text that comes through hook 2

char* DetourFetched(uint32_t hash, char* original) {
    static std::atomic<bool> seen;
    if (g_late.load(std::memory_order_relaxed) && g_late.exchange(false)) HookFunctionLate();
    return Translate(hash, original, seen, "hook 2");
}

// -------------------------------------------------------- other hook modules
// Another module may patch the same two sites. We never patch over it and never
// restore our own jumps: the modules would overwrite each other while the game
// runs that code. The conflict is only named in the log and in the banner.
std::atomic<bool> g_conflict;
std::wstring g_conflictName;  // written once, before g_conflict is set

const uint8_t* g_game;
uint8_t* g_sites[2];          // set once both jumps are in place
uint8_t g_siteBytes[2][8];
std::atomic<bool> g_watch;

// Target of the jump at p, or nullptr if there is none we understand.
const uint8_t* JumpTarget(const uint8_t* p) {
    if (!Readable(p, 16)) return nullptr;
    const uint8_t* target = nullptr;
    if (p[0] == 0xE9) {  // jmp rel32
        int32_t rel;
        memcpy(&rel, p + 1, 4);
        return p + 5 + rel;
    }
    if (p[0] == 0xEB) return p + 2 + static_cast<int8_t>(p[1]);  // jmp rel8
    if (p[0] == 0xFF && p[1] == 0x25) {                          // jmp [rip+disp32]
        int32_t rel;
        memcpy(&rel, p + 2, 4);
        if (Readable(p + 6 + rel, 8)) memcpy(&target, p + 6 + rel, 8);
        return target;
    }
    const bool rax = p[0] == 0x48 && p[1] == 0xB8 && ((p[10] == 0xFF && p[11] == 0xE0) || (p[10] == 0x50 && p[11] == 0xC3));
    const bool r11 = p[0] == 0x49 && p[1] == 0xBB && p[10] == 0x41 && p[11] == 0xFF && p[12] == 0xE3;
    if (rax || r11) memcpy(&target, p + 2, 8);  // mov reg, imm64 / jmp reg (or push rax / ret)
    return target;
}

// Path of the module that contains p; false for the game image and for memory outside any module.
bool ForeignModule(const void* p, const uint8_t* game, std::wstring& path) {
    HMODULE m = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            static_cast<LPCWSTR>(p), &m) || reinterpret_cast<uint8_t*>(m) == game)
        return false;
    wchar_t buf[MAX_PATH * 4];
    DWORD n = GetModuleFileNameW(m, buf, ARRAYSIZE(buf));
    path.assign(buf, n);
    return n != 0;
}

// Finds out who owns the jump at `site`. Hooks often go through a stub outside any
// module, so follow the jumps, then look for an address that such a stub calls.
std::wstring HookOwner(const uint8_t* site, const uint8_t* game) {
    std::wstring path;
    const uint8_t* p = site;
    for (int hop = 0; hop < 8; ++hop) {
        const uint8_t* next = JumpTarget(p);
        if (!next) break;
        p = next;
        if (ForeignModule(p, game, path)) return path;
    }
    if (p != site && Readable(p, 80))
        for (int i = 0; i < 64; ++i) {
            const uint8_t* target = nullptr;
            if (p[i] == 0x48 && p[i + 1] == 0xB8) {  // mov rax, imm64
                memcpy(&target, p + i + 2, 8);
            } else if (p[i] == 0xFF && (p[i + 1] == 0x15 || p[i + 1] == 0x25)) {  // call/jmp [rip+disp32]
                int32_t rel;
                memcpy(&rel, p + i + 2, 4);
                if (Readable(p + i + 6 + rel, 8)) memcpy(&target, p + i + 6 + rel, 8);
            }
            if (target && ForeignModule(target, game, path)) return path;
        }
    if (kOtherHook && GetModuleHandleW(kOtherHook)) return kOtherHook;  // unknown stub: the usual suspect
    return L"";
}

void ReportConflict(const uint8_t* site, const uint8_t* game, const char* which, const char* when) {
    static std::atomic<bool> reported;
    if (reported.exchange(true)) return;
    const std::wstring path = HookOwner(site, game);
    const uint8_t* b = site;
    Log("CONFLICT: %s was %s by %ls [%02X %02X %02X %02X %02X %02X %02X %02X]. Use only one of the two modules.",
        which, when, path.empty() ? L"an unknown module" : path.c_str(), b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7]);
    g_conflictName = path.substr(path.find_last_of(L"\\/") + 1);
    g_conflict.store(true, std::memory_order_release);
}

// Called every few seconds after our jumps are in place.
void CheckSites() {
    if (!g_watch.load(std::memory_order_acquire) || g_conflict.load()) return;
    for (int i = 0; i < 2; ++i)
        if (memcmp(g_sites[i], g_siteBytes[i], 8) != 0)
            return ReportConflict(g_sites[i], g_game, i ? "hook 2" : "hook 1", "patched over");
}

// Address to patch at one place. `foreign` is set if another module's jump is already there.
uint8_t* Locate(const std::vector<Range>& code, const Site& site, bool& foreign) {
    foreign = false;
    if (uint8_t* at = FindOnly(code, site.pattern)) return at + site.patch;
    uint8_t* at = FindOnly(code, site.around);
    if (!at || !JumpTarget(at + site.aroundPatch)) return nullptr;
    foreign = true;
    return at + site.aroundPatch;
}

// One page that a rel32 jump can reach from anywhere in the image.
uint8_t* AllocNear(const uint8_t* base, size_t imageSize) {
    constexpr uintptr_t kGran = 0x10000, kReach = 0x7FF00000;
    const uintptr_t lo = reinterpret_cast<uintptr_t>(base), hi = lo + imageSize;
    auto tryAt = [](uintptr_t p) {
        return static_cast<uint8_t*>(VirtualAlloc(reinterpret_cast<void*>(p), 0x1000,
                                                  MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    };
    MEMORY_BASIC_INFORMATION mbi;
    for (uintptr_t p = (hi + kGran - 1) & ~(kGran - 1); p + 0x1000 - lo < kReach;) {
        if (!VirtualQuery(reinterpret_cast<void*>(p), &mbi, sizeof mbi)) break;
        uintptr_t end = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
        if (mbi.State == MEM_FREE && end - p >= 0x1000)
            if (uint8_t* m = tryAt(p)) return m;
        p = (end + kGran - 1) & ~(kGran - 1);
    }
    for (uintptr_t p = (lo & ~(kGran - 1)) - kGran; p >= kGran && hi - p < kReach;) {
        if (!VirtualQuery(reinterpret_cast<void*>(p), &mbi, sizeof mbi)) break;
        if (mbi.State == MEM_FREE)
            if (uint8_t* m = tryAt(p)) return m;
        uintptr_t start = mbi.State == MEM_FREE ? p : reinterpret_cast<uintptr_t>(mbi.AllocationBase);
        p = (start & ~(kGran - 1)) - kGran;
    }
    return nullptr;
}

struct Emitter {
    uint8_t* p;
    void Bytes(std::initializer_list<uint8_t> b) { for (uint8_t x : b) *p++ = x; }
    void Copy(const void* src, size_t n) { memcpy(p, src, n); p += n; }
    void Hex(const char* text) { for (uint8_t x : ParsePattern(text).bytes) *p++ = x; }
    void Ptr(const void* v) { Copy(&v, 8); }
    void Jmp(const uint8_t* target) {
        int32_t rel = static_cast<int32_t>(target - (p + 5));
        *p++ = 0xE9;
        Copy(&rel, 4);
    }
    void Align() { while (reinterpret_cast<uintptr_t>(p) & 15) *p++ = 0xCC; }
};

// Writes "jmp target" + NOPs over `len` (5..8) bytes with a single 8-byte store.
// The store is atomic, so other threads never see half a jump.
bool PatchJmp(uint8_t* at, size_t len, const uint8_t* target) {
    alignas(8) uint8_t code[8];
    memcpy(code, at, 8);
    memset(code, 0x90, len);
    int32_t rel = static_cast<int32_t>(target - (at + 5));
    code[0] = 0xE9;
    memcpy(code + 1, &rel, 4);
    LONG64 value;
    memcpy(&value, code, 8);
    DWORD old;
    if (!VirtualProtect(at, 8, PAGE_EXECUTE_READWRITE, &old)) return false;
    InterlockedExchange64(reinterpret_cast<volatile LONG64*>(at), value);
    VirtualProtect(at, 8, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, 8);
    return true;
}

// Darner adds its own items to the pause menu. For their names it patches the entry of the same function,
// just before the game starts, and it adds nothing if that code is no longer the original. So there hook 1
// comes later, when the game runs, and goes in front of Darner's jump: what we do not know, Darner answers.
constexpr const wchar_t* kPatchesFirst = L"darner_native.dll";

const uint8_t* g_lateEntry;  // our stub for hook 1; with g_sites written before g_late is set
size_t g_lateLength;

void WatchSites() {
    for (int i = 0; i < 2; ++i) memcpy(g_siteBytes[i], g_sites[i], 8);
    g_watch.store(true, std::memory_order_release);
}

void HookFunctionLate() {
    uint8_t* const at = g_sites[0];
    const uint8_t* const jump = JumpTarget(at);
    if (jump) g_origGetText = reinterpret_cast<GetTextFn>(const_cast<uint8_t*>(jump));
    const bool ok = PatchJmp(at, jump ? 5 : g_lateLength, g_lateEntry);
    Log("hook 1 %s, %ls", ok ? "ok" : "FAILED", jump ? L"in front of the other module's jump" : L"nobody else uses the function");
    if (ok) WatchSites();
}

void InstallHooks(const Image& image, const Game& game, uint8_t* first, uint8_t* second) {
    uint8_t* page = AllocNear(image.base, image.size);
    if (!page) return Log("FAILED: no free memory within 2 GB of the game image");

    Emitter e{page};
    const uint8_t* entry1 = e.p;  // first -> DetourGetText
    e.Bytes({0x48, 0xB8});        // mov rax, imm64
    e.Ptr(reinterpret_cast<void*>(&DetourGetText));
    e.Bytes({0xFF, 0xE0});        // jmp rax
    e.Align();
    g_origGetText = reinterpret_cast<GetTextFn>(e.p);  // stolen prologue, then back
    e.Copy(first, game.function.length);
    e.Jmp(first + game.function.length);
    e.Align();
    const uint8_t* entry2 = e.p;  // second -> DetourFetched(hash, text)
    e.Hex(game.inside.before);
    e.Bytes({0x48, 0xB8});        // mov rax, imm64
    e.Ptr(reinterpret_cast<void*>(&DetourFetched));
    e.Bytes({0xFF, 0xD0});        // call rax
    e.Hex(game.inside.after);
    e.Jmp(second + game.inside.length);

    DWORD old;
    if (!VirtualProtect(page, 0x1000, PAGE_EXECUTE_READ, &old))
        return Log("FAILED: cannot make the stub page executable (error %lu)", GetLastError());
    FlushInstructionCache(GetCurrentProcess(), page, 0x1000);

    if (DebugSwitch(L"collisions")) InitSelfTest(image);
    g_game = image.base;
    g_sites[0] = first;
    g_sites[1] = second;
    const bool late = GetModuleHandleW(kPatchesFirst) != nullptr;
    if (late) {
        g_lateEntry = entry1;
        g_lateLength = game.function.length;
        g_late.store(true);
    }
    bool a = late || PatchJmp(first, game.function.length, entry1);
    bool b = PatchJmp(second, game.inside.length, entry2);
    Log("hooks: 1 %s, 2 %s (game version %s, image %p, size 0x%zX, at %zX and %zX)", !a ? "FAILED" : late ? "later" : "ok", b ? "ok" : "FAILED",
        game.name, static_cast<void*>(image.base), image.size, static_cast<size_t>(first - image.base),
        static_cast<size_t>(second - image.base));
    if (a && b && !late) WatchSites();
}

std::atomic<bool> g_installed;

// Recognises the game image by its code, not its file name, which depends on the loader.
void TryImage(void* baseAddr, size_t imageSize) {
    const Image image{static_cast<uint8_t*>(baseAddr), imageSize};
    if (!image.base || imageSize < kMinCode || !kGames[0].function.pattern || g_installed.load() || g_conflict.load()) return;
    const std::vector<Range> code = CodeRanges(image);
    size_t total = 0;
    for (const Range& r : code) total += r.to - r.from;
    if (total < kMinCode) return;
    for (const Game& game : kGames) {
        bool foreign1, foreign2;
        uint8_t* first = Locate(code, game.function, foreign1);
        uint8_t* second = Locate(code, game.inside, foreign2);
        if (!first || !second) continue;
        // Our own jumps also look foreign, but g_installed is set before they are written.
        if (g_installed.load()) return;
        if (foreign1 || foreign2)
            return ReportConflict(foreign1 ? first : second, image.base, foreign1 ? "hook 1" : "hook 2", "already patched");
        if (!g_installed.exchange(true)) InstallHooks(image, game, first, second);
        return;
    }
}

// ------------------------------------------------------------ image discovery
struct UnicodeString { USHORT length, maximumLength; PWSTR buffer; };
struct DllLoadedData {
    ULONG flags;
    const UnicodeString* fullName;
    const UnicodeString* baseName;
    void* base;
    ULONG imageSize;
};
using NotifyFn = void(CALLBACK*)(ULONG reason, const DllLoadedData* data, void* ctx);
using LdrRegisterFn = LONG(NTAPI*)(ULONG flags, NotifyFn fn, void* ctx, void** cookie);

void CALLBACK OnDllNotification(ULONG reason, const DllLoadedData* data, void*) {
    if (reason == 1 && data) TryImage(data->base, data->imageSize);  // 1 = loaded, code not run yet
}

void ScanLoadedModules() {
    static HMODULE mods[4096];
    DWORD bytes = 0;
    if (!K32EnumProcessModules(GetCurrentProcess(), mods, sizeof mods, &bytes)) return;
    size_t n = bytes / sizeof(HMODULE);
    if (n > ARRAYSIZE(mods)) n = ARRAYSIZE(mods);
    for (size_t i = 0; i < n; ++i) {
        MODULEINFO mi;
        if (K32GetModuleInformation(GetCurrentProcess(), mods[i], &mi, sizeof mi))
            TryImage(mi.lpBaseOfDll, mi.SizeOfImage);
    }
}

// ------------------------------------------------------------- updating texts
// Only the text file is ever updated. The new texts are used at once, but the game keeps what it
// has already copied, so the banner recommends a restart. The old ones stay in memory for that.
#ifndef CS_HOOK_UPDATE_URL
#define CS_HOOK_UPDATE_URL ""
#endif
constexpr size_t kMaxPack = 100 << 20;

struct Config {
    std::wstring url;     // folder with cs_ui.version and cs_ui.bin; empty = no network at all
    std::wstring hotkey;  // as shown on the button
    UINT modifiers = 0, key = 0;
} g_config;

struct Manifest {
    std::string version, sha256;
    size_t size = 0;
} g_new;  // written once, before g_update becomes kOffer

enum Update { kIdle, kOffer, kRunning, kDone, kFailed };
std::atomic<int> g_update{kIdle};
std::atomic<int> g_percent;
const wchar_t* g_updateError;  // written before g_update becomes kFailed
bool g_missing;                // there was no text file; written before g_update leaves kIdle

// "Ctrl+Alt+U": Ctrl or Alt is required, the key is A-Z, 0-9 or F1-F24.
bool ParseHotkey(const std::wstring& text, Config& out) {
    UINT modifiers = 0, key = 0;
    std::wstring label;
    for (size_t at = 0; at <= text.size();) {
        const size_t end = text.find(L'+', at) == std::wstring::npos ? text.size() : text.find(L'+', at);
        std::wstring part = text.substr(at, end - at);
        at = end + 1;
        part.erase(0, part.find_first_not_of(L" \t"));
        part.erase(part.find_last_not_of(L" \t") + 1);
        for (wchar_t& c : part) if (c >= L'a' && c <= L'z') c -= 32;
        if (part.empty() || key) return false;
        const UINT f = part[0] == L'F' ? wcstoul(part.c_str() + 1, nullptr, 10) : 0;
        if (part == L"CTRL") modifiers |= MOD_CONTROL, label += L"Ctrl+";
        else if (part == L"ALT") modifiers |= MOD_ALT, label += L"Alt+";
        else if (part == L"SHIFT") modifiers |= MOD_SHIFT, label += L"Shift+";
        else if (f >= 1 && f <= 24 && part == L"F" + std::to_wstring(f)) key = VK_F1 + f - 1, label += L"F" + std::to_wstring(f);
        else if (part.size() == 1 && ((part[0] >= L'A' && part[0] <= L'Z') || (part[0] >= L'0' && part[0] <= L'9')))
            key = part[0], label += part;
        else return false;
    }
    if (!key || !(modifiers & (MOD_CONTROL | MOD_ALT))) return false;
    out.modifiers = modifiers;
    out.key = key;
    out.hotkey = label;
    return true;
}

void ReadConfig(const std::wstring& ini = SelfDir() + L"\\cs_hook.ini") {
    auto get = [&](const wchar_t* name, const wchar_t* fallback) {
        wchar_t value[1024];
        GetPrivateProfileStringW(L"update", name, fallback, value, ARRAYSIZE(value), ini.c_str());
        return std::wstring(value);
    };
    const std::wstring url = get(L"url", L""), check = get(L"check", L"");
    g_config.url = !check.empty() && check != L"1" ? L"" : url.empty() ? L"" CS_HOOK_UPDATE_URL : url;
    while (!g_config.url.empty() && g_config.url.back() == L'/') g_config.url.pop_back();
    if (!ParseHotkey(get(L"hotkey", L"Ctrl+Alt+U"), g_config)) {
        Log("cs_hook.ini: this hotkey cannot be used, Ctrl+Alt+U stays");
        ParseHotkey(L"Ctrl+Alt+U", g_config);
    }
}

// Numbers of "1.10.0" or "v1.10.0"; empty for anything else, such as a date or a commit id.
std::vector<uint32_t> ParseVersion(const char* p) {
    std::vector<uint32_t> out;
    if (*p == 'v') ++p;
    for (;; ++p) {
        uint32_t n = 0;
        int digits = 0;
        for (; *p >= '0' && *p <= '9' && digits < 9; ++p, ++digits) n = n * 10 + (*p - '0');
        if (!digits || out.size() == 8) return {};
        out.push_back(n);
        if (*p != '.') break;
    }
    if (*p || out.size() < 2) return {};
    while (out.size() > 2 && out.back() == 0) out.pop_back();  // 1.2.0 = 1.2
    return out;
}

bool NewerVersion(const char* offered, const char* installed) {
    const auto a = ParseVersion(offered), b = ParseVersion(installed);
    return !a.empty() && !b.empty() && a > b;
}

// Lines "version=1.2.3", "size=<bytes>" and "sha256=<hex>"; others are ignored.
bool ParseManifest(const char* text, Manifest& out) {
    auto field = [&](const char* name) -> std::string {
        const size_t n = strlen(name);
        for (const char* p = text; p; p = strchr(p, '\n')) {
            if (*p == '\n') ++p;
            if (strncmp(p, name, n) == 0) return std::string(p + n, strcspn(p + n, "\r\n"));
        }
        return {};
    };
    const std::string size = field("size=");
    out.version = field("version=");
    out.sha256 = field("sha256=");
    if (size.empty() || size.size() > 9 || size.find_first_not_of("0123456789") != std::string::npos) return false;
    out.size = strtoul(size.c_str(), nullptr, 10);
    return !ParseVersion(out.version.c_str()).empty() && out.size >= 16 && out.size <= kMaxPack &&
           out.sha256.size() == 64 && out.sha256.find_first_not_of("0123456789abcdef") == std::string::npos;
}

struct Internet {
    HINTERNET h;
    ~Internet() { if (h) WinHttpCloseHandle(h); }
    operator HINTERNET() const { return h; }
};

// Reads the whole answer into `buf`. One larger than `cap` is an error.
bool Download(const wchar_t* name, uint8_t* buf, size_t cap, ULONGLONG maxMs, size_t& got) {
    const std::wstring url = g_config.url + L"/" + name;
    const ULONGLONG start = GetTickCount64();
    auto fail = [&](const char* why) {
        const DWORD error = GetLastError();
        Log("update: %ls: %s (error %lu)", name, why, error);
        return false;
    };
    got = 0;
    wchar_t host[256], path[2048];
    URL_COMPONENTS u{};
    u.dwStructSize = sizeof u;
    u.lpszHostName = host;
    u.dwHostNameLength = ARRAYSIZE(host);
    u.lpszUrlPath = path;
    u.dwUrlPathLength = ARRAYSIZE(path);
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &u)) return fail("bad address");
    const bool https = u.nScheme == INTERNET_SCHEME_HTTPS;
    SetLastError(0);
    // Plain http only within this computer, for tests.
    if (!https && wcscmp(host, L"127.0.0.1") != 0 && _wcsicmp(host, L"localhost") != 0)
        return fail("refused, the address must start with https://");

    const Internet session{WinHttpOpen(L"ai-cestina", https ? WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY : WINHTTP_ACCESS_TYPE_NO_PROXY,
                                       WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0)};
    if (!session || !WinHttpSetTimeouts(session, 5000, 5000, 5000, 10000)) return fail("cannot start");
    const Internet connection{WinHttpConnect(session, host, u.nPort, 0)};
    if (!connection) return fail("cannot start");
    const Internet request{WinHttpOpenRequest(connection, L"GET", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                              WINHTTP_FLAG_REFRESH | (https ? WINHTTP_FLAG_SECURE : 0))};
    // GitHub redirects to another https host. Never send cookies or the Windows account.
    DWORD redirects = https ? WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP : WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    DWORD off = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
    if (!request || !WinHttpSetOption(request, WINHTTP_OPTION_REDIRECT_POLICY, &redirects, sizeof redirects) ||
        !WinHttpSetOption(request, WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof off))
        return fail("cannot start");
    if (!WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, nullptr, 0, 0, 0) ||
        !WinHttpReceiveResponse(request, nullptr))
        return fail("no answer from the server");
    DWORD status = 0, length = sizeof status;
    WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &length, nullptr);
    SetLastError(status);
    if (status != 200) return fail("the server refused");
    for (;;) {
        uint8_t extra;
        const bool full = got == cap;
        const size_t want = full ? 1 : cap - got < 65536 ? cap - got : 65536;
        DWORD n = 0;
        if (!WinHttpReadData(request, full ? &extra : buf + got, static_cast<DWORD>(want), &n)) return fail("the connection broke");
        SetLastError(0);
        if (!n) return true;
        if (full) return fail("larger than expected");
        got += n;
        if (g_update.load() == kRunning) g_percent = static_cast<int>(got * 100 / cap);
        if (GetTickCount64() - start > maxMs) return fail("took too long");
    }
}

std::string Sha256(uint8_t* data, size_t size) {
    uint8_t digest[32];
    if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, data, static_cast<ULONG>(size), digest, sizeof digest) != 0) return {};
    char hex[65];
    for (int i = 0; i < 32; ++i) snprintf(hex + 2 * i, 3, "%02x", digest[i]);
    return hex;
}

// Downloads the new texts and writes them to `file` only after every check.
// Returns nullptr on success, otherwise the reason for the banner.
const wchar_t* FetchPack(HANDLE file) {
    auto* data = static_cast<uint8_t*>(VirtualAlloc(nullptr, g_new.size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!data) return L"málo paměti";
    const wchar_t* error = nullptr;
    size_t got;
    Pack main, collisions;
    DWORD written = 0;
    if (!Download(L"cs_ui.bin", data, g_new.size, 30 * 60000, got)) {
        error = L"stahování selhalo";
    } else {
        const char* why = got != g_new.size ? "wrong size" : Sha256(data, got) != g_new.sha256 ? "wrong SHA-256" : ParseFile(data, got, main, collisions);
        if (!why) {
            const char* version = PackVersion(collisions);
            if (!main.count || !version || version != g_new.version) why = "it holds a different version";
        }
        if (why) {
            Log("update: rejected the downloaded cs_ui.bin: %s", why);
            error = L"stažený soubor je vadný";
        } else if (!WriteFile(file, data, static_cast<DWORD>(got), &written, nullptr) || written != got || !FlushFileBuffers(file)) {
            Log("update: cannot write the new file (error %lu)", GetLastError());
            error = L"zápis na disk selhal";
        }
    }
    VirtualFree(data, 0, MEM_RELEASE);
    return error;
}

// The text file itself changes only in the last step, a rename, which is all or nothing.
const wchar_t* InstallUpdate() {
    const std::wstring next = g_packPath + L".new", backup = g_packPath + L".bak", copy = backup + L".new";
    if (g_packFromEnv) {
        Log("update: CS_HOOK_PACK chose the text file, it is not changed");
        return L"soubor určuje CS_HOOK_PACK";
    }
    const DWORD attributes = GetFileAttributesW(g_packPath.c_str());
    const HANDLE file = !g_missing && (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_READONLY))
        ? INVALID_HANDLE_VALUE
        : CreateFileW(next.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        Log("update: the text file or its folder is read-only");
        return L"do složky s texty nejde zapisovat";
    }
    const wchar_t* error = FetchPack(file);
    CloseHandle(file);
    if (!error && ((!g_missing && (!CopyFileW(g_packPath.c_str(), copy.c_str(), FALSE) ||
                                   !MoveFileExW(copy.c_str(), backup.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))) ||
                   // A file that appeared meanwhile belongs to the player.
                   !MoveFileExW(next.c_str(), g_packPath.c_str(), (g_missing ? 0 : MOVEFILE_REPLACE_EXISTING) | MOVEFILE_WRITE_THROUGH))) {
        Log("update: cannot replace the text file (error %lu)", GetLastError());
        DeleteFileW(copy.c_str());
        error = L"soubor s texty nejde nahradit";
    }
    if (error) DeleteFileW(next.c_str());
    return error;
}

DWORD WINAPI InstallThread(void*) {
    g_updateError = InstallUpdate();
    if (!g_updateError && LoadPackFile(std::wstring(g_packPath))) g_live.store(true, std::memory_order_release);  // otherwise the next start uses them
    if (!g_updateError) Log("update: installed %s, used from %s%s", g_new.version.c_str(), g_live.load() ? "now on" : "the next start", g_missing ? "" : "; the old file is kept as .bak");
    else Log("update: failed, the old texts stay");
    g_update.store(g_updateError ? kFailed : kDone, std::memory_order_release);
    return 0;
}

// The player pressed the button or the hotkey.
void AcceptUpdate() {
    int expected = kOffer;
    if (!g_update.compare_exchange_strong(expected, kRunning)) return;
    Log("update: downloading %s", g_new.version.c_str());
    if (HANDLE t = CreateThread(nullptr, 0, InstallThread, nullptr, 0, nullptr)) CloseHandle(t);
    else g_updateError = L"málo paměti", g_update.store(kFailed, std::memory_order_release);
}

void DismissUpdate() {
    int expected = kOffer;
    if (g_update.compare_exchange_strong(expected, kIdle)) Log("update: offer closed");
}

DWORD WINAPI CheckThread(void*) {
    EnsurePack();
    const Texts* const texts = g_texts.load(std::memory_order_acquire);
    const char* installed = g_missing || !texts ? "" : PackVersion(texts->collisions);
    if (!g_missing && (!installed || ParseVersion(installed).empty()))
        return Log("update: the installed texts are not a release (%s), not checking", installed ? installed : "no version"), 0;
    uint8_t text[1024];
    size_t size;
    if (!Download(L"cs_ui.version", text, sizeof text - 1, 15000, size)) return 0;
    text[size] = 0;
    if (!ParseManifest(reinterpret_cast<const char*>(text), g_new)) return Log("update: cs_ui.version is damaged"), 0;
    if (g_missing) {
        Log("update: the texts are missing, downloading %s", g_new.version.c_str());
        g_update.store(kRunning, std::memory_order_release);
        return InstallThread(nullptr);
    }
    if (!NewerVersion(g_new.version.c_str(), installed))
        return Log("update: no newer texts (installed %s, published %s)", installed, g_new.version.c_str()), 0;
    Log("update: %s is available, installed %s", g_new.version.c_str(), installed);
    g_update.store(kOffer, std::memory_order_release);
    return 0;
}

// Once per game start, and only in the game itself: the loader may put us into other processes too.
void StartUpdateCheck() {
    static bool started;
    if (started || g_config.url.empty() || !g_watch.load()) return;
    started = true;
    EnsurePack();
    if (g_packPath.empty() && !g_packFromEnv) {
        g_packPath = SelfDir() + L"\\cs_ui.bin";
        // A damaged file stays as it is, the banner reports it.
        g_missing = GetFileAttributesW(g_packPath.c_str()) == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND;
    }
    if (HANDLE t = CreateThread(nullptr, 0, CheckThread, nullptr, 0, nullptr)) CloseHandle(t);
}

// ------------------------------------------------------------- version banner
// A small click-through window over the game window. It never takes focus and
// is hidden while another program is in front. A second window, the only part that can be
// clicked, holds the update button beside it, or the address of the project under it.
constexpr wchar_t kBannerClass[] = L"cs_hook_banner";
constexpr wchar_t kButtonClass[] = L"cs_hook_button";
constexpr wchar_t kHomePage[] = L"github.com/ai-cestina/gta6-ai-cestina";
constexpr DWORD kBannerMs = 20000, kBannerWaitMs = 180000;
constexpr DWORD kOfferMs = 60000, kOfferWaitMs = 1800000;
std::wstring g_bannerText;

bool Offering() { return g_update.load(std::memory_order_acquire) == kOffer && !g_conflict.load(); }

// What the second window holds.
enum class Extra { kNone, kButton, kLink };
std::atomic<Extra> g_extra{Extra::kNone};

Extra WantedExtra() {
    if (Offering()) return Extra::kButton;
    return g_update.load() == kIdle && !g_conflict.load() && g_texts.load() && kGames[0].function.pattern ? Extra::kLink : Extra::kNone;
}

void PaintLink(HDC dc, RECT r) {
    constexpr wchar_t kLabel[] = L"Nové verze a opravy textů: ";
    LOGFONTW look;
    GetObjectW(GetCurrentObject(dc, OBJ_FONT), sizeof look, &look);
    look.lfUnderline = TRUE;
    SIZE label, address;
    GetTextExtentPoint32W(dc, kLabel, ARRAYSIZE(kLabel) - 1, &label);
    GetTextExtentPoint32W(dc, kHomePage, ARRAYSIZE(kHomePage) - 1, &address);
    const int x = (r.right - label.cx - address.cx) / 2, y = (r.bottom - label.cy) / 2 - r.bottom / 10;  // close to the first line
    TextOutW(dc, x, y, kLabel, ARRAYSIZE(kLabel) - 1);
    HFONT font = CreateFontIndirectW(&look);
    HGDIOBJ old = SelectObject(dc, font);
    SetTextColor(dc, RGB(120, 190, 255));
    TextOutW(dc, x + label.cx, y, kHomePage, ARRAYSIZE(kHomePage) - 1);
    SelectObject(dc, old);
    DeleteObject(font);
}

void PaintBanner(HDC dc, RECT r, Extra part) {
    const bool restart = g_update.load(std::memory_order_acquire) == kDone && !g_conflict.load();  // a warning
    HBRUSH back = CreateSolidBrush(part == Extra::kButton ? RGB(30, 110, 60) : restart ? RGB(140, 80, 0) : RGB(20, 20, 24));
    FillRect(dc, &r, back);
    DeleteObject(back);
    HFONT font = CreateFontW(-(r.bottom * 9 / 20), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                             CLEARTYPE_QUALITY, 0, L"Segoe UI");
    HGDIOBJ old = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    constexpr UINT kFormat = DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS;
    if (part == Extra::kButton) {  // the last square closes the offer
        RECT close = r;
        r.right = close.left = r.right - r.bottom;
        DrawTextW(dc, L"×", -1, &close, kFormat);
        const std::wstring text = L"Aktualizovat" + (g_config.hotkey.empty() ? L"" : L" (" + g_config.hotkey + L")");
        DrawTextW(dc, text.c_str(), -1, &r, kFormat);
    } else if (part == Extra::kLink) {
        PaintLink(dc, r);
    } else {
        DrawTextW(dc, g_bannerText.c_str(), -1, &r, kFormat);
    }
    SelectObject(dc, old);
    DeleteObject(font);
}

LRESULT CALLBACK BannerProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(w, &ps);
        RECT r;
        GetClientRect(w, &r);
        PaintBanner(dc, r, Extra::kNone);
        EndPaint(w, &ps);
        return 0;
    }
    if (msg == WM_NCHITTEST) return HTTRANSPARENT;
    return DefWindowProcW(w, msg, wp, lp);
}

// On its own thread, because starting a browser can take a while.
DWORD WINAPI HomePageThread(void*) {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    const auto result = reinterpret_cast<INT_PTR>(
        ShellExecuteW(nullptr, L"open", (std::wstring(L"https://") + kHomePage).c_str(), nullptr, nullptr, SW_SHOWNORMAL));
    Log(result > 32 ? "banner: project page opened" : "banner: the project page cannot be opened (error %d)", static_cast<int>(result));
    if (SUCCEEDED(com)) CoUninitialize();
    return 0;
}

void OpenHomePage() {
    static ULONGLONG last;  // a double click opens it once
    const ULONGLONG now = GetTickCount64();
    if (last && now - last < 2000) return;
    last = now;
    if (HANDLE t = CreateThread(nullptr, 0, HomePageThread, nullptr, 0, nullptr)) CloseHandle(t);
}

LRESULT CALLBACK ButtonProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    static bool pressed;
    RECT r;
    GetClientRect(w, &r);
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        PaintBanner(BeginPaint(w, &ps), r, g_extra);
        EndPaint(w, &ps);
        return 0;
    }
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_LBUTTONDOWN:
        pressed = true;
        return 0;
    case WM_LBUTTONUP:
        if (pressed && g_extra == Extra::kLink) OpenHomePage();
        else if (pressed) static_cast<short>(LOWORD(lp)) >= r.right - r.bottom ? DismissUpdate() : AcceptUpdate();
        pressed = false;
        return 0;
    case WM_HOTKEY:
        AcceptUpdate();
        return 0;
    }
    return DefWindowProcW(w, msg, wp, lp);
}

// The foreground window, if it is a real window of this process.
HWND GameWindow() {
    HWND w = GetForegroundWindow();
    DWORD pid = 0;
    if (!w || !GetWindowThreadProcessId(w, &pid) || pid != GetCurrentProcessId() || IsIconic(w)) return nullptr;
    RECT r;
    return GetClientRect(w, &r) && r.right >= 640 && r.bottom >= 360 ? w : nullptr;
}

std::wstring BannerText() {
    if (g_conflict.load(std::memory_order_acquire))
        return L"AI Čeština: koliduje s " + (g_conflictName.empty() ? std::wstring(L"neznámým modulem") : g_conflictName) +
               L" – nech jen jeden";
    if (!kGames[0].function.pattern) return L"AI Čeština: zkušební sestavení bez zapojení do hry";
    const int update = g_update.load(std::memory_order_acquire);
    std::wstring offered;
    if (update != kIdle) offered.assign(g_new.version.begin(), g_new.version.end());  // digits and dots
    switch (update) {
    case kOffer: return L"AI Čeština: je nová verze textů " + offered;
    case kRunning: return L"AI Čeština: stahuji texty " + offered + L"  •  " + std::to_wstring(g_percent.load()) + L" %";
    case kDone: return L"AI Čeština: texty " + offered + (!g_live.load() ? L" jsou stažené, začnou platit po restartu hry"
                                                      : g_missing     ? L" jsou stažené, zbytek se přeloží po restartu"
                                                                      : L" už platí, lepší je ale hru restartovat");
    case kFailed: return std::wstring(L"AI Čeština: texty zůstaly původní – ") + g_updateError;
    }
    const Texts* const texts = g_texts.load(std::memory_order_acquire);
    if (!texts || !texts->main.count) {
        return L"AI Čeština: texty se nepodařilo načíst, chybí cs_ui.bin?";
    } else {
        wchar_t version[128] = L"neznámá";
        if (const char* v = PackVersion(texts->collisions)) MultiByteToWideChar(CP_UTF8, 0, v, -1, version, ARRAYSIZE(version));
        version[ARRAYSIZE(version) - 1] = 0;
        return std::wstring(L"AI Čeština  •  verze textů: ") + version + L"  •  počet textů: " +
                       std::to_wstring(texts->main.count);
    }
}

// Places in a client area of cx * cy pixels.
struct Places { RECT banner, extra; };  // left, top, width, height
Places PlaceBanner(long cx, long cy, Extra extra) {
    const long h = cy / 24 > 26 ? cy / 24 : 26;
    const long width = h * 17 < cx ? h * 17 : cx, button = extra == Extra::kButton ? h * 8 : 0;
    const long x = (cx - width) / 2, y = cy / 40;
    if (extra == Extra::kLink) return {{x, y, width, h}, {x, y + h, width, h}};
    return {{x, y, width - button, h}, {x + width - button, y, button, h}};
}

// The banner windows need an owner: CNF 2.0 draws the game into the first visible window of the process
// that has none. It would take the banner, and end when the banner closes.
HWND CreateBannerWindow(const wchar_t* name, WNDPROC proc, DWORD style, HWND owner) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = g_self;
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32649));  // IDC_HAND
    wc.lpszClassName = name;
    RegisterClassW(&wc);
    HWND w = CreateWindowExW(WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | style,
                             name, L"", WS_POPUP, 0, 0, 10, 10, owner, nullptr, g_self, nullptr);
    if (w) SetLayeredWindowAttributes(w, 0, 215, LWA_ALPHA);
    return w;
}

void ShowBanner() {
    g_bannerText = BannerText();
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HWND owner = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, g_self, nullptr);  // never shown
    HWND w = owner ? CreateBannerWindow(kBannerClass, BannerProc, WS_EX_TRANSPARENT, owner) : nullptr;
    if (!w) {
        Log("banner: cannot create window (error %lu)", GetLastError());
        if (owner) DestroyWindow(owner);
        return;
    }
    HWND button = CreateBannerWindow(kButtonClass, ButtonProc, WS_EX_TRANSPARENT, owner);
    constexpr DWORD kTick = 100;
    DWORD shown = 0;
    bool everShown = false, offered = false, hotkey = false;
    RECT last{};
    for (DWORD ticks = 0, waited = 0;; ++ticks, waited += kTick) {
        if (ticks % 20 == 0) {
            CheckSites();
            StartUpdateCheck();
        }
        const int state = g_update.load(std::memory_order_acquire);
        const Extra extra = button ? WantedExtra() : Extra::kNone;
        const bool offer = extra == Extra::kButton;
        if (g_extra.exchange(extra) != extra && button) InvalidateRect(button, nullptr, FALSE);
        if (offered && state == kIdle) break;  // closed by the player
        offered = state == kOffer;
        if (std::wstring text = BannerText(); text != g_bannerText) {  // e.g. a conflict found meanwhile
            g_bannerText = text;
            shown = 0;
            if (state != kIdle) waited = 0;
            InvalidateRect(w, nullptr, FALSE);
        }
        if (state != kRunning && (shown >= (offer ? kOfferMs : kBannerMs) || waited >= (offer ? kOfferWaitMs : kBannerWaitMs))) break;
        HWND game = GameWindow();
        // Taken only while the offer is visible, so other programs keep the combination.
        if (const bool want = offer && game && !g_config.hotkey.empty(); want != hotkey) {
            if (hotkey) {
                UnregisterHotKey(button, 1);
            } else if (!RegisterHotKey(button, 1, g_config.modifiers | MOD_NOREPEAT, g_config.key)) {
                Log("update: the hotkey is used by another program (error %lu), set a different one in cs_hook.ini", GetLastError());
                g_config.hotkey.clear();
                InvalidateRect(button, nullptr, FALSE);
            }
            hotkey = want && !g_config.hotkey.empty();
        }
        RECT c;
        POINT p{0, 0};
        if (!game) {
            ShowWindow(w, SW_HIDE);
        } else if (GetClientRect(game, &c) && ClientToScreen(game, &p)) {
            const auto [b, k] = PlaceBanner(c.right, c.bottom, extra);
            const RECT now{p.x + b.left, p.y + b.top, b.right, b.bottom};
            if (memcmp(&now, &last, sizeof now) != 0) {
                InvalidateRect(w, nullptr, FALSE);
                if (button) InvalidateRect(button, nullptr, FALSE);
            }
            last = now;
            SetWindowPos(w, HWND_TOPMOST, now.left, now.top, now.right, now.bottom, SWP_NOACTIVATE | SWP_SHOWWINDOW);
            if (extra != Extra::kNone) {
                // While the game hides the cursor to look around, clicks belong to the game.
                CURSORINFO cursor{};
                cursor.cbSize = sizeof cursor;
                const bool clickable = GetCursorInfo(&cursor) && (cursor.flags & CURSOR_SHOWING);
                const LONG_PTR style = GetWindowLongPtrW(button, GWL_EXSTYLE);
                const LONG_PTR wanted = clickable ? style & ~LONG_PTR{WS_EX_TRANSPARENT} : style | WS_EX_TRANSPARENT;
                if (wanted != style) SetWindowLongPtrW(button, GWL_EXSTYLE, wanted);
                SetWindowPos(button, HWND_TOPMOST, p.x + k.left, p.y + k.top, k.right, k.bottom, SWP_NOACTIVATE | SWP_SHOWWINDOW);
            }
            if (!everShown) Log("banner shown over a %ldx%ld window", c.right, c.bottom);
            everShown = true;
            shown += kTick;
        }
        if (button && (!game || extra == Extra::kNone)) ShowWindow(button, SW_HIDE);
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        Sleep(kTick);
    }
    if (offered) DismissUpdate();  // it ran out and comes back at the next start
    if (!everShown) Log("banner: the game window never came to the front");
    if (button) DestroyWindow(button);  // also gives the hotkey back
    DestroyWindow(w);
    DestroyWindow(owner);
    UnregisterClassW(kButtonClass, g_self);
    UnregisterClassW(kBannerClass, g_self);
}

DWORD WINAPI InitThread(void*) {
    HMODULE pinned;  // hooks and the notification point into this DLL: never unload
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                       reinterpret_cast<LPCWSTR>(&InitThread), &pinned);
    Log(kGames[0].function.pattern ? "cs_hook started" : "cs_hook started, built without game data: the game stays unchanged");
    // A second copy of this module, under any name or in any folder, stays passive.
    wchar_t name[64];
    swprintf(name, ARRAYSIZE(name), L"Local\\cs_hook_%lu", GetCurrentProcessId());
    if (CreateMutexW(nullptr, FALSE, name) && GetLastError() == ERROR_ALREADY_EXISTS) {
        Log("another copy of cs_hook is already loaded, this one does nothing: %ls", SelfDir().c_str());
        return 0;
    }
    auto reg = reinterpret_cast<LdrRegisterFn>(
        GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "LdrRegisterDllNotification"));
    void* cookie;
    LONG status = reg ? reg(0, OnDllNotification, nullptr, &cookie) : -1;
    if (status != 0) Log("LdrRegisterDllNotification failed (0x%08lX), only already loaded images are checked", status);
    ScanLoadedModules();  // after registering, so an image cannot slip in between
    EnsurePack();
    ReadConfig();
    ShowBanner();
    if (!g_installed.load() && !g_conflict.load())
        Log("the game code was not found: different game build, or not the game process");
    int seen = g_update.load();
    // Keep watching for a module that patches over us later, and show it once.
    while (!g_conflict.load() && (g_watch.load() || g_late.load())) {
        Sleep(5000);
        CheckSites();
        if (const int state = g_update.load(); g_conflict.load() || (state != kIdle && state != seen)) {
            ShowBanner();  // the answer about updates may come late
            seen = g_update.load();
        }
    }
    return 0;
}

// WinHTTP, BCrypt, Shell32 and Ole32 are loaded at the first use, and always the ones of Windows: a file with
// such a name in the game folder may be some mod loader.
FARPROC WINAPI DelayLoadHook(unsigned event, DelayLoadInfo* info) {
    wchar_t dir[MAX_PATH];
    if (event != dliNotePreLoadLibrary || !GetSystemDirectoryW(dir, ARRAYSIZE(dir))) return nullptr;
    const std::string name = info->szDll;
    return reinterpret_cast<FARPROC>(LoadLibraryW((std::wstring(dir) + L"\\" + std::wstring(name.begin(), name.end())).c_str()));
}

}  // namespace

extern "C" const PfnDliHook __pfnDliNotifyHook2 = DelayLoadHook;

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = self;
        if (HANDLE t = CreateThread(nullptr, 0, InitThread, nullptr, 0, nullptr)) CloseHandle(t);
    }
    return TRUE;
}
