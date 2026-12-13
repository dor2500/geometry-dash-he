// Turns a song into a level: find the beats, split the song into phrases by loudness, then lay
// obstacles so that every one of them is cleared by a tap on a beat.
#include "levelgen.h"
#include <algorithm>
#include <cmath>
#include <complex>
#include <random>
using std::vector; using std::string; using std::max; using std::min;

// ------------------------------------------------------------------ song analysis
static void fft(vector<std::complex<float>>& a) {
    size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; i++) { size_t b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1) {
        std::complex<float> w = std::polar(1.f, -6.2831853f / len);
        for (size_t i = 0; i < n; i += len) { std::complex<float> c(1); for (size_t k = 0; k < len / 2; k++) { auto u = a[i + k], v = a[i + k + len / 2] * c; a[i + k] = u + v; a[i + k + len / 2] = u - v; c *= w; } }
    }
}
SongInfo analyseSong(const vector<float>& in, int rate) {
    SongInfo r; const int SR = 22050, W = 1024, H = 256; r.seconds = in.size() / (float)rate; if (r.seconds < 5) return r;
    vector<float> x((size_t)(r.seconds * SR)); double q = rate / (double)SR;
    for (size_t i = 0; i < x.size(); i++) { size_t a = (size_t)(i * q), b = min(in.size(), max(a + 1, (size_t)((i + 1) * q))); float s = 0; for (size_t k = a; k < b; k++) s += in[k]; x[i] = s / max<size_t>(1, b - a); }
    int n = (int)x.size() / H; const float fr = SR / (float)H; vector<float> on(n), en(n), prev(W / 2);
    vector<std::complex<float>> f(W);
    for (int i = 0; i < n; i++) {
        float e = 0; for (int k = 0; k < W; k++) { int p = i * H + k - W / 2; float v = p >= 0 && p < (int)x.size() ? x[p] : 0; e += v * v; f[k] = v * (.5f - .5f * std::cos(6.2831853f * k / W)); }
        fft(f); en[i] = std::sqrt(e / W); float flux = 0;
        for (int k = 1; k < W / 2; k++) { float m = std::log1p(10 * std::abs(f[k])); flux += max(0.f, m - prev[k]) * (k < 12 ? 2.5f : 1.f); prev[k] = m; }
        on[i] = flux;
    }
    // remove the local average, then normalise
    vector<float> o(n); int wd = (int)(fr * .4f); double run = 0; for (int i = 0; i < min(wd, n); i++) run += on[i];
    double sd = 0;
    for (int i = 0; i < n; i++) { if (i + wd < n) run += on[i + wd]; if (i - wd - 1 >= 0) run -= on[i - wd - 1]; o[i] = max(0.f, on[i] - (float)(run / (min(n - 1, i + wd) - max(0, i - wd) + 1))); sd += o[i] * o[i]; }
    sd = std::sqrt(sd / n) + 1e-6; for (auto& v : o) v /= (float)sd;
    // tempo: autocorrelation with a preference for 130 BPM
    float best = -1; int lag = 0; int l0 = (int)(fr * 60 / 185), l1 = (int)(fr * 60 / 70); vector<float> ac(l1 * 2 + 3);
    for (int l = l0 / 2; l < (int)ac.size(); l++) { double s = 0; for (int i = l; i < n; i++) s += o[i] * o[i - l]; ac[l] = (float)(s / max(1, n - l)); }
    for (int l = l0; l <= l1; l++) { float p = std::log2((60 * fr / l) / 130) / .75f, s = (ac[l] + .5f * max({ ac[2 * l - 1], ac[2 * l], ac[2 * l + 1] })) * std::exp(-.5f * p * p); if (s > best) best = s, lag = l; }
    float d = ac[lag - 1] - ac[lag + 1], c = ac[lag - 1] - 2 * ac[lag] + ac[lag + 1], per = lag + (std::fabs(c) > 1e-9f ? std::clamp(.5f * d / c, -.5f, .5f) : 0.f);
    r.bpm = 60 * fr / per;
    // beat tracking by dynamic programming (Ellis 2007)
    vector<float> sm(n), score(n); vector<int> back(n, -1);
    for (int i = 0; i < n; i++) { float s = 0; for (int k = -3; k <= 3; k++) if (i + k >= 0 && i + k < n) s += o[i + k] * std::exp(-.5f * k * k / 1.5f); sm[i] = s; }
    for (int i = 0; i < n; i++) {
        float b = 0; int at = -1;
        for (int p = i - (int)(per * 2); p <= i - (int)(per / 2); p++) if (p >= 0) { float g = std::log((i - p) / per), s = score[p] - 100 * g * g; if (s > b) b = s, at = p; }
        score[i] = sm[i] + b; back[i] = at;
    }
    int e = n - 1; for (int i = max(0, n - (int)(per * 1.5f)); i < n; i++) if (score[i] > score[e]) e = i;
    vector<int> bt; for (int i = e; i >= 0; i = back[i]) bt.push_back(i); std::reverse(bt.begin(), bt.end());
    while (!bt.empty() && bt[0] > per * .8f) bt.insert(bt.begin(), (int)(bt[0] - per));
    vector<float> be, bs;
    for (size_t k = 0; k < bt.size(); k++) { int a = bt[k], b = min(n, (int)(a + per)); float s = 0; for (int i = a; i < b; i++) s += en[i]; be.push_back(s / max(1, b - a)); bs.push_back(sm[a]); }
    auto rank = [](vector<float> v) { vector<float> s = v; std::sort(s.begin(), s.end()); float lo = s[s.size() / 20], hi = s[s.size() * 19 / 20]; for (auto& q : v) q = std::clamp((q - lo) / max(1e-6f, hi - lo), 0.f, 1.f); return v; };
    if (bt.size() < 8) return r;
    r.energy = rank(be); r.strength = rank(bs); for (int b : bt) r.beats.push_back(b / fr);
    return r;
}

