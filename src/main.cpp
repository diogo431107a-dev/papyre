// PAPYRE's A Plain, Yet Rapid Editor, for Windows.
// Copyright (C) 2026 Diro <diro@gansoazul.com.br>
//
// This program is free software: you can redistribute it and/or modify it under the terms of
// the GNU General Public License as published by the Free Software Foundation, either version 3
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
// without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
// See the GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License along with this program,
// in LICENSE.txt. If not, see <https://www.gnu.org/licenses/>.
#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#define NOMINMAX
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <algorithm>
#include <cwchar>
#include "Scintilla.h"
#include "app.h"

#define WIDE_(s) L##s
#define WIDE(s) WIDE_(s)
#define NAME WIDE(APP_NAME)

static HWND hMain, hSci;
static wchar_t path[32768];

static sptr_t sci(unsigned m, uptr_t w = 0, sptr_t l = 0) { return SendMessageW(hSci, m, w, l); }
static void fail(const wchar_t *msg) { MessageBoxW(hMain, msg, NAME, MB_ICONERROR); }

static void setTitle() {
    static wchar_t t[33000];
    swprintf(t, 33000, L"%ls%ls - " NAME, sci(SCI_GETMODIFY) ? L"*" : L"", path[0] ? path : L"Untitled");
    SetWindowTextW(hMain, t);
}

static bool load(const wchar_t *p) {
    HANDLE f = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    if (f == INVALID_HANDLE_VALUE) { fail(L"Could not open the file."); return false; }
    LARGE_INTEGER n;
    char *buf = nullptr;
    DWORD got = 0;
    bool ok = GetFileSizeEx(f, &n) && n.QuadPart < 0x7FFF0000 &&
              (buf = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)n.QuadPart + 1)) &&
              ReadFile(f, buf, (DWORD)n.QuadPart, &got, 0) && got == (DWORD)n.QuadPart;
    CloseHandle(f);
    if (ok) {
        sci(SCI_CLEARALL);
        sci(SCI_ADDTEXT, got, (sptr_t)buf);   // bytes go in unchanged
        int eol = SC_EOL_CRLF;
        for (DWORD i = 0; i < got; i++)
            if (buf[i] == '\n') { eol = (i && buf[i - 1] == '\r') ? SC_EOL_CRLF : SC_EOL_LF; break; }
        sci(SCI_SETEOLMODE, eol);
        sci(SCI_GOTOPOS, 0);
        sci(SCI_EMPTYUNDOBUFFER);
        sci(SCI_SETSAVEPOINT);
        if (p != path) lstrcpynW(path, p, 32768);
    } else fail(L"Could not read the file.");
    if (buf) HeapFree(GetProcessHeap(), 0, buf);
    setTitle();
    return ok;
}

static bool pick(bool save, wchar_t *out) {
    OPENFILENAMEW o = {};
    o.lStructSize = sizeof o;
    o.hwndOwner = hMain;
    o.lpstrFile = out;
    o.nMaxFile = 32768;
    o.lpstrFilter = L"Text files\0*.txt\0All files\0*.*\0";
    o.lpstrDefExt = L"txt";
    o.Flags = save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST;
    return save ? GetSaveFileNameW(&o) : GetOpenFileNameW(&o);
}

static bool save(bool as) {
    static wchar_t p[32768];
    lstrcpynW(p, path, 32768);
    if ((as || !p[0]) && !pick(true, p)) return false;
    HANDLE f = CreateFileW(p, GENERIC_WRITE, 0, 0, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
    if (f == INVALID_HANDLE_VALUE) { fail(L"Could not save the file."); return false; }
    DWORD len = (DWORD)sci(SCI_GETLENGTH), put = 0;
    const char *text = (const char *)sci(SCI_GETCHARACTERPOINTER);
    bool ok = WriteFile(f, text, len, &put, 0) && put == len && SetEndOfFile(f);
    ok = CloseHandle(f) && ok;
    if (!ok) { fail(L"Could not save the file."); return false; }
    lstrcpynW(path, p, 32768);
    sci(SCI_SETSAVEPOINT);
    setTitle();
    return true;
}

static bool mayDiscard() {
    if (!sci(SCI_GETMODIFY)) return true;
    int r = MessageBoxW(hMain, L"Save changes?", NAME, MB_YESNOCANCEL | MB_ICONQUESTION);
    return r == IDNO || (r == IDYES && save(false));
}

// Settings live in the registry: read once at launch, written on close or change
static const wchar_t *const REG_KEY = L"Software\\" NAME;

struct Geometry { RECT rc; DWORD maximized; };   // rc is the unmaximized window, in screen coordinates
static Geometry geometry;                        // as stored in the registry
static bool haveGeometry;
static RECT cascaded;                            // where this window opened, if shifted from another
static DWORD wrapAtStart;

static void loadSettings() {
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, REG_KEY, 0, KEY_QUERY_VALUE, &k) != ERROR_SUCCESS) return;
    DWORD type, n = sizeof wrapAtStart;
    if (RegQueryValueExW(k, L"WordWrap", 0, &type, (BYTE *)&wrapAtStart, &n) != ERROR_SUCCESS ||
        type != REG_DWORD || n != sizeof wrapAtStart) wrapAtStart = 0;
    n = sizeof geometry;
    haveGeometry = RegQueryValueExW(k, L"Window", 0, &type, (BYTE *)&geometry, &n) == ERROR_SUCCESS &&
                   type == REG_BINARY && n == sizeof geometry;
    RegCloseKey(k);
}

