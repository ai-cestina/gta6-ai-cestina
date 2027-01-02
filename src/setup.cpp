// AI Čeština setup: one file that holds cs_hook.dll and cs_ui.bin and copies them into the
// mods folder of the ports it finds. No admin rights, no network, no registry, no game file touched.
//
//   setup.exe                         the window
//   setup.exe /install <mods folder>  the same without a window; exit code 0 = done
//   setup.exe /remove <mods folder>
//   setup.exe /find <file> <folder>...  writes the mods folders found under the given folders
//   setup.exe /launchers <file>         writes those named in the settings of the launchers
#define UNICODE
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <shlobj.h>
#pragma comment(lib, "user32")
#pragma comment(lib, "gdi32")
#pragma comment(lib, "comctl32")
#pragma comment(lib, "shell32")
#pragma comment(lib, "ole32")
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

struct Blob {
    const uint8_t* data = nullptr;
    size_t size = 0;
};

Blob Resource(int id) {
    HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA);
    HGLOBAL g = r ? LoadResource(nullptr, r) : nullptr;
    return g ? Blob{static_cast<const uint8_t*>(LockResource(g)), SizeofResource(nullptr, r)} : Blob{};
}

// ------------------------------------------------------------- version of the texts
// The second block of cs_ui.bin holds it under the key of (table 0, "\x02"), see tools/package.py.
template <class Read>  // bool Read(size_t offset, void* to, size_t size)
std::wstring TextVersion(Read read) {
    uint32_t start = 0, count = 0, key = 0x811C9DC5;
    for (uint32_t b : {0u, 0u, 0u, 0u, 2u}) key = (key ^ b) * 0x01000193;
    if (!read(12, &start, 4) || !start || !read(size_t{start} + 8, &count, 4) || count > 100000) return L"";
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t e[3];
        char text[64] = {};
        if (!read(size_t{start} + 16 + size_t{i} * 12, e, 12)) return L"";
        if (e[0] != key) continue;
        if (e[2] >= sizeof text || !read(size_t{start} + 16 + size_t{count} * 12 + e[1], text, e[2])) return L"";
        return std::wstring(text, text + strlen(text));  // digits and dots, or a date
    }
    return L"";
}

std::wstring OwnVersion() {
    const Blob b = Resource(2);
    return TextVersion([&](size_t at, void* to, size_t n) { return at + n <= b.size && memcpy(to, b.data + at, n); });
}

// ------------------------------------------------------------- files
std::wstring Join(const std::wstring& dir, const wchar_t* name) { return dir + (dir.ends_with(L'\\') ? L"" : L"\\") + name; }
bool IsDir(const std::wstring& p) { const DWORD a = GetFileAttributesW(p.c_str()); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY); }
bool IsFile(const std::wstring& p) { const DWORD a = GetFileAttributesW(p.c_str()); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }
bool Same(const std::wstring& a, const std::wstring& b) { return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_EQUAL; }
std::wstring Parent(const std::wstring& p) { return p.substr(0, p.find_last_of(L'\\')); }
std::wstring Leaf(const std::wstring& p) { return p.substr(p.find_last_of(L'\\') + 1); }

