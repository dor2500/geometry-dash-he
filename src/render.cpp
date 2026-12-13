// Frame hook: 8-bit filter, 4K off-screen rendering, frame limiter, window input.
#include "gfx.h"
#include "levels.h"
#include <timeapi.h>
#include <cmath>
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "winmm.lib")
typedef char GLchar;
#define F(r, n, a) static r(APIENTRY* n) a;
F(GLuint, CreateShader, (GLenum)) F(void, ShaderSource, (GLuint, GLsizei, const GLchar* const*, const GLint*)) F(void, CompileShader, (GLuint)) F(GLuint, CreateProgram, ())
F(void, AttachShader, (GLuint, GLuint)) F(void, LinkProgram, (GLuint)) F(void, UseProgram, (GLuint)) F(GLint, GetUniformLocation, (GLuint, const GLchar*))
F(void, Uniform1i, (GLint, GLint)) F(void, Uniform2f, (GLint, GLfloat, GLfloat)) F(void, Uniform3fv, (GLint, GLsizei, const GLfloat*))
F(void, GetProgramInfoLog, (GLuint, GLsizei, GLsizei*, GLchar*)) F(void, GetShaderInfoLog, (GLuint, GLsizei, GLsizei*, GLchar*))
F(void, ActiveTexture, (GLenum)) F(void, BindBuffer, (GLenum, GLuint)) F(void, GenFramebuffers, (GLsizei, GLuint*)) F(void, DeleteFramebuffers, (GLsizei, const GLuint*))
F(void, FramebufferTexture2D, (GLenum, GLenum, GLenum, GLuint, GLint)) F(void, GenRenderbuffers, (GLsizei, GLuint*)) F(void, DeleteRenderbuffers, (GLsizei, const GLuint*)) F(void, BindRenderbuffer, (GLenum, GLuint))
F(void, RenderbufferStorage, (GLenum, GLenum, GLsizei, GLsizei)) F(void, FramebufferRenderbuffer, (GLenum, GLenum, GLenum, GLuint)) F(GLenum, CheckFramebufferStatus, (GLenum)) F(void, GenerateMipmap, (GLenum))
F(BOOL, SwapInterval, (int))
#undef F
static void(APIENTRY* BindFramebuffer)(GLenum, GLuint);
static bool loadGl() {
    static int st; if (st) return st > 0; st = 1;
#define L(n) *(void**)&n = (void*)wglGetProcAddress("gl" #n); if (!n) { logf("no gl" #n); st = -1; }
    L(CreateShader) L(ShaderSource) L(CompileShader) L(CreateProgram) L(AttachShader) L(LinkProgram) L(UseProgram) L(GetUniformLocation) L(Uniform1i) L(Uniform2f) L(Uniform3fv) L(GetProgramInfoLog) L(GetShaderInfoLog)
    L(ActiveTexture) L(BindBuffer) L(GenFramebuffers) L(DeleteFramebuffers) L(FramebufferTexture2D) L(GenRenderbuffers) L(DeleteRenderbuffers) L(BindRenderbuffer) L(RenderbufferStorage) L(FramebufferRenderbuffer) L(CheckFramebufferStatus) L(GenerateMipmap)
#undef L
    *(void**)&SwapInterval = (void*)wglGetProcAddress("wglSwapIntervalEXT");
    return st > 0;
}
#define FB 0x8D40
static const char* FS = R"(#version 120
uniform sampler2D tex; uniform vec2 grid; uniform int count; uniform vec3 pal[64];
float bayer2(vec2 a) { a = floor(a); return fract(a.x / 2.0 + a.y * a.y * 0.75); }
float bayer(vec2 a) { return bayer2(0.5 * a) * 0.25 + bayer2(a); }
void main() {
  vec2 cell = floor(gl_TexCoord[0].xy * grid); vec2 c = (cell + 0.5) / grid; vec2 s = 0.25 / grid;
  vec3 a = (texture2D(tex, c - s).rgb + texture2D(tex, c + vec2(s.x, -s.y)).rgb + texture2D(tex, c + vec2(-s.x, s.y)).rgb + texture2D(tex, c + s).rgb) * 0.25;
  a = mix(a, texture2D(tex, c).rgb, 0.45);
  float d = bayer(cell) - 0.47;
  if (count == 0) { gl_FragColor = vec4(floor(a * 7.0 + 0.5 + d * 0.5) / 7.0, 1.0); return; }
  if (count == 4) {
    float l = clamp(pow(dot(a, vec3(0.299, 0.587, 0.114)), 0.85) + d * 0.2, 0.0, 0.999);
    gl_FragColor = vec4(l < 0.25 ? pal[0] : l < 0.5 ? pal[1] : l < 0.75 ? pal[2] : pal[3], 1.0); return;
  }
  a += d * 0.10; float best = 1e9; vec3 r = a;
  for (int i = 0; i < 64; i++) {
    if (i >= count) break;
    vec3 e = a - pal[i]; float m = (a.r + pal[i].r) * 0.5; float q = dot(e * e, vec3(2.0 + m, 4.0, 3.0 - m));
    if (q < best) { best = q; r = pal[i]; }
  }
  gl_FragColor = vec4(r, 1.0);
})";
static const int NES[] = { 0x7C7C7C,0x0000FC,0x0000BC,0x4428BC,0x940084,0xA80020,0xA81000,0x881400,0x503000,0x007800,0x006800,0x005800,0x004058,0x000000,0xBCBCBC,0x0078F8,0x0058F8,0x6844FC,0xD800CC,0xE40058,0xF83800,0xE45C10,0xAC7C00,0x00B800,0x00A800,0x00A844,0x008888,0xF8F8F8,0x3CBCFC,0x6888FC,0x9878F8,0xF878F8,0xF85898,0xF87858,0xFCA044,0xF8B800,0xB8F818,0x58D854,0x58F898,0x00E8D8,0x787878,0xA4E4FC,0xB8B8F8,0xD8B8F8,0xF8B8F8,0xF8A4C0,0xF0D0B0,0xFCE0A8,0xF8D878,0xD8F878,0xB8F8B8,0xB8F8D8,0x00FCFC };
static const int GB[] = { 0x0F380F, 0x306230, 0x8BAC0F, 0x9BBC0F };
static const int C64[] = { 0x000000,0xFFFFFF,0x9F4E44,0x6ABFC6,0xA057A3,0x5CAB5E,0x50459B,0xC9D487,0xA1683C,0x6D5412,0xCB7E75,0x626262,0x898989,0x9AE29B,0x887ECB,0xADADAD };

