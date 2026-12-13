#define UNICODE
#define _UNICODE
#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <tlhelp32.h>
#include <compressapi.h>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

constexpr int IDC_PATH_EDIT = 101;
constexpr int IDC_BROWSE_BTN = 102;
constexpr int IDC_STATUS_LBL = 103;
constexpr int IDC_INSTALL_BTN = 104;
constexpr int IDC_UNINSTALL_BTN = 105;
constexpr int IDC_LAUNCH_BTN = 106;
constexpr int IDC_CLOSE_BTN = 107;
constexpr int IDC_PROGRESS = 108;
constexpr int IDC_CHK_SHORTCUT = 109;
constexpr int IDC_CHK_LAUNCH = 110;

constexpr UINT WM_INSTALL_PROGRESS = WM_APP + 1;
constexpr UINT WM_INSTALL_DONE = WM_APP + 2;

HWND g_hwnd = nullptr;
HWND g_edit = nullptr;
HWND g_browseBtn = nullptr;
HWND g_status = nullptr;
HWND g_installBtn = nullptr;
HWND g_uninstallBtn = nullptr;
HWND g_launchBtn = nullptr;
HWND g_closeBtn = nullptr;
HWND g_progress = nullptr;
HWND g_chkShortcut = nullptr;
HWND g_chkLaunch = nullptr;
HFONT g_titleFont = nullptr;
HFONT g_bodyFont = nullptr;
HFONT g_boldFont = nullptr;
bool g_installing = false;

struct InstallResult {
    bool ok = false;
    std::wstring err;
    fs::path dir;
};

bool isGameDir(const fs::path& dir) {
    std::error_code ec;
    return !dir.empty() && fs::is_regular_file(dir / L"GeometryDash.exe", ec);
}

bool isModInstalled(const fs::path& dir) {
    std::error_code ec;
    return !dir.empty() && fs::is_directory(dir / L"gdhe", ec);
}

bool hasGeodeConflict(const fs::path& dir) {
    std::error_code ec;
    return !dir.empty() && fs::is_regular_file(dir / L"XINPUT9_1_0.dll", ec) && !isModInstalled(dir);
}

bool isGameRunning() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    bool running = false;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, L"GeometryDash.exe") == 0) {
                running = true;
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return running;
}

std::wstring defaultFullInstallDir() {
    wchar_t localApp[MAX_PATH]{};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, localApp))) {
        return (fs::path(localApp) / L"Programs" / L"Geometry Dash").wstring();
    }
    return L"C:\\Games\\Geometry Dash";
}

std::wstring readSteamPath() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", 0, KEY_READ, &key) != ERROR_SUCCESS) {
        return {};
    }
    wchar_t buf[MAX_PATH]{};
    DWORD sz = sizeof(buf);
    DWORD type = 0;
    LONG rc = RegQueryValueExW(key, L"SteamPath", nullptr, &type, reinterpret_cast<LPBYTE>(buf), &sz);
    RegCloseKey(key);
    if (rc == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ)) {
        return buf;
    }
    return {};
}

std::wstring detectGameDir() {
#ifdef GDHE_FULL_INSTALL
    return defaultFullInstallDir();
#else
    wchar_t exeBuf[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exeBuf, MAX_PATH);
    fs::path exeDir = fs::path(exeBuf).parent_path();

    std::vector<fs::path> candidates = {
        exeDir,
        exeDir / L"Geometry Dash",
        exeDir.parent_path() / L"Geometry Dash",
    };

    std::wstring steam = readSteamPath();
    if (!steam.empty()) {
        candidates.push_back(fs::path(steam) / L"steamapps" / L"common" / L"Geometry Dash");
    }

    candidates.push_back(L"C:\\Program Files (x86)\\Steam\\steamapps\\common\\Geometry Dash");
    candidates.push_back(L"C:\\Program Files\\Steam\\steamapps\\common\\Geometry Dash");
    candidates.push_back(L"D:\\SteamLibrary\\steamapps\\common\\Geometry Dash");
    candidates.push_back(L"E:\\SteamLibrary\\steamapps\\common\\Geometry Dash");

    for (const auto& c : candidates) {
        if (isGameDir(c)) return c.wstring();
    }
    return {};
#endif
}

