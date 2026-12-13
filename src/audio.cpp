// 8-bit sound: a bit-crusher DSP on FMOD's master channel group.
#include "common.h"
#include <atomic>
#include <cmath>
typedef int R;
struct DspDesc {                       // FMOD_DSP_DESCRIPTION (2.x, plugin sdk 110)
    unsigned sdk; char name[32]; unsigned version; int in, out;
    void *create, *release, *reset, *read, *process, *setpos;
    int nparams; void* params; void *sf, *si, *sb, *sd, *gf, *gi, *gb, *gd;
    void* should; void* user; void *reg, *dereg, *mix;
};
static R(__stdcall* oInit)(void*, int, unsigned, void*);
static void* g_sys; void* audioSystem() { return g_sys; }
static std::atomic<bool> g_on{ false };
static R __stdcall readCb(void*, float* in, float* out, unsigned len, int ic, int* oc) {
    int ch = ic; *oc = ch;
    static float hold[8]; static int cnt;
    if (!g_on) { memcpy(out, in, sizeof(float) * len * ch); return 0; }
    for (unsigned i = 0; i < len; i++) {
        if (cnt-- <= 0) {
            cnt = 4;                   // about 9-10 kHz
            for (int c = 0; c < ch && c < 8; c++) {
                float v = in[i * ch + c]; v = v < -1 ? -1 : v > 1 ? 1 : v;
                hold[c] = std::floor(v * 20.f + .5f) / 20.f;
            }
        }
        for (int c = 0; c < ch; c++) out[i * ch + c] = hold[c < 8 ? c : 7] * .8f;
    }
    return 0;
}
static R __stdcall hInit(void* sys, int n, unsigned f, void* x) {
    R r = oInit(sys, n, f, x); if (r) return r;
    g_sys = sys;
    HMODULE m = GetModuleHandleW(L"fmod.dll");
    auto create = sym<R(__stdcall*)(void*, DspDesc*, void**)>(m, "FMOD_System_CreateDSP");
    auto master = sym<R(__stdcall*)(void*, void**)>(m, "FMOD_System_GetMasterChannelGroup");
    auto add = sym<R(__stdcall*)(void*, int, void*)>(m, "FMOD_ChannelGroup_AddDSP");
    static DspDesc d{}; d.sdk = 110; strcpy_s(d.name, "gdhe 8bit"); d.version = 1; d.in = d.out = 1; d.read = (void*)readCb;
    void *dsp = 0, *grp = 0; R a = create(sys, &d, &dsp), b = master(sys, &grp), c = -1;
    if (!a && !b) c = add(grp, 0, dsp);
    logf("audio dsp: %d %d %d", a, b, c);
    return r;
}
void audioSetRetro(bool on) { g_on = on; }
void installAudioHooks() {
    HMODULE m = GetModuleHandleW(L"fmod.dll");
    if (m) hook(GetProcAddress(m, "?init@System@FMOD@@QAG?AW4FMOD_RESULT@@HIPAX@Z"), hInit, (void**)&oInit);
}