struct Size2 { float w, h; Size2(float a, float b) : w(a), h(b) {} Size2(const Size2& o) : w(o.w), h(o.h) {} };
static void* (__cdecl* pDir)(); static void* (__cdecl* pApp)(); static void* (__cdecl* pView)();
static const float* (__thiscall* pFrameSize)(void*); static void(__thiscall* pSetFrame)(void*, float, float); static void(__thiscall* pScreenScale)(void*, float, float);
static void(__thiscall* pViewport)(void*); static void(__thiscall* pProj)(void*, int); static void(__thiscall* pVsyncUpd)(void*); static void(__thiscall* pFull)(void*, bool); static bool(__thiscall* pIsFull)(void*);
static void(__thiscall* oInterval)(void*, double); static void(__thiscall* oSwap)(void*);
static void* (__cdecl* g_gm)(); static void(__thiscall* g_reload)(void*, bool, bool, bool);
static double g_gameInterval = 1 / 60.0; static int g_fullReq = -1;

// ---------- 4K target ----------
static GLuint g_prog, g_copy; static int g_cw, g_ch;
static GLuint g_fbo, g_tex, g_rb; static int g_fw, g_fh; static bool g_redirect;
static void APIENTRY bindRedirect(GLenum t, GLuint f) { BindFramebuffer(t, f == 0 && g_redirect ? g_fbo : f); }
static void hookGlew() {                         // glew exports its function table; called once the context exists
    static HGLRC ctx; HGLRC c = wglGetCurrentContext(); if (c == ctx) return; ctx = c;
    g_fbo = g_tex = g_rb = g_prog = g_copy = 0; g_cw = g_ch = 0; g_redirect = false;      // names belonged to the previous context
    auto g = (decltype(BindFramebuffer)*)GetProcAddress(GetModuleHandleW(L"glew32.dll"), "__glewBindFramebuffer");
    if (g && *g && *g != bindRedirect) { BindFramebuffer = *g; *g = bindRedirect; }
    else if (!g) { *(void**)&BindFramebuffer = (void*)wglGetProcAddress("glBindFramebuffer"); logf("glew table not found"); }
}
static void useFrameSize(void* view, float w, float h) { pSetFrame(view, w, h); void* d = pDir(); pScreenScale(d, w, h); pViewport(d); pProj(d, 0); logf("frame size %.0fx%.0f", w, h); }
static void ensureTarget(int w, int h) {
    if (g_fbo && g_fw == w && g_fh == h) return;
    if (g_fbo) { DeleteFramebuffers(1, &g_fbo); glDeleteTextures(1, &g_tex); DeleteRenderbuffers(1, &g_rb); g_fbo = 0; }
    if (!w) return;
    glGenTextures(1, &g_tex); glBindTexture(GL_TEXTURE_2D, g_tex); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F);
    GenRenderbuffers(1, &g_rb); BindRenderbuffer(0x8D41, g_rb); RenderbufferStorage(0x8D41, 0x88F0, w, h); BindRenderbuffer(0x8D41, 0);
    GenFramebuffers(1, &g_fbo); BindFramebuffer(FB, g_fbo); FramebufferTexture2D(FB, 0x8CE0, GL_TEXTURE_2D, g_tex, 0); FramebufferRenderbuffer(FB, 0x821A, 0x8D41, g_rb);
    GLenum s = CheckFramebufferStatus(FB); g_fw = w; g_fh = h; logf("4k target %dx%d status %x", w, h, s);
    if (s != 0x8CD5) { g_set.render4k = false; BindFramebuffer(FB, 0); }
}
static void quad() {
    glBegin(GL_QUADS); glTexCoord2f(0, 0); glVertex2f(-1, -1); glTexCoord2f(1, 0); glVertex2f(1, -1); glTexCoord2f(1, 1); glVertex2f(1, 1); glTexCoord2f(0, 1); glVertex2f(-1, 1); glEnd();
}
static void makeProg() {
    GLuint s = CreateShader(0x8B30); ShaderSource(s, 1, &FS, 0); CompileShader(s); g_prog = CreateProgram(); AttachShader(g_prog, s); LinkProgram(g_prog);
    char b[600] = ""; GetShaderInfoLog(s, 600, 0, b); if (*b) logf("shader: %s", b); *b = 0; GetProgramInfoLog(g_prog, 600, 0, b); if (*b) logf("program: %s", b);
}
static void retro(GLuint tex, int w, int h) {
    if (!g_prog) makeProg();
    static const int rows[] = { 270, 180, 120 }; int r = rows[g_set.pixel];
    const int* p = g_set.palette == 0 ? NES : g_set.palette == 1 ? GB : C64; int n = g_set.palette == 0 ? 53 : g_set.palette == 1 ? 4 : g_set.palette == 2 ? 16 : 0;
    float v[64 * 3] = {}; for (int i = 0; i < n; i++) { v[i * 3] = (p[i] >> 16 & 255) / 255.f; v[i * 3 + 1] = (p[i] >> 8 & 255) / 255.f; v[i * 3 + 2] = (p[i] & 255) / 255.f; }
    UseProgram(g_prog); glBindTexture(GL_TEXTURE_2D, tex);
    Uniform1i(GetUniformLocation(g_prog, "tex"), 0); Uniform2f(GetUniformLocation(g_prog, "grid"), std::round((float)r * w / h), (float)r); Uniform1i(GetUniformLocation(g_prog, "count"), n); Uniform3fv(GetUniformLocation(g_prog, "pal"), 64, v);
    quad(); UseProgram(0);
}