bool createDesktopShortcut(const fs::path& exePath) {
    wchar_t desktop[MAX_PATH]{};
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_DESKTOPDIRECTORY, nullptr, 0, desktop))) return false;
    fs::path lnkPath = fs::path(desktop) / L"Geometry Dash בעברית.lnk";

    IShellLinkW* link = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link)))) return false;
    link->SetPath(exePath.c_str());
    link->SetWorkingDirectory(exePath.parent_path().c_str());
    link->SetDescription(L"Geometry Dash 2.2 בעברית");

    IPersistFile* pf = nullptr;
    bool ok = false;
    if (SUCCEEDED(link->QueryInterface(IID_PPV_ARGS(&pf)))) {
        ok = SUCCEEDED(pf->Save(lnkPath.c_str(), TRUE));
        pf->Release();
    }
    link->Release();
    return ok;
}

bool decompressPayload(std::vector<uint8_t>& rawOut, std::wstring& err) {
    HRSRC res = FindResourceW(nullptr, MAKEINTRESOURCEW(101), RT_RCDATA);
    if (!res) {
        err = L"לא נמצאו קובצי ההתקנה בתוך הקובץ.";
        return false;
    }
    HGLOBAL loaded = LoadResource(nullptr, res);
    if (!loaded) {
        err = L"שגיאה בטעינת משאב ההתקנה.";
        return false;
    }
    DWORD resSize = SizeofResource(nullptr, res);
    const uint8_t* ptr = static_cast<const uint8_t*>(LockResource(loaded));
    if (!ptr || resSize < 20) {
        err = L"חבילת ההתקנה פגומה.";
        return false;
    }

    uint32_t magic = 0;
    uint64_t rawLen = 0;
    uint64_t cmpLen = 0;
    std::memcpy(&magic, ptr, 4);
    std::memcpy(&rawLen, ptr + 4, 8);
    std::memcpy(&cmpLen, ptr + 12, 8);
    if (magic != 0x45484447 || 20 + cmpLen > resSize) {
        err = L"פורמט חבילת ההתקנה אינו תקין.";
        return false;
    }

    DECOMPRESSOR_HANDLE decomp = nullptr;
    if (!CreateDecompressor(COMPRESS_ALGORITHM_XPRESS_HUFF, nullptr, &decomp)) {
        err = L"שגיאה באתחול מנוע הפריסה של Windows.";
        return false;
    }

    rawOut.resize(static_cast<size_t>(rawLen));
    SIZE_T outSize = 0;
    BOOL ok = Decompress(decomp, ptr + 20, static_cast<SIZE_T>(cmpLen), rawOut.data(), rawOut.size(), &outSize);
    CloseDecompressor(decomp);
    if (!ok || outSize != rawLen) {
        err = L"פריסת הקבצים נכשלה.";
        return false;
    }
    return true;
}

