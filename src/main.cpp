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
#include <dlgs.h>
#include <shellapi.h>
#include <algorithm>
#include <cwchar>
#include <string>
#include "Scintilla.h"
#include "app.h"
#include "spell.h"
#include "comment.h"
#include "recent.h"
#include "fileicon.h"
#include "highlight.h"

#define RECENT_TIMER 2

#define WIDE_(s) L##s
#define WIDE(s) WIDE_(s)
#define NAME WIDE(APP_NAME)

HWND hMain, hSci;
static wchar_t path[32768];

static sptr_t sci(unsigned m, uptr_t w = 0, sptr_t l = 0) { return SendMessageW(hSci, m, w, l); }
static void fail(const wchar_t *msg) { MessageBoxW(hMain, msg, NAME, MB_ICONERROR); }

// Windows' own words for what went wrong
static void failWith(const wchar_t *file, DWORD error) {
    static wchar_t text[33800];
    wchar_t reason[1000];
    if (!FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, 0, error, 0, reason, 1000, 0))
        swprintf(reason, 1000, L"Error %lu", error);
    swprintf(text, 33800, L"%ls\n\n%ls", file, reason);
    fail(text);
}

// The list of recent files is written once things are quiet, so it never delays opening or saving
static bool recentDue;
static void noteRecent() {
    recentDue = true;
    SetTimer(hMain, RECENT_TIMER, 200, 0);
}
static void flushRecent() {
    KillTimer(hMain, RECENT_TIMER);
    if (recentDue && path[0]) recentAdd(path);
    recentDue = false;
}

static void setTitle() {
    static wchar_t t[33000];
    swprintf(t, 33000, L"%ls%ls - " NAME, sci(SCI_GETMODIFY) ? L"*" : L"", path[0] ? path : L"Untitled");
    SetWindowTextW(hMain, t);
}

static bool load(const wchar_t *p) {
    HANDLE f = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    if (f == INVALID_HANDLE_VALUE) { failWith(p, GetLastError()); return false; }
    LARGE_INTEGER n;
    char *buf = nullptr;
    DWORD got = 0;
    bool ok = GetFileSizeEx(f, &n) && n.QuadPart < 0x7FFF0000 &&
              (buf = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)n.QuadPart + 1)) &&
              ReadFile(f, buf, (DWORD)n.QuadPart, &got, 0) && got == (DWORD)n.QuadPart;
    CloseHandle(f);
    if (ok) {
        sci(SCI_CLEARALL);
        highlightFile(p);
        sci(SCI_ADDTEXT, got, (sptr_t)buf);   // bytes go in unchanged
        int eol = SC_EOL_CRLF;
        for (DWORD i = 0; i < got; i++)
            if (buf[i] == '\n') { eol = (i && buf[i - 1] == '\r') ? SC_EOL_CRLF : SC_EOL_LF; break; }
        sci(SCI_SETEOLMODE, eol);
        sci(SCI_GOTOPOS, 0);
        sci(SCI_EMPTYUNDOBUFFER);
        sci(SCI_SETSAVEPOINT);
        flushRecent();
        static wchar_t full[32768];             // so that it still points there if the current folder changes
        DWORD n = GetFullPathNameW(p, 32768, full, 0);
        lstrcpynW(path, n && n < 32768 ? full : p, 32768);
        noteRecent();
    } else fail(L"Could not read the file.");
    if (buf) HeapFree(GetProcessHeap(), 0, buf);
    setTitle();
    return ok;
}

// What the Open and Save dialogs show. Text files come first, so they are the default.
#define TEXT_FILES \
    L"*.txt;*.text;*.md;*.markdown;*.mdown;*.rst;*.adoc;*.asciidoc;*.org;*.tex;*.bib;*.log;*.csv;" \
    L"*.tsv;*.json;*.jsonl;*.jsonc;*.json5;*.xml;*.yaml;*.yml;*.toml;*.ini;*.cfg;*.conf;*.config;" \
    L"*.properties;*.env;*.reg;*.inf;*.nfo;*.opml;*.srt;*.vtt;*.diff;*.patch;*.gitignore;" \
    L"*.gitattributes;*.editorconfig"