// ---------- input ----------
typedef void(__thiscall* Touch)(void*, int, int*, float*, float*);
static Touch oT[3];
static void touch(int k, void* s, int n, int* id, float* x, float* y) {
    if (overlayOpen() && k != 2) return;
    if (!g_redirect || n < 1 || n > 10) { oT[k](s, n, id, x, y); return; }
    HWND w = WindowFromDC(wglGetCurrentDC()); RECT r{}; GetClientRect(w, &r);
    float fx = (float)g_fw / max(1L, r.right), fy = (float)g_fh / max(1L, r.bottom), a[10], b[10];
    for (int i = 0; i < n; i++) { a[i] = x[i] * fx; b[i] = y[i] * fy; }
    oT[k](s, n, id, a, b);
}
static void __fastcall hT0(void* s, int, int n, int* i, float* x, float* y) { touch(0, s, n, i, x, y); }
static void __fastcall hT1(void* s, int, int n, int* i, float* x, float* y) { touch(1, s, n, i, x, y); }
static void __fastcall hT2(void* s, int, int n, int* i, float* x, float* y) { touch(2, s, n, i, x, y); }

// ---------- frame limiter ----------
static double now() { static LARGE_INTEGER f; if (!f.QuadPart) QueryPerformanceFrequency(&f); LARGE_INTEGER t; QueryPerformanceCounter(&t); return (double)t.QuadPart / f.QuadPart; }
static void writeInterval(double s) {            // CCApplication keeps it as ticks and as seconds, plus a second "forced" pair
    char* a = (char*)pApp(); oInterval(a, s); *(long long*)(a + 0x18) = *(long long*)(a + 0x10); *(float*)(a + 0x90) = *(float*)(a + 0x8c) = (float)s;
}
static int targetFps() { return overlayOpen() ? max(30, g_set.fps) : g_set.fps; }
static void limiter() {
    static bool was; static int last; static double next;
    if (!g_set.fpsOn) { if (was) { was = false; last = 0; writeInterval(g_gameInterval); pVsyncUpd(pApp()); } return; }
    int f = targetFps(); double p = 1.0 / f;
    if (!was || last != f) { writeInterval(p); next = now() + p; last = f; was = true; if (SwapInterval) SwapInterval(0); }
    static HANDLE tm = CreateWaitableTimerExW(0, 0, 2 /*high resolution*/, TIMER_ALL_ACCESS);
    for (;;) {
        double left = next - now(); if (left <= 0) break;
        if (left > .002) { LARGE_INTEGER d; d.QuadPart = -(long long)(min(left - .0012, .05) * 1e7); if (tm && SetWaitableTimer(tm, &d, 0, 0, 0, 0)) WaitForSingleObject(tm, 60); else Sleep(1); }
        else YieldProcessor();
    }
    double t = now(); next += p; if (next < t) next = t + p;
}
static void __fastcall hInterval(void* s, int, double v) { g_gameInterval = v; if (g_set.fpsOn) writeInterval(1.0 / targetFps()); else oInterval(s, v); }

