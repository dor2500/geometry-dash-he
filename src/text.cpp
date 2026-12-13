// Dictionary lookup, printf-style pattern matching and a small bidi pass.
#include "common.h"
#include <algorithm>
#include <fstream>
#include <mutex>
#include <set>
using std::string; using std::wstring;

struct Pattern { std::vector<string> lit; std::vector<char> kind; wstring he; };
static std::unordered_map<string, wstring> g_dict;
static std::vector<Pattern> g_pat;
static std::unordered_map<string, std::pair<bool, wstring>> g_cache;

wstring fromUtf8(const string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), 0, 0);
    wstring w(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n); return w;
}
string toUtf8(const wstring& w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), 0, 0, 0, 0);
    string s(n, 0); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, 0, 0); return s;
}
static string unesc(const string& s) {
    string r;
    for (size_t i = 0; i < s.size(); i++)
        if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == 'n') { r += '\n'; i++; } else r += s[i];
    return r;
}
// Splits on %s %i %d %.02f ... ; returns false when there is no placeholder.
static bool compile(const string& k, Pattern& p) {
    string cur; bool any = false;
    for (size_t i = 0; i < k.size(); i++) {
        if (k[i] == '%' && i + 1 < k.size()) {
            if (k[i + 1] == '%') { cur += '%'; i++; continue; }
            size_t j = i + 1;
            while (j < k.size() && (isdigit((unsigned char)k[j]) || k[j] == '.')) j++;
            if (j < k.size() && strchr("sidf", k[j])) {
                p.lit.push_back(cur); cur.clear(); p.kind.push_back(k[j] == 's' ? 's' : 'n'); i = j; any = true; continue;
            }
        }
        cur += k[i];
    }
    p.lit.push_back(cur);
    return any;
}
void loadLanguage() {
    std::ifstream f(g_dir + L"lang.tsv", std::ios::binary);
    string line; int n = 0;
    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t t = line.find('\t');
        if (line.empty() || line[0] == '#' && t == string::npos || t == string::npos) continue;
        string k = unesc(line.substr(0, t)); wstring v = fromUtf8(unesc(line.substr(t + 1)));
        if (v.empty()) continue;
        Pattern p; n++;
        if (compile(k, p)) { p.he = v; g_pat.push_back(p); }
        g_dict[k] = v;
    }
    // longest literal text first, so specific patterns win
    auto len = [](const Pattern& p) { size_t n = 0; for (auto& s : p.lit) n += s.size(); return n; };
    std::stable_sort(g_pat.begin(), g_pat.end(), [&](const Pattern& a, const Pattern& b) { return len(a) > len(b); });
    logf("language: %d entries, %d patterns", n, (int)g_pat.size());
}
static bool number(const string& s) {
    if (s.empty()) return false;
    for (char c : s) if (!isdigit((unsigned char)c) && !strchr(".,-+ ", c)) return false;
    return true;
}
static bool match(const Pattern& p, const string& s, std::vector<string>& cap) {
    if (s.compare(0, p.lit[0].size(), p.lit[0])) return false;
    size_t pos = p.lit[0].size(); cap.clear();
    for (size_t i = 0; i < p.kind.size(); i++) {
        const string& nx = p.lit[i + 1]; size_t e;
        if (i + 1 == p.kind.size()) {
            if (s.size() < pos + nx.size() || s.compare(s.size() - nx.size(), nx.size(), nx)) return false;
            e = s.size() - nx.size();
        } else if (nx.empty()) { e = pos; while (e < s.size() && isdigit((unsigned char)s[e])) e++; }
        else { e = s.find(nx, pos); if (e == string::npos) return false; }
        if (e < pos) return false;
        string c = s.substr(pos, e - pos);
        if (c.empty() || (p.kind[i] == 'n' && !number(c))) return false;
        if (p.kind[i] == 's' && c.size() > 400) return false;
        cap.push_back(c); pos = e + nx.size();
    }
    return true;
}
static bool lookup(const string& s, wstring& out, int depth) {
    auto it = g_dict.find(s);
    if (it != g_dict.end()) { out = it->second; return true; }
    if (depth > 3) return false;
    std::vector<string> cap;
    for (auto& p : g_pat) {
        if (!match(p, s, cap)) continue;
        // {1} {2} ... refer to captures, in source order
        wstring r; const wstring& h = p.he;
        for (size_t i = 0; i < h.size(); i++) {
            if (h[i] == L'{' && i + 2 < h.size() && h[i + 2] == L'}' && iswdigit(h[i + 1])) {
                size_t k = h[i + 1] - L'1'; i += 2;
                if (k < cap.size()) { wstring t; r += lookup(cap[k], t, depth + 1) ? t : fromUtf8(cap[k]); }
            } else r += h[i];
        }
        out = r; return true;
    }
    return false;
}
const wstring* translate(const char* z) {
    if (!z || !*z) return nullptr;
    bool alpha = false;
    for (const char* c = z; *c; c++) if (isalpha((unsigned char)*c)) { alpha = true; break; }
    if (!alpha) return nullptr;
    string s(z);
    auto it = g_cache.find(s);
    if (it == g_cache.end()) {
        if (g_cache.size() > 8000) g_cache.clear();
        wstring out; bool ok = lookup(s, out, 0);
        // the game pads some labels with blanks
        if (!ok) {
            size_t a = s.find_first_not_of(" \n"), b = s.find_last_not_of(" \n");
            if (a != string::npos && (a || b + 1 != s.size()) && lookup(s.substr(a, b + 1 - a), out, 0)) {
                out = fromUtf8(s.substr(0, a)) + out + fromUtf8(s.substr(b + 1)); ok = true;
            }
        }
#ifdef GDHE_DEV
        if (!ok) { std::ofstream m(g_dir + L"missing.txt", std::ios::app); string q; for (char c : s) if (c == '\n') q += "\\n"; else q += c; m << q << "\n"; }
#endif
        it = g_cache.emplace(s, std::make_pair(ok, out)).first;
    }
    return it->second.first ? &it->second.second : nullptr;
}

