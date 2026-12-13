// The mod's own settings panel (F10), drawn with GDI+ and shown as one textured quad.
#include "gfx.h"
#include "levels.h"
#include <shellapi.h>
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "comdlg32.lib")
#include <windowsx.h>
#include <cmath>
using namespace Gdiplus; using std::wstring;
void toggleFullscreenLater(); bool isFullscreen();
static int g_tab, g_diff = 1; static bool g_open, g_dirty = true, g_menu, g_drag; static int g_hover = -1, g_vw, g_vh; static float g_k = 1, g_px, g_py;
static WNDPROC oProc; static HWND g_wnd;
bool overlayOpen() { return g_open; } void overlayClose() { g_open = false; }
const int PW = 860, PH = 800, RH = 57, RY = 100;
enum { Heb, Retro, Pixel, Pal, Snd, FpsOn, Fps, K4, Full, Show, Voice, N };
static const wchar_t* LBL[N] = { L"עברית", L"מצב 8bit", L"גודל פיקסל", L"צבעים", L"צליל 8bit", L"הגבלת FPS", L"קצב פריימים", L"רינדור ב-4K", L"מסך מלא", L"הצגת מונה FPS", L"קריין בעברית" };
static RectF row(int i) { return RectF(30, (REAL)RY + i * RH, PW - 60, RH - 7); }
static RectF tabR(int i) { return RectF(i ? 150.f : 470.f, 24, 300, 60); }
static RectF diffR(int i) { return RectF(40 + (5 - i) * 131.f, 212, 125, 46); }
static const RectF PICK(470, 152, 350, 50), BUILD(40, 270, 780, 56);
static const int LY = 396, LH = 46, LMAX = 8;
static std::vector<int> shownLevels() {          // all bonus levels, and as many recent weeks as fit
    std::vector<int> r; auto& v = extraLevels(); int weeks = LMAX - 5; for (int i = 0; i < (int)v.size(); i++) if (v[i].bonus || weeks-- > 0) r.push_back(i); return r;
}
static RectF lvlR(int i) { return RectF(40, (REAL)LY + i * LH, 780, LH - 5); }
static const float SX = 106, SW = 330;           // slider
static int fpsAt(float x) { return (int)std::lround(1 + 119 * min(1.f, max(0.f, (x - SX) / SW))); }
static void act(int i, float x) {
    Settings& s = g_set;
    switch (i) {
    case Heb: s.hebrew = !s.hebrew; break;
    case Retro: s.retro = !s.retro; break;
    case Pixel: s.pixel = (s.pixel + 1) % 3; break;
    case Pal: s.palette = (s.palette + 1) % 4; break;
    case Snd: s.retroSound = !s.retroSound; break;
    case FpsOn: s.fpsOn = !s.fpsOn; break;
    case K4: s.render4k = !s.render4k; break;
    case Full: toggleFullscreenLater(); break;
    case Show: s.showFps = !s.showFps; break;
    case Voice: s.voice = (s.voice + 1) % 3; break;
    case Fps:
        if (x < SX - 14) s.fps--; else if (x > SX + SW + 60) return; else if (x > SX + SW + 14) s.fps++; else { s.fps = fpsAt(x); g_drag = true; }
        s.fps = min(120, max(1, s.fps)); s.fpsOn = true; break;
    }
    applySettings();
}
static bool tabClick(float x, float y) {
    for (int i = 0; i < 2; i++) if (tabR(i).Contains(x, y)) { g_tab = i; g_hover = -1; return true; }
    if (!g_tab) return false;
    if (levelsBusy()) return true;
    if (PICK.Contains(x, y)) pickSong();
    for (int i = 0; i < 6; i++) if (diffR(i).Contains(x, y)) g_diff = i;
    if (BUILD.Contains(x, y)) { if (picked().empty()) pickSong(); else buildWeekly(picked(), g_diff); }
    auto v = shownLevels(); for (int i = 0; i < (int)v.size(); i++) if (lvlR(i).Contains(x, y)) playExtra(v[i]);
    return true;
}
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM l) {
    if (m == WM_KEYDOWN || m == WM_SYSKEYDOWN) {
        if (a == VK_F10) { g_open = !g_open; g_drag = false; g_dirty = true; return 0; }
        if (a == VK_F8) { g_set.retro = !g_set.retro; applySettings(); g_dirty = true; return 0; }
        if (g_open && !(a == VK_F4 && m == WM_SYSKEYDOWN)) {
            if (a == VK_ESCAPE) g_open = false;
            if (a == VK_LEFT || a == VK_RIGHT) { g_set.fps = min(120, max(1, g_set.fps + (a == VK_RIGHT ? 1 : -1))); g_set.fpsOn = true; applySettings(); }
            g_dirty = true; return 0;
        }
    }
    if (g_open && (m == WM_CHAR || m == WM_MOUSEWHEEL)) return 0;
    if (m == WM_DROPFILES) {
        wchar_t f[1024]; if (DragQueryFileW((HDROP)a, 0, f, 1024)) { setPicked(f); g_tab = 1; g_open = g_dirty = true; } DragFinish((HDROP)a); return 0;
    }
    if (m == WM_LBUTTONDOWN || m == WM_MOUSEMOVE || m == WM_LBUTTONUP || m == WM_LBUTTONDBLCLK) {
        float x = (float)GET_X_LPARAM(l), y = (float)GET_Y_LPARAM(l); bool down = m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK;
        if (!g_open && g_menu && down) { float b = g_vh * .05f; if (std::fabs(x - g_vw / 2) < b * 4.6f && y < b * 1.2f) { g_tab = x > g_vw / 2; g_open = g_dirty = true; return 0; } }
        if (g_open) {
            float px = (x - g_px) / g_k, py = (y - g_py) / g_k;
            if (down) {
                g_dirty = true;
                if (px < 0 || py < 0 || px > PW || py > PH || (px < 84 && py < 84)) g_open = false;
                else if (tabClick(px, py)) {}
                else for (int i = 0; i < N; i++) if (row(i).Contains(px, py)) act(i, px);
            } else if (m == WM_LBUTTONUP) { if (g_drag) applySettings(); g_drag = false; }
            else if (g_drag) { int f = fpsAt(px); if (f != g_set.fps) { g_set.fps = f; g_dirty = true; } }
            else { int h = -1; if (!g_tab) { for (int i = 0; i < N; i++) if (row(i).Contains(px, py)) h = i; } else for (int i = 0; i < LMAX; i++) if (lvlR(i).Contains(px, py)) h = i; if (h != g_hover) { g_hover = h; g_dirty = true; } }
            return 0;
        }
    }
    return CallWindowProcW(oProc, w, m, a, l);
}
static void box(Graphics& g, RectF r, float d, Color c) {
    GraphicsPath p; d = min(d, min(r.Width, r.Height));
    p.AddArc(r.X, r.Y, d, d, 180, 90); p.AddArc(r.GetRight() - d, r.Y, d, d, 270, 90); p.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0, 90); p.AddArc(r.X, r.GetBottom() - d, d, d, 90, 90); p.CloseFigure();
    SolidBrush b(c); g.FillPath(&b, &p);
}
static void text(Graphics& g, const wstring& s, RectF r, float em, Color c, StringAlignment al, FontFamily* f, bool rtl = true) {
    Font fn(f, em, FontStyleRegular, UnitPixel); SolidBrush b(c); StringFormat sf; if (rtl) sf.SetFormatFlags(StringFormatFlagsDirectionRightToLeft);
    sf.SetAlignment(al); sf.SetLineAlignment(StringAlignmentCenter); g.DrawString(s.c_str(), -1, &fn, r, &sf, &b);
}
static const int DC[6] = { 0x2E9BFF, 0x2FBF3C, 0xF2B200, 0xF27A00, 0xE2347C, 0xC0202C };
static Color rgb(int c) { return Color(0xFF000000 | c); }
static void levelsTab(Graphics& g) {
    const Color white(255, 255, 255), black(0, 0, 0), dimc(170, 180, 216); bool busy = levelsBusy();
    box(g, RectF(26, 98, PW - 52, 262), 24, Color(36, 50, 110));
    text(g, L"שלב השבוע · שבוע " + std::to_wstring(currentWeek()), RectF(40, 104, 780, 46), 32, Color(255, 220, 40), StringAlignmentNear, fontBold());
    text(g, haveThisWeek() ? L"כבר יש שלב לשבוע הזה. בנייה חדשה תחליף אותו" : L"שיר אחד, רמה אחת, שלב חדש בכל שבוע", RectF(40, 104, 440, 46), 20, dimc, StringAlignmentFar, fontText());
    box(g, PICK, 18, black); RectF r = PICK; r.Inflate(-3, -3); box(g, r, 14, Color(0, 132, 206)); text(g, L"בחירת שיר מהמחשב", r, 26, white, StringAlignmentCenter, fontBold());
    wstring f = picked(); f = f.substr(f.find_last_of(L"\\/") + 1); if (f.size() > 34) f = f.substr(0, 31) + L"…"; text(g, f.empty() ? L"או גוררים קובץ לתוך המשחק" : f, RectF(40, 152, 424, 50), 22, f.empty() ? dimc : white, StringAlignmentCenter, fontText(), f.empty());
    for (int i = 0; i < 6; i++) { r = diffR(i); box(g, r, 18, i == g_diff ? white : black); r.Inflate(-4, -4); box(g, r, 14, i == g_diff ? rgb(DC[i]) : Color(58, 70, 120)); text(g, DIFF_NAME[i], r, 23, i == g_diff ? white : dimc, StringAlignmentCenter, fontBold()); }
    box(g, BUILD, 22, black); r = BUILD; r.Inflate(-3, -3); box(g, r, 18, busy ? Color(96, 100, 124) : Color(70, 180, 34)); text(g, busy ? L"בונה…" : L"בניית שלב השבוע", r, 32, white, StringAlignmentCenter, fontBold());
    text(g, levelsStatus(), RectF(40, 327, 780, 32), 20, Color(190, 255, 150), StringAlignmentCenter, fontText());
    text(g, L"רשימת השלבים", RectF(40, 360, 780, 36), 25, white, StringAlignmentNear, fontBold());
    auto v = shownLevels(); auto& all = extraLevels();
    for (int i = 0; i < (int)v.size(); i++) {
        auto& e = all[v[i]]; r = lvlR(i); box(g, r, 16, i == g_hover ? Color(52, 70, 146) : Color(36, 50, 110));
        PointF tri[3] = { PointF(r.GetRight() - 16, r.Y + 9), PointF(r.GetRight() - 16, r.GetBottom() - 9), PointF(r.GetRight() - 37, r.Y + r.Height / 2) }; SolidBrush b(e.bonus ? Color(255, 220, 40) : Color(92, 214, 40)); g.FillPolygon(&b, tri, 3);
        wstring t = e.title; if (t.size() > 34) t = t.substr(0, 32) + L"…"; text(g, e.bonus ? t : L"שבוע " + std::to_wstring(e.week) + L": " + t, RectF(r.X + 160, r.Y, r.Width - 206, r.Height), 25, white, StringAlignmentNear, fontBold());
        box(g, RectF(r.X + 8, r.Y + 6, 140, r.Height - 12), 14, rgb(DC[e.diff])); text(g, DIFF_NAME[e.diff], RectF(r.X + 8, r.Y + 6, 140, r.Height - 12), 20, white, StringAlignmentCenter, fontBold());
    }
}
static void panel(Graphics& g) {
    Settings& s = g_set; const Color white(255, 255, 255), black(0, 0, 0), green(92, 214, 40), yellow(255, 220, 40), dimc(150, 160, 200);
    box(g, RectF(0, 0, PW, PH), 44, black); box(g, RectF(5, 5, PW - 10, PH - 10), 38, white); box(g, RectF(10, 10, PW - 20, PH - 20), 32, Color(24, 34, 78));
    for (int i = 0; i < 2; i++) { RectF r = tabR(i); if (i == g_tab) box(g, r, 24, Color(52, 70, 146)); r.Inflate(-26, -6); if (i == g_tab) drawFitted(g, r, i ? L"שלבים" : L"הגדרות", Gold); else text(g, i ? L"שלבים" : L"הגדרות", r, 36, dimc, StringAlignmentCenter, fontBold()); }
    box(g, RectF(24, 24, 54, 54), 54, white); box(g, RectF(29, 29, 44, 44), 44, Color(226, 52, 52)); drawFitted(g, RectF(37, 37, 28, 28), L"X", White);
    if (g_tab) { levelsTab(g); return; }
    for (int i = 0; i < N; i++) {
        RectF r = row(i); box(g, r, 18, i == g_hover ? Color(52, 70, 146) : Color(36, 50, 110));
        bool dim = (i == Pixel || i == Pal || i == Snd) && !s.retro || i == Fps && !s.fpsOn;
        text(g, LBL[i], RectF(r.X + 440, r.Y, r.Width - 460, r.Height), 30, dim ? dimc : white, StringAlignmentNear, fontBold());
        int tg = i == Heb ? s.hebrew : i == Retro ? s.retro : i == Snd ? s.retroSound : i == FpsOn ? s.fpsOn : i == K4 ? s.render4k : i == Full ? isFullscreen() : i == Show ? s.showFps : -1;
        if (tg >= 0) {
            box(g, RectF(r.X + 20, r.Y + 9, 76, 34), 34, black); box(g, RectF(r.X + 23, r.Y + 12, 70, 28), 28, tg ? green : Color(96, 100, 124));
            box(g, RectF(r.X + (tg ? 64.f : 24.f), r.Y + 11, 30, 30), 30, white);
            text(g, tg ? L"פועל" : L"כבוי", RectF(r.X + 104, r.Y, 110, r.Height), 25, tg ? Color(160, 255, 110) : Color(170, 176, 206), StringAlignmentCenter, fontText());
        }
        if (i == Pixel || i == Pal || i == Voice) {
            static const wchar_t *px[] = { L"עדין", L"רגיל", L"גס" }, *vo[] = { L"כבוי", L"רגיל", L"פטפטן" }, *pl[] = { L"NES", L"Game Boy", L"Commodore 64", L"מקוריים" };
            box(g, RectF(r.X + 20, r.Y + 6, 230, 40), 16, black); box(g, RectF(r.X + 23, r.Y + 9, 224, 34), 12, Color(0, 132, 206));
            text(g, i == Voice ? (voiceState() < 0 ? L"אין קול בווינדוס" : vo[s.voice]) : i == Pixel ? px[s.pixel] : pl[s.palette], RectF(r.X + 20, r.Y + 6, 230, 40), 24, white, StringAlignmentCenter, fontBold());
        }
        if (i == Fps) {
            float y = r.Y + r.Height / 2, t = (s.fps - 1) / 119.f;
            box(g, RectF(r.X + 26, y - 3, 24, 7), 4, yellow); box(g, RectF(SX + SW + 26, y - 3, 24, 7), 4, yellow); box(g, RectF(SX + SW + 34.5f, y - 11.5f, 7, 24), 4, yellow);
            box(g, RectF(SX, y - 8, SW, 16), 16, black); if (t > .03f) box(g, RectF(SX + 2, y - 6, (SW - 4) * t, 12), 12, green);
            box(g, RectF(SX + SW * t - 16, y - 16, 32, 32), 32, black); box(g, RectF(SX + SW * t - 13, y - 13, 26, 26), 26, yellow);
            text(g, std::to_wstring(s.fps), RectF(SX + SW + 56, r.Y, 100, r.Height), 34, dim ? dimc : white, StringAlignmentCenter, fontBold(), false);
        }
    }
    text(g, L"F10 פותח וסוגר את החלון  ·  F8 מפעיל ומכבה 8bit  ·  שינוי שפה: אחרי הפעלה מחדש", RectF(20, PH - 62, PW - 40, 44), 21, Color(180, 190, 230), StringAlignmentCenter, fontText());
}
struct Tex { GLuint id = 0; int w = 0, h = 0; };
static void upload(Tex& t, int w, int h, float k, void (*draw)(Graphics&)) {
    Bitmap bm(w, h, PixelFormat32bppPARGB);
    { Graphics g(&bm); g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetTextRenderingHint(TextRenderingHintAntiAlias); g.Clear(Color(0, 0, 0, 0)); g.ScaleTransform(k, k); draw(g); }
    BitmapData d; Rect r(0, 0, w, h); bm.LockBits(&r, ImageLockModeRead, PixelFormat32bppPARGB, &d);
    if (!t.id) glGenTextures(1, &t.id); glBindTexture(GL_TEXTURE_2D, t.id); glPixelStorei(GL_UNPACK_ALIGNMENT, 4); glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, 0x80E1, GL_UNSIGNED_BYTE, d.Scan0); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    bm.UnlockBits(&d); t.w = w; t.h = h;
}
static void put(Tex& t, float x, float y) {
    float a = x / g_vw * 2 - 1, b = 1 - y / g_vh * 2, c = a + t.w * 2.f / g_vw, d = b - t.h * 2.f / g_vh; glBindTexture(GL_TEXTURE_2D, t.id);
    glBegin(GL_QUADS); glTexCoord2f(0, 0); glVertex2f(a, b); glTexCoord2f(1, 0); glVertex2f(c, b); glTexCoord2f(1, 1); glVertex2f(c, d); glTexCoord2f(0, 1); glVertex2f(a, d); glEnd();
}
static int g_fpsTxt;
void overlayFrame(HWND w, int vw, int vh, bool menu, double fps) {
    static Tex tp, tb, tf;
    if (w != g_wnd) { gfxInit(); g_wnd = w; DragAcceptFiles(w, TRUE); oProc = (WNDPROC)SetWindowLongPtrW(w, GWLP_WNDPROC, (LONG_PTR)proc); tp = tb = tf = Tex(); }   // a new window has a new GL context
    bool rs = vw != g_vw || vh != g_vh; g_vw = vw; g_vh = vh; g_menu = menu; if (rs) tb.id ? (void)(tb.w = 0) : (void)0;
    glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    if (menu && !g_open) {
        float b = vh * .05f;
        static bool had; if (had != haveThisWeek()) { had = !had; tb.w = 0; }
        if (!tb.w) upload(tb, (int)(b * 9.2f), (int)(b * 1.2f), b / 60, [](Graphics& g) {
            for (int i = 0; i < 2; i++) { float x = i ? 282.f : 6.f; box(g, RectF(x, 4, 264, 60), 24, Color(0, 0, 0)); box(g, RectF(x + 3, 7, 258, 54), 20, Color(255, 255, 255)); box(g, RectF(x + 7, 11, 250, 46), 16, i ? haveThisWeek() ? Color(70, 180, 34) : Color(226, 92, 20) : Color(0, 132, 206)); drawFitted(g, RectF(x + 18, 15, 228, 38), i ? haveThisWeek() ? L"שלבים" : L"שלב השבוע!" : L"8bit · FPS · 4K", White); } });
        put(tb, (float)(int)(vw / 2 - tb.w / 2), 0);
    }
    if (g_set.showFps) {
        int f = (int)std::lround(fps); static int lf = -1;
        if (f != lf || rs || !tf.id) { lf = g_fpsTxt = f; float k = vh / 1080.f; upload(tf, (int)(190 * k) + 1, (int)(56 * k) + 1, k, [](Graphics& g) { drawFitted(g, RectF(4, 4, 180, 48), std::to_wstring(g_fpsTxt) + L" FPS", White); }); }
        put(tf, vw * .01f, vh * .93f);
    }
    if (g_open) {
        g_k = min(vh * .94f / PH, vw * .94f / PW); int tw = (int)(PW * g_k), th = (int)(PH * g_k); g_px = (vw - tw) / 2.f; g_py = (vh - th) / 2.f;
        static wstring ls; static bool lb; wstring st = levelsStatus() + picked(); if (g_tab && (st != ls || lb != levelsBusy())) { ls = st; lb = levelsBusy(); g_dirty = true; }
        if (g_dirty || rs || !tp.id) { g_dirty = false; upload(tp, tw, th, g_k, panel); }
        glDisable(GL_TEXTURE_2D); glColor4f(0, 0, 0, .55f); glBegin(GL_QUADS); glVertex2f(-1, -1); glVertex2f(1, -1); glVertex2f(1, 1); glVertex2f(-1, 1); glEnd(); glEnable(GL_TEXTURE_2D); glColor4f(1, 1, 1, 1);
        put(tp, g_px, g_py);
    }
    glDisable(GL_BLEND);
}