#define SOURCE_FILES \
    L"*.c;*.h;*.cc;*.cpp;*.cxx;*.hh;*.hpp;*.hxx;*.inl;*.ixx;*.m;*.mm;*.cs;*.vb;*.fs;*.fsi;*.fsx;" \
    L"*.java;*.kt;*.kts;*.scala;*.groovy;*.gradle;*.go;*.rs;*.zig;*.nim;*.d;*.swift;*.dart;*.py;" \
    L"*.pyw;*.pyi;*.rb;*.php;*.pl;*.pm;*.lua;*.r;*.jl;*.js;*.mjs;*.cjs;*.jsx;*.ts;*.mts;*.cts;" \
    L"*.tsx;*.vue;*.svelte;*.astro;*.html;*.htm;*.css;*.scss;*.sass;*.less;*.sql;*.graphql;*.gql;" \
    L"*.proto;*.sh;*.bash;*.zsh;*.fish;*.ps1;*.psm1;*.psd1;*.bat;*.cmd;*.vbs;*.asm;*.s;*.ex;" \
    L"*.exs;*.erl;*.hrl;*.hs;*.ml;*.mli;*.clj;*.cljs;*.lisp;*.el;*.scm;*.rkt;*.pas;*.dpr;*.ada;" \
    L"*.adb;*.ads;*.f90;*.f95;*.v;*.sv;*.vhd;*.vhdl;*.sol;*.glsl;*.hlsl;*.wgsl;*.vert;*.frag;" \
    L"*.tf;*.cmake;*.mak;*.mk;*.rc;*.idl;*.cr;*.coffee;*.tcl;*.awk;makefile;dockerfile"
enum { TEXT_GROUP = 1, SOURCE_GROUP, ALL_GROUP };

// The first group whose dialog filter would show this file
static DWORD groupOf(const wchar_t *file) {
    const wchar_t *slash = wcsrchr(file, L'\\'), *name = slash ? slash + 1 : file, *dot = wcsrchr(name, L'.');
    DWORD group = TEXT_GROUP;
    for (const wchar_t *list : { TEXT_FILES, SOURCE_FILES }) {
        for (const wchar_t *p = list; *p;) {
            size_t n = wcscspn(p, L";");
            const wchar_t *want = *p == L'*' ? p + 1 : p, *have = *p == L'*' ? dot : name;
            size_t w = n - (size_t)(want - p);
            if (have && wcslen(have) == w && !_wcsnicmp(have, want, w)) return group;
            p += n + (p[n] == L';');
        }
        group++;
    }
    return ALL_GROUP;
}

static bool pick(bool save, wchar_t *out) {
    OPENFILENAMEW o = {};
    o.lStructSize = sizeof o;
    o.hwndOwner = hMain;
    o.lpstrFile = out;
    o.nMaxFile = 32768;
    o.lpstrFilter = L"Text files\0" TEXT_FILES L"\0Source code\0" SOURCE_FILES L"\0All files\0*.*\0";
    // A file being saved again under another name keeps its kind, or .md could become .md.txt
    o.nFilterIndex = save && out[0] ? groupOf(out) : (DWORD)TEXT_GROUP;
    static wchar_t extension[32];
    const wchar_t *dot = save ? wcsrchr(out, L'.') : 0;
    bool keep = dot && !wcschr(dot, L'\\') && dot[1] && wcslen(dot) < 32;
    lstrcpynW(extension, keep ? dot + 1 : L"txt", 32);
    o.lpstrDefExt = extension;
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
    if (lstrcmpW(path, p)) {
        flushRecent();
        lstrcpynW(path, p, 32768);
        noteRecent();
        highlightFile(path);
    }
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
extern const wchar_t *const REG_KEY;
const wchar_t *const REG_KEY = L"Software\\" NAME;

struct Geometry { RECT rc; DWORD maximized; };   // rc is the unmaximized window, in screen coordinates
static Geometry geometry;                        // as stored in the registry
static bool haveGeometry;
static RECT cascaded;                            // where this window opened, if shifted from another
static bool wrapAtStart;
static wchar_t fontName[LF_FACESIZE] = L"Consolas";
static DWORD fontSize = 1100;                    // in hundredths of a point

static bool readFlag(HKEY k, const wchar_t *name) {
    DWORD v, type, n = sizeof v;
    return RegQueryValueExW(k, name, 0, &type, (BYTE *)&v, &n) == ERROR_SUCCESS && type == REG_DWORD && n == sizeof v && v;
}

static void loadSettings() {
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, REG_KEY, 0, KEY_QUERY_VALUE, &k) != ERROR_SUCCESS) return;
    wrapAtStart = readFlag(k, L"WordWrap");
    spellOn = readFlag(k, L"Spelling");         // the checker itself loads at the first check
    DWORD type, n = sizeof fontName - sizeof(wchar_t), size;
    wchar_t name[LF_FACESIZE] = {};
    if (RegQueryValueExW(k, L"Font", 0, &type, (BYTE *)name, &n) == ERROR_SUCCESS && type == REG_SZ && name[0]) {
        n = sizeof size;
        if (RegQueryValueExW(k, L"FontSize", 0, &type, (BYTE *)&size, &n) == ERROR_SUCCESS &&
            type == REG_DWORD && n == sizeof size && size >= 100 && size <= 100000) {
            lstrcpynW(fontName, name, LF_FACESIZE);
            fontSize = size;
        }
    }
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

