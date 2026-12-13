// Text: CCLabelBMFont (every label in the game) and TextArea (wrapped paragraphs).
#include "common.h"
#include <fstream>
#include <regex>
#include <cmath>
using std::string; using std::wstring;

static void (__thiscall* oSetStr)(void*, const char*, bool);
static void (__thiscall* oSetU16)(void*, wchar_t*, bool);
static void (__thiscall* pSetFnt)(void*, const char*);
static const char* (__thiscall* pGetFnt)(void*);
static bool (__thiscall* pBatched)(void*);
static void* (__thiscall* pChild)(void*, int);
static void (__thiscall* pSetTag)(void*, int);

static const wstring* g_pending;
static bool g_para;              // inside TextArea::setString with a Hebrew text

static bool starts(const char* a, const char* b) { return !strncmp(a, b, strlen(b)); }
static void useHebrewFont(void* self) {
    const char* f = pGetFnt(self);
    if (!f || starts(f, "gdhe/")) return;
    pSetFnt(self, starts(f, "goldFont") ? "gdhe/goldFont.fnt" : starts(f, "chatFont") ? "gdhe/chatFont.fnt" : "gdhe/bigFont.fnt");
}
static void __fastcall hSetU16(void* self, int, wchar_t* s, bool b) {
    if (g_pending) { const wstring* p = g_pending; g_pending = nullptr; oSetU16(self, (wchar_t*)p->c_str(), b); return; }
    oSetU16(self, s, b);
}
// Colour tags and the typewriter effect find letters by tag = position in the text. The engine numbers
// them left to right, so after every layout pass of a paragraph line they are renumbered in reading order.
static void* g_lineOwner; static std::vector<int> g_lineMap;
static void (__thiscall* oChars)(void*);
static void __fastcall hChars(void* self, int) {
    oChars(self);
    if (!g_para || self != g_lineOwner) return;
    std::vector<void*> ch(g_lineMap.size());
    for (size_t i = 0; i < ch.size(); i++) ch[i] = pChild(self, (int)i);
    for (size_t i = 0; i < ch.size(); i++) if (ch[i]) pSetTag(ch[i], g_lineMap[i]);
}
static void __fastcall hSetStr(void* self, int, const char* s, bool b) {
    if (!g_set.hebrew || !s || !*s || pBatched(self)) { oSetStr(self, s, b); return; }
    wstring logical; bool have = false;
    if (hasHebrewBytes(s)) { logical = fromBytes(s); have = true; }
    else if (const wstring* t = translate(s)) { logical = *t; have = true; }
    if (!have) { oSetStr(self, s, b); return; }
    std::vector<int> map; wstring vis = toVisual(logical, &map);
    useHebrewFont(self);
    if (g_para) { g_lineOwner = self; g_lineMap = map; }
    g_pending = &vis;
    oSetStr(self, s, b);          // keeps the English text for getString(); the glyphs come from `vis`
    g_pending = nullptr;
}

// ---------------- TextArea (2.200 only, addresses checked at install) ----------------
struct GdStr { union { char buf[16]; char* ptr; }; unsigned size, cap; };
static void (__thiscall* oTextArea)(void*, GdStr);
static void* (__cdecl* crtNew)(size_t);
static void (__cdecl* crtDel)(void*);
static const char* g_font = "";
static void* oFontCfg; static void* oSplit;

