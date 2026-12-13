// Bonus levels and the "level of the week": song + difficulty -> a level in the player's own level list.
#include "common.h"
#include "levels.h"
#include "levelgen.h"
#include <objbase.h>
#include <commdlg.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>
#include <thread>
using std::string; using std::wstring;
typedef int R;

const wchar_t* DIFF_NAME[6] = { L"קל", L"רגיל", L"קשה", L"קשה מאוד", L"מטורף", L"דמון" };
static const struct { const wchar_t* name; int diff; unsigned seed; } BONUS[] = {
    { L"פיקסל ראשון", 0, 11 }, { L"רכבת לילה", 1, 24 }, { L"מדבר ניאון", 2, 38 }, { L"סופת קוצים", 3, 45 }, { L"מפלצת 8 ביט", 5, 61 } };
static std::vector<ExtraLevel> g_list; static wstring g_status; static std::atomic<int> g_busy{ 0 };   // 1 working, 2 ready to start
static std::mutex g_mx; static wstring g_pick;
static struct { ExtraLevel lv; string data; Plan plan; float seconds; } g_job;
static char* g_exe; static HMODULE g_cocos;

bool levelsBusy() { return g_busy != 0; }
wstring levelsStatus() { std::lock_guard<std::mutex> l(g_mx); return g_status; }
static void status(const wstring& s) { std::lock_guard<std::mutex> l(g_mx); g_status = s; }
const std::vector<ExtraLevel>& extraLevels() { return g_list; }

// ---- ISO week
static void isoWeek(int& year, int& week) {
    SYSTEMTIME t; GetLocalTime(&t); FILETIME f; SYSTEMTIME d{}; d.wYear = t.wYear; d.wMonth = t.wMonth; d.wDay = t.wDay; SystemTimeToFileTime(&d, &f);
    long long day = ((long long)f.dwHighDateTime << 32 | f.dwLowDateTime) / 864000000000LL; int wd = (t.wDayOfWeek + 6) % 7; day += 3 - wd;       // Thursday decides the year
    long long v = day * 864000000000LL; f.dwHighDateTime = (DWORD)(v >> 32); f.dwLowDateTime = (DWORD)v; FileTimeToSystemTime(&f, &d); year = d.wYear;
    SYSTEMTIME j{}; j.wYear = d.wYear; j.wMonth = j.wDay = 1; SystemTimeToFileTime(&j, &f); week = (int)((day - ((long long)f.dwHighDateTime << 32 | f.dwLowDateTime) / 864000000000LL) / 7) + 1;
}
int currentWeek() { int y, w; isoWeek(y, w); return w; }
static wstring ini() { return g_dir + L"weekly.ini"; }
static wstring songFile(int id) { wchar_t p[MAX_PATH]; GetEnvironmentVariableW(L"LOCALAPPDATA", p, MAX_PATH); return wstring(p) + L"\\GeometryDash\\" + std::to_wstring(id) + L".mp3"; }
static void reload() {
    g_list.clear(); int i = 1;
    wchar_t sec[8192]; DWORD n = GetPrivateProfileSectionNamesW(sec, 8192, ini().c_str()); std::vector<wstring> keys;
    for (wchar_t* p = sec; n && *p; p += wcslen(p) + 1) if (wcslen(p) == 7) keys.push_back(p);
    std::sort(keys.rbegin(), keys.rend()); int y, w; isoWeek(y, w);
    for (auto& k : keys) {
        wchar_t t[128]; GetPrivateProfileStringW(k.c_str(), L"title", L"", t, 128, ini().c_str()); ExtraLevel e; e.week = _wtoi(k.c_str() + 5); e.current = _wtoi(k.c_str()) == y && e.week == w;
        e.title = t; e.diff = std::clamp((int)GetPrivateProfileIntW(k.c_str(), L"diff", 1, ini().c_str()), 0, 5); e.seed = GetPrivateProfileIntW(k.c_str(), L"seed", 1, ini().c_str()); e.song = GetPrivateProfileIntW(k.c_str(), L"song", 0, ini().c_str());
        if (e.song && GetFileAttributesW(songFile(e.song).c_str()) != INVALID_FILE_ATTRIBUTES) g_list.push_back(e);
    }
    for (auto& b : BONUS) { ExtraLevel e; e.title = b.name; e.diff = b.diff; e.seed = b.seed; e.song = 9900000 + i; e.bonus = i++; g_list.push_back(e); }
}
bool haveThisWeek() { for (auto& e : g_list) if (e.current) return true; return false; }