std::wstring InstalledVersion(const std::wstring& mods) {
    if (!IsFile(Join(mods, L"cs_hook.dll"))) return L"";
    HANDLE f = CreateFileW(Join(mods, L"cs_ui.bin").c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return L"bez textů";
    const std::wstring v = TextVersion([&](size_t at, void* to, size_t n) {
        LARGE_INTEGER p;
        p.QuadPart = static_cast<LONGLONG>(at);
        DWORD got;
        return SetFilePointerEx(f, p, nullptr, FILE_BEGIN) && ReadFile(f, to, static_cast<DWORD>(n), &got, nullptr) && got == n;
    });
    CloseHandle(f);
    return v.empty() ? L"neznámá verze" : v;
}

std::wstring Reason(DWORD e) {
    switch (e) {
    case ERROR_SHARING_VIOLATION: case ERROR_LOCK_VIOLATION: case ERROR_USER_MAPPED_FILE:
        return L"soubor se právě používá, zavři hru a zkus to znovu";
    case ERROR_ACCESS_DENIED: case ERROR_WRITE_PROTECT:
        return L"do složky nejde zapisovat. Zavři hru, případně spusť instalátor jako správce";
    case ERROR_DISK_FULL: case ERROR_HANDLE_DISK_FULL:
        return L"na disku není dost místa";
    }
    return L"chyba Windows číslo " + std::to_wstring(e);
}

// The running game keeps the module loaded, and then nothing in the folder may change.
DWORD InUse(const std::wstring& file) {
    HANDLE f = CreateFileW(file.c_str(), GENERIC_READ | GENERIC_WRITE | DELETE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) {
        const DWORD e = GetLastError();
        return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND ? 0 : e;
    }
    CloseHandle(f);
    return 0;
}

DWORD Put(const std::wstring& file, Blob b) {
    const std::wstring temp = file + L".new";
    HANDLE f = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return GetLastError();
    DWORD got = 0, e = 0;
    if (!WriteFile(f, b.data, static_cast<DWORD>(b.size), &got, nullptr) || got != b.size || !FlushFileBuffers(f))
        e = GetLastError() ? GetLastError() : ERROR_WRITE_FAULT;
    CloseHandle(f);
    if (!e && !MoveFileExW(temp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) e = GetLastError();
    if (e) DeleteFileW(temp.c_str());
    return e;
}

// Both return an empty text when done, otherwise the reason.
std::wstring Install(const std::wstring& mods) {
    const Blob dll = Resource(1), texts = Resource(2);
    if (!dll.size || !texts.size) return L"instalátor je poškozený, stáhni ho znovu";
    if (const int e = SHCreateDirectoryExW(nullptr, mods.c_str(), nullptr); e && !IsDir(mods)) return Reason(static_cast<DWORD>(e));
    for (const wchar_t* name : {L"cs_hook.dll", L"cs_ui.bin"})
        if (DWORD e = InUse(Join(mods, name))) return Reason(e);
    if (DWORD e = Put(Join(mods, L"cs_ui.bin"), texts)) return Reason(e);
    if (DWORD e = Put(Join(mods, L"cs_hook.dll"), dll)) return Reason(e);
    return L"";
}

// Only our own files. Settings and logs of the player stay.
std::wstring Remove(const std::wstring& mods) {
    const wchar_t* names[] = {L"cs_hook.dll", L"cs_ui.bin", L"cs_ui.bin.bak"};
    for (const wchar_t* name : names)
        if (DWORD e = InUse(Join(mods, name))) return Reason(e);
    for (const wchar_t* name : names)
        if (!DeleteFileW(Join(mods, name).c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND && GetLastError() != ERROR_PATH_NOT_FOUND)
            return Reason(GetLastError());
    return L"";
}

// ------------------------------------------------------------- finding the ports
struct Port {
    std::wstring name, mods;
};

// Where a port keeps its mods, by the name of its program.
struct Rule {
    const wchar_t *exe, *name;
    const wchar_t* shared;  // under %LOCALAPPDATA%; nullptr = beside the program
};
constexpr Rule kRules[] = {
    {L"vodka.exe", L"Vodka", nullptr},
    {L"vodka-continued.exe", L"Vodka Continued", nullptr},
    {L"tequila.exe", L"Tequila", nullptr},
    {L"whiskey.exe", L"Whiskey", nullptr},
    {L"victory-suspect.exe", L"Suspect", nullptr},
    {L"suspect-classic.exe", L"Suspect", nullptr},
    {L"victory-amd.exe", L"Victory", nullptr},
    {L"larp.exe", L"Larp", nullptr},
    {L"cnf.exe", L"CNF", nullptr},
    {L"MiniXS.exe", L"MiniXS", L"larp\\mods"},
    {L"darner.exe", L"Darner", L"darner\\mods"},
    {L"coroq-engine.exe", L"Coroq", L"Coroq\\mods"},
    {L"victory.exe", L"Victory", L"victory\\mods"},
    {L"victory-play.exe", L"Victory", L"victory\\mods"},
    {L"revictory.exe", L"Victory", L"victory\\mods"},
    {L"Foxhound.exe", L"Foxhound", L"victory\\mods"},
    {L"OceanDrive.exe", L"OceanDrive", L"victory\\mods"},
};

std::wstring Variable(const wchar_t* name) {
    wchar_t v[MAX_PATH] = {};
    const DWORD n = GetEnvironmentVariableW(name, v, ARRAYSIZE(v));
    return n && n < ARRAYSIZE(v) ? v : L"";
}
std::wstring LocalAppData() { return Variable(L"LOCALAPPDATA"); }

// "Vodka-continued" is "Vodka Continued".
bool SameName(std::wstring a, std::wstring b) {
    for (std::wstring* s : {&a, &b}) std::erase_if(*s, [](wchar_t c) { return c == L' ' || c == L'-' || c == L'_'; });
    return Same(a, b);
}

bool Match(const std::wstring& dir, const wchar_t* file, Port& out) {
    for (const Rule& r : kRules) {
        if (!Same(file, r.exe)) continue;
        if (r.shared) {
            if (LocalAppData().empty()) return false;
            out = {r.name, Join(LocalAppData(), r.shared)};
        } else {
            if (IsFile(Join(Parent(dir), file))) return false;  // a second copy inside the port, for example in "native"
            // The larp family has its program in "bin" and the mods one level up.
            const std::wstring home = Same(Leaf(dir), L"bin") && Same(r.exe, L"larp.exe") ? Parent(dir) : dir;
            const std::wstring port = Same(Leaf(dir), L"bin") ? Parent(dir) : home;  // CNF 2.0 has the mods in "bin" too
            const std::wstring folder = Same(Leaf(port), L"app") ? Leaf(Parent(port)) : Leaf(port);  // ViceLauncher: <port>\app
            out = {SameName(folder, r.name) || folder.ends_with(L':') ? r.name : std::wstring(r.name) + L" (" + folder + L")", Join(home, L"mods")};
            // CNF 2.0 loads no mods by itself. cnf-loader is an avrt.dll beside it.
            if (Same(r.exe, L"cnf.exe") && !IsFile(Join(dir, L"avrt.dll"))) out.name += L", chybí cnf-loader";
        }
        return true;
    }
    return false;
}

std::atomic<bool> g_stop;

// Program files are looked for by name only, nothing is opened.
template <class Found>
void Search(const std::wstring& dir, int depth, const Found& found) {
    WIN32_FIND_DATAW d;
    HANDLE h = FindFirstFileExW(Join(dir, L"*").c_str(), FindExInfoBasic, &d, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
    if (h == INVALID_HANDLE_VALUE) return;
    std::vector<std::wstring> next;
    do {
        if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (d.cFileName[0] == L'.' || d.cFileName[0] == L'$' || (d.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) continue;
            bool skip = false;
            for (const wchar_t* s : {L"Windows", L"WinSxS", L"System Volume Information", L"node_modules", L"Windows Kits", L"Microsoft", L"Packages", L"Temp", L"__pycache__"})
                skip |= Same(d.cFileName, s);
            if (!skip && depth > 0) next.push_back(Join(dir, d.cFileName));
        } else if (Port p; Match(dir, d.cFileName, p)) {
            found(p);
        }
    } while (!g_stop && FindNextFileW(h, &d));
    FindClose(h);
    for (const std::wstring& n : next) {
        if (g_stop) return;
        Search(n, depth - 1, found);
    }
}

constexpr int kDepth = 6;

// ------------------------------------------------------------- settings of the launchers
// Read only. Of the JSON we need just the texts and the names they are stored under.
struct Setting {
    std::wstring key, value;
};

std::vector<Setting> Settings(const std::wstring& file) {
    std::vector<Setting> all;
    HANDLE f = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return all;
    LARGE_INTEGER size{};
    std::string raw;
    if (GetFileSizeEx(f, &size) && size.QuadPart > 0 && size.QuadPart < 8 << 20) {
        raw.resize(static_cast<size_t>(size.QuadPart));
        DWORD got = 0;
        if (!ReadFile(f, raw.data(), static_cast<DWORD>(raw.size()), &got, nullptr)) got = 0;
        raw.resize(got);
    }
    CloseHandle(f);
    if (raw.empty()) return all;
    std::wstring s(static_cast<size_t>(MultiByteToWideChar(CP_UTF8, 0, raw.data(), static_cast<int>(raw.size()), nullptr, 0)), 0);
    MultiByteToWideChar(CP_UTF8, 0, raw.data(), static_cast<int>(raw.size()), s.data(), static_cast<int>(s.size()));
    std::wstring key;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == L',' || s[i] == L'{') key.clear();
        if (s[i] != L'"') continue;
        std::wstring text;
        for (++i; i < s.size() && s[i] != L'"'; ++i) {
            if (s[i] != L'\\' || i + 1 >= s.size()) {
                text += s[i];
            } else if (s[++i] == L'u' && i + 4 < s.size()) {
                text += static_cast<wchar_t>(wcstoul(s.substr(i + 1, 4).c_str(), nullptr, 16));
                i += 4;
            } else {
                text += s[i] == L'n' ? L'\n' : s[i] == L't' ? L'\t' : s[i];
            }
        }
        size_t next = i + 1;
        while (next < s.size() && wcschr(L" \t\r\n", s[next])) ++next;
        if (next < s.size() && s[next] == L':') key = text;
        else all.push_back({key, text});
    }
    return all;
}

bool FullPath(const std::wstring& p) { return p.size() > 3 && p[1] == L':' && (p[2] == L'\\' || p[2] == L'/'); }

// The ports the launchers know about; much faster than looking through the disks.
template <class Found>
void FromLaunchers(const Found& found) {
    const std::wstring roaming = Variable(L"APPDATA"), local = LocalAppData();
    for (const std::wstring& file : {Join(roaming, L"app.skuza.vodka\\launcher-config.json"), Join(roaming, L"app.tequila.launcher\\launcher-config.json"),
                                     Join(local, L"AmericasLauncher\\config.json"), Join(local, L"ViceLauncher\\settings.json")}) {
        const std::vector<Setting> all = Settings(file);
        // The Vodka launcher starts Vodka and Vodka Continued with one mods folder, if the player has set it.
        std::wstring own;
        for (const Setting& s : all)
            if (s.key == L"modsDir" && FullPath(s.value)) own = s.value;
        for (wchar_t& c : own) if (c == L'/') c = L'\\';
        while (own.size() > 3 && own.back() == L'\\') own.pop_back();
        if (!own.empty()) found(Port{file.find(L"app.skuza.vodka") != std::wstring::npos ? L"Vodka a Vodka Continued" : L"Tequila", own});
        for (Setting s : all) {
            if (g_stop) return;
            if (!FullPath(s.value)) continue;
            for (wchar_t& c : s.value) if (c == L'/') c = L'\\';
            if (Port p; IsFile(s.value) && Match(Parent(s.value), Leaf(s.value).c_str(), p)) {
                if (own.empty()) found(p);
            } else if (s.key == L"folder" || s.key == L"workspaceRoot" || s.key == L"CustomRunnersDir" || s.key == L"VodkaInstallDir") {
                Search(s.value, 4, found);
            }
        }
    }
}

std::vector<std::wstring> Drives() {
    std::vector<std::wstring> all;
    wchar_t text[512];
    const DWORD n = GetLogicalDriveStringsW(ARRAYSIZE(text) - 1, text);
    for (const wchar_t* p = text; n && n < ARRAYSIZE(text) && *p; p += wcslen(p) + 1)
        if (const UINT t = GetDriveTypeW(p); t == DRIVE_FIXED || t == DRIVE_REMOVABLE) all.push_back(p);
    return all;
}

// The folder the player picked: the mods folder itself, or the folder of the port.
Port FromFolder(std::wstring dir) {
    while (dir.size() > 3 && dir.back() == L'\\') dir.pop_back();
    if (Same(Leaf(dir), L"mods")) return {Leaf(Parent(dir)), dir};
    Port found;
    Search(dir, 2, [&](const Port& p) { if (found.mods.empty()) found = p; });
    if (!found.mods.empty()) return found;
    return {Leaf(dir), IsDir(Join(dir, L"mods")) ? Join(dir, L"mods") : dir};
}

// ------------------------------------------------------------- window
enum { kList = 100, kAdd, kInstall, kRemove, kClose, kStatus };
constexpr UINT kFound = WM_APP + 1, kSearched = WM_APP + 2;
constexpr DWORD kTitleColor = RGB(224, 64, 158);
HWND g_window, g_list, g_status;
HFONT g_font, g_title;
UINT g_dpi = 96;
bool g_searching = true, g_touched = false;
std::vector<Port> g_ports;
std::atomic<int> g_threads;

int Px(int v) { return MulDiv(v, static_cast<int>(g_dpi), 96); }

void Status(const std::wstring& text) { SetWindowTextW(g_status, text.c_str()); }

void Refresh(int i) {
    const std::wstring v = InstalledVersion(g_ports[i].mods);
    std::wstring text = v.empty() ? L"není nainstalováno" : v;
    ListView_SetItemText(g_list, i, 1, text.data());
}

void AddPort(const Port& p, bool check) {
    for (size_t i = 0; i < g_ports.size(); ++i)
        if (Same(g_ports[i].mods, p.mods)) {
            if (check) ListView_SetCheckState(g_list, static_cast<int>(i), TRUE);
            return;
        }
    g_ports.push_back(p);
    const int i = static_cast<int>(g_ports.size()) - 1;
    LVITEMW item{};
    item.mask = LVIF_TEXT;
    item.iItem = i;
    item.pszText = g_ports[i].name.data();
    ListView_InsertItem(g_list, &item);
    ListView_SetItemText(g_list, i, 2, g_ports[i].mods.data());
    Refresh(i);
    ListView_SetCheckState(g_list, i, check);
}

DWORD WINAPI SearchThread(void* root) {
    std::wstring* dir = static_cast<std::wstring*>(root);
    const auto found = [](const Port& p) {
        Port* copy = new Port(p);
        if (!PostMessageW(g_window, kFound, 0, reinterpret_cast<LPARAM>(copy))) delete copy;
    };
    if (dir->empty()) FromLaunchers(found);
    else Search(*dir, kDepth, found);
    delete dir;
    if (--g_threads == 0) PostMessageW(g_window, kSearched, 0, 0);
    return 0;
}

void StartSearch() {
    std::vector<std::wstring> drives = Drives();
    drives.insert(drives.begin(), L"");  // the settings of the launchers
    g_threads = static_cast<int>(drives.size());
    for (const std::wstring& d : drives) {
        std::wstring* copy = new std::wstring(d);
        if (HANDLE t = CreateThread(nullptr, 0, SearchThread, copy, 0, nullptr)) CloseHandle(t);
        else SearchThread(copy);
    }
}

std::wstring PickFolder() {
    std::wstring result;
    IFileOpenDialog* dialog = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)))) return result;
    DWORD options = 0;
    dialog->GetOptions(&options);
    dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    dialog->SetTitle(L"Vyber složku portu nebo jeho složku mods");
    IShellItem* item = nullptr;
    if (SUCCEEDED(dialog->Show(g_window)) && SUCCEEDED(dialog->GetResult(&item))) {
        wchar_t* path = nullptr;
        if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) result = path, CoTaskMemFree(path);
        item->Release();
    }
    dialog->Release();
    return result;
}

