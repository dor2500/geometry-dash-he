// Hebrew announcer. Lines come from gdhe\voice.tsv and are spoken by the Hebrew voice that is
// installed in Windows, so no recordings ship with the mod. Everything runs on one worker thread.
#include "common.h"
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.SpeechSynthesis.h>
#include <winrt/Windows.Storage.Streams.h>
#include <condition_variable>
#include <fstream>
#include <mutex>
#include <random>
#include <thread>
using namespace winrt; using namespace Windows::Media::SpeechSynthesis; using namespace Windows::Storage::Streams;
typedef int R;
struct ExInfo { int size; unsigned len; void* rest[40]; };     // FMOD_CREATESOUNDEXINFO, only the first two fields are used
static std::unordered_map<std::string, std::vector<std::wstring>> g_lines;
static std::mutex g_mx; static std::condition_variable g_cv;
static std::wstring g_say; static ULONGLONG g_when; static int g_prio, g_playing; static volatile int g_state;   // 0 starting, 1 ready, -1 no Hebrew voice
static std::mt19937 g_rng{ std::random_device{}() };
int voiceState() { return g_state; }

static std::vector<uint8_t> synth(SpeechSynthesizer& s, const std::wstring& t) {
    auto st = s.SynthesizeTextToStreamAsync(t).get();
    DataReader r(st.GetInputStreamAt(0)); unsigned n = (unsigned)st.Size(); r.LoadAsync(n).get();
    std::vector<uint8_t> b(n); r.ReadBytes(b); return b;
}
static void worker() {
    try {
        init_apartment(); SpeechSynthesizer s; bool ok = false;
        for (auto v : SpeechSynthesizer::AllVoices()) if (std::wstring(v.Language()).rfind(L"he", 0) == 0) { s.Voice(v); ok = true; logf("voice: %s", toUtf8(std::wstring(v.DisplayName())).c_str()); break; }
        if (!ok) { g_state = -1; logf("voice: no Hebrew voice in Windows"); return; }
        try { s.Options().SpeakingRate(1.1); s.Options().AudioPitch(1.06); } catch (...) {}
        HMODULE m = GetModuleHandleW(L"fmod.dll");
        auto create = sym<R(__stdcall*)(void*, const char*, unsigned, ExInfo*, void**)>(m, "FMOD_System_CreateSound");
        auto play = sym<R(__stdcall*)(void*, void*, void*, int, void**)>(m, "FMOD_System_PlaySound");
        auto vol = sym<R(__stdcall*)(void*, float)>(m, "FMOD_Channel_SetVolume");
        auto stop = sym<R(__stdcall*)(void*)>(m, "FMOD_Channel_Stop");
        auto busy = sym<R(__stdcall*)(void*, int*)>(m, "FMOD_Channel_IsPlaying");
        auto rel = sym<R(__stdcall*)(void*)>(m, "FMOD_Sound_Release");
        if (!create || !play || !vol || !stop || !busy || !rel) { g_state = -1; return; }
        synth(s, L"שלום"); g_state = 1;                       // the first call is slow
        void *snd = nullptr, *ch = nullptr;
        for (;;) {
            std::wstring t; ULONGLONG when; int prio;
            { std::unique_lock<std::mutex> l(g_mx); g_cv.wait(l, [] { return !g_say.empty(); }); t.swap(g_say); when = g_when; prio = g_prio; }
            int on = 0; if (ch) busy(ch, &on);
            if (on && prio <= g_playing) continue;
            auto w = synth(s, t); ULONGLONG d = GetTickCount64() - when;
            if (d > 2500 || !audioSystem()) continue;
            if (on) stop(ch); if (snd) rel(snd); snd = ch = nullptr;
            ExInfo x{}; x.len = (unsigned)w.size(); R a = 0;
            for (int sz : { 140, 144, 148, 136, 132 }) { x.size = sz; a = create(audioSystem(), (const char*)w.data(), 0x800 | 0x100, &x, &snd); if (!a) break; }   // OPENMEMORY | CREATESAMPLE
            R b = a ? a : play(audioSystem(), snd, nullptr, 0, &ch); if (!b) vol(ch, 1.7f);
            g_playing = prio;
#ifdef GDHE_DEV
            logf("say [%s] %d/%d after %u ms", toUtf8(t).c_str(), a, b, (unsigned)d);
#endif
        }
    } catch (hresult_error const& e) { g_state = -1; logf("voice: failed %08x", (unsigned)(int32_t)e.code()); }
    catch (...) { g_state = -1; }
}
void voiceInit() {
    std::ifstream f(g_dir + L"voice.tsv", std::ios::binary); std::string l; int n = 0;
    while (std::getline(f, l)) {
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back();
        size_t t = l.find('\t'); if (t == std::string::npos || l[0] == '#') continue;
        g_lines[l.substr(0, t)].push_back(fromUtf8(l.substr(t + 1))); n++;
    }
    logf("voice lines: %d", n);
    std::thread(worker).detach();
}
// prio: a higher number may interrupt a lower one
void voiceSay(const char* ev, int prio, int number) {
    if (!g_set.voice || g_state != 1) return;
    auto it = g_lines.find(ev); if (it == g_lines.end()) return;
    auto& v = it->second; if (v.empty()) return;
    size_t k = g_rng() % (v.size() > 1 ? v.size() - 1 : 1); std::wstring t = v[k]; std::swap(v[k], v.back());      // the last one used is never picked again right away
    size_t p = t.find(L"{n}"); if (p != std::wstring::npos) t.replace(p, 3, std::to_wstring(number));
    { std::lock_guard<std::mutex> l(g_mx); g_say = t; g_when = GetTickCount64(); g_prio = prio; } g_cv.notify_one();
}