// ---- decode any format the game's own FMOD can read
static bool decode(const wstring& file, std::vector<float>& mono, int& rate) {
    HMODULE m = GetModuleHandleW(L"fmod.dll"); void* snd = nullptr; mono.clear();
    auto create = sym<R(__stdcall*)(void*, const char*, unsigned, void*, void**)>(m, "FMOD_System_CreateSound"); auto rel = sym<R(__stdcall*)(void*)>(m, "FMOD_Sound_Release");
    auto fmt = sym<R(__stdcall*)(void*, int*, int*, int*, int*)>(m, "FMOD_Sound_GetFormat"); auto def = sym<R(__stdcall*)(void*, float*, int*)>(m, "FMOD_Sound_GetDefaults");
    auto read = sym<R(__stdcall*)(void*, void*, unsigned, unsigned*)>(m, "FMOD_Sound_ReadData");
    if (!create || !rel || !fmt || !def || !read || !audioSystem()) return false;
    R r = create(audioSystem(), toUtf8(file).c_str(), 0x2000 | 0x4000 | 0x80, nullptr, &snd); if (r) { logf("song: FMOD error %d", r); return false; }   // OPENONLY | ACCURATETIME | CREATESTREAM
    int ty, f, ch, bits, pr; float hz; fmt(snd, &ty, &f, &ch, &bits); def(snd, &hz, &pr); rate = (int)hz; int fs = bits / 8 * ch; std::vector<unsigned char> b(fs ? 65536 / fs * fs : 0);
    if (fs && ch > 0 && f >= 1 && f <= 5) for (;;) {
        unsigned got = 0; r = read(snd, b.data(), (unsigned)b.size(), &got);
        for (unsigned i = 0; i + fs <= got; i += fs) { float s = 0; for (int c = 0; c < ch; c++) { unsigned char* p = &b[i + c * (bits / 8)];
            s += f == 1 ? *(char*)p / 128.f : f == 2 ? *(short*)p / 32768.f : f == 3 ? (p[0] << 8 | p[1] << 16 | p[2] << 24) / 2147483648.f : f == 4 ? *(int*)p / 2147483648.f : *(float*)p; } mono.push_back(s / ch); }
        if (r || !got || mono.size() > (size_t)rate * 601) break;
    }
    rel(snd); return !mono.empty();
}
static void build(ExtraLevel e, wstring src, bool weekly) {
    status(L"מקשיב לשיר ומחפש את הקצב…");
    std::vector<float> x; int rate = 0; auto fail = [](const wchar_t* s) { status(s); g_busy = 0; };
    if (!decode(src, x, rate)) return fail(L"לא הצלחתי לקרוא את הקובץ. נסו MP3, OGG, WAV או FLAC");
    double sec = x.size() / (double)rate; if (sec < 20) return fail(L"השיר קצר מדי. צריך לפחות 20 שניות"); if (sec > 600) return fail(L"השיר ארוך מדי. עד 10 דקות");
    SongInfo s = analyseSong(x, rate); g_job.plan = Plan(); g_job.data = generateLevel(s, e.diff, e.seed, &g_job.plan);
    if (g_job.data.empty()) return fail(L"לא מצאתי קצב ברור בשיר הזה");
    logf("level: %.1f bpm, %.0f s, %d beats, %d KB", s.bpm, sec, (int)s.beats.size(), (int)g_job.data.size() / 1024);
    wstring dst = songFile(e.song); if (_wcsicmp(dst.c_str(), src.c_str()) && !CopyFileW(src.c_str(), dst.c_str(), FALSE)) return fail(L"לא הצלחתי להעתיק את השיר לתיקיית המשחק");
    if (weekly) {
        int y, w; isoWeek(y, w); wchar_t k[16]; swprintf_s(k, L"%04d-%02d", y, w); wstring f = ini();
        if (GetFileAttributesW(f.c_str()) == INVALID_FILE_ATTRIBUTES) { HANDLE h = CreateFileW(f.c_str(), GENERIC_WRITE, 0, 0, CREATE_NEW, 0, 0); DWORD n; if (h != INVALID_HANDLE_VALUE) { WriteFile(h, "\xFF\xFE", 2, &n, 0); CloseHandle(h); } }
        WritePrivateProfileStringW(k, L"title", e.title.c_str(), f.c_str()); WritePrivateProfileStringW(k, L"diff", std::to_wstring(e.diff).c_str(), f.c_str());
        WritePrivateProfileStringW(k, L"seed", std::to_wstring(e.seed).c_str(), f.c_str()); WritePrivateProfileStringW(k, L"song", std::to_wstring(e.song).c_str(), f.c_str());
    }
    wchar_t t[96]; swprintf_s(t, L"מוכן: %d פעימות בדקה, %d:%02d דקות", (int)std::lround(s.bpm), (int)sec / 60, (int)sec % 60); status(t);
    g_job.lv = e; g_job.seconds = (float)sec; g_busy = 2; if (weekly) voiceSay("weekly", 2, 0);
}
void playExtra(int i) {
    if (g_busy || i < 0 || i >= (int)g_list.size()) return; g_busy = 1; ExtraLevel e = g_list[i];
    std::thread(build, e, e.bonus ? g_dir + L"songs\\" + std::to_wstring(e.bonus) + L".mp3" : songFile(e.song), false).detach();
}
void buildWeekly(const wstring& file, int diff) {
    if (g_busy || file.empty()) return; g_busy = 1; ExtraLevel e; int y, w; isoWeek(y, w); e.week = w; e.fresh = true; e.diff = diff; e.song = 9900000 + y % 100 * 100 + w; e.current = true;
    size_t a = file.find_last_of(L"\\/") + 1, b = file.find_last_of(L'.'); e.title = file.substr(a, b == wstring::npos || b < a ? wstring::npos : b - a); if (e.title.size() > 60) e.title.resize(60);
    e.seed = GetTickCount() % 100000; for (wchar_t c : e.title) e.seed = e.seed * 31 + c; e.seed &= 0xFFFFFF;
    std::thread(build, e, file, true).detach();
}
void pickSong() {                                    // own thread: the dialog must not block the game
    static std::atomic<bool> open{ false }; if (open.exchange(true)) return;
    std::thread([] {
        wchar_t f[1024] = L""; OPENFILENAMEW o{ sizeof o }; o.lpstrFile = f; o.nMaxFile = 1024; o.lpstrTitle = L"בחירת שיר לשלב השבוע"; o.lpstrFilter = L"קובצי שמע (MP3, OGG, WAV, FLAC)\0*.mp3;*.ogg;*.wav;*.flac\0"; o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER | OFN_HIDEREADONLY;
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); if (GetOpenFileNameW(&o)) setPicked(f); CoUninitialize(); open = false;
    }).detach();
}
void setPicked(const wstring& f) { { std::lock_guard<std::mutex> l(g_mx); g_pick = f; } status(L""); }
wstring picked() { std::lock_guard<std::mutex> l(g_mx); return g_pick; }