void Apply(bool install) {
    std::vector<int> chosen;
    for (int i = 0; i < static_cast<int>(g_ports.size()); ++i)
        if (ListView_GetCheckState(g_list, i)) chosen.push_back(i);
    if (chosen.empty()) return Status(L"Nejdřív zaškrtni aspoň jeden port, nebo přidej jeho složku.");
    HCURSOR old = SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(32514)));  // IDC_WAIT
    std::wstring failed;
    int done = 0;
    for (int i : chosen) {
        if (!install && InstalledVersion(g_ports[i].mods).empty()) continue;
        const std::wstring why = install ? Install(g_ports[i].mods) : Remove(g_ports[i].mods);
        if (why.empty()) ++done;
        else failed += L"\n\n" + g_ports[i].name + L": " + why + L".";
        Refresh(i);
    }
    SetCursor(old);
    if (!failed.empty()) {
        Status(L"Něco se nepovedlo.");
        MessageBoxW(g_window, (L"Tyhle porty se nepovedlo změnit:" + failed).c_str(), L"AI Čeština", MB_ICONWARNING);
    } else if (install) {
        Status(L"Hotovo. Ve hře nech jazyk textů angličtinu (English), čeština se ukáže místo ní.");
    } else {
        Status(done ? L"Hotovo, čeština je odebraná." : L"V zaškrtnutých portech čeština není.");
    }
}