// ------------------------------------------------------------------ level
static const float SPEED[] = { 251.16f, 311.58f, 387.42f, 468.f, 576.f }; static const int SPEED_OBJ[] = { 200, 201, 202, 203, 1334 }, SPEED_KEY[] = { 1, 0, 2, 3, 4 };
const float G = 2794, V0 = 603.7f, AIR = .432f;             // cube: gravity, jump speed, time in the air
struct Diff { int speed, spikes; float gap, slack; int shipGap; float pillar; int modes; float ballGap; float dens; };
static const Diff D[] = {
    { 1, 1, .95f, .110f, 7, 1.25f, 2, .95f, .62f }, { 1, 2, .74f, .085f, 6, 1.00f, 3, .80f, .74f }, { 2, 2, .62f, .065f, 6, .80f, 4, .72f, .84f },
    { 2, 3, .54f, .050f, 5, .70f, 4, .66f, .92f }, { 3, 3, .50f, .042f, 5, .62f, 4, .62f, .97f }, { 3, 3, .47f, .034f, 4, .56f, 4, .58f, 1.f } };
struct Pal { int bg, gr, obj, glow; };
static const Pal PAL[] = { { 0x2866FF, 0x1038A8, 0x9FE8FF, 0x35D0FF }, { 0xB42AE0, 0x5A1080, 0xFFC2FA, 0xFF5CE0 }, { 0xFF6A1E, 0x8E2C08, 0xFFE9A8, 0xFFC928 }, { 0x12A86A, 0x06583A, 0xC8FFD8, 0x4CFF9A }, { 0xE02448, 0x700A22, 0xFFC4CC, 0xFF5A6E }, { 0x3A2AA0, 0x140A50, 0xC6C0FF, 0x8A6CFF } };

