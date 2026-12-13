// XInput proxy loader. libcocos2d.dll imports XInputGetState, so Windows loads this
// file from the game folder before the game starts - nothing on disk is modified.
#include "common.h"
#include "levels.h"
#include <cstdarg>
#include <cstdio>
#include "../third_party/minhook/include/MinHook.h"
Settings g_set; std::wstring g_dir;
static HMODULE g_xinput;
extern "C" DWORD WINAPI XInputGetState_(DWORD i, void* s) {
    static DWORD(WINAPI * f)(DWORD, void*) = nullptr; static bool tried;
    if (!tried) {
        tried = true; wchar_t p[MAX_PATH]; GetSystemDirectoryW(p, MAX_PATH);
        std::wstring d = p;
        for (auto n : { L"\\xinput1_4.dll", L"\\xinput9_1_0.dll" })
            if ((g_xinput = LoadLibraryW((d + n).c_str()))) { f = (decltype(f))GetProcAddress(g_xinput, "XInputGetState"); if (f) break; }
    }
    return f ? f(i, s) : ERROR_DEVICE_NOT_CONNECTED;
}
void logf(const char* f, ...) {
    static bool first = true; FILE* o = nullptr;
    _wfopen_s(&o, (g_dir + L"gdhe.log").c_str(), first ? L"w" : L"a"); first = false;
    if (!o) return;
    va_list a; va_start(a, f); vfprintf(o, f, a); va_end(a); fputc('\n', o); fclose(o);
}
bool hook(void* t, void* d, void** o) {
    if (!t) { logf("hook: no target"); return false; }
    MH_STATUS s = MH_CreateHook(t, d, o); if (s == MH_OK) s = MH_EnableHook(t);
    if (s != MH_OK) logf("hook %p failed: %s", t, MH_StatusToString(s));
    return s == MH_OK;
}
static std::wstring ini() { return g_dir + L"settings.ini"; }
static int geti(const wchar_t* k, int d, int lo, int hi) { int v = GetPrivateProfileIntW(L"gdhe", k, d, ini().c_str()); return v < lo ? lo : v > hi ? hi : v; }
static void puti(const wchar_t* k, int v) { WritePrivateProfileStringW(L"gdhe", k, std::to_wstring(v).c_str(), ini().c_str()); }
static void loadSettings() {
    Settings& s = g_set;
    s.hebrew = geti(L"hebrew", 1, 0, 1); s.retro = geti(L"retro", 0, 0, 1); s.pixel = geti(L"pixel", 1, 0, 2);
    s.palette = geti(L"palette", 0, 0, 3); s.retroSound = geti(L"retro_sound", 1, 0, 1); s.fpsOn = geti(L"fps_on", 0, 0, 1);
    s.fps = geti(L"fps", 60, 1, 120); s.render4k = geti(L"render_4k", 0, 0, 1); s.showFps = geti(L"show_fps", 0, 0, 1);
    s.voice = geti(L"voice", 1, 0, 2);
}
void saveSettings() {
    Settings& s = g_set;
    puti(L"hebrew", s.hebrew); puti(L"retro", s.retro); puti(L"pixel", s.pixel); puti(L"palette", s.palette); puti(L"retro_sound", s.retroSound);
    puti(L"fps_on", s.fpsOn); puti(L"fps", s.fps); puti(L"render_4k", s.render4k); puti(L"show_fps", s.showFps); puti(L"voice", s.voice);
}
// Runs from CCApplication::run, after every DLL is initialised and before the first frame.
static int (__thiscall* oRun)(void*);
static int __fastcall hRun(void* self) {
    HMODULE c = GetModuleHandleW(L"libcocos2d.dll"), e = GetModuleHandleW(nullptr);
    auto nt = (IMAGE_NT_HEADERS*)((char*)e + ((IMAGE_DOS_HEADER*)e)->e_lfanew);
    bool known = nt->FileHeader.TimeDateStamp == 1702921605;   // Geometry Dash 2.200, Windows
    logf("game timestamp %u known=%d", nt->FileHeader.TimeDateStamp, known);
    loadSettings(); loadLanguage();
    installTextHooks(c, e, known); installSpriteHooks(c); installRenderHooks(c, e, known); installAudioHooks(); installVoice(e, known); installLevels(c, e, known);
    audioSetRetro(g_set.retro && g_set.retroSound);
    return oRun(self);
}
// Entry point hook: at that moment every DLL has finished initialising and no game code has run.
static int (WINAPI* oEntry)();
static int WINAPI hEntry() {
    HMODULE c = GetModuleHandleW(L"libcocos2d.dll");
    if (c) hook(GetProcAddress(c, "?run@CCApplication@cocos2d@@UAEHXZ"), hRun, (void**)&oRun);
    return oEntry();
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID) {
    if (r != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(h);
    wchar_t p[MAX_PATH]; GetModuleFileNameW(h, p, MAX_PATH); g_dir = p; g_dir = g_dir.substr(0, g_dir.find_last_of(L'\\') + 1) + L"gdhe\\";
    char* e = (char*)GetModuleHandleW(nullptr);
    auto nt = (IMAGE_NT_HEADERS*)(e + ((IMAGE_DOS_HEADER*)e)->e_lfanew);
    MH_Initialize();
    hook(e + nt->OptionalHeader.AddressOfEntryPoint, hEntry, (void**)&oEntry);
    return TRUE;
}