HWND Control(const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id) {
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, Px(x), Px(y), Px(w), Px(h), g_window,
                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
    SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(g_font), FALSE);
    return c;
}

void CreateControls() {
    LOGFONTW f{};
    f.lfHeight = -Px(15);
    f.lfCharSet = DEFAULT_CHARSET;
    f.lfQuality = CLEARTYPE_QUALITY;
    wcscpy_s(f.lfFaceName, L"Segoe UI");
    g_font = CreateFontIndirectW(&f);
    f.lfHeight = -Px(28);
    f.lfWeight = FW_BOLD;
    g_title = CreateFontIndirectW(&f);
    HWND icon = Control(L"STATIC", L"", SS_ICON | SS_REALSIZECONTROL, 20, 16, 48, 48, 0);
    SendMessageW(icon, STM_SETICON, reinterpret_cast<WPARAM>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON, Px(48), Px(48), 0)), 0);
    HWND title = Control(L"STATIC", L"AI Čeština", SS_NOPREFIX, 80, 12, 400, 36, 1);
    SendMessageW(title, WM_SETFONT, reinterpret_cast<WPARAM>(g_title), FALSE);
    Control(L"STATIC", (L"Neoficiální český překlad textů pro GTA 6, verze " + OwnVersion()).c_str(), SS_NOPREFIX, 81, 48, 660, 22, 0);
    Control(L"STATIC", L"Zavři hru a zaškrtni porty, do kterých chceš češtinu dát:", SS_NOPREFIX, 20, 84, 720, 22, 0);
    g_list = Control(WC_LISTVIEWW, L"", WS_TABSTOP | WS_BORDER | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_NOSORTHEADER, 20, 110, 720, 220, kList);
    ListView_SetExtendedListViewStyle(g_list, LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
    struct { const wchar_t* text; int width; } columns[] = {{L"Port", 210}, {L"Čeština", 140}, {L"Složka", 346}};
    for (int i = 0; i < 3; ++i) {
        LVCOLUMNW c{};
        c.mask = LVCF_TEXT | LVCF_WIDTH;
        c.pszText = const_cast<wchar_t*>(columns[i].text);
        c.cx = Px(columns[i].width);
        ListView_InsertColumn(g_list, i, &c);
    }
    g_status = Control(L"STATIC", L"Hledám porty na discích, může to trvat asi půl minuty…", SS_NOPREFIX, 20, 340, 720, 24, kStatus);
    Control(L"BUTTON", L"Přidat &složku…", WS_TABSTOP, 20, 374, 140, 34, kAdd);
    Control(L"BUTTON", L"&Odebrat češtinu", WS_TABSTOP, 324, 374, 140, 34, kRemove);
    Control(L"BUTTON", L"&Nainstalovat", WS_TABSTOP | BS_DEFPUSHBUTTON, 474, 374, 150, 34, kInstall);
    Control(L"BUTTON", L"&Zavřít", WS_TABSTOP, 634, 374, 106, 34, kClose);
}