struct Builder {
    string s; vector<std::pair<float, string>> o; Plan* p; const SongInfo& song; std::mt19937 rng; const Diff& d;
    vector<float> ts, xs, vs;                                // speed changes
    Builder(const SongInfo& sg, int df, unsigned seed, Plan* pl) : p(pl), song(sg), rng(seed), d(D[df]) {}
    float rnd() { return (rng() % 10000) / 10000.f; }
    int seg(float t) const { int i = (int)ts.size() - 1; while (i > 0 && ts[i] > t) i--; return i; }
    float X(float t) const { int i = seg(t); return xs[i] + (t - ts[i]) * vs[i]; }
    float V(float t) const { return vs[seg(t)]; }
    static string n(float v) { char b[32]; if (std::fabs(v - std::round(v)) < .01f) snprintf(b, 32, "%d", (int)std::lround(v)); else snprintf(b, 32, "%.2f", v); return b; }
    void obj(int id, float x, float y, const string& ex = "") { o.push_back({ x, "1," + std::to_string(id) + ",2," + n(x) + ",3," + n(y) + ex + ";" }); }
    void click(float x) { if (p) p->clicks.push_back({ x }); }
    void path(float x, float y) { if (p) p->path.push_back({ x, y }); }
    void color(float x, int ch, int rgb, float dur) { obj(899, x, 645, ",7," + std::to_string(rgb >> 16 & 255) + ",8," + std::to_string(rgb >> 8 & 255) + ",9," + std::to_string(rgb & 255) + ",10," + n(dur) + ",23," + std::to_string(ch) + (ch == 3 ? ",35,0.28,17,1,36,1" : ",35,1,36,1")); }
    void pulse(float x, int ch, int rgb, float out) { obj(1006, x, 615, ",7," + std::to_string(rgb >> 16 & 255) + ",8," + std::to_string(rgb >> 8 & 255) + ",9," + std::to_string(rgb & 255) + ",45,0,46,0.04,47," + n(out) + ",51," + std::to_string(ch) + ",52,0,48,0,36,1"); }
    void spikes(float c, int k, float y, bool down = false) { for (int i = 0; i < k; i++) obj(8, c + (i - (k - 1) / 2.f) * 30, down ? y - 15 : y + 15, down ? ",6,180" : ""); }
    void fill(float a, float b, float y) { int k = (int)((b - a) / 30); if (k < 1) return; float c = (a + b) / 2; for (int i = 0; i < k; i++) obj(8, c + (i - (k - 1) / 2.f) * 30, y + 15); }
    void column(float x, float y0, float y1) { for (float y = y0 + 15; y < y1; y += 30) obj(1, x, y); }
    void floorRun(float a, float b, int h) { if (h <= 0 || b <= a) return; int k = max(1, (int)std::ceil((b - a) / 30 - .05f)); for (int i = 0; i < k; i++) column(a + 15 + i * 30, 0, h * 30.f); }
    int level(float jumpX) { return (int)jumpX; }