static void applyFont() {
    char name[LF_FACESIZE * 3];
    WideCharToMultiByte(CP_UTF8, 0, fontName, -1, name, sizeof name, 0, 0);
    sci(SCI_STYLESETFONT, STYLE_DEFAULT, (sptr_t)name);
    sci(SCI_STYLESETSIZEFRACTIONAL, STYLE_DEFAULT, fontSize);
    sci(SCI_STYLECLEARALL);
    highlightColors();
}

// Windows' font dialog has lists of styles and scripts too. Hide them, and give the styles' room to the fonts.
static UINT_PTR CALLBACK fontDialog(HWND h, UINT m, WPARAM, LPARAM) {
    if (m != WM_INITDIALOG) return 0;
    RECT style;
    GetWindowRect(GetDlgItem(h, cmb2), &style);
    for (int id : { (int)stc1, (int)cmb1 }) {
        RECT r;
        HWND c = GetDlgItem(h, id);
        GetWindowRect(c, &r);
        SetWindowPos(c, 0, 0, 0, style.right - r.left, r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER);
    }
    for (int id : { (int)cmb2, (int)cmb5 }) {
        HWND list = GetDlgItem(h, id);
        ShowWindow(GetWindow(list, GW_HWNDPREV), SW_HIDE);   // its label
        ShowWindow(list, SW_HIDE);
    }
    return 0;
}

static void chooseFont() {
    LOGFONTW f = {};
    HDC dc = GetDC(hMain);
    f.lfHeight = -MulDiv((int)fontSize, GetDeviceCaps(dc, LOGPIXELSY), 7200);
    ReleaseDC(hMain, dc);
    f.lfWeight = FW_NORMAL;
    f.lfCharSet = DEFAULT_CHARSET;
    lstrcpynW(f.lfFaceName, fontName, LF_FACESIZE);
    CHOOSEFONTW c = {};
    c.lStructSize = sizeof c;
    c.hwndOwner = hMain;
    c.lpLogFont = &f;
    c.lpfnHook = fontDialog;
    c.Flags = CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT | CF_NOVERTFONTS | CF_NOSCRIPTSEL | CF_FORCEFONTEXIST | CF_ENABLEHOOK;
    if (!ChooseFontW(&c)) return;
    lstrcpynW(fontName, f.lfFaceName, LF_FACESIZE);
    fontSize = (DWORD)c.iPointSize * 10;
    applyFont();
    sci(SCI_SETSCROLLWIDTH, 1);                 // measured again in the new font
    RegSetKeyValueW(HKEY_CURRENT_USER, REG_KEY, L"Font", REG_SZ, fontName, (DWORD)((lstrlenW(fontName) + 1) * sizeof(wchar_t)));
    RegSetKeyValueW(HKEY_CURRENT_USER, REG_KEY, L"FontSize", REG_DWORD, &fontSize, sizeof fontSize);
}