struct Adv { int orig[300]; int heb[300]; bool ok; };
static std::unordered_map<string, Adv> g_adv;
static wstring g_res;
static void readFnt(const wstring& file, int* t, bool hebrew) {
    std::ifstream f(file); string l;
    while (std::getline(f, l)) {
        int id, adv; const char* a = strstr(l.c_str(), "xadvance=");
        if (sscanf_s(l.c_str(), "char id=%d", &id) != 1 || !a || sscanf_s(a, "xadvance=%d", &adv) != 1) continue;
        if (id < 128) t[id] = adv;
        else if (hebrew && id >= 0x5D0 && id <= 0x5EA) t[0xE0 + id - 0x5D0] = adv;
    }
}
static Adv& advances(const string& font) {
    auto it = g_adv.find(font); if (it != g_adv.end()) return it->second;
    Adv& a = g_adv[font]; memset(&a, 0, sizeof a);
    string base = font.substr(0, font.find(".fnt"));
    string he = starts(font.c_str(), "goldFont") ? "goldFont" : starts(font.c_str(), "chatFont") ? "chatFont" : "bigFont";
    readFnt(g_res + fromUtf8(base) + L"-uhd.fnt", a.orig, false);
    readFnt(g_res + L"gdhe\\" + fromUtf8(he) + L"-uhd.fnt", a.heb, true);
    a.ok = a.orig['a'] && a.heb[0xE0];
    return a;
}
extern "C" void __cdecl fixWidths(char* self) {
    if (!g_para) return;
    int* t = (int*)(self + 0x1fc);
    if (t[298] == (t['a'] ^ 0x47444845)) return;      // done already; the upper half starts out uninitialised
    Adv& a = advances(g_font); if (!a.ok) return;
    double r = 0; int n = 0;
    for (int c = 33; c < 127; c++) if (t[c] > 0 && a.orig[c] > 0) { r += (double)t[c] / a.orig[c]; n++; }
    if (!n) return; r /= n;
    for (int c = 32; c < 300; c++) if (a.heb[c]) t[c] = (int)std::lround(a.heb[c] * r); else if (c > 126) t[c] = 0;
    t[298] = t['a'] ^ 0x47444845;
}
__declspec(naked) static void hFontCfg() {
    __asm { mov eax, [esp + 4]
            mov g_font, eax
            jmp dword ptr [oFontCfg] }
}
__declspec(naked) static void hSplit() {
    __asm { pushad
            sub esp, 64
            movdqu [esp], xmm0
            movdqu [esp + 16], xmm1
            movdqu [esp + 32], xmm2
            movdqu [esp + 48], xmm3
            push ecx
            call fixWidths
            add esp, 4
            movdqu xmm0, [esp]
            movdqu xmm1, [esp + 16]
            movdqu xmm2, [esp + 32]
            movdqu xmm3, [esp + 48]
            add esp, 64
            popad
            jmp dword ptr [oSplit] }
}
static void __fastcall hTextArea(void* self, int, GdStr s) {
    const char* z = s.cap >= 16 ? s.ptr : s.buf;
    const wstring* t = g_set.hebrew ? translate(z) : nullptr;
    if (!t) { bool k = g_para; g_para = false; oTextArea(self, s); g_para = k; return; }
    string b = toBytes(*t);
    if (s.cap >= 16) crtDel(s.ptr);
    s.cap = s.size = 0;
    unsigned cap = (unsigned)b.size() | 15;
    if (b.size() < 16) { memcpy(s.buf, b.c_str(), b.size() + 1); s.cap = 15; }
    else { s.ptr = (char*)crtNew(cap + 1); memcpy(s.ptr, b.c_str(), b.size() + 1); s.cap = cap; }
    s.size = (unsigned)b.size();
    g_para = true; oTextArea(self, s); g_para = false;      // the callee owns `s`
}
static bool patch(unsigned char* p, std::initializer_list<int> was, std::initializer_list<int> now) {
    int i = 0; for (int b : was) if (p[i++] != b) return false;
    DWORD o; VirtualProtect(p, now.size(), PAGE_EXECUTE_READWRITE, &o);
    i = 0; for (int b : now) p[i++] = (unsigned char)b;
    VirtualProtect(p, now.size(), o, &o); return true;
}
void installTextHooks(HMODULE c, HMODULE exe, bool known) {
    pSetFnt = sym<decltype(pSetFnt)>(c, "?setFntFile@CCLabelBMFont@cocos2d@@QAEXPBD@Z");
    pGetFnt = sym<decltype(pGetFnt)>(c, "?getFntFile@CCLabelBMFont@cocos2d@@QAEPBDXZ");
    pBatched = sym<decltype(pBatched)>(c, "?getIsBatched@CCLabelBMFont@cocos2d@@QBE_NXZ");
    pChild = sym<decltype(pChild)>(c, "?getChildByTag@CCNode@cocos2d@@UAEPAV12@H@Z");
    pSetTag = sym<decltype(pSetTag)>(c, "?setTag@CCObject@cocos2d@@UAEXH@Z");
    hook(GetProcAddress(c, "?createFontChars@CCLabelBMFont@cocos2d@@QAEXXZ"), hChars, (void**)&oChars);
    hook(GetProcAddress(c, "?setString@CCLabelBMFont@cocos2d@@UAEXPBD_N@Z"), hSetStr, (void**)&oSetStr);
    hook(GetProcAddress(c, "?setString@CCLabelBMFont@cocos2d@@MAEXPAG_N@Z"), hSetU16, (void**)&oSetU16);
    if (!known) { logf("unknown game build: wrapped paragraphs stay in English"); return; }
    HMODULE crt = GetModuleHandleW(L"MSVCR120.dll");
    crtNew = sym<decltype(crtNew)>(crt, "??2@YAPAXI@Z"); crtDel = sym<decltype(crtDel)>(crt, "??3@YAXPAX@Z");
    g_res = g_dir + L"..\\Resources\\";
    unsigned char* b = (unsigned char*)exe;
    // the line splitter reads letters as signed chars; Hebrew needs the upper half of the table
    if (!patch(b + 0x497fd, { 0x0F, 0xBE }, { 0x0F, 0xB6 }) || !patch(b + 0x498df, { 0x0F, 0xBE }, { 0x0F, 0xB6 })) { logf("paragraph patch mismatch"); return; }
    hook(b + 0x1c970, hFontCfg, &oFontCfg);
    hook(b + 0x496f0, hSplit, &oSplit);
    hook(b + 0x521c0, hTextArea, (void**)&oTextArea);
}