// ---- hand the level to the game
static string levelName(const ExtraLevel& e) {
    wstring t = e.title, r;
    for (wchar_t c : t) if ((c >= 0x5D0 && c <= 0x5EA) || c == L' ' || c == L'-' || (c < 128 && iswalnum(c))) r += c;
    if (r.size() > (e.bonus ? 20u : 12u)) r.resize(e.bonus ? 20 : 12); while (!r.empty() && r.back() == L' ') r.pop_back(); if (!e.bonus) r += L" שבוע " + std::to_wstring(e.week); return toBytes(r);
}
static void* makeLevel(const string& name, const string& data, int song, float sec, int objects) {
    alignas(16) static char dict[1024]; memset(dict, 0, sizeof dict);
    static auto ctor = sym<void(__thiscall*)(void*)>(g_cocos, "??0DS_Dictionary@@QAE@XZ"); static auto dtor = sym<void(__thiscall*)(void*)>(g_cocos, "??1DS_Dictionary@@QAE@XZ");
    static auto load = sym<bool(__thiscall*)(void*, const string&)>(g_cocos, "?loadRootSubDictFromString@DS_Dictionary@@QAE_NABV?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@@Z");
    static auto step = sym<bool(__thiscall*)(void*, const char*)>(g_cocos, "?stepIntoSubDictWithKey@DS_Dictionary@@QAE_NPBD@Z");
    if (!ctor || !load || !step) return nullptr;
    auto i = [](const char* k, int v) { return string("<k>") + k + "</k><i>" + std::to_string(v) + "</i>"; }; int len = sec < 10 ? 0 : sec < 30 ? 1 : sec < 60 ? 2 : sec < 120 ? 3 : 4;
    string x = "<?xml version=\"1.0\"?><plist version=\"1.0\" gjver=\"2.0\"><dict><k>root</k><d><k>kCEK</k><i>4</i><k>k2</k><s>" + name + "</s><k>k4</k><s>" + data + "</s>" + i("k21", 2) + i("k16", 1) + i("k23", len) + i("k45", song) + i("k48", objects) + i("k50", 38) + "<k>k13</k><t /><k>k47</k><t /></d></dict></plist>";
    ctor(dict); bool ok = load(dict, x) && step(dict, "root"); void* lv = nullptr;
    if (ok) { lv = ((void* (*)())(g_exe + 0x112540))(); ((void(__thiscall*)(void*, void*))(g_exe + 0x113B90))(lv, dict); }
    dtor(dict); return lv;
}
static int songOffset() {                              // where GJGameLevel keeps the custom song id
    static int off = -1; if (off >= 0) return off; off = 0;
    void* lv = makeLevel("x", "", 9871234, 60, 1); if (lv) for (int o = 0xE0; o < 0x488; o += 4) if (*(int*)((char*)lv + o) == 9871234) { off = o; break; }
    return off;
}
static void* scene(void* lv) {                         // PlayLayer::scene(level, false, false): ecx, edx, one stack argument, cleaned by the caller
    void* f = g_exe + 0x2D68A0; void* r; 
    __asm push 0
    __asm mov ecx, lv
    __asm xor edx, edx
    __asm call f
    __asm add esp, 4
    __asm mov r, eax
    return r;
}
static void start() {
    auto& e = g_job.lv; char* mgr = ((char* (*)())(g_exe + 0x272F00))(); void* arr = mgr ? *(void**)(mgr + 0x124) : nullptr; int so = songOffset(); if (!arr || !so) { logf("level: no local level list"); return; }
    static auto insert = sym<void(__thiscall*)(void*, void*, unsigned)>(g_cocos, "?insertObject@CCArray@cocos2d@@QAEXPAVCCObject@2@I@Z"); static auto removeAt = sym<void(__thiscall*)(void*, unsigned, bool)>(g_cocos, "?removeObjectAtIndex@CCArray@cocos2d@@QAEXI_N@Z");
    int objects = (int)std::count(g_job.data.begin(), g_job.data.end(), ';') - 1; void* lv = nullptr;
    unsigned* d = *(unsigned**)((char*)arr + 0x34);
    for (unsigned k = 0; d && k < d[0]; k++) { char* q = ((char**)d[3])[k]; if (*(int*)(q + so) == e.song) { if (!e.bonus && e.fresh) { removeAt(arr, k, true); break; } lv = q; break; } }     // keeps the player's progress
    if (!lv) { lv = makeLevel(levelName(e), g_job.data, e.song, g_job.seconds, objects); if (!lv) { logf("level: the game refused it"); return; } insert(arr, lv, 0); }
    char* gm = ((char* (*)())(g_exe + 0x11F720))(); *(int*)(gm + 0x21C) = 3;                                    // leaving the level opens its page in "my levels"
    static auto fade = sym<void* (*)(float, void*)>(g_cocos, "?create@CCTransitionFade@cocos2d@@SAPAV12@MPAVCCScene@2@@Z"); static auto dir = sym<void* (*)()>(g_cocos, "?sharedDirector@CCDirector@cocos2d@@SAPAV12@XZ");
    static auto replace = sym<bool(__thiscall*)(void*, void*)>(g_cocos, "?replaceScene@CCDirector@cocos2d@@QAE_NPAVCCScene@2@@Z"); replace(dir(), fade(.5f, scene(lv)));
}
#ifdef GDHE_DEV
extern int g_bot; static bool devBot() { return g_bot != 0; }
#else
static bool devBot() { return false; }
#endif
void levelsFrame(bool menu) {
    static bool once; if (!once) { once = true; reload(); }
    if (g_busy != 2) return;
    reload(); if (!menu && !devBot()) { status(L"השלב מוכן. חזרו לתפריט הראשי והפעילו אותו מהרשימה"); g_busy = 0; return; }
    overlayClose(); start(); g_busy = 0;
}

