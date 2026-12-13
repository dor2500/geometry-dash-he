// Words that are painted into the game's sprite sheets.
// gdhe\sprites.tsv says which frame, which rectangle and what to write. The sheet that the
// player's own game has just loaded is edited in video memory; no artwork is shipped.
#include "gfx.h"
#include <fstream>
#include <sstream>
#include <map>
#include <cmath>
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "opengl32.lib")
using namespace Gdiplus; using std::string; using std::wstring;
#define GL_BGRA 0x80E1

static PrivateFontCollection* g_fonts[3]; static FontFamily* g_fam[3];
void gfxInit() {
    static bool done; if (done) return; done = true;
    ULONG_PTR tok; GdiplusStartupInput in; GdiplusStartup(&tok, &in, nullptr);
    const wchar_t* f[] = { L"gdhe-bold.ttf", L"gdhe-text.ttf", L"gdhe-hand.ttf" };
    for (int i = 0; i < 3; i++) {
        g_fonts[i] = new PrivateFontCollection; g_fonts[i]->AddFontFile((g_dir + f[i]).c_str());
        int n = 0; g_fam[i] = new FontFamily[1]; g_fonts[i]->GetFamilies(1, g_fam[i], &n);
        if (!n) { logf("font %d failed", i); g_fam[i] = FontFamily::GenericSansSerif()->Clone(); }
    }
}
FontFamily* fontBold() { return g_fam[0]; } FontFamily* fontText() { return g_fam[1]; } FontFamily* fontHand() { return g_fam[2]; }

static void textPath(GraphicsPath& p, const wstring& t, FontFamily* f, float em) {
    StringFormat sf(StringFormat::GenericTypographic()); sf.SetFormatFlags(StringFormatFlagsDirectionRightToLeft | StringFormatFlagsNoWrap | StringFormatFlagsNoClip);
    sf.SetAlignment(StringAlignmentCenter);
    std::wstringstream ss(t); wstring l; float y = 0;
    while (std::getline(ss, l)) { p.AddString(l.c_str(), -1, f, FontStyleRegular, em, RectF(-5000, y, 10000, em * 2), &sf); y += em * .93f; }
}
static void fit(GraphicsPath& p, RectF r) {
    RectF b; p.GetBounds(&b); if (b.Width <= 0 || b.Height <= 0) return;
    float k = min(r.Width / b.Width, r.Height / b.Height);
    Matrix m(k, 0, 0, k, r.X + r.Width / 2 - (b.X + b.Width / 2) * k, r.Y + r.Height / 2 - (b.Y + b.Height / 2) * k);
    p.Transform(&m);
}
static void stroke(Graphics& g, GraphicsPath& p, Color c, float w) { Pen n(c, w); n.SetLineJoin(LineJoinRound); g.DrawPath(&n, &p); }