static const char* cls(void* o) {                // MSVC RTTI name of an engine object
    __try { void** vt = *(void***)o; char* col = (char*)vt[-1]; return *(char**)(col + 12) + 8; } __except (1) { return ""; }
}
static void* (__thiscall* pScene)(void*); static void* (__thiscall* pKids)(void*);
std::string sceneNames() {
    std::string r; char* a = nullptr; void* s = pScene(pDir()); if (s) a = (char*)pKids(s); if (!a) return r;
    unsigned* d = *(unsigned**)(a + 0x34); if (!d) return r;
    for (unsigned i = 0; i < d[0]; i++) { r += cls(((void**)d[3])[i]); r += ' '; }
    return r;
}
#ifdef GDHE_DEV
void popTop() {                                  // closes the topmost popup without answering it
    char* a = (char*)pKids(pScene(pDir())); unsigned* d = *(unsigned**)(a + 0x34); if (!d || d[0] < 2) return;
    static auto rm = sym<void(__thiscall*)(void*, bool)>(GetModuleHandleW(L"libcocos2d.dll"), "?removeFromParentAndCleanup@CCNode@cocos2d@@UAEX_N@Z"); rm(((void**)d[3])[d[0] - 1], true);
}
#endif
static bool mainMenu() {
    static int skip; static bool v; if (skip-- > 0) return v; skip = 4;
    std::string s = sceneNames(); v = s.find(".?AVMenuLayer@") == 0 && std::count(s.begin(), s.end(), ' ') == 1; return v;
}
void toggleFullscreenLater() { g_fullReq = !pIsFull(pView()); }
bool isFullscreen() { return pIsFull(pView()); }
void applySettings() { audioSetRetro(g_set.retro && g_set.retroSound); saveSettings(); }

