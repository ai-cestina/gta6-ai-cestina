// What the hook needs to know about the game. The real game_sites.h is not in this repository.
// With this example the module builds and loads the texts, but changes nothing in the game.
#ifndef GAME_SELF_TEST

constexpr const wchar_t* kOldPackName = nullptr;  // other accepted name of the text file
constexpr const wchar_t* kOtherHook = nullptr;    // module to name when the owner of a foreign patch is unknown

constexpr Game kGames[] = {{"none", {}, {}}};

#else

bool SelfTestActive() { return false; }
void InitSelfTest(const Image&) {}
void SelfTestStep() {}

#endif