// ---- single byte form used inside the game's own paragraph layout ----
string toBytes(const wstring& w) {
    string r;
    for (wchar_t c : w) {
        if (c >= 0x5D0 && c <= 0x5EA) r += (char)(0xE0 + (c - 0x5D0));
        else if (c == 0x5BE || c == 0x2013 || c == 0x2014) r += '-';
        else if (c == 0x5F3 || c == 0x2019 || c == 0x2018) r += '\'';
        else if (c == 0x5F4 || c == 0x201C || c == 0x201D) r += '"';
        else if (c < 0x80) r += (char)c;
        else r += '?';
    }
    return r;
}
wstring fromBytes(const string& s) {
    wstring r;
    for (unsigned char c : s) r += (c >= 0xE0 && c <= 0xFA) ? (wchar_t)(0x5D0 + c - 0xE0) : (wchar_t)c;
    return r;
}
bool hasHebrewBytes(const char* s) {
    for (; s && *s; s++) { unsigned char c = *s; if (c >= 0xE0 && c <= 0xFA) return true; }
    return false;
}

// ---- bidi: the engine only draws left to right, so lines are stored in visual order ----
static bool isHeb(wchar_t c) { return c >= 0x5D0 && c <= 0x5EA; }
static bool isLtr(wchar_t c) { return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= 0xC0 && c < 0x590); }
static void line(const wstring& s, int a, int b, wstring& out, std::vector<int>* map) {
    int n = b - a; std::vector<char> ltr(n, 0);
    for (int i = 0; i < n; i++) ltr[i] = isLtr(s[a + i]);
    // neutrals between two left-to-right characters join them (12:30, "Dry Out", v2.2)
    for (int i = 0; i < n;) {
        if (ltr[i] || isHeb(s[a + i])) { i++; continue; }
        int j = i; while (j < n && !ltr[j] && !isHeb(s[a + j])) j++;
        if (i > 0 && j < n && ltr[i - 1] && ltr[j]) {
            bool nl = false; for (int k = i; k < j; k++) if (wcschr(L"()[]", s[a + k]) && 0) nl = true;
            if (!nl) for (int k = i; k < j; k++) ltr[k] = 1;
        }
        i = j;
    }
    for (int i = 0; i < n; i++) {       // signs stick to their number: 50%, -5, +10
        wchar_t c = s[a + i];
        if (!ltr[i] && c == '%' && i > 0 && ltr[i - 1]) ltr[i] = 1;
        if (!ltr[i] && (c == '-' || c == '+' || c == '#') && i + 1 < n && iswdigit(s[a + i + 1]) && (i == 0 || s[a + i - 1] == ' ')) ltr[i] = 1;
    }
    std::vector<int> v;
    for (int i = n; i-- > 0;) {
        if (!ltr[i]) { v.push_back(i); continue; }
        int j = i; while (j > 0 && ltr[j - 1]) j--;
        for (int k = j; k <= i; k++) v.push_back(k);
        i = j;
    }
    for (int i : v) {
        wchar_t c = s[a + i];
        if (!ltr[i]) { static const wchar_t m[] = L"()[]{}<>"; if (auto q = wcschr(m, c)) c = m[(q - m) ^ 1]; }
        out += c; if (map) map->push_back(a + i);
    }
}
wstring toVisual(const wstring& s, std::vector<int>* map) {
    wstring r; int a = 0, n = (int)s.size();
    for (int i = 0; i <= n; i++)
        if (i == n || s[i] == '\n') {
            bool h = false; for (int k = a; k < i; k++) h |= isHeb(s[k]);
            if (h) line(s, a, i, r, map);
            else for (int k = a; k < i; k++) { r += s[k]; if (map) map->push_back(k); }
            if (i < n) { r += L'\n'; if (map) map->push_back(i); }
            a = i + 1;
        }
    return r;
}