    // ---- cube: every tap sits on a beat
    void cube(const vector<float>& bt, const vector<float>& st, float t0, float t1, float beat) {
        int h = 0; float free = t0, runX = 0; size_t i = 0;
        auto closeRun = [&](float x) { floorRun(runX, x, h); };
        auto half = [&] { return beat / 2 >= .2f && beat / 2 <= .34f; };
        for (; i < bt.size(); i++) {
            float t = bt[i]; if (t < free || t + 1.1f > t1) continue;
            if (rnd() > d.dens && st[i] < .8f) continue;
            float v = V(t), x = X(t), s = d.slack * v, r = rnd(), room = t1 - t;
            int k = 1; for (int q = 2; q <= d.spikes; q++) if (v * .344f - (q - 1) * 30 - 36 >= 2 * s) k = q;      // widest row this speed and difficulty allow
            if (h > 0 && (h == 3 || room < 2.2f || r < .22f)) {                     // step off the edge
                closeRun(x); h = 0; free = t + .30f + d.slack + .12f; continue;
            }
            click(x); float y = h * 30.f;
            if (r < .50f) {                                                           // spikes
                spikes(x + .216f * v, k > 1 && rnd() < .35f ? k - 1 : k, y); free = t + AIR + .05f;
            } else if (r < .66f && h < 3 && room > 3) {                               // step up
                float b = x + .2f * v; closeRun(b); if (h == 0 && rnd() < .5f) {} h++; runX = b; free = t + .375f + .07f;
            } else if (r < .80f && h > 0 && room > 3) {                               // gap between platforms
                float e = x + s - 15, b = x + AIR * v + 15 - s; if (b - e < 45) b = e + 45; closeRun(e); fill(e, b, 0); runX = b; free = t + AIR + .09f;
            } else if (r < .92f && d.spikes > 1 && half() && room > 2.2f) {          // jump, then a yellow orb half a beat later
                float q = beat / 2, oy = y + 15 + V0 * q - G / 2 * q * q, t2 = (V0 + std::sqrt(V0 * V0 + 2 * G * (oy - y - 15))) / G;
                obj(36, x + q * v, oy); click(x + q * v); fill(x + .06f * v + 12 + s, x + (q + t2 - .05f) * v - 12 - s * 1.3f, y); free = t + q + t2 + .07f;
            } else if (h == 0 && room > 2.2f) {                                      // jump pad
                if (p) p->clicks.pop_back(); obj(35, x + 12, 3); fill(x + 55, x + .57f * v - 20, 0); free = t + .64f + .06f;
            } else { spikes(x + .216f * v, k, y); free = t + AIR + .05f; }
            free = max(free, t + d.gap - .02f);
        }
        if (h) closeRun(X(t1 - .75f));
    }
    // ---- ship / UFO: pillars on the beat
    void fly(int mode, const vector<float>& bt, float t0, float t1, float ceil) {
        float c = ceil / 2, last = t0 + .55f; int gap = d.shipGap + (mode == 3); path(X(t0), c);
        for (float t : bt) {
            if (t < last + d.pillar || t > t1 - .35f) continue;
            float dt = t - last, reach = min(105.f, 1100 * dt * dt / 5) * (mode == 3 ? .7f : 1.f), lim = gap * 15.f + 15;
            c = std::clamp(c + (rnd() * 2 - 1) * (reach + 20), lim, ceil - lim); c = std::round(c / 15) * 15; float lo = std::round((c - gap * 15) / 30) * 30, hi = lo + gap * 30; c = (lo + hi) / 2;
            float x = X(t); column(x, 0, lo); column(x, hi, ceil); path(x, c); last = t;
        }
        path(X(t1), 60);
    }
    // ---- ball: change sides on the beat
    void ball(const vector<float>& bt, float t0, float t1) {
        bool up = false; float free = t0 + .5f, side = X(t0) + 60; const float T = .5f; vector<float> flips;
        for (float t : bt) if (t >= free && t < t1 - .7f) { flips.push_back(t); free = t + max(d.ballGap, T + .06f); }
        if (flips.size() % 2) flips.pop_back();
        for (size_t i = 0; i < flips.size(); i++) {
            float t = flips[i], x = X(t), v = V(t), s = d.slack * v; click(x);
            float nx = i + 1 < flips.size() ? X(flips[i + 1]) : X(t1 - .3f);
            // the side being left turns deadly right after the tap, until shortly before the ball returns
            float a = x + .07f * v + 22 + s, b = min(a + 30 * (d.spikes + 1.f), nx + .30f * v); int k = max(1, (int)((b - a) / 30));
            for (int q = 0; q < k; q++) obj(8, a + q * 30, up ? 225.f : 15.f, up ? ",6,180" : "");
            up = !up; side = x;
        }
    }
    void portal(int id, float x, float ceil) { for (float y = 45; y < ceil + 20; y += 80) obj(id, x, y); }
};