static void toggleWrap() {
    DWORD v = sci(SCI_GETWRAPMODE) == SC_WRAP_NONE;
    sci(SCI_SETWRAPMODE, v ? SC_WRAP_WORD : SC_WRAP_NONE);
    RegSetKeyValueW(HKEY_CURRENT_USER, REG_KEY, L"WordWrap", REG_DWORD, &v, sizeof v);
}

// As 2026-01-02 10:07, whatever the format set in Windows, and in place of any selection
static void insertNow(bool date, bool time) {
    SYSTEMTIME t;
    GetLocalTime(&t);
    char d[32] = "", h[32] = "";
    if (date) snprintf(d, sizeof d, "%04d-%02d-%02d", t.wYear, t.wMonth, t.wDay);
    if (time) snprintf(h, sizeof h, "%s%02d:%02d", date ? " " : "", t.wHour, t.wMinute);
    sci(SCI_REPLACESEL, 0, (sptr_t)(std::string(d) + h).c_str());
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
        L"Uses Scintilla and Lexilla, Copyright 1998-2021 by Neil Hodgson.",
        L"About " NAME, MB_OK);
}

// Opens here if nothing would be lost, and in a new window otherwise
static void openRecent(const wchar_t *file) {
    static wchar_t p[32768];
    lstrcpynW(p, file, 32768);                  // the list behind it can change
    bool empty = !path[0] && !sci(SCI_GETLENGTH);
    if (CompareStringOrdinal(p, -1, path, -1, TRUE) == CSTR_EQUAL) return;   // it's this one
    HANDLE f = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    if (f == INVALID_HANDLE_VALUE) {
        DWORD error = GetLastError();
        // Forget it only if it's really gone, not if its drive isn't connected
        wchar_t drive[] = { p[0], L':', L'\\', 0 };
        if (error == ERROR_FILE_NOT_FOUND ||
            (error == ERROR_PATH_NOT_FOUND && (p[1] != L':' || GetFileAttributesW(drive) != INVALID_FILE_ATTRIBUTES)))
            recentRemove(p);
        failWith(p, error);
        return;
    }
    CloseHandle(f);
    if (empty || !sci(SCI_GETMODIFY)) { load(p); return; }
    static wchar_t exe[32768], line[65600];
    GetModuleFileNameW(0, exe, 32768);
    swprintf(line, 65600, L"\"%ls\" \"%ls\"", exe, p);
    STARTUPINFOW si = {};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi;
    if (!CreateProcessW(exe, line, 0, 0, FALSE, 0, 0, 0, &si, &pi)) { failWith(p, GetLastError()); return; }
    AllowSetForegroundWindow(pi.dwProcessId);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
}

void saveSpelling(DWORD on) {
    RegSetKeyValueW(HKEY_CURRENT_USER, REG_KEY, L"Spelling", REG_DWORD, &on, sizeof on);
}

void command(int id) {
    switch (id) {
    case CMD_NEW:
        if (!mayDiscard()) break;
        sci(SCI_CLEARALL);
        sci(SCI_EMPTYUNDOBUFFER);
        sci(SCI_SETSAVEPOINT);
        flushRecent();
        path[0] = 0;
        highlightFile(path);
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
    case CMD_DELETE:     sci(SCI_CLEAR); break;
    case CMD_DATETIME:   insertNow(true, true); break;
    case CMD_DATE:       insertNow(true, false); break;
    case CMD_TIME:       insertNow(false, true); break;
    case CMD_COMMENT:
    case CMD_UNCOMMENT:
        if (comment(path, id == CMD_COMMENT) && spellOn) spellTimer();   // these lines lost their underlines
        break;
    case CMD_ZOOMIN:     sci(SCI_ZOOMIN); break;
    case CMD_ZOOMOUT:    sci(SCI_ZOOMOUT); break;
    case CMD_ZOOMRESET:  sci(SCI_SETZOOM, 0); break;
    case CMD_WRAP:       toggleWrap(); break;
    case CMD_FONT:       chooseFont(); break;
    case CMD_SPELLING:   spellToggle(); break;
    case CMD_HIGHLIGHT:  highlightToggle(); break;
    case CMD_KEYS:       showKeys(); break;
    case CMD_ABOUT:      showAbout(); break;
    default: if (const wchar_t *file = recentPath(id)) openRecent(file);
    }
}

