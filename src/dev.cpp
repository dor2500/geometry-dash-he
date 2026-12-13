// Test driver, only in GDHE_DEV builds: reads gdhe\cmd.txt and plays it back inside the game.
#ifdef GDHE_DEV
#include "gfx.h"
#include "levels.h"
extern int g_bot, g_deaths, g_wins;
#pragma comment(lib, "ole32.lib")
#include <fstream>
#include <sstream>
#include <deque>
using namespace Gdiplus;
std::string sceneNames(); void popTop();
static std::deque<std::string> q; static int wait_;
static void shot(const std::string& p, int w, int h) {
    std::vector<unsigned char> b((size_t)w * h * 4); glReadBuffer(GL_BACK); glPixelStorei(GL_PACK_ALIGNMENT, 4); glReadPixels(0, 0, w, h, 0x80E1, GL_UNSIGNED_BYTE, b.data());
    Bitmap bm(w, h, -w * 4, PixelFormat32bppRGB, b.data() + (size_t)(h - 1) * w * 4); CLSID c; CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}", &c); bm.Save(fromUtf8(p).c_str(), &c);
}
void devFrame(HWND wnd, int w, int h) {
    if (q.empty()) { std::wstring f = g_dir + L"cmd.txt"; { std::ifstream i(f); std::string l; while (std::getline(i, l)) { if (!l.empty() && l.back() == '\r') l.pop_back(); q.push_back(l); } } if (!q.empty()) DeleteFileW(f.c_str()); }
    if (wait_ > 0) { wait_--; return; }
    if (q.empty()) return;
    std::string line = q.front(); q.pop_front(); std::stringstream s(line); std::string c; s >> c;
    if (c == "wait") s >> wait_;
    if (c == "shot") { std::string p; std::getline(s, p); shot(p.substr(1), w, h); }
    if (c == "move" || c == "down" || c == "up") { float x, y; s >> x >> y; LPARAM l = MAKELPARAM((int)(x * w), (int)(y * h)); PostMessageW(wnd, WM_MOUSEMOVE, c == "move" ? 0 : 1, l); if (c != "move") PostMessageW(wnd, c == "down" ? WM_LBUTTONDOWN : WM_LBUTTONUP, c == "down", l); }
    if (c == "click") { std::string a, b; s >> a >> b; a += " " + b; q.push_front("up " + a); q.push_front("wait 3"); q.push_front("down " + a); q.push_front("wait 2"); q.push_front("move " + a); }
    if (c == "key" || c == "keydown" || c == "keyup") { int k; s >> std::hex >> k; LPARAM l = 1 | MapVirtualKeyW(k, 0) << 16; if (k >= 0x21 && k <= 0x2E) l |= 1 << 24; if (c != "keyup") PostMessageW(wnd, WM_KEYDOWN, k, l); if (c != "keydown") PostMessageW(wnd, WM_KEYUP, k, l | 0xC0000000); }
    if (c == "size") { int a, b; s >> a >> b; RECT r{ 0, 0, a, b }; AdjustWindowRect(&r, GetWindowLongW(wnd, GWL_STYLE), 0); SetWindowPos(wnd, 0, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE); }
    if (c == "set") { std::string k; int v; s >> k >> v; Settings& g = g_set; if (k == "retro") g.retro = v; if (k == "pixel") g.pixel = v; if (k == "palette") g.palette = v; if (k == "fpson") g.fpsOn = v; if (k == "fps") g.fps = v; if (k == "4k") g.render4k = v; if (k == "showfps") g.showFps = v; if (k == "voice") g.voice = v; applySettings(); }
    if (c == "until") { int k; s >> k; static int f; if (g_wins || g_deaths >= k || f > 20000) { logf("result wins=%d deaths=%d", g_wins, g_deaths); g_wins = g_deaths = f = 0; } else { f++; q.push_front(line); } }
    if (c == "quit" && currentPlayLayer()) ((void(__thiscall*)(void*))((char*)GetModuleHandleW(nullptr) + 0x2E5650))(currentPlayLayer());
    if (c == "speed") { float v; s >> v; static auto d = sym<void* (*)()>(GetModuleHandleW(L"libcocos2d.dll"), "?sharedDirector@CCDirector@cocos2d@@SAPAV12@XZ"); static auto g = sym<void* (__thiscall*)(void*)>(GetModuleHandleW(L"libcocos2d.dll"), "?getScheduler@CCDirector@cocos2d@@UAEPAVCCScheduler@2@XZ"); static auto t = sym<void(__thiscall*)(void*, float)>(GetModuleHandleW(L"libcocos2d.dll"), "?setTimeScale@CCScheduler@cocos2d@@QAEXM@Z"); t(g(d()), v); }
    if (c == "bot") s >> g_bot;
    if (c == "play") { int i; s >> i; playExtra(i); }
    if (c == "week") { int d; std::string p; s >> d; std::getline(s, p); buildWeekly(fromUtf8(p.substr(1)), d); }
    if (c == "pick") { std::string p; std::getline(s, p); setPicked(fromUtf8(p.substr(1))); }
    if (c == "pop") popTop();
    if (c == "log") { std::string p; std::getline(s, p); logf("dev %u%s [%s] %dx%d", GetTickCount(), p.c_str(), sceneNames().c_str(), w, h); }
}
#endif