#ifdef GDHE_DEV                                          // plays a generated level by its own plan
int g_bot, g_deaths, g_wins;
static void(__thiscall* oUpdate)(void*, float);
static void __fastcall hUpdate(void* self, int, float dt) {
    static bool held; static float lastX; static size_t ci;
    if (g_bot && currentPlayLayer() == self) {
        char* pl = *(char**)((char*)self + 0x870); auto press = [&](bool d) { ((void(__thiscall*)(void*, bool, int, bool))(g_exe + 0x1B2880))(self, d, 1, true); held = d; };
        if (pl && !pl[0x7b0]) {
            float* p = ((float* (__thiscall*)(void*))(*(void***)pl)[0x64 / 4])(pl); float x = p[0], y = p[1] - 90; auto& P = g_job.plan; float step = std::max(0.f, x - lastX); if (x < lastX) { ci = 0; step = 5; if (held) press(false); } lastX = x;
            int mode = 0; for (auto& m : P.modes) if (x > m.x - 20) mode = m.mode;
            if (mode == 1 || mode == 3) {
                static float ly; float vy = (y - ly) / std::max(dt, .001f); ly = y; float ty = y; for (size_t i = 0; i + 1 < P.path.size(); i++) if (x >= P.path[i].x + 34 && x < P.path[i + 1].x + 34) { ty = P.path[i + 1].y; break; } ty += 0;
                bool want = mode == 1 ? y + vy * .11f < ty : y + vy * .05f < ty - 14 && !held; if (want != held) press(want);
                while (ci < P.clicks.size() && P.clicks[ci].x < x) ci++;
            } else {
                if (held) press(false);
                if (ci < P.clicks.size() && x + step * .5f >= P.clicks[ci].x) { press(true); ci++; }
            }
        } else if (pl) { static float shown; if (shown != lastX) { shown = lastX; g_deaths++; int md = 0; for (auto& m : g_job.plan.modes) if (lastX > m.x) md = m.mode; float nc = 0, pc = 0; for (auto& c : g_job.plan.clicks) { if (c.x <= lastX) pc = c.x; else { nc = c.x; break; } } float gy = 0; for (auto& c : g_job.plan.path) if (c.x >= lastX - 40) { gy = c.y; break; } logf("bot died x=%.0f y=%.0f mode=%d lastClick=%.0f next=%.0f aim=%.0f", lastX, ((float* (__thiscall*)(void*))(*(void***)pl)[0x64 / 4])(pl)[1], md, pc, nc, gy); } if (held) press(false); }
    }
    oUpdate(self, dt);
}
#endif
void installLevels(HMODULE cocos, HMODULE exe, bool known) {
    g_exe = known ? (char*)exe : nullptr; g_cocos = cocos;
#ifdef GDHE_DEV
    if (known) hook(g_exe + 0x1B75E0, hUpdate, (void**)&oUpdate);
#endif
}
bool levelsAvailable() { return g_exe != nullptr; }