bool extractPayload(const fs::path& targetDir, std::wstring& err, HWND notifyHwnd = nullptr) {
#ifndef GDHE_FULL_INSTALL
    if (!isGameDir(targetDir)) {
        err = L"הקובץ GeometryDash.exe לא נמצא בתיקייה שנבחרה.";
        return false;
    }
    if (hasGeodeConflict(targetDir)) {
        err = L"נמצא XINPUT9_1_0.dll קיים (כנראה Geode). יש להסיר את Geode לפני ההתקנה.";
        return false;
    }
#endif
    if (isGameRunning()) {
        err = L"Geometry Dash פתוח כרגע. יש לסגור את המשחק ולנסות שוב.";
        return false;
    }

    std::error_code ec;
    fs::create_directories(targetDir, ec);
    if (ec) {
        err = L"לא ניתן ליצור את תיקיית היעד:\n" + targetDir.wstring();
        return false;
    }

    std::vector<uint8_t> raw;
    if (!decompressPayload(raw, err)) return false;

    if (raw.size() < 4) {
        err = L"ארכיון ההתקנה ריק.";
        return false;
    }
    size_t pos = 0;
    uint32_t count = 0;
    std::memcpy(&count, raw.data() + pos, 4);
    pos += 4;

    uint32_t lastStep = 0;
    for (uint32_t i = 0; i < count; ++i) {
        if (pos + 4 > raw.size()) { err = L"ארכיון פגום."; return false; }
        uint32_t pathLen = 0;
        std::memcpy(&pathLen, raw.data() + pos, 4);
        pos += 4;

        size_t pathBytes = static_cast<size_t>(pathLen) * sizeof(wchar_t);
        if (pos + pathBytes + 4 > raw.size()) { err = L"ארכיון פגום."; return false; }
        std::wstring rel(reinterpret_cast<const wchar_t*>(raw.data() + pos), pathLen);
        pos += pathBytes;

        uint32_t dataLen = 0;
        std::memcpy(&dataLen, raw.data() + pos, 4);
        pos += 4;

        if (pos + dataLen > raw.size()) { err = L"ארכיון פגום."; return false; }
        const uint8_t* data = raw.data() + pos;
        pos += dataLen;

        fs::path dest = targetDir / rel;
        fs::create_directories(dest.parent_path(), ec);

        HANDLE h = CreateFileW(dest.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) {
            err = L"לא ניתן לכתוב את הקובץ:\n" + dest.wstring() + L"\nודאו שהמשחק סגור ושיש הרשאות כתיבה לתיקייה.";
            return false;
        }
        DWORD written = 0;
        if (dataLen > 0 && (!WriteFile(h, data, dataLen, &written, nullptr) || written != dataLen)) {
            CloseHandle(h);
            err = L"שגיאה בכתיבת הקובץ:\n" + dest.wstring();
            return false;
        }
        CloseHandle(h);

        if (notifyHwnd && count > 0) {
            uint32_t pct = ((i + 1) * 100) / count;
            if (pct != lastStep) {
                lastStep = pct;
                PostMessageW(notifyHwnd, WM_INSTALL_PROGRESS, pct, 0);
            }
        }
    }
    return true;
}

bool uninstallMod(const fs::path& gameDir, std::wstring& err) {
    if (!isGameDir(gameDir)) {
        err = L"הקובץ GeometryDash.exe לא נמצא בתיקייה שנבחרה.";
        return false;
    }
    if (!isModInstalled(gameDir)) {
        err = L"המוד אינו מותקן בתיקייה זו.";
        return false;
    }
    if (isGameRunning()) {
        err = L"Geometry Dash פתוח כרגע. יש לסגור את המשחק ולנסות שוב.";
        return false;
    }

    std::error_code ec;
    fs::remove(gameDir / L"XINPUT9_1_0.dll", ec);
    if (ec) {
        err = L"לא ניתן למחוק את XINPUT9_1_0.dll. ודאו שהמשחק סגור.";
        return false;
    }
    fs::remove_all(gameDir / L"gdhe", ec);
    fs::remove_all(gameDir / L"Resources" / L"gdhe", ec);
    return true;
}

std::wstring getEditPath() {
    int len = GetWindowTextLengthW(g_edit);
    std::wstring s(len, L'\0');
    if (len > 0) {
        GetWindowTextW(g_edit, &s[0], len + 1);
    }
    while (!s.empty() && (s.back() == L' ' || s.back() == L'\\' || s.back() == L'/')) {
        if (s.size() == 3 && s[1] == L':') break;
        s.pop_back();
    }
    return s;
}