// ---- game events ----
static void* g_play; static ULONGLONG g_lastDeath, g_nextChat; static int g_lastPct; static bool g_spoke;
static char* g_exe;
void* currentPlayLayer() { return g_play; }
static int pct() { return ((int(__thiscall*)(void*))(g_exe + 0x2E09E0))(g_play); }
static bool chance(int normal, int chatty) { return (int)(g_rng() % 100) < (g_set.voice > 1 ? chatty : normal); }
static void planChat() { g_nextChat = GetTickCount64() + (g_set.voice > 1 ? 9000 + g_rng() % 9000 : 22000 + g_rng() % 26000); }

static void (__thiscall* oDestroy)(void*, void*, void*);
static void __fastcall hDestroy(void* self, int, void* player, void* obj) {
    char* p = *(char**)((char*)self + 0x870); char was = p ? p[0x7b0] : 1;
    oDestroy(self, player, obj);
    if (!p || was || !p[0x7b0]) return;
    g_play = self; ULONGLONG now = GetTickCount64(); int n = pct(); g_spoke = false;
    if (now - g_lastDeath > 3500 && chance(40, 85)) { voiceSay(n >= 80 ? "death_late" : n <= 5 ? "death_early" : "death", 1, n); g_lastDeath = now; }
}
static void (__thiscall* oBest)(void*, bool, int, int, bool, bool, bool);
static void __fastcall hBest(void* self, int, bool a, int b, int c, bool d, bool e, bool f) {
    oBest(self, a, b, c, d, e, f); g_play = self; int n = pct();
    if (n >= 10 && n < 100) { voiceSay("best", 2, n); g_lastDeath = GetTickCount64(); }
}
static void (__thiscall* oDone)(void*);
static void __fastcall hDone(void* self, int) { oDone(self); g_play = self;
#ifdef GDHE_DEV
    extern int g_wins; g_wins++; logf("level complete");
#endif
    voiceSay("win", 3, 100); g_spoke = true; g_nextChat = ~0ull; }
static void (__thiscall* oReset)(void*);
static void __fastcall hReset(void* self, int) {
    oReset(self); bool first = g_play != self; g_play = self; g_lastPct = 0;
    if (first) { planChat(); if (chance(60, 100)) voiceSay("start", 1, 0); }
}
static void (__thiscall* oGone)(void*);
static void __fastcall hGone(void* self, int) { if (g_play == self) g_play = nullptr; oGone(self); }

void installVoice(HMODULE exe, bool known) {
    voiceInit(); if (!known) return;
    char* e = g_exe = (char*)exe;
    hook(e + 0x2E0A90, hDestroy, (void**)&oDestroy); hook(e + 0x2D9100, hBest, (void**)&oBest);
    hook(e + 0x2D7F30, hDone, (void**)&oDone); hook(e + 0x2E42B0, hReset, (void**)&oReset); hook(e + 0x2D6580, hGone, (void**)&oGone);
}
void voiceFrame(bool menu, bool playing) {
    static bool hello; ULONGLONG now = GetTickCount64();
    if (menu && !hello && g_state == 1) { hello = true; voiceSay("hello", 1, 0); }
    if (!playing || !g_play || !g_set.voice) return;
    int n = pct();
    for (int m : { 25, 50, 75, 90 }) if (g_lastPct < m && n >= m && n < m + 3) { char k[8]; sprintf_s(k, "at%d", m); if (chance(60, 100)) { voiceSay(k, 1, n); planChat(); } }
    g_lastPct = n;
    if (now > g_nextChat) { voiceSay("chat", 0, n); planChat(); }
}