void drawFitted(Graphics& g, RectF r, const wstring& text, Style st) {
    g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetPixelOffsetMode(PixelOffsetModeHalf);
    int lines = 1; for (wchar_t c : text) lines += c == '\n';
    GraphicsPath p(FillModeWinding);
    if (st == Hand) { textPath(p, text, fontHand(), 100); fit(p, r); SolidBrush b(Color(255, 255, 255)); g.FillPath(&b, &p); return; }
    if (st <= Gold) {
        float o = r.Height / lines * .13f;
        r.Inflate(-o - 1, -o - 1);
        textPath(p, text, fontBold(), 100); fit(p, r);
        stroke(g, p, st == Gold ? Color(255, 255, 255) : Color(0, 0, 0), st == Gold ? o * 3.2f : o * 2);
        if (st == Gold) stroke(g, p, Color(0, 0, 0), o * 1.9f);
        RectF b; p.GetBounds(&b); b.Inflate(1, 1);
        LinearGradientBrush lg(b, st == Gold ? Color(255, 240, 40) : Color(255, 255, 255), st == Gold ? Color(255, 170, 0) : Color(255, 255, 255), LinearGradientModeVertical);
        stroke(g, p, st == Gold ? Color(255, 205, 20) : Color(255, 255, 255), o * .35f);
        g.FillPath(&lg, &p); return;
    }
    // pixel lettering: rasterise small without anti-aliasing, then enlarge every dot
    const int N = 15; Bitmap bm(260, 40, PixelFormat32bppARGB); Graphics s(&bm);
    s.SetTextRenderingHint(TextRenderingHintSingleBitPerPixelGridFit); s.Clear(Color(0, 0, 0, 0));
    StringFormat sf(StringFormat::GenericTypographic()); sf.SetFormatFlags(StringFormatFlagsDirectionRightToLeft | StringFormatFlagsNoWrap); sf.SetAlignment(StringAlignmentCenter);
    Font f(fontBold(), (REAL)N + 2, FontStyleRegular, UnitPixel); SolidBrush wb(Color(255, 255, 255));
    s.DrawString(text.c_str(), -1, &f, RectF(0, 4, 260, 34), &sf, &wb);
    int x0 = 999, y0 = 999, x1 = -1, y1 = -1; std::vector<POINT> dots;
    for (int y = 0; y < 40; y++) for (int x = 0; x < 260; x++) { Color c; bm.GetPixel(x, y, &c); if (c.GetA() > 127) { dots.push_back({ x, y }); x0 = min(x0, x); x1 = max(x1, x); y0 = min(y0, y); y1 = max(y1, y); } }
    if (dots.empty()) return;
    float d = min(r.Width / (x1 - x0 + 1 + 4.2f), r.Height / (y1 - y0 + 1 + 4.2f));
    float ox = r.X + (r.Width - d * (x1 - x0 + 1)) / 2 - x0 * d - d * .4f, oy = r.Y + (r.Height - d * (y1 - y0 + 1)) / 2 - y0 * d - d * .4f;
    for (auto& q : dots) p.AddRectangle(RectF(ox + q.x * d, oy + q.y * d, d * 1.02f, d * 1.02f));
    { Matrix m(1, 0, 0, 1, d * 1.1f, d * 1.2f); GraphicsPath* sh = p.Clone(); sh->Transform(&m); SolidBrush b(Color(95, 0, 0, 0)); stroke(g, *sh, Color(95, 0, 0, 0), d * 3); g.FillPath(&b, sh); delete sh; }
    stroke(g, p, Color(255, 255, 255), d * 3.6f); stroke(g, p, Color(0, 0, 0), d * 2.1f);
    static const int pal[4][5] = { { 0xC6FF3A, 0xB4F51E, 0x86EA00, 0x4FD000, 0x35A800 }, { 0x53FFF0, 0x36F6EC, 0x22DDE8, 0x0FBFE0, 0x0796BC }, { 0xFFFF6A, 0xFFF02A, 0xFFDB00, 0xFFC000, 0xFF9600 }, { 0x2CF6FF, 0x12E2FF, 0x00C6FF, 0x00A2FF, 0x0076F0 } };
    g.SetSmoothingMode(SmoothingModeNone);
    for (auto& q : dots) { int c = pal[st - PixGreen][min(4, ((int)q.y - y0) * 5 / max(1, y1 - y0 + 1))]; SolidBrush b(Color(255, c >> 16 & 255, c >> 8 & 255, c & 255)); g.FillRectangle(&b, ox + q.x * d, oy + q.y * d, d * 1.05f, d * 1.05f); }
}

struct Edit { int x, y, w, h; char erase; Style st; wstring text; };
static std::map<string, std::vector<Edit>> g_edits;
static void loadEdits() {
    std::ifstream f(g_dir + L"sprites.tsv", std::ios::binary); string l;
    while (std::getline(f, l)) {
        while (!l.empty() && (l.back() == '\r')) l.pop_back();
        if (l.empty() || l[0] == '#') continue;
        std::stringstream s(l); string n, e, st; Edit d; s >> n >> d.x >> d.y >> d.w >> d.h >> e >> st; string t; std::getline(s, t); t.erase(0, t.find_first_not_of(" \t"));
        size_t p; while ((p = t.find("\\n")) != string::npos) t.replace(p, 2, "\n");
        d.erase = e[0]; d.text = fromUtf8(t);
        d.st = st == "gold" ? Gold : st == "pgreen" ? PixGreen : st == "pcyan" ? PixCyan : st == "pgold" ? PixGold : st == "pblue" ? PixBlue : st == "hand" ? Hand : White;
        g_edits[n + "_001.png"].push_back(d);
    }
    logf("sprites: %d frames", (int)g_edits.size());
}