#ifdef GDHE_DEV
void devFrame(HWND, int w, int h);
#endif
static void __fastcall hSwap(void* view) {
    HWND wnd = WindowFromDC(wglGetCurrentDC()); RECT rc{}; GetClientRect(wnd, &rc); int w = rc.right, h = rc.bottom;
    hookGlew();
#ifdef GDHE_DEV
    static int boot; if (++boot == 30 && pIsFull(view)) g_fullReq = 0;      // tests run in a window that never takes focus
    if (IsIconic(wnd)) ShowWindow(wnd, SW_SHOWNOACTIVATE);
#endif
    if (!loadGl() || w < 16 || h < 16) { oSwap(view); limiter(); return; }
    static double prev = now(), acc; static int cnt; static double shown; double t = now(); acc += t - prev; prev = t; cnt++;
    if (acc >= .5) { shown = cnt / acc; acc = 0; cnt = 0; }

    GLint prog, act, buf, tx; glGetIntegerv(0x8B8D, &prog); glGetIntegerv(0x84E0, &act); glGetIntegerv(0x8894, &buf);
    ActiveTexture(0x84C0); glGetIntegerv(GL_TEXTURE_BINDING_2D, &tx);
    glPushAttrib(GL_ALL_ATTRIB_BITS); glPushClientAttrib(GL_CLIENT_ALL_ATTRIB_BITS); BindBuffer(0x8892, 0); BindBuffer(0x88EC, 0); UseProgram(0);
    for (GLenum m : { GL_PROJECTION, GL_TEXTURE, GL_MODELVIEW }) { glMatrixMode(m); glPushMatrix(); glLoadIdentity(); }
    for (GLenum c : { GL_DEPTH_TEST, GL_SCISSOR_TEST, GL_STENCIL_TEST, GL_CULL_FACE, GL_ALPHA_TEST, GL_BLEND }) glDisable(c);
    glEnable(GL_TEXTURE_2D); glColorMask(1, 1, 1, 1); glColor4f(1, 1, 1, 1); glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
    BindFramebuffer(FB, 0); glViewport(0, 0, w, h);
    if (g_redirect) {
        glBindTexture(GL_TEXTURE_2D, g_tex); GenerateMipmap(GL_TEXTURE_2D);
        if (g_set.retro) retro(g_tex, w, h); else quad();
    } else if (g_set.retro) {
        if (!g_copy) glGenTextures(1, &g_copy);
        glBindTexture(GL_TEXTURE_2D, g_copy);
        if (g_cw != w || g_ch != h) {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, 0); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F); g_cw = w; g_ch = h;
        }
        glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, w, h); retro(g_copy, w, h);
    }
    bool menu = mainMenu(); levelsFrame(menu); voiceFrame(menu, currentPlayLayer() && sceneNames().find("Pause") == std::string::npos);
    overlayFrame(wnd, w, h, menu, shown);
#ifdef GDHE_DEV
    devFrame(wnd, w, h);
