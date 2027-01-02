// Copyright (C) 2026 Diro <diro@gansoazul.com.br>
// Part of Papyre, free software under the GNU GPL, version 3 or later.

#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>
#include "Scintilla.h"
#include "comment.h"
#include "languages.h"

extern HWND hSci;

static sptr_t sci(unsigned m, uptr_t w = 0, sptr_t l = 0) { return SendMessageW(hSci, m, w, l); }

struct Marks {
    const char *files;                          // as in Language
    const char *open, *close;                   // close is null when the comment ends with the line
    const char *more;                           // another open that uncommenting takes off, or null
    const char *never;                          // what the comment can't contain, or null
};

static const char QUOTE[] = ">";

// A file that mixes languages, such as a script inside .html, gets the marks of its main one
static const Marks marks[] = {
    { " .md .markdown .mdown ", QUOTE, nullptr, nullptr, nullptr },
    { " .c .h .cc .cpp .cxx .hh .hpp .hxx .inl .ixx .m .mm .cs .java .kt .kts .scala .groovy .gradle .js .mjs .cjs .jsx .ts .mts .cts "
      ".tsx .go .rs .zig .d .dart .swift .php .fs .fsi .fsx .pas .dpr .v .sv .proto .sol .glsl .hlsl .wgsl .vert .frag .rc .idl .scss "
      ".sass .less .adoc .asciidoc .json .jsonl .jsonc .json5 ", "//", nullptr, nullptr, nullptr },
    { " .py .pyw .pyi .rb .cr .pl .pm .r .jl .nim .sh .bash .zsh .fish .ps1 .psm1 .psd1 .tcl .coffee .ex .exs .awk .tf .yaml .yml .toml "
      ".graphql .gql .s .org .gitignore .gitattributes .cmake cmakelists.txt .mak .mk makefile gnumakefile dockerfile .dockerfile ",
      "#", nullptr, nullptr, nullptr },
    { " .cfg .conf .properties .env .editorconfig ", "#", nullptr, ";", nullptr },
    { " .ini .inf ", ";", nullptr, "#", nullptr },
    { " .reg .asm ", ";", nullptr, nullptr, nullptr },
    { " .lisp .el .scm .rkt .clj .cljs ", ";;", nullptr, ";", nullptr },
    { " .sql .lua .hs .ada .adb .ads .vhd .vhdl ", "--", nullptr, nullptr, nullptr },
    { " .tex .bib .erl .hrl ", "%", nullptr, nullptr, nullptr },
    { " .vb .vbs ", "'", nullptr, nullptr, nullptr },
    { " .f90 .f95 ", "!", nullptr, nullptr, nullptr },
    { " .bat .cmd ", "rem", nullptr, "::", nullptr },   // :: fails inside parentheses
    { " .rst ", "..", nullptr, nullptr, nullptr },
    { " .html .htm .vue .svelte .astro ", "<!--", "-->", nullptr, "-->" },
    { " .xml .opml .config .svg .xaml ", "<!--", "-->", nullptr, "--" },
    { " .css ", "/*", "*/", nullptr, "*/" },
    { " .ml .mli ", "(*", "*)", nullptr, nullptr },     // these nest
};

static const Marks *marksOf(const wchar_t *path) {
    FileName name(path);
    for (const Marks &m : marks) if (name.in(m.files)) return &m;
    return nullptr;
}

bool canComment(const wchar_t *path) { return marksOf(path); }

// So that a comment can hold another: what it can't contain gets one more backslash after its
// first character, or one less when by is -1. -->, -\->, -\\-> and so on.
static std::string slashes(const std::string &in, const char *never, int by) {
    if (!never) return in;
    std::string out;
    for (size_t i = 0; i < in.size();) {
        out += in[i];
        if (in[i++] != never[0]) continue;
        size_t n = 0;
        while (i + n < in.size() && in[i + n] == '\\') n++;
        bool found = !in.compare(i + n, strlen(never + 1), never + 1);
        out.append(found && (n || by > 0) ? n + by : n, '\\');
        i += n;
    }
    return out;
}

static size_t indentOf(const std::string &line) { return std::min(line.find_first_not_of(" \t"), line.size()); }

// The length of this mark at that place, or 0
static size_t markAt(const std::string &line, size_t at, const char *mark) {
    size_t n = mark ? strlen(mark) : 0;
    if (!n || line.size() - at < n) return 0;
    for (size_t i = 0; i < n; i++) if (tolower((unsigned char)line[at + i]) != mark[i]) return 0;
    bool word = isalpha((unsigned char)mark[0]);    // rem, but not remove
    return word && at + n < line.size() && line[at + n] != ' ' && line[at + n] != '\t' ? 0 : n;
}

static void add(std::string &line, size_t at, const Marks &m) {
    std::string body = slashes(line.substr(at), m.never, 1);
    line = line.substr(0, at) + m.open + " " + body + (m.close ? std::string(" ") + m.close : "");
}