static void* (__cdecl* pCache)(); static void* (__thiscall* pFrame)(void*, const char*);
static void* (__thiscall* pTex)(void*); static const float* (__thiscall* pRect)(void*); static bool (__thiscall* pRot)(void*);
static unsigned(__thiscall* pName)(void*); static unsigned(__thiscall* pW)(void*); static unsigned(__thiscall* pH)(void*);
static void(__cdecl* pBind)(unsigned);

static void editFrame(std::vector<unsigned>& px, int TW, const float* rc, bool rot, const std::vector<Edit>& eds, float k) {
    int X = (int)lround(rc[0]), Y = (int)lround(rc[1]), w = (int)lround(rc[2]), h = (int)lround(rc[3]);
    std::vector<unsigned> im(w * h);              // upright copy, premultiplied BGRA
    auto at = [&](int u, int v) -> unsigned& { return rot ? px[(size_t)(Y + u) * TW + X + h - 1 - v] : px[(size_t)(Y + v) * TW + X + u]; };
    for (int v = 0; v < h; v++) for (int u = 0; u < w; u++) im[v * w + u] = at(u, v);
    for (auto& e : eds) {
        int x0 = max(0, (int)lround(e.x * k)), y0 = max(0, (int)lround(e.y * k)), x1 = min(w, (int)lround((e.x + e.w) * k)), y1 = min(h, (int)lround((e.y + e.h) * k));
        if (e.erase == 'T') for (int v = y0; v < y1; v++) for (int u = x0; u < x1; u++) im[v * w + u] = 0;
        if (e.erase == 'L') for (int v = y0; v < y1; v++) {
            unsigned a = im[v * w + max(0, x0 - 1)], b = im[v * w + min(w - 1, x1)];
            for (int u = x0; u < x1; u++) {
                float t = float(u - x0 + 1) / (x1 - x0 + 1); unsigned c = 0;
                for (int s = 0; s < 32; s += 8) c |= (unsigned)lround((a >> s & 255) * (1 - t) + (b >> s & 255) * t) << s;
                im[v * w + u] = c;
            }
        }
        Bitmap bm(w, h, w * 4, PixelFormat32bppPARGB, (BYTE*)im.data()); Graphics g(&bm);
        if (e.erase == 'C') {                     // rebuild the plus-shaped button behind the words
            g.SetCompositingMode(CompositingModeSourceCopy); g.SetSmoothingMode(SmoothingModeNone); SolidBrush none(Color(0, 0, 0, 0)); g.FillRectangle(&none, 0, 0, w, h); g.SetCompositingMode(CompositingModeSourceOver);
            const float u = w / 326.f; const RectF part[] = { { 60, 24, 200, 198 }, { 42, 88, 240, 74 }, { 118, 4, 88, 240 } };
            auto fill = [&](float o, float dx, Color c) { SolidBrush b(c); for (RectF r : part) { r.Inflate(o, o); r.Offset(dx, dx); g.FillRectangle(&b, r.X * u, r.Y * u, r.Width * u, r.Height * u); } };
            fill(0, 12, Color(90, 0, 0, 0)); fill(4, 0, Color(255, 255, 255)); fill(1, 0, Color(0, 0, 0));
            const int top[] = { 0x27E6E0, 0xA6E62E, 0x9BE22C }, bot[] = { 0x0A8FA8, 0x6CC81C, 0x3C9C10 };
            for (int i = 0; i < 3; i++) { RectF r = part[i]; r.Inflate(-3, -3); RectF q(r.X * u, r.Y * u, r.Width * u, r.Height * u); LinearGradientBrush b(q, Color(0xFF000000 | top[i]), Color(0xFF000000 | bot[i]), LinearGradientModeVertical); g.FillRectangle(&b, q); }
        }
        drawFitted(g, RectF((REAL)x0, (REAL)y0, (REAL)(x1 - x0), (REAL)(y1 - y0)), e.text, e.st); g.Flush(FlushIntentionSync);
    }
    for (int v = 0; v < h; v++) for (int u = 0; u < w; u++) at(u, v) = im[v * w + u];
}
static std::map<string, void*> g_seen;            // frame -> texture object it was last painted into
static void afterLoad(const std::map<string, void*>& before) {
    void* c = pCache(); std::map<void*, std::vector<std::pair<void*, const std::vector<Edit>*>>> todo;
    for (auto& e : g_edits) {
        void* f = pFrame(c, e.first.c_str()); if (!f) continue;
        void* t = pTex(f); auto b = before.find(e.first);
        if (!t || (b != before.end() && b->second == t)) continue;
        todo[t].push_back({ f, &e.second });
    }
    float k = 0;
    {   static float(__thiscall* csf)(void*); static void* (__cdecl* dir)(); HMODULE m = GetModuleHandleW(L"libcocos2d.dll");
        if (!csf) { csf = sym<decltype(csf)>(m, "?getContentScaleFactor@CCDirector@cocos2d@@QAEMXZ"); dir = sym<decltype(dir)>(m, "?sharedDirector@CCDirector@cocos2d@@SAPAV12@XZ"); }
        k = csf(dir()) / 4.f; }
    for (auto& t : todo) {
        gfxInit(); int W = pW(t.first), H = pH(t.first); std::vector<unsigned> px((size_t)W * H);
        pBind(pName(t.first)); glPixelStorei(GL_PACK_ALIGNMENT, 4); glGetTexImage(GL_TEXTURE_2D, 0, GL_BGRA, GL_UNSIGNED_BYTE, px.data());
        for (auto& f : t.second) editFrame(px, W, pRect(f.first), pRot(f.first), *f.second, k);
        GLint old; glGetIntegerv(GL_UNPACK_ALIGNMENT, &old); glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, W, H, GL_BGRA, GL_UNSIGNED_BYTE, px.data()); glPixelStorei(GL_UNPACK_ALIGNMENT, old);
        logf("sheet %dx%d: %d sprites translated, gl error %x", W, H, (int)t.second.size(), glGetError());
    }
}
static std::map<string, void*> snapshot() {
    std::map<string, void*> r; void* c = pCache();
    for (auto& e : g_edits) if (void* f = pFrame(c, e.first.c_str())) r[e.first] = pTex(f);
    return r;
}
static void(__thiscall* oAdd1)(void*, const char*);
static int g_depth;
static void __fastcall hAdd1(void* s, int, const char* p) {
    if (!g_set.hebrew || g_depth) { oAdd1(s, p); return; }
    auto b = snapshot(); g_depth++; oAdd1(s, p); g_depth--; afterLoad(b);
}
void installSpriteHooks(HMODULE c) {
    if (!g_set.hebrew) return;
    loadEdits();
    pCache = sym<decltype(pCache)>(c, "?sharedSpriteFrameCache@CCSpriteFrameCache@cocos2d@@SAPAV12@XZ");
    pFrame = sym<decltype(pFrame)>(c, "?spriteFrameByName@CCSpriteFrameCache@cocos2d@@QAEPAVCCSpriteFrame@2@PBD@Z");
    pTex = sym<decltype(pTex)>(c, "?getTexture@CCSpriteFrame@cocos2d@@QAEPAVCCTexture2D@2@XZ");
    pRect = sym<decltype(pRect)>(c, "?getRectInPixels@CCSpriteFrame@cocos2d@@QAEABVCCRect@2@XZ");
    pRot = sym<decltype(pRot)>(c, "?isRotated@CCSpriteFrame@cocos2d@@QAE_NXZ");
    pName = sym<decltype(pName)>(c, "?getName@CCTexture2D@cocos2d@@UAEIXZ"); pW = sym<decltype(pW)>(c, "?getPixelsWide@CCTexture2D@cocos2d@@UAEIXZ"); pH = sym<decltype(pH)>(c, "?getPixelsHigh@CCTexture2D@cocos2d@@UAEIXZ");
    pBind = sym<decltype(pBind)>(c, "?ccGLBindTexture2D@cocos2d@@YAXI@Z");
    hook(GetProcAddress(c, "?addSpriteFramesWithFile@CCSpriteFrameCache@cocos2d@@QAEXPBD@Z"), hAdd1, (void**)&oAdd1);
}