LRESULT CALLBACK Proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case kFound: {
        Port* p = reinterpret_cast<Port*>(lp);
        AddPort(*p, !InstalledVersion(p->mods).empty());
        delete p;
        return 0;
    }
    case kSearched: {
        g_searching = false;
        bool any = false;
        for (int i = 0; i < static_cast<int>(g_ports.size()); ++i) any |= ListView_GetCheckState(g_list, i) != 0;
        if (!any && !g_touched && g_ports.size() == 1) ListView_SetCheckState(g_list, 0, TRUE);
        if (!g_touched)
            Status(g_ports.empty() ? L"Žádný známý port jsem nenašel. Přidej jeho složku tlačítkem dole."
                                   : L"Hledání skončilo. Když tu tvůj port chybí, přidej jeho složku.");
        return 0;
    }
    case WM_CTLCOLORSTATIC:
        SetBkMode(reinterpret_cast<HDC>(wp), TRANSPARENT);
        if (GetDlgCtrlID(reinterpret_cast<HWND>(lp)) == 1) SetTextColor(reinterpret_cast<HDC>(wp), kTitleColor);
        return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case kAdd:
            if (const std::wstring dir = PickFolder(); !dir.empty()) {
                g_touched = true;
                AddPort(FromFolder(dir), true);
                Status(L"Složka je přidaná a zaškrtnutá. Pokračuj tlačítkem Nainstalovat.");
            }
            return 0;
        case kInstall:
        case IDOK:
            g_touched = true;
            Apply(true);
            return 0;
        case kRemove:
            g_touched = true;
            Apply(false);
            return 0;
        case kClose:
        case IDCANCEL:
            DestroyWindow(w);
            return 0;
        }
        break;
    case WM_DESTROY:
        g_stop = true;
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(w, msg, wp, lp);
}