string generateLevel(const SongInfo& sg, int df, unsigned seed, Plan* plan) {
    df = std::clamp(df, 0, 5); Builder b(sg, df, seed, plan); const Diff& d = D[df]; const int n = (int)sg.beats.size(); if (n < 16) return "";
    float beat = 60 / sg.bpm; int PH = beat < .4f ? 16 : beat > .7f ? 8 : 12; if (PH == 12) PH = 16;
    // phrases of 16 beats
    struct Ph { int a, b; float e; int mode, sp; }; vector<Ph> ph;
    for (int i = 0; i < n; i += PH) { int j = min(n, i + PH); if (n - j < PH / 2) j = n; float e = 0; for (int k = i; k < j; k++) e += sg.energy[k]; ph.push_back({ i, j, e / (j - i), 0, d.speed }); if (j == n) break; }
    int prevFly = 0;
    for (size_t i = 0; i < ph.size(); i++) {
        Ph& q = ph[i]; if (i && i + 1 < ph.size() && ph[i - 1].mode == 0 && (b.rnd() < .85f)) { int m; do m = 1 + b.rng() % (d.modes - 1); while (d.modes > 2 && m == prevFly); q.mode = prevFly = m; }
        if (df >= 2) q.sp = std::clamp(d.speed + (q.e > .72f && df != 3 ? 1 : q.e < .3f ? -1 : 0), 1, 4); else if (df == 1 && q.e > .75f) q.sp = 2;
        if (df == 5 && q.mode == 0) q.sp = min(q.sp, 3);
    }
    const Pal& pal = PAL[(seed ^ seed >> 5) % 6]; auto hex = [](int c, float k) { int r = min(255, (int)((c >> 16 & 255) * k)), g = min(255, (int)((c >> 8 & 255) * k)), l = min(255, (int)((c & 255) * k)); return r << 16 | g << 8 | l; };
    // time -> x, with a speed change at the start of a phrase
    b.ts = { 0 }; b.xs = { 0 }; b.vs = { SPEED[ph[0].sp] };
    for (size_t i = 1; i < ph.size(); i++) if (ph[i].sp != ph[i - 1].sp) { float t = sg.beats[ph[i].a], x = b.X(t); b.ts.push_back(t); b.xs.push_back(x); b.vs.push_back(SPEED[ph[i].sp]); }
    const int OBJ[] = { 12, 13, 47, 111 };
    for (size_t i = 0; i < ph.size(); i++) {
        Ph& q = ph[i]; float t0 = i ? sg.beats[q.a] : 0, t1 = i + 1 < ph.size() ? sg.beats[q.b] : sg.seconds - 1.2f, x0 = b.X(t0); int pm = i ? ph[i - 1].mode : 0; float pc = pm == 0 ? 90.f : pm == 2 ? 240.f : 300.f;
        if (i && q.sp != ph[i - 1].sp) b.portal(SPEED_OBJ[q.sp], x0 + 22, pc);
        if (q.mode != pm) { b.portal(OBJ[q.mode], x0 + 60, pc); if (pm == 2) b.portal(10, x0 + 30, pc); }
        if (plan) plan->modes.push_back({ x0 + 60, q.mode });
        vector<float> bt, st; for (int k = q.a; k < q.b; k++) { bt.push_back(sg.beats[k]); st.push_back(sg.strength[k]); if (df >= 3 && q.mode == 0 && k + 1 < n && beat / 2 > .3f && q.e > .5f) { bt.push_back((sg.beats[k] + sg.beats[k + 1]) / 2); st.push_back(.4f); } }
        float from = i == 0 ? 1.9f : q.mode == 0 && pm ? t0 + .95f : t0 + .25f;
        if (q.mode == 0) b.cube(bt, st, from, t1, beat); else if (q.mode == 2) b.ball(bt, t0 + .25f, t1); else b.fly(q.mode, bt, t0 + .2f, t1, 300);
        // look: each phrase has its own colours, every beat a pulse, the energy drawn as bars in the background
        float k = .45f + .75f * q.e; if (i) { const Pal& pp = q.mode ? PAL[((seed ^ seed >> 5) + 1 + q.mode) % 6] : pal; b.color(x0, 1000, hex(pp.bg, k), .4f); b.color(x0, 1001, hex(pp.gr, k), .4f); b.color(x0, 1004, pp.obj, .4f); b.color(x0, 3, pp.glow, .4f); }
    }
    float end = b.X(sg.seconds - .9f);
    for (int i = 0; i < n; i++) {
        float t = sg.beats[i]; if (t > sg.seconds - 1.f) break; float x = b.X(t), e = sg.energy[i];
        if (i % 4 == 0 || sg.strength[i] > .75f) b.pulse(x, 1000, hex(pal.glow, .55f + .45f * e), .35f);
        b.pulse(x, 3, 0xFFFFFF, .22f);
        for (int h = 0; h < 2; h++) {                        // background bars
            float y = 30 + (h ? (sg.energy[min(n - 1, i + 1)] + e) / 2 : e) * 190 * (.65f + .5f * b.rnd()); float bx = x + h * beat / 2 * b.V(t);
            b.obj(211, bx, y / 2, ",21,3,24,-3,25,-5,121,1,64,1,128,1.1,129," + Builder::n(y / 30));
        }
        if (b.rnd() < .5f) b.obj(211, x + 40, 130 + b.rnd() * 160, ",21,3,24,-3,25,-6,121,1,6,45,32," + Builder::n(.2f + .5f * b.rnd()));
    }
    b.obj(211, end, -300, ",21,3,121,1");                    // the level ends after its last object
    std::stable_sort(b.o.begin(), b.o.end(), [](auto& l, auto& r) { return l.first < r.first; });
    auto ch = [](int id, int c, float op, int blend) { return "1_" + std::to_string(c >> 16 & 255) + "_2_" + std::to_string(c >> 8 & 255) + "_3_" + std::to_string(c & 255) + "_11_255_12_255_13_255_4_-1_6_" + std::to_string(id) + (blend ? "_5_1" : "") + "_7_" + Builder::n(op) + "_15_1_18_0_8_1|"; };
    float k0 = .45f + .75f * ph[0].e;
    string s = "kS38," + ch(1000, hex(pal.bg, k0), 1, 0) + ch(1001, hex(pal.gr, k0), 1, 0) + ch(1009, hex(pal.gr, k0 * .8f), 1, 0) + ch(1002, 0xFFFFFF, 1, 1) + ch(1004, pal.obj, 1, 0) + ch(3, pal.glow, .28f, 1);
    s += ",kA13,0,kA15,0,kA16,0,kA14,,kA6," + std::to_string(1 + seed % 12) + ",kA7," + std::to_string(1 + seed / 7 % 8) + ",kA17,1,kA18,0,kS39,0,kA2,0,kA3,0,kA8,0,kA4," + std::to_string(SPEED_KEY[ph[0].sp]) + ",kA9,0,kA10,0,kA11,0;";
    for (auto& q : b.o) s += q.second;
    if (plan) std::sort(plan->clicks.begin(), plan->clicks.end(), [](auto& l, auto& r) { return l.x < r.x; });
    return s;
}

#ifdef LEVELGEN_TEST                                        // cl /std:c++17 /O2 /EHsc /DLEVELGEN_TEST levelgen.cpp ; ffmpeg ... -f f32le -ac 1 -ar 44100
#include <cstdio>
int main(int c, char** v) {
    for (int a = 1; a < c; a++) {
        FILE* f = fopen(v[a], "rb"); fseek(f, 0, SEEK_END); long n = ftell(f) / 4; rewind(f); vector<float> x(n); fread(x.data(), 4, n, f); fclose(f);
        SongInfo s = analyseSong(x, 44100); printf("%s: %.2f bpm, %.1f s, %d beats, first %.3f\n", v[a], s.bpm, s.seconds, (int)s.beats.size(), s.beats.empty() ? 0 : s.beats[0]);
        for (int d = 0; d < 6; d++) { Plan p; string l = generateLevel(s, d, 7 + d, &p); printf("  diff %d: %d objects, %d KB, %d clicks, modes", d, (int)std::count(l.begin(), l.end(), ';'), (int)l.size() / 1024, (int)p.clicks.size()); for (auto& m : p.modes) printf(" %d", m.mode); puts(""); }
    }
}
#endif