void refreshStatus() {
    if (g_installing) return;
    fs::path dir = getEditPath();

#ifdef GDHE_FULL_INSTALL
    if (dir.empty()) {
        SetWindowTextW(g_status, L"בחרו תיקייה להתקנת המשחק.");
        EnableWindow(g_installBtn, FALSE);
        return;
    }
    SetWindowTextW(g_status, isGameDir(dir) ? L"המשחק כבר קיים בתיקייה זו — לחיצה על 'התקן' תעדכן את כל הקבצים." : L"מוכן להתקנה. לחצו על 'התקן' כדי לפרוס את המשחק והמוד בעברית.");
    EnableWindow(g_installBtn, TRUE);
#else
    if (dir.empty()) {
        SetWindowTextW(g_status, L"בחרו את התיקייה שבה נמצא GeometryDash.exe.");
        EnableWindow(g_installBtn, FALSE);
        EnableWindow(g_uninstallBtn, FALSE);
        EnableWindow(g_launchBtn, FALSE);
        return;
    }
    if (!isGameDir(dir)) {
        SetWindowTextW(g_status, L"לא נמצא GeometryDash.exe בתיקייה זו.");
        EnableWindow(g_installBtn, FALSE);
        EnableWindow(g_uninstallBtn, FALSE);
        EnableWindow(g_launchBtn, FALSE);
        return;
    }
    EnableWindow(g_launchBtn, TRUE);
    if (hasGeodeConflict(dir)) {
        SetWindowTextW(g_status, L"התנגשות: נמצא XINPUT9_1_0.dll (Geode). יש להסירו לפני ההתקנה.");
        EnableWindow(g_installBtn, FALSE);
        EnableWindow(g_uninstallBtn, FALSE);
        return;
    }
    if (isModInstalled(dir)) {
        SetWindowTextW(g_status, L"המשחק זוהה והמוד מותקן. ניתן לעדכן או להסיר.");
        SetWindowTextW(g_installBtn, L"עדכן מוד");
        EnableWindow(g_installBtn, TRUE);
        EnableWindow(g_uninstallBtn, TRUE);
    } else {
        SetWindowTextW(g_status, L"המשחק זוהה (גרסה 2.200). מוכן להתקנת המוד בעברית.");
        SetWindowTextW(g_installBtn, L"התקן מוד");
        EnableWindow(g_installBtn, TRUE);
        EnableWindow(g_uninstallBtn, FALSE);
    }
#endif
}

std::wstring browseForFolder(HWND owner, const std::wstring& initial) {
    std::wstring result;
    IFileOpenDialog* dlg = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&dlg)))) {
        DWORD opts = 0;
        dlg->GetOptions(&opts);
        dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
        dlg->SetTitle(L"בחירת תיקיית התקנה");

        if (!initial.empty()) {
            IShellItem* initItem = nullptr;
            if (SUCCEEDED(SHCreateItemFromParsingName(initial.c_str(), nullptr, IID_PPV_ARGS(&initItem)))) {
                dlg->SetFolder(initItem);
                initItem->Release();
            }
        }
        if (SUCCEEDED(dlg->Show(owner))) {
            IShellItem* item = nullptr;
            if (SUCCEEDED(dlg->GetResult(&item))) {
                PWSTR path = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
                    result = path;
                    CoTaskMemFree(path);
                }
                item->Release();
            }
        }
        dlg->Release();
    }
    return result;
}