// Gives how much went from before the text
static size_t remove(std::string &line, const Marks &m) {
    size_t at = indentOf(line), n = markAt(line, at, m.open), from = at + n;
    if (!n) from = at + (n = markAt(line, at, m.more));
    if (!n) return 0;
    std::string rest;
    size_t end = line.size();
    if (m.close) {                              // only when the whole line is one comment
        size_t c = strlen(m.close), o = strlen(m.open), p = from;
        for (int depth = 1; ; p++) {
            if (p >= line.size()) return 0;
            if (!line.compare(p, c, m.close)) {
                if (!--depth) break;
                p += c - 1;
            } else if (!m.never && !line.compare(p, o, m.open)) {
                depth++;
                p += o - 1;
            }
        }
        end = p;
        rest = line.substr(p + c);
        if (indentOf(rest) < rest.size()) return 0;
    }
    if (from < end && line[from] == ' ') { from++; n++; }
    if (m.close && end > from && line[end - 1] == ' ') end--;
    line = line.substr(0, at) + slashes(line.substr(from, end - from), m.never, -1) + rest;
    return n;
}

// Changes these whole lines. places are offsets in the text, and move along with it
static std::string change(const std::string &text, const Marks &m, bool adding, size_t (&places)[2]) {
    auto lineEnd = [&](size_t p) { return std::min(text.find_first_of("\r\n", p), text.size()); };
    auto next = [&](size_t end) { return end + (!text.compare(end, 2, "\r\n") ? 2 : end < text.size()); };
    bool quote = m.open == QUOTE, one = next(lineEnd(0)) >= text.size() && lineEnd(0) == text.size();
    // The marks line up where the least indented line starts
    std::string shared;
    bool first = true;
    if (adding && !quote) {
        for (size_t p = 0; p < text.size(); p = next(lineEnd(p))) {
            size_t end = lineEnd(p), i = p;
            while (i < end && (text[i] == ' ' || text[i] == '\t')) i++;
            if (i == end && !one) continue;
            if (first) shared = text.substr(p, i - p);
            first = false;
            size_t same = 0;
            while (same < shared.size() && p + same < i && text[p + same] == shared[same]) same++;
            shared.resize(same);
        }
    }
    std::string out;
    out.reserve(text.size() + text.size() / 8 + 16);
    const size_t was[2] = { places[0], places[1] };
    bool selected = was[0] != was[1];
    for (size_t p = 0;;) {
        size_t end = lineEnd(p), at, moved = 0;
        std::string line = text.substr(p, end - p);
        if (adding) {
            at = shared.size();
            if (quote || one || indentOf(line) < line.size()) {
                add(line, at, m);
                moved = strlen(m.open) + 1;
            }
        } else {
            at = indentOf(line);
            moved = remove(line, m);
        }
        for (int i = 0; i < 2; i++) {
            if (was[i] < p || was[i] > end) continue;
            size_t column = was[i] - p;
            // A selection that starts right where the mark goes takes it in
            bool before = selected && was[i] < was[1 - i] ? column <= at : column < at;
            if (!before) column = adding ? column + moved : std::max(at, column - std::min(column, moved));
            places[i] = out.size() + std::min(column, line.size());
        }
        out += line;
        p = next(end);
        out.append(text, end, p - end);
        if (p == end) break;
        for (int i = 0; i < 2; i++) if (was[i] > end && was[i] < p) places[i] = out.size();
    }
    return out;
}

bool comment(const wchar_t *path, bool adding) {
    const Marks *m = marksOf(path);
    if (!m) return false;
    Sci_Position caret = sci(SCI_GETCURRENTPOS), anchor = sci(SCI_GETANCHOR);
    if (sci(SCI_GETSELECTIONMODE) != SC_SEL_STREAM || sci(SCI_GETSELECTIONS) > 1) {     // a rectangle: its lines
        caret = sci(SCI_GETSELECTIONNCARET, 0);
        anchor = caret;
        for (sptr_t i = 0, n = sci(SCI_GETSELECTIONS); i < n; i++) {
            anchor = std::min<Sci_Position>(anchor, sci(SCI_GETSELECTIONNSTART, i));
            caret = std::max<Sci_Position>(caret, sci(SCI_GETSELECTIONNEND, i));
        }
    }
    Sci_Position low = std::min(caret, anchor), high = std::max(caret, anchor);
    sptr_t firstLine = sci(SCI_LINEFROMPOSITION, low), lastLine = sci(SCI_LINEFROMPOSITION, high);
    // A selection that ends where a line starts doesn't have that line
    bool whole = lastLine > firstLine && sci(SCI_POSITIONFROMLINE, lastLine) == high;
    Sci_Position start = sci(SCI_POSITIONFROMLINE, firstLine), end = sci(SCI_GETLINEENDPOSITION, lastLine - whole);
    std::string text((size_t)(end - start) + 1, 0);
    Sci_TextRangeFull r = { { start, end }, &text[0] };
    sci(SCI_GETTEXTRANGEFULL, 0, (sptr_t)&r);
    text.pop_back();

    size_t places[2] = { (size_t)(std::min(caret, end) - start), (size_t)(std::min(anchor, end) - start) };
    std::string now = change(text, *m, adding, places);
    if (now == text) return false;
    Sci_Position newEnd = start + (Sci_Position)now.size(), past = high - end;
    sptr_t top = sci(SCI_GETFIRSTVISIBLELINE);
    sci(SCI_SETTARGETRANGE, start, end);
    sci(SCI_REPLACETARGET, now.size(), (sptr_t)now.data());
    caret = whole && caret == high ? newEnd + past : start + (Sci_Position)places[0];
    anchor = whole && anchor == high ? newEnd + past : start + (Sci_Position)places[1];
    sci(SCI_SETSELECTION, caret, anchor);
    sci(SCI_CHOOSECARETX);
    sci(SCI_SETFIRSTVISIBLELINE, top);
    return true;
}