static void saveGeometry() {
    Geometry g = {};
    WINDOWPLACEMENT p = {};
    p.length = sizeof p;
    if (!GetWindowPlacement(hMain, &p)) return;
    g.maximized = p.showCmd == SW_SHOWMAXIMIZED ||
                  (p.showCmd == SW_SHOWMINIMIZED && (p.flags & WPF_RESTORETOMAXIMIZED));
    if (p.showCmd == SW_SHOWNORMAL) {
        GetWindowRect(hMain, &g.rc);   // also right for a window snapped to a screen edge
    } else {
        // This one is relative to the work area, so add any taskbar at the top or left
        g.rc = p.rcNormalPosition;
        MONITORINFO mi = {};
        mi.cbSize = sizeof mi;
        if (GetMonitorInfoW(MonitorFromRect(&g.rc, MONITOR_DEFAULTTONEAREST), &mi))
            OffsetRect(&g.rc, mi.rcWork.left - mi.rcMonitor.left, mi.rcWork.top - mi.rcMonitor.top);
    }
    // Don't let the cascade shift creep into the saved place when the window was never moved
    if (!IsRectEmpty(&cascaded) && EqualRect(&g.rc, &cascaded)) {
        if (!g.maximized) return;
        g.rc = geometry.rc;
    }
    RegSetKeyValueW(HKEY_CURRENT_USER, REG_KEY, L"Window", REG_BINARY, &g, sizeof g);
}

// Where to open: the saved place, or the nearest visible one if its title bar would be off every monitor
static bool startRect(RECT *r) {
    if (!haveGeometry) return false;
    *r = geometry.rc;
    LONG w = r->right - r->left, h = r->bottom - r->top;
    if (w < 100 || h < 50 || w > 32767 || h > 32767) return false;
    RECT title = { r->left + 40, r->top + 5, r->right - 40, r->top + 25 };
    if (MonitorFromRect(&title, MONITOR_DEFAULTTONULL)) return true;
    MONITORINFO mi = {};
    mi.cbSize = sizeof mi;
    if (!GetMonitorInfoW(MonitorFromRect(r, MONITOR_DEFAULTTONEAREST), &mi)) return false;
    const RECT &a = mi.rcWork;
    w = std::min(w, a.right - a.left);
    h = std::min(h, a.bottom - a.top);
    r->left = std::max(a.left, std::min(r->left, a.right - w));
    r->top = std::max(a.top, std::min(r->top, a.bottom - h));
    r->right = r->left + w;
    r->bottom = r->top + h;
    return true;
}

static bool windowAt(LONG x, LONG y) {
    for (HWND h = 0; (h = FindWindowExW(0, h, NAME, 0));) {
        RECT r;
        if (GetWindowRect(h, &r) && r.left == x && r.top == y) return true;
    }
    return false;
}