#endif
    for (GLenum m : { GL_PROJECTION, GL_TEXTURE, GL_MODELVIEW }) { glMatrixMode(m); glPopMatrix(); }
    glPopClientAttrib(); glPopAttrib(); glBindTexture(GL_TEXTURE_2D, tx); ActiveTexture(act); BindBuffer(0x8892, buf); UseProgram(prog);
    oSwap(view);

    if (g_fullReq >= 0) {                        // the game's own path: it rebuilds the window and reloads every texture
        bool to = g_fullReq != 0; g_fullReq = -1;
        if (g_redirect) { g_redirect = false; BindFramebuffer(FB, 0); useFrameSize(view, (float)w, (float)h); ensureTarget(0, 0); }
        if (g_gm) g_reload(g_gm(), true, to, true);
        limiter(); return;
    }
    // 4K: the game draws into a 2160-line target with the window's aspect ratio
    const float* fs = pFrameSize(view); int fh = max(2160, h), fw = (int)std::lround((double)fh * w / h) & ~1;
    if (g_set.render4k && fh > h) {
        ensureTarget(fw, fh); g_redirect = g_fbo && g_set.render4k;
        if (g_redirect) { if (std::fabs(fs[0] - fw) > 1 || std::fabs(fs[1] - fh) > 1) useFrameSize(view, (float)fw, (float)fh); BindFramebuffer(FB, g_fbo); }
    } else if (g_redirect) { g_redirect = false; BindFramebuffer(FB, 0); useFrameSize(view, (float)w, (float)h); ensureTarget(0, 0); }
    else if (std::fabs(fs[0] - w) > 1 || std::fabs(fs[1] - h) > 1) useFrameSize(view, (float)w, (float)h);      // the window was resized
    ActiveTexture(0x84C0); glBindTexture(GL_TEXTURE_2D, tx); ActiveTexture(act);
    limiter();
}
void installRenderHooks(HMODULE c, HMODULE exe, bool known) {
    if (known) { g_gm = (decltype(g_gm))((char*)exe + 0x11f720); g_reload = (decltype(g_reload))((char*)exe + 0x12c590); }
    timeBeginPeriod(1);
#define S(p, n) p = sym<decltype(p)>(c, n)
    S(pDir, "?sharedDirector@CCDirector@cocos2d@@SAPAV12@XZ"); S(pApp, "?sharedApplication@CCApplication@cocos2d@@SAPAV12@XZ"); S(pView, "?sharedOpenGLView@CCEGLView@cocos2d@@SAPAV12@XZ");
    S(pFrameSize, "?getFrameSize@CCEGLViewProtocol@cocos2d@@UBEABVCCSize@2@XZ"); S(pSetFrame, "?setFrameSize@CCEGLViewProtocol@cocos2d@@UAEXMM@Z"); S(pScreenScale, "?updateScreenScale@CCDirector@cocos2d@@QAEXVCCSize@2@@Z");
    S(pViewport, "?setViewport@CCDirector@cocos2d@@QAEXXZ"); S(pProj, "?setProjection@CCDirector@cocos2d@@QAEXW4ccDirectorProjection@2@@Z"); S(pVsyncUpd, "?updateVerticalSync@CCApplication@cocos2d@@QAEXXZ");
    S(pFull, "?toggleFullScreen@CCEGLView@cocos2d@@QAEX_N@Z"); S(pIsFull, "?getIsFullscreen@CCEGLView@cocos2d@@QBE_NXZ");
    S(pScene, "?getRunningScene@CCDirector@cocos2d@@QAEPAVCCScene@2@XZ"); S(pKids, "?getChildren@CCNode@cocos2d@@UAEPAVCCArray@2@XZ");
    hook(GetProcAddress(c, "?swapBuffers@CCEGLView@cocos2d@@UAEXXZ"), hSwap, (void**)&oSwap);
    hook(GetProcAddress(c, "?setAnimationInterval@CCApplication@cocos2d@@UAEXN@Z"), hInterval, (void**)&oInterval);
    hook(GetProcAddress(c, "?handleTouchesBegin@CCEGLViewProtocol@cocos2d@@UAEXHQAHQAM1@Z"), hT0, (void**)&oT[0]);
    hook(GetProcAddress(c, "?handleTouchesMove@CCEGLViewProtocol@cocos2d@@UAEXHQAHQAM1@Z"), hT1, (void**)&oT[1]);
    hook(GetProcAddress(c, "?handleTouchesEnd@CCEGLViewProtocol@cocos2d@@UAEXHQAHQAM1@Z"), hT2, (void**)&oT[2]);
}