void setCtrlFont(HWND ctrl, HFONT font) {
    SendMessageW(ctrl, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
}

DWORD WINAPI installWorker(LPVOID param) {
    auto* res = static_cast<InstallResult*>(param);
    res->ok = extractPayload(res->dir, res->err, g_hwnd);
    PostMessageW(g_hwnd, WM_INSTALL_DONE, 0, reinterpret_cast<LPARAM>(res));
    return 0;
}

void setUiBusy(bool busy) {
    g_installing = busy;
    EnableWindow(g_edit, !busy);
    EnableWindow(g_browseBtn, !busy);
    EnableWindow(g_installBtn, !busy);
    if (g_uninstallBtn) EnableWindow(g_uninstallBtn, !busy);
    if (g_launchBtn) EnableWindow(g_launchBtn, !busy);
    EnableWindow(g_closeBtn, !busy);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        g_titleFont = CreateFontW(-22, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        g_bodyFont = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                 OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        g_boldFont = CreateFontW(-14, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                 OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");

#ifdef GDHE_FULL_INSTALL
        HWND title = CreateWindowW(L"STATIC", L"התקנת Geometry Dash בעברית",
                                   WS_CHILD | WS_VISIBLE, 20, 16, 500, 30, hwnd, nullptr, nullptr, nullptr);
        HWND desc = CreateWindowW(L"STATIC",
                                  L"התקנה מלאה של Geometry Dash 2.200 כולל המוד בעברית, מצב 8bit,\n"
                                  L"קריין בעברית, בחירת FPS, רינדור 4K, 5 שלבים חדשים ושלב השבוע.",
                                  WS_CHILD | WS_VISIBLE, 20, 52, 500, 38, hwnd, nullptr, nullptr, nullptr);
        HWND pathLbl = CreateWindowW(L"STATIC", L"תיקיית התקנה:",
                                     WS_CHILD | WS_VISIBLE, 20, 102, 500, 20, hwnd, nullptr, nullptr, nullptr);
#else
        HWND title = CreateWindowW(L"STATIC", L"Geometry Dash בעברית — התקנת המוד",
                                   WS_CHILD | WS_VISIBLE, 20, 16, 500, 30, hwnd, nullptr, nullptr, nullptr);
        HWND desc = CreateWindowW(L"STATIC",
                                  L"תרגום לעברית (RTL), מצב 8bit, בחירת FPS, רינדור 4K, קריין בעברית,\n"
                                  L"5 שלבים חדשים ושלב השבוע מכל שיר. מתאים לגרסה 2.200 ל-Windows.",
                                  WS_CHILD | WS_VISIBLE, 20, 52, 500, 38, hwnd, nullptr, nullptr, nullptr);
        HWND pathLbl = CreateWindowW(L"STATIC", L"תיקיית המשחק (איפה שנמצא GeometryDash.exe):",
                                     WS_CHILD | WS_VISIBLE, 20, 102, 500, 20, hwnd, nullptr, nullptr, nullptr);
#endif
        setCtrlFont(title, g_titleFont);
        setCtrlFont(desc, g_bodyFont);
        setCtrlFont(pathLbl, g_boldFont);

        g_edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                 WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | ES_LEFT,
                                 106, 126, 414, 26, hwnd, reinterpret_cast<HMENU>(IDC_PATH_EDIT), nullptr, nullptr);
        setCtrlFont(g_edit, g_bodyFont);

        g_browseBtn = CreateWindowW(L"BUTTON", L"עיון...",
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                    20, 125, 78, 28, hwnd, reinterpret_cast<HMENU>(IDC_BROWSE_BTN), nullptr, nullptr);
        setCtrlFont(g_browseBtn, g_bodyFont);

        g_status = CreateWindowW(L"STATIC", L"",
                                 WS_CHILD | WS_VISIBLE, 20, 164, 500, 24, hwnd, reinterpret_cast<HMENU>(IDC_STATUS_LBL), nullptr, nullptr);
        setCtrlFont(g_status, g_boldFont);

        g_progress = CreateWindowW(PROGRESS_CLASSW, nullptr,
                                   WS_CHILD | WS_VISIBLE | PBS_SMOOTH,
                                   20, 194, 500, 16, hwnd, reinterpret_cast<HMENU>(IDC_PROGRESS), nullptr, nullptr);
        SendMessageW(g_progress, PBM_SETRANGE32, 0, 100);

#ifdef GDHE_FULL_INSTALL
        g_chkShortcut = CreateWindowW(L"BUTTON", L"צור קיצור דרך בשולחן העבודה",
                                      WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                                      20, 220, 240, 22, hwnd, reinterpret_cast<HMENU>(IDC_CHK_SHORTCUT), nullptr, nullptr);
        setCtrlFont(g_chkShortcut, g_bodyFont);
        SendMessageW(g_chkShortcut, BM_SETCHECK, BST_CHECKED, 0);

        g_chkLaunch = CreateWindowW(L"BUTTON", L"הפעל את המשחק בסיום ההתקנה",
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                                    270, 220, 250, 22, hwnd, reinterpret_cast<HMENU>(IDC_CHK_LAUNCH), nullptr, nullptr);
        setCtrlFont(g_chkLaunch, g_bodyFont);
        SendMessageW(g_chkLaunch, BM_SETCHECK, BST_CHECKED, 0);

        g_installBtn = CreateWindowW(L"BUTTON", L"התקן",
                                     WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                                     20, 254, 140, 36, hwnd, reinterpret_cast<HMENU>(IDC_INSTALL_BTN), nullptr, nullptr);
        setCtrlFont(g_installBtn, g_boldFont);

        g_closeBtn = CreateWindowW(L"BUTTON", L"סגור",
                                   WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                   430, 254, 90, 36, hwnd, reinterpret_cast<HMENU>(IDC_CLOSE_BTN), nullptr, nullptr);
        setCtrlFont(g_closeBtn, g_bodyFont);
#else
        g_installBtn = CreateWindowW(L"BUTTON", L"התקן מוד",
                                     WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                                     20, 224, 120, 34, hwnd, reinterpret_cast<HMENU>(IDC_INSTALL_BTN), nullptr, nullptr);
        setCtrlFont(g_installBtn, g_boldFont);

        g_uninstallBtn = CreateWindowW(L"BUTTON", L"הסר מוד",
                                       WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                       148, 224, 100, 34, hwnd, reinterpret_cast<HMENU>(IDC_UNINSTALL_BTN), nullptr, nullptr);
        setCtrlFont(g_uninstallBtn, g_bodyFont);

        g_launchBtn = CreateWindowW(L"BUTTON", L"הפעל משחק",
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                    256, 224, 110, 34, hwnd, reinterpret_cast<HMENU>(IDC_LAUNCH_BTN), nullptr, nullptr);
        setCtrlFont(g_launchBtn, g_bodyFont);

        g_closeBtn = CreateWindowW(L"BUTTON", L"סגור",
                                   WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                   440, 224, 80, 34, hwnd, reinterpret_cast<HMENU>(IDC_CLOSE_BTN), nullptr, nullptr);
        setCtrlFont(g_closeBtn, g_bodyFont);
#endif

        std::wstring detected = detectGameDir();
        if (!detected.empty()) SetWindowTextW(g_edit, detected.c_str());
        refreshStatus();
        return 0;
    }
    case WM_INSTALL_PROGRESS: {
        SendMessageW(g_progress, PBM_SETPOS, wParam, 0);
        return 0;
    }
    case WM_INSTALL_DONE: {
        auto* res = reinterpret_cast<InstallResult*>(lParam);
        setUiBusy(false);
        if (res->ok) {
            SendMessageW(g_progress, PBM_SETPOS, 100, 0);
            refreshStatus();
#ifdef GDHE_FULL_INSTALL
            if (SendMessageW(g_chkShortcut, BM_GETCHECK, 0, 0) == BST_CHECKED) {
                createDesktopShortcut(res->dir / L"GeometryDash.exe");
            }
            bool launch = (SendMessageW(g_chkLaunch, BM_GETCHECK, 0, 0) == BST_CHECKED);
            MessageBoxW(hwnd, L"ההתקנה הושלמה בהצלחה!\n\nקיצורים במשחק:\nF10 — הגדרות ושלב השבוע\nF8 — מצב 8bit",
                        L"Geometry Dash בעברית", MB_OK | MB_ICONINFORMATION | MB_RTLREADING | MB_RIGHT);
            if (launch) {
                fs::path exe = res->dir / L"GeometryDash.exe";
                ShellExecuteW(hwnd, L"open", exe.c_str(), nullptr, res->dir.c_str(), SW_SHOWNORMAL);
            }
            DestroyWindow(hwnd);
#else
            MessageBoxW(hwnd, L"המוד הותקן בהצלחה!\nאפשר להפעיל את המשחק.\n\nקיצורים במשחק:\nF10 — הגדרות ושלב השבוע\nF8 — מצב 8bit",
                        L"ההתקנה הושלמה", MB_OK | MB_ICONINFORMATION | MB_RTLREADING | MB_RIGHT);
#endif
        } else {
            refreshStatus();
            MessageBoxW(hwnd, res->err.c_str(), L"שגיאה בהתקנה", MB_OK | MB_ICONERROR | MB_RTLREADING | MB_RIGHT);
        }
        delete res;
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        int code = HIWORD(wParam);
        if (id == IDC_PATH_EDIT && code == EN_CHANGE) {
            refreshStatus();
            return 0;
        }
        if (id == IDC_BROWSE_BTN) {
            std::wstring picked = browseForFolder(hwnd, getEditPath());
            if (!picked.empty()) {
                SetWindowTextW(g_edit, picked.c_str());
                refreshStatus();
            }
            return 0;
        }
        if (id == IDC_INSTALL_BTN) {
            auto* res = new InstallResult();
            res->dir = getEditPath();
            setUiBusy(true);
            SetWindowTextW(g_status, L"פורס קבצים... נא להמתין.");
            SendMessageW(g_progress, PBM_SETPOS, 0, 0);
            HANDLE th = CreateThread(nullptr, 0, installWorker, res, 0, nullptr);
            if (th) CloseHandle(th);
            return 0;
        }
        if (id == IDC_UNINSTALL_BTN) {
            std::wstring dir = getEditPath();
            std::wstring err;
            if (uninstallMod(dir, err)) {
                SendMessageW(g_progress, PBM_SETPOS, 0, 0);
                refreshStatus();
                MessageBoxW(hwnd, L"המוד הוסר בהצלחה.", L"הסרה הושלמה", MB_OK | MB_ICONINFORMATION | MB_RTLREADING | MB_RIGHT);
            } else {
                MessageBoxW(hwnd, err.c_str(), L"שגיאה בהסרה", MB_OK | MB_ICONERROR | MB_RTLREADING | MB_RIGHT);
            }
            return 0;
        }
        if (id == IDC_LAUNCH_BTN) {
            fs::path exe = fs::path(getEditPath()) / L"GeometryDash.exe";
            ShellExecuteW(hwnd, L"open", exe.c_str(), nullptr, exe.parent_path().c_str(), SW_SHOWNORMAL);
            return 0;
        }
        if (id == IDC_CLOSE_BTN) {
            DestroyWindow(hwnd);
            return 0;
        }
        break;
    }
    case WM_CTLCOLORSTATIC: {
        HDC hdc = reinterpret_cast<HDC>(wParam);
        SetBkMode(hdc, TRANSPARENT);
        return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));
    }
    case WM_DESTROY:
        DeleteObject(g_titleFont);
        DeleteObject(g_bodyFont);
        DeleteObject(g_boldFont);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nCmdShow) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv && argc >= 3) {
        if (_wcsicmp(argv[1], L"/S") == 0) {
            std::wstring err;
            bool ok = extractPayload(argv[2], err);
            LocalFree(argv);
            CoUninitialize();
            return ok ? 0 : 1;
        }
        if (_wcsicmp(argv[1], L"/U") == 0) {
            std::wstring err;
            bool ok = uninstallMod(argv[2], err);
            LocalFree(argv);
            CoUninitialize();
            return ok ? 0 : 1;
        }
    }
    if (argv) LocalFree(argv);

    INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_PROGRESS_CLASS };
    InitCommonControlsEx(&icc);

    WNDCLASSW wc{};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = L"GDHESetupWnd";
    RegisterClassW(&wc);

#ifdef GDHE_FULL_INSTALL
    RECT rc{ 0, 0, 540, 306 };
#else
    RECT rc{ 0, 0, 540, 276 };
#endif
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRectEx(&rc, style, FALSE, WS_EX_LAYOUTRTL);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;

    g_hwnd = CreateWindowExW(WS_EX_LAYOUTRTL, L"GDHESetupWnd", L"Geometry Dash בעברית",
                             style, x, y, w, h, nullptr, nullptr, hInst, nullptr);
    ShowWindow(g_hwnd, nCmdShow);
    UpdateWindow(g_hwnd);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    CoUninitialize();
    return 0;
}
