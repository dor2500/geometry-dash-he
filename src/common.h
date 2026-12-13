#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <string>
#include <vector>
#include <unordered_map>

struct Settings {
    bool hebrew = true;
    bool retro = false;       // 8-bit picture
    int  pixel = 1;           // 0 fine, 1 normal, 2 coarse
    int  palette = 0;         // 0 NES, 1 Game Boy, 2 C64, 3 original colours
    bool retroSound = true;   // bit-crush while retro is on
    bool fpsOn = false;
    int  fps = 60;            // 1..120
    bool render4k = false;
    bool showFps = false;
    int  voice = 1;           // Hebrew announcer: 0 off, 1 normal, 2 chatty
};
extern Settings g_set;
extern std::wstring g_dir;    // <game>\gdhe\   (with trailing slash)
void saveSettings();
void logf(const char* f, ...);

std::wstring fromUtf8(const std::string&);
std::string toUtf8(const std::wstring&);

// text.cpp
void loadLanguage();
const std::wstring* translate(const char* s);                  // null when there is nothing to change
std::wstring toVisual(const std::wstring& s, std::vector<int>* visToLog = nullptr);
std::string toBytes(const std::wstring& s);                    // Hebrew -> 1 byte per letter (cp1255)
std::wstring fromBytes(const std::string& s);
bool hasHebrewBytes(const char* s);

// hooks_text.cpp / sprites.cpp
void installTextHooks(HMODULE cocos, HMODULE exe, bool knownBuild);
void installSpriteHooks(HMODULE cocos);

// render.cpp
void installRenderHooks(HMODULE cocos, HMODULE exe, bool knownBuild);
// overlay.cpp
void overlayFrame(HWND wnd, int w, int h, bool onMainMenu, double fps);
bool overlayOpen(); void overlayClose();
void applySettings();          // push g_set into the running game
// audio.cpp
void installAudioHooks();
void audioSetRetro(bool on);
void* audioSystem();           // FMOD::System* once the game has created it
// voice.cpp
void installVoice(HMODULE exe, bool knownBuild);
void voiceFrame(bool mainMenu, bool playing);
void voiceSay(const char* event, int priority, int number);
int voiceState();
void* currentPlayLayer();

template <class T> T sym(HMODULE m, const char* name) {
    T p = (T)GetProcAddress(m, name);
    if (!p) logf("missing export %s", name);
    return p;
}
bool hook(void* target, void* detour, void** orig);