int Window() {
    HINSTANCE self = GetModuleHandleW(nullptr);
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE))) return 1;
    INITCOMMONCONTROLSEX cc{sizeof cc, ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&cc);
    WNDCLASSW wc{};
    wc.lpfnWndProc = Proc;
    wc.hInstance = self;
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));  // IDC_ARROW
    wc.hIcon = LoadIconW(self, MAKEINTRESOURCEW(1));
    wc.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
    wc.lpszClassName = L"ai_cestina_setup";
    RegisterClassW(&wc);
    g_dpi = GetDpiForSystem();
    constexpr DWORD kStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    RECT r{0, 0, Px(760), Px(424)};
    AdjustWindowRectExForDpi(&r, kStyle, FALSE, 0, g_dpi);
    const int cx = r.right - r.left, cy = r.bottom - r.top;
    g_window = CreateWindowExW(0, wc.lpszClassName, L"AI Čeština – instalace", kStyle, (GetSystemMetrics(SM_CXSCREEN) - cx) / 2,
                               (GetSystemMetrics(SM_CYSCREEN) - cy) / 2, cx, cy, nullptr, nullptr, self, nullptr);
    if (!g_window) return 1;
    CreateControls();
    ShowWindow(g_window, SW_SHOWNORMAL);
    StartSearch();
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0)
        if (!IsDialogMessageW(g_window, &m)) TranslateMessage(&m), DispatchMessageW(&m);
    return 0;
}