// Grey out what can't be used and tick what is on, only when a menu is opened
static void updateMenu(HMENU m) {
    if (m == GetSubMenu(GetMenu(hMain), 0)) { flushRecent(); recentMenu(m); return; }
    auto enable = [m](int id, bool on) { EnableMenuItem(m, id, on ? MF_ENABLED : MF_GRAYED); };
    bool selection = !sci(SCI_GETSELECTIONEMPTY);
    enable(CMD_UNDO, sci(SCI_CANUNDO));
    enable(CMD_REDO, sci(SCI_CANREDO));
    enable(CMD_CUT, selection);
    enable(CMD_COPY, selection);
    enable(CMD_PASTE, sci(SCI_CANPASTE));
    enable(CMD_COMMENT, canComment(path));
    enable(CMD_UNCOMMENT, canComment(path));
    CheckMenuItem(m, CMD_WRAP, sci(SCI_GETWRAPMODE) == SC_WRAP_NONE ? MF_UNCHECKED : MF_CHECKED);
    CheckMenuItem(m, CMD_SPELLING, spellOn ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(m, CMD_HIGHLIGHT, highlightOn() ? MF_CHECKED : MF_UNCHECKED);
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
        if (spellOn) spellNotify((SCNotification *)l);
        return 0;
    }
    case WM_TIMER: if (w == SPELL_TIMER) spellTimer(); else if (w == RECENT_TIMER) flushRecent(); return 0;
    case WM_SPELL: spellMessage(w, l); return 0;
    case WM_CONTEXTMENU: if (spellOn && (HWND)w == hSci) { spellContextMenu(l); return 0; } break;
    case WM_CLOSE: if (mayDiscard()) { flushRecent(); saveGeometry(); DestroyWindow(h); setFileIcon(); } return 0;
    case WM_QUERYENDSESSION: return mayDiscard();
    case WM_ENDSESSION: if (w) { flushRecent(); saveGeometry(); } return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

// Does this key type that character on the current keyboard layout?
static bool types(wchar_t c, WPARAM key, bool shift) {
    SHORT k = VkKeyScanW(c);
    return k != -1 && LOBYTE(k) == key && HIBYTE(k) == (shift ? 1 : 0);
}

// AltGr counts as Ctrl+Alt. On some layouts AltGr+Shift+C is a character, which should be typed
static bool altGrTypes(WPARAM key) {
    BYTE keys[256];
    wchar_t c[4];
    return GetKeyState(VK_RMENU) < 0 && GetKeyState(VK_CONTROL) < 0 && GetKeyboardState(keys) &&
           ToUnicode((UINT)key, 0, keys, c, 4, 4) && c[0] >= 32;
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
    applyFont();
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
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_F5 && GetKeyState(VK_CONTROL) >= 0) {
            command(GetKeyState(VK_SHIFT) < 0 ? CMD_DATE : CMD_DATETIME);
            continue;
        }
        // With Alt it still goes on to Windows, which would otherwise open the menu when Alt is released
        if (msg.message == WM_SYSKEYDOWN && msg.wParam == VK_F5 && GetKeyState(VK_SHIFT) < 0 && GetKeyState(VK_CONTROL) >= 0) command(CMD_TIME);
        if ((msg.message == WM_SYSKEYDOWN || msg.message == WM_KEYDOWN) && msg.wParam == 'C' &&
            GetKeyState(VK_MENU) < 0 && GetKeyState(VK_SHIFT) < 0 && !altGrTypes('C')) {
            // Once per press, as each one adds or takes off a level
            if (!(msg.lParam & (1 << 30))) command(GetKeyState(VK_CONTROL) < 0 ? CMD_UNCOMMENT : CMD_COMMENT);
            DispatchMessageW(&msg);             // for the same reason, but without typing a character
            continue;
        }
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_F12) { command(CMD_ABOUT); continue; }
        // Stop Scintilla inserting control characters for unused Ctrl combos
        if (msg.message == WM_CHAR && msg.wParam < 32 && msg.wParam != 8 && msg.wParam != 9 && msg.wParam != 13 && msg.wParam != 27) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
