// Copyright (C) 2026 Diro <diro@gansoazul.com.br>
// Part of Papyre, free software under the GNU GPL, version 3 or later.

#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <string>
#include "ILexer.h"
#include "Scintilla.h"
#include "LexerModule.h"
#include "highlight.h"
#include "languages.h"

extern const wchar_t *const REG_KEY;
extern HWND hSci;

static sptr_t sci(unsigned m, uptr_t w = 0, sptr_t l = 0) { return SendMessageW(hSci, m, w, l); }

static const Language *language;                // of the file in the window, or null for plain text
static bool colored;                            // whether Scintilla has a lexer now
static int on = -1;                             // not read from the registry yet

bool highlightOn() {
    if (on < 0) {
        DWORD v = 1, n = sizeof v;
        on = RegGetValueW(HKEY_CURRENT_USER, REG_KEY, L"Highlighting", RRF_RT_REG_DWORD, 0, &v, &n) != ERROR_SUCCESS || v;
    }
    return on;
}

void highlightColors() {
    if (!colored) return;
    int paint = 0;
    for (const unsigned char *p = language->paint; *p != PAINT_END; p++) {
        if (*p > PAINT_END) { paint = *p - PAINT_END; continue; }
        const Look &look = looks[paint];
        sci(SCI_STYLESETFORE, *p, RGB(look.red, look.green, look.blue));
        if (look.bold) sci(SCI_STYLESETBOLD, *p, 1);
        if (look.italic) sci(SCI_STYLESETITALIC, *p, 1);
    }
}

static void apply() {
    bool want = language && highlightOn();
    if (!want && !colored) return;
    colored = want;
    sci(SCI_STYLECLEARALL);
    Scintilla::ILexer5 *lexer = nullptr;
    if (want) {
        lexer = language->lexer->Create();
        std::string options = language->options ? language->options : "";
        for (size_t at = 0; at < options.size();) {
            size_t equals = options.find('=', at), end = std::min(options.find(' ', at), options.size());
            lexer->PropertySet(options.substr(at, equals - at).c_str(), options.substr(equals + 1, end - equals - 1).c_str());
            at = end + 1;
        }
        for (int i = 0; language->words[i]; i++) lexer->WordListSet(i, language->words[i]);
    }
    sci(SCI_SETILEXER, 0, (sptr_t)lexer);       // Scintilla frees it
    sci(SCI_CLEARDOCUMENTSTYLE);
    sci(SCI_STARTSTYLING, 0);
    // Far down a huge file, show the text first and color it when there's time
    sci(SCI_SETIDLESTYLING, want ? SC_IDLESTYLING_TOVISIBLE : SC_IDLESTYLING_NONE);
    highlightColors();
}

void highlightFile(const wchar_t *path) {
    const wchar_t *slash = wcsrchr(path, L'\\'), *name = slash ? slash + 1 : path;
    char lower[64];
    size_t n = wcslen(name), skip = n < sizeof lower ? 0 : n - sizeof lower + 1;   // its extension is enough
    for (size_t i = skip; i <= n; i++) {
        wchar_t c = name[i];
        lower[i - skip] = c >= L'A' && c <= L'Z' ? (char)(c | 32) : c < 128 ? (char)c : '?';
    }
    const Language *now = languageOf(lower);
    if (now == language) return;
    language = now;
    apply();
}

void highlightToggle() {
    DWORD v = on = !highlightOn();
    RegSetKeyValueW(HKEY_CURRENT_USER, REG_KEY, L"Highlighting", REG_DWORD, &v, sizeof v);
    apply();
}