int Find(const wchar_t* file, wchar_t** dirs, int count) {
    std::wstring all;
    const auto found = [&](const Port& p) { all += p.name + L"\t" + p.mods + L"\n"; };
    if (!count) FromLaunchers(found);
    for (int i = 0; i < count; ++i) Search(dirs[i], kDepth, found);
    std::string text(static_cast<size_t>(WideCharToMultiByte(CP_UTF8, 0, all.c_str(), static_cast<int>(all.size()), nullptr, 0, nullptr, nullptr)), 0);
    WideCharToMultiByte(CP_UTF8, 0, all.c_str(), static_cast<int>(all.size()), text.data(), static_cast<int>(text.size()), nullptr, nullptr);
    return Put(file, {reinterpret_cast<const uint8_t*>(text.data()), text.size()}) ? 1 : 0;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv || argc < 2) return Window();
    const std::wstring what = argv[1];
    if (what == L"/find" && argc > 3) return Find(argv[2], argv + 3, argc - 3);
    if (what == L"/launchers" && argc == 3) return Find(argv[2], nullptr, 0);
    if (argc != 3 || (what != L"/install" && what != L"/remove")) return 2;
    wchar_t full[1024];  // the shell function wants a full path
    const DWORD n = GetFullPathNameW(argv[2], ARRAYSIZE(full), full, nullptr);
    if (!n || n >= ARRAYSIZE(full)) return 2;
    return (what == L"/install" ? Install(full) : Remove(full)).empty() ? 0 : 1;
}