// Shift down and right until no other window of ours has the same corner
static void cascade(RECT *r) {
    if (!windowAt(r->left, r->top)) return;
    int step = GetSystemMetrics(SM_CYCAPTION) + GetSystemMetrics(SM_CYSIZEFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
    MONITORINFO mi = {};
    mi.cbSize = sizeof mi;
    bool known = GetMonitorInfoW(MonitorFromRect(r, MONITOR_DEFAULTTONEAREST), &mi);
    for (int i = 0; i < 100 && windowAt(r->left, r->top); i++) {
        OffsetRect(r, step, step);
        // Too close to the edge to grab: start again from the top left
        if (known && (r->left + 200 > mi.rcWork.right || r->top + 100 > mi.rcWork.bottom))
            OffsetRect(r, mi.rcWork.left - r->left, mi.rcWork.top - r->top);
    }
    cascaded = *r;
}

static void toggleWrap() {
    DWORD v = sci(SCI_GETWRAPMODE) == SC_WRAP_NONE;
    sci(SCI_SETWRAPMODE, v ? SC_WRAP_WORD : SC_WRAP_NONE);
    RegSetKeyValueW(HKEY_CURRENT_USER, REG_KEY, L"WordWrap", REG_DWORD, &v, sizeof v);
}

static void showKeys() {
    MessageBoxW(hMain,
        L"Lines\n"
        L"Ctrl+D\t\tDuplicate\n"
        L"Ctrl+L\t\tCut the line\n"
        L"Ctrl+Shift+T\tCopy the line\n"
        L"Ctrl+Shift+L\tDelete the line\n"
        L"Ctrl+T\t\tSwap with the line above\n\n"
        L"Selection\n"
        L"Ctrl+Shift+U\tUPPERCASE\n"
        L"Ctrl+U\t\tlowercase\n"
        L"Alt+drag\t\tSelect a rectangle\n\n"
        L"Zoom\n"
        L"Ctrl+=\t\tZoom in\n"
        L"Ctrl+-\t\tZoom out\n"
        L"Ctrl+0\t\tReset zoom\n"
        L"Ctrl+wheel\tZoom in or out",
        L"Keyboard Shortcuts", MB_OK);
}

static void showAbout() {
    MessageBoxW(hMain,
        NAME L" " WIDE(APP_VERSION) L"\n"
        L"PAPYRE's A Plain, Yet Rapid Editor\n\n"
        WIDE(APP_COPYRIGHT) L"\n"
        L"Free software under the GNU GPL, version 3 or later. No warranty.\n"
        L"https://github.com/diogo431107a-dev/papyre\n\n"
        L"Uses Scintilla, Copyright 1998-2021 by Neil Hodgson.",
        L"About " NAME, MB_OK);
}

static void command(int id) {
    switch (id) {
    case CMD_NEW:
        if (!mayDiscard()) break;
        sci(SCI_CLEARALL);
        sci(SCI_EMPTYUNDOBUFFER);
        sci(SCI_SETSAVEPOINT);
        path[0] = 0;
        setTitle();
        break;
    case CMD_OPEN: {
        static wchar_t p[32768];
        p[0] = 0;
        if (mayDiscard() && pick(false, p)) load(p);
        break;
    }
    case CMD_SAVE:       save(false); break;
    case CMD_SAVEAS:     save(true); break;
    case CMD_EXIT:       SendMessageW(hMain, WM_CLOSE, 0, 0); break;
    case CMD_UNDO:       sci(SCI_UNDO); break;
    case CMD_REDO:       sci(SCI_REDO); break;
    case CMD_CUT:        sci(SCI_CUT); break;
    case CMD_COPY:       sci(SCI_COPY); break;
    case CMD_PASTE:      sci(SCI_PASTE); break;
    case CMD_SELECTALL:  sci(SCI_SELECTALL); break;
    case CMD_ZOOMIN:     sci(SCI_ZOOMIN); break;
    case CMD_ZOOMOUT:    sci(SCI_ZOOMOUT); break;
    case CMD_ZOOMRESET:  sci(SCI_SETZOOM, 0); break;
    case CMD_WRAP:       toggleWrap(); break;
    case CMD_KEYS:       showKeys(); break;
    case CMD_ABOUT:      showAbout(); break;
    }
}

// Grey out what can't be used and tick what is on, only when a menu is opened
static void updateMenu(HMENU m) {
    auto enable = [m](int id, bool on) { EnableMenuItem(m, id, on ? MF_ENABLED : MF_GRAYED); };
    bool selection = !sci(SCI_GETSELECTIONEMPTY);
    enable(CMD_UNDO, sci(SCI_CANUNDO));
    enable(CMD_REDO, sci(SCI_CANREDO));
    enable(CMD_CUT, selection);
    enable(CMD_COPY, selection);
    enable(CMD_PASTE, sci(SCI_CANPASTE));
    CheckMenuItem(m, CMD_WRAP, sci(SCI_GETWRAPMODE) == SC_WRAP_NONE ? MF_UNCHECKED : MF_CHECKED);
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_SIZE: MoveWindow(hSci, 0, 0, LOWORD(l), HIWORD(l), TRUE); return 0;
    case WM_SETFOCUS: SetFocus(hSci); return 0;
    case WM_COMMAND: if (!l) command(LOWORD(w)); return 0;   // l is set when Scintilla sends it
    case WM_INITMENUPOPUP: if (!HIWORD(l)) updateMenu((HMENU)w); return 0;
    case WM_NOTIFY: {
        unsigned c = ((NMHDR *)l)->code;
        if (c == SCN_SAVEPOINTREACHED || c == SCN_SAVEPOINTLEFT) setTitle();
        return 0;
    }
    case WM_CLOSE: if (mayDiscard()) { saveGeometry(); DestroyWindow(h); } return 0;
    case WM_QUERYENDSESSION: return mayDiscard();
    case WM_ENDSESSION: if (w) saveGeometry(); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

// Does this key type that character on the current keyboard layout?
static bool types(wchar_t c, WPARAM key, bool shift) {
    SHORT k = VkKeyScanW(c);
    return k != -1 && LOBYTE(k) == key && HIBYTE(k) == (shift ? 1 : 0);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show) {
    SetProcessDPIAware();
    Scintilla_RegisterClasses(inst);
    WNDCLASSW wc = {};
    wc.lpfnWndProc = proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(0, IDC_ARROW);
    wc.hIcon = LoadIcon(inst, MAKEINTRESOURCE(ID_APP));
    wc.lpszMenuName = MAKEINTRESOURCEW(ID_APP);
    wc.lpszClassName = NAME;
    RegisterClassW(&wc);
    loadSettings();
    RECT r = { CW_USEDEFAULT, CW_USEDEFAULT, 0, 0 };
    bool placed = startRect(&r);
    if (placed) cascade(&r);
    hMain = CreateWindowW(NAME, NAME, WS_OVERLAPPEDWINDOW, r.left, r.top,
                          placed ? r.right - r.left : CW_USEDEFAULT, placed ? r.bottom - r.top : CW_USEDEFAULT,
                          0, 0, inst, 0);
    // A shortcut set to run minimized or maximized still wins
    if (placed && geometry.maximized && (show == SW_SHOWNORMAL || show == SW_SHOWDEFAULT)) show = SW_SHOWMAXIMIZED;
    GetClientRect(hMain, &r);
    hSci = CreateWindowW(L"Scintilla", L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL,
                         0, 0, r.right, r.bottom, hMain, 0, inst, 0);
    if (!hSci) return 1;
    sci(SCI_SETCODEPAGE, SC_CP_UTF8);
    sci(SCI_STYLESETFONT, STYLE_DEFAULT, (sptr_t)"Consolas");
    sci(SCI_STYLESETSIZE, STYLE_DEFAULT, 11);
    sci(SCI_STYLECLEARALL);
    sci(SCI_SETMARGINWIDTHN, 1, 0);
    sci(SCI_SETSCROLLWIDTH, 1);
    sci(SCI_SETSCROLLWIDTHTRACKING, 1);
    if (wrapAtStart) sci(SCI_SETWRAPMODE, SC_WRAP_WORD);
    ShowWindow(hMain, show);
    UpdateWindow(hMain);
    SetFocus(hSci);
    setTitle();

    int argc;
    wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv && argc > 1) load(argv[1]);
    if (argv) LocalFree(argv);

    MSG msg;
    while (GetMessageW(&msg, 0, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN && GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0) {
            bool shift = GetKeyState(VK_SHIFT) < 0;
            if (msg.wParam == 'S') { command(shift ? CMD_SAVEAS : CMD_SAVE); continue; }
            if (msg.wParam == 'O') { command(CMD_OPEN); continue; }
            if (msg.wParam == 'N') { command(CMD_NEW); continue; }
            if (msg.wParam == VK_OEM_PLUS || types(L'=', msg.wParam, shift)) { command(CMD_ZOOMIN); continue; }
            if (types(L'-', msg.wParam, shift)) { command(CMD_ZOOMOUT); continue; }
            if (msg.wParam == '0' && !shift) { command(CMD_ZOOMRESET); continue; }
        }
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_F1) { command(CMD_KEYS); continue; }
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_F12) { command(CMD_ABOUT); continue; }
        // Stop Scintilla inserting control characters for unused Ctrl combos
        if (msg.message == WM_CHAR && msg.wParam < 32 && msg.wParam != 8 && msg.wParam != 9 && msg.wParam != 13 && msg.wParam != 27) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
