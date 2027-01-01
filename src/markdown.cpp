// Copyright (C) 2026 Diro <diro@gansoazul.com.br>
// Part of Papyre, free software under the GNU GPL, version 3 or later.

// A Markdown lexer for Lexilla, in place of its own, which colors past the end of code blocks,
// links and code spans. It follows the CommonMark rules, plus GitHub's tables and strikethrough.
//
// Blocks are decided line by line, and what a line leaves open is kept as its line state. Bold,
// italics, code and links can run over several lines, so a paragraph is colored all at once.

#include <cstring>
#include <algorithm>
#include <string>
#include <vector>
#include "ILexer.h"
#include "Scintilla.h"
#include "SciLexer.h"
#include "LexerModule.h"
#include "DefaultLexer.h"
#include "languages.h"

using Scintilla::IDocument;

namespace {

enum { PLAIN = SCE_MARKDOWN_DEFAULT, MARKER = SCE_MARKDOWN_PRECHAR };

// What is still open after a line, packed into Scintilla's one number per line
struct State {
    unsigned fence : 2;                         // in a code block: 1 for `, 2 for ~
    unsigned fenceSize : 6;
    unsigned list : 6;                          // the column where the innermost list item's text starts
    unsigned quote : 3;                         // how many > deep
    unsigned paragraph : 1;
    unsigned lines : 6;                         // of the open paragraph, to go back to where it starts
    unsigned table : 1;
    unsigned comment : 1;
    unsigned front : 2;                         // in front matter: 1 for ---, 2 for +++
    unsigned html : 2;                          // in HTML: 1 up to a blank line, 2 up to </script> and the like
};
const unsigned MAX_LINES = 60;                  // longer paragraphs are colored in pieces

int pack(State s) { int n = 0; static_assert(sizeof s == sizeof n, ""); memcpy(&n, &s, sizeof n); return n; }
State unpack(int n) { State s; memcpy(&s, &n, sizeof s); return s; }

bool blank(char c) { return c == ' ' || c == '\t'; }
bool space(char c) { return blank(c) || c == '\n'; }
bool digit(char c) { return c >= '0' && c <= '9'; }
bool letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool punctuation(char c) { return c > ' ' && c < 127 && !digit(c) && !letter(c); }

enum Kind { SPACE, PUNCTUATION, WORD };
Kind kindOf(unsigned u) {
    if (u < 128) return u <= ' ' ? SPACE : punctuation((char)u) ? PUNCTUATION : WORD;
    if (u == 0xA0 || (u >= 0x2000 && u <= 0x200A) || u == 0x2028 || u == 0x2029 || u == 0x202F || u == 0x3000) return SPACE;
    if (u == 0xA1 || u == 0xA7 || u == 0xAB || u == 0xB6 || u == 0xB7 || u == 0xBB || u == 0xBF || (u >= 0x2010 && u <= 0x205E) ||
        (u >= 0x3001 && u <= 0x3003) || (u >= 0x3008 && u <= 0x3011)) return PUNCTUATION;
    return WORD;
}
Kind kindAt(const std::string &t, size_t i) {   // of the character that starts here
    if (i >= t.size()) return SPACE;
    unsigned char c = (unsigned char)t[i];
    auto next = [&](size_t k) { return i + k < t.size() ? (unsigned char)t[i + k] & 0x3Fu : 0u; };
    if (c < 0xC0) return c < 128 ? kindOf(c) : WORD;
    if (c < 0xE0) return kindOf((c & 0x1Fu) << 6 | next(1));
    if (c < 0xF0) return kindOf((c & 0x0Fu) << 12 | next(1) << 6 | next(2));
    return WORD;
}
Kind kindBefore(const std::string &t, size_t i) {
    if (!i) return SPACE;
    i--;
    while (i && ((unsigned char)t[i] & 0xC0) == 0x80) i--;
    return kindAt(t, i);
}

class Painter {
    IDocument *doc;
    Sci_Position from;                          // where styles begins
    std::string styles;

    // The open paragraph, without what is before its text on each line
    std::string text;
    std::vector<Sci_Position> where;            // where each byte of it is in the document

    std::string line;
    Sci_Position start = 0;                     // of this line

    void paint(size_t a, size_t b, int style) {  // part of this line
        std::fill(styles.begin() + (start - from) + (Sci_Position)a, styles.begin() + (start - from) + (Sci_Position)b, (char)style);
    }

    struct Run { size_t at; int size, used; char c; bool opens, closes; };   // of * or _ or ~

    // Where a link's (address "title") ends, or 0
    size_t address(size_t i) const {
        const std::string &t = text;
        auto skip = [&] { while (i < t.size() && space(t[i])) i++; };
        i++;
        skip();
        if (i < t.size() && t[i] == '<') {
            while (++i < t.size() && t[i] != '>' && t[i] != '\n') if (t[i] == '\\') i++;
            if (i >= t.size() || t[i] != '>') return 0;
            i++;
        } else {
            for (int depth = 0; i < t.size() && !space(t[i]); i++) {
                if (t[i] == '\\') i++;
                else if (t[i] == '(') depth++;
                else if (t[i] == ')' && !depth--) break;
            }
        }
        skip();
        if (i < t.size() && (t[i] == '"' || t[i] == '\'' || t[i] == '(')) {
            char end = t[i] == '(' ? ')' : t[i];
            while (++i < t.size() && t[i] != end) if (t[i] == '\\') i++;
            i++;
            skip();
        }
        return i < t.size() && t[i] == ')' ? i + 1 : 0;
    }

    // Where an HTML tag ends, or 0
    size_t tag(size_t i) const {
        const std::string &t = text;
        size_t limit = std::min(t.size(), i + 2000);
        i++;
        if (i < limit && t[i] == '/') i++;
        if (i >= limit || !letter(t[i])) return 0;
        while (i < limit && (letter(t[i]) || digit(t[i]) || t[i] == '-')) i++;
        if (i < limit && !space(t[i]) && t[i] != '>' && t[i] != '/') return 0;
        for (char quote = 0; i < limit; i++) {
            if (quote) { if (t[i] == quote) quote = 0; }
            else if (t[i] == '"' || t[i] == '\'') quote = t[i];
            else if (t[i] == '<') return 0;
            else if (t[i] == '>') return i + 1;
        }
        return 0;
    }

    // Colors the open paragraph and closes it. With a heading style, all of it is that.
    void flush(int heading = 0) {
        const std::string &t = text;
        if (t.empty()) return;
        std::string s(t.size(), (char)(heading ? heading : PLAIN));
        if (!heading) spans(s);
        for (size_t i = 0; i < t.size(); i++)
            if (t[i] != '\n') styles[(size_t)(where[i] - from)] = s[i];
        text.clear();
        where.clear();
    }

    void spans(std::string &s) const {
        const std::string &t = text;
        const size_t n = t.size();
        std::vector<Run> runs;
        std::vector<size_t> brackets;
        size_t noTicks[32] = {};                // no run of this many ` from here on
        bool noComment = false;
        auto fill = [&](size_t a, size_t b, int style) { std::fill(s.begin() + (Sci_Position)a, s.begin() + (Sci_Position)b, (char)style); };
        for (size_t i = 0; i < n;) {
            char c = t[i];
            size_t end = 0;
            if (c == '\\') { i += i + 1 < n && punctuation(t[i + 1]) ? 2 : 1; continue; }
            if (c == '`') {
                size_t size = 1;
                while (i + size < n && t[i + size] == '`') size++;
                if (size >= 32 || !noTicks[size]) {
                    for (size_t j = i + size; j < n && !end;) {
                        if (t[j] != '`') { j++; continue; }
                        size_t k = j;
                        while (k < n && t[k] == '`') k++;
                        if (k - j == size) end = k;
                        j = k;
                    }
                    if (!end && size < 32) noTicks[size] = 1;
                }
                if (end) fill(i, end, SCE_MARKDOWN_CODE);
                i = end ? end : i + size;
                continue;
            }
            if (c == '<') {
                if (!noComment && !t.compare(i, 4, "<!--")) {
                    end = t.find("-->", i + 4);
                    if (end != std::string::npos) { fill(i, end + 3, MARKDOWN_COMMENT); i = end + 3; continue; }
                    noComment = true;
                }
                size_t j = i + 1;
                bool address = false;
                while (j < n && j < i + 2000 && t[j] > ' ' && t[j] != '<' && t[j] != '>') address |= t[j] == ':' || t[j] == '@', j++;
                if (address && j < n && t[j] == '>' && letter(t[i + 1])) { fill(i, j + 1, SCE_MARKDOWN_LINK); i = j + 1; continue; }
                end = tag(i);
                i = end ? end : i + 1;          // HTML stays plain, and nothing in it counts
                continue;
            }
            if (c == '[') { brackets.push_back(i && t[i - 1] == '!' && (i < 2 || t[i - 2] != '\\') ? i - 1 : i); i++; continue; }
            if (c == ']') {
                if (brackets.empty()) { i++; continue; }
                size_t open = brackets.back();
                brackets.pop_back();
                size_t inside = open + (t[open] == '!' ? 2 : 1);
                if (i + 1 < n && t[i + 1] == '(') end = address(i + 1);
                if (!end && i + 1 < n && t[i + 1] == '[' && i > inside) {
                    size_t j = t.find_first_of("[]", i + 2);
                    if (j != std::string::npos && t[j] == ']') end = j + 1;
                }
                if (!end && inside < i && t[inside] == '^') end = i + 1;   // a footnote
                if (end) {
                    fill(open, end, SCE_MARKDOWN_LINK);
                    while (!runs.empty() && runs.back().at >= open) runs.pop_back();
                }
                i = end ? end : i + 1;
                continue;
            }
            if (c == 'h' && (!t.compare(i, 7, "http://") || !t.compare(i, 8, "https://")) && kindBefore(t, i) != WORD) {
                size_t j = i;
                while (j < n && !space(t[j]) && t[j] != '<' && t[j] != '`') j++;
                while (j > i && (strchr("?!.,:;*_~'\"]", t[j - 1]) ||
                       (t[j - 1] == ')' && std::count(t.begin() + (Sci_Position)i, t.begin() + (Sci_Position)j, ')') >
                                           std::count(t.begin() + (Sci_Position)i, t.begin() + (Sci_Position)j, '(')))) j--;
                if (brackets.empty()) fill(i, j, SCE_MARKDOWN_LINK);
                i = std::max(j, i + 1);
                continue;
            }
            if (c == '*' || c == '_' || c == '~') {
                size_t j = i;
                while (j < n && t[j] == c) j++;
                Kind before = kindBefore(t, i), after = kindAt(t, j);
                bool left = after != SPACE && (after != PUNCTUATION || before != WORD);
                bool right = before != SPACE && (before != PUNCTUATION || after != WORD);
                Run r = { i, (int)(j - i), 0, c, left, right };
                if (c == '_') {                 // not inside snake_case
                    r.opens = left && (!right || before == PUNCTUATION);
                    r.closes = right && (!left || after == PUNCTUATION);
                }
                if ((c != '~' || r.size == 2) && (r.opens || r.closes)) runs.push_back(r);
                i = j;
                continue;
            }
            i++;
        }

        // Pair them up, the way CommonMark does it
        std::vector<char> how(n);               // 1 bold, 2 italics, 4 struck, 8 the marks themselves
        std::vector<int> open;
        for (int k = 0; k < (int)runs.size(); k++) {
            Run &b = runs[(size_t)k];
            int whole = b.size;
            while (b.closes && b.size) {
                int found = (int)open.size() - 1;
                int limit = std::max(0, (int)open.size() - 200);
                for (; found >= limit; found--) {
                    const Run &a = runs[(size_t)open[(size_t)found]];
                    if (a.c == b.c && !((a.closes || b.opens) && (a.size + a.used + whole) % 3 == 0 &&
                                        ((a.size + a.used) % 3 || whole % 3))) break;
                }
                if (found < limit) break;
                Run &a = runs[(size_t)open[(size_t)found]];
                int size = a.size >= 2 && b.size >= 2 ? 2 : 1;
                size_t from1 = a.at + (size_t)a.size - (size_t)size, from2 = b.at + (size_t)b.used;
                char kind = b.c == '~' ? 4 : size == 2 ? 1 : 2;
                for (size_t i = from1 + (size_t)size; i < from2; i++) how[i] |= kind;
                for (int i = 0; i < size; i++) how[from1 + (size_t)i] |= 8, how[from2 + (size_t)i] |= 8;
                a.size -= size; a.used += size;
                b.size -= size; b.used += size;
                open.resize((size_t)found + (a.size ? 1 : 0));
            }
            if (b.opens && b.size) {
                b.at += (size_t)b.used;
                b.used = whole - b.size;
                open.push_back(k);
            }
        }
        for (size_t i = 0; i < n; i++)
            if (how[i] && s[i] == PLAIN)
                s[i] = (char)(how[i] & 8 ? MARKER : how[i] & 4 ? SCE_MARKDOWN_STRIKEOUT : how[i] == 3 ? MARKDOWN_STRONG_EMPHASIS :
                              how[i] == 1 ? SCE_MARKDOWN_STRONG1 : SCE_MARKDOWN_EM1);
    }

    size_t run(size_t i, char c) const { size_t j = i; while (j < line.size() && line[j] == c) j++; return j - i; }
    bool restBlank(size_t i) const { return line.find_first_not_of(" \t", i) == std::string::npos; }
    void skip(size_t &i, unsigned &column) const {
        for (; i < line.size() && blank(line[i]); i++) column += line[i] == '\t' ? 4 - column % 4 : 1;
    }

    bool rule(size_t i) const {                 // three or more of - * _ and nothing else
        char c = line[i];
        int n = 0;
        if (c != '-' && c != '*' && c != '_') return false;
        for (; i < line.size(); i++) if (line[i] == c) n++; else if (!blank(line[i])) return false;
        return n >= 3;
    }

    bool tableRule(size_t i) const {            // |---|:--:|
        return line.find('|', i) != std::string::npos && line.find("-", i) != std::string::npos &&
               line.find_first_not_of(" \t|:-", i) == std::string::npos;
    }

    // Where a - * + 1. or 1) ends, or 0
    size_t bullet(size_t i, bool &one) const {
        size_t j = i;
        one = true;
        if (line[i] == '-' || line[i] == '*' || line[i] == '+') j++;
        else {
            while (j < line.size() && j < i + 9 && digit(line[j])) j++;
            if (j == i || j >= line.size() || (line[j] != '.' && line[j] != ')')) return 0;
            one = j == i + 1 && line[i] == '1';
            j++;
        }
        return j == line.size() || blank(line[j]) ? j : 0;
    }

    // Whether HTML that Markdown leaves alone starts here, as in State
    unsigned html(size_t i, bool open) const {
        size_t j = i + 1;
        bool closing = j < line.size() && line[j] == '/';
        if (closing) j++;
        std::string name = " ";
        while (j < line.size() && (letter(line[j]) || digit(line[j]) || line[j] == '-')) name += (char)(line[j++] | 32);
        name += ' ';
        if (name.size() < 3 || !letter(name[1])) return !line.compare(i, 2, "<?") || !line.compare(i, 2, "<!") ? 1 : 0;
        if (j < line.size() && !blank(line[j]) && line[j] != '>' && line[j] != '/') return 0;
        if (!closing && strstr(" script pre style textarea ", name.c_str())) return 2;
        if (strstr(" address article aside base basefont blockquote body caption center col colgroup dd details dialog dir div dl dt "
                   "fieldset figcaption figure footer form frame frameset h1 h2 h3 h4 h5 h6 head header hr html iframe legend li link "
                   "main menu menuitem nav noframes ol optgroup option p param search section summary table tbody td tfoot th thead "
                   "title tr track ul ", name.c_str())) return 1;
        if (open) return 0;
        size_t end = line.find('>', j);         // any other tag, if it's alone on its line
        return end != std::string::npos && restBlank(end + 1) ? 1 : 0;
    }
    bool htmlEnds() const {
        for (size_t i = line.find("</"); i != std::string::npos; i = line.find("</", i + 2)) {
            std::string name;
            for (size_t j = i + 2; j < line.size() && letter(line[j]); j++) name += (char)(line[j] | 32);
            if (name == "script" || name == "pre" || name == "style" || name == "textarea") return true;
        }
        return false;
    }

    void block(State &s);

public:
    Painter(IDocument *d, Sci_Position at) : doc(d), from(at) {}
    void lines(Sci_Position first, Sci_Position end);
};

// Colors what this line decides by itself, and adds the rest to the open paragraph
void Painter::block(State &s) {
    size_t i = 0;
    unsigned column = 0, depth = 0;
    const size_t n = line.size();
    skip(i, column);
    while (depth < s.quote && i < n && line[i] == '>' && column < s.list + 4u + 60u * (depth == 0)) {
        paint(i, i + 1, SCE_MARKDOWN_BLOCKQUOTE);
        i++;
        if (i < n && line[i] == ' ') i++;
        column = 0;
        skip(i, column);
        depth++;
    }
    bool inside = depth == s.quote;             // still in the same quote
    auto close = [&] { flush(); s.paragraph = s.table = 0; s.lines = 0; };

    if (!inside) s.fence = s.comment = s.html = 0;
    if (s.comment) {
        size_t end = line.find("-->", i);
        s.comment = end == std::string::npos;
        paint(i, s.comment ? n : end + 3, MARKDOWN_COMMENT);
        return;
    }
    if (s.fence) {
        if (i < n && column < s.list) s.fence = 0;   // the list item it was in has ended
        else {
            size_t size = run(i, s.fence == 1 ? '`' : '~');
            paint(std::min(i, (size_t)s.list), n, SCE_MARKDOWN_CODEBK);
            if (size >= s.fenceSize && column < s.list + 4u && restBlank(i + size)) s.fence = 0;
            return;
        }
    }
    if (s.html == 2) { if (htmlEnds()) s.html = 0; return; }
    if (i == n) s.html = 0;
    if (s.html) return;
    if (i == n) {
        close();
        if (!inside) { s.quote = depth; s.list = 0; }
        return;
    }

    unsigned base = s.list;
    bool outside = !inside || column < base;    // of the innermost list item or quote
    if (outside) base = column;
    auto leave = [&] {                          // something new starts here
        close();
        if (!inside) { s.quote = depth; s.list = 0; inside = true; }
        else if (outside) s.list = column < 2 ? 0 : column;
        outside = false;
    };
    for (;;) {
        bool open = s.paragraph;
        if (column >= base + 4) {
            if (open) break;
            leave();
            paint(i, n, SCE_MARKDOWN_CODEBK);
            return;
        }
        char c = line[i];
        if (c == '>') {
            leave();
            paint(i, i + 1, SCE_MARKDOWN_BLOCKQUOTE);
            if (s.quote < 7) s.quote++;
            s.list = base = column = 0;
            i++;
            if (i < n && line[i] == ' ') i++;
            skip(i, column);
            if (i == n) return;
            continue;
        }
        if (c == '#') {
            size_t size = run(i, '#');
            if (size <= 6 && (i + size == n || blank(line[i + size]))) {
                leave();
                paint(i, i + size, MARKER);
                paint(i + size, n, SCE_MARKDOWN_HEADER1 + (int)size - 1);
                size_t end = line.find_last_not_of(" \t") + 1, tail = end;
                while (tail > i + size && line[tail - 1] == '#') tail--;
                if (tail < end && blank(line[tail - 1])) paint(tail, n, MARKER);
                return;
            }
        }
        if (open && !outside && !s.table && (c == '=' || c == '-') && restBlank(i + run(i, c)) && !text.empty()) {
            int style = c == '=' ? SCE_MARKDOWN_HEADER1 : SCE_MARKDOWN_HEADER2;
            flush(style);
            close();
            paint(i, n, MARKER);
            return;
        }
        if (rule(i)) {
            leave();
            paint(i, n, SCE_MARKDOWN_HRULE);
            return;
        }
        if (c == '`' || c == '~') {
            size_t size = run(i, c);
            if (size >= 3 && (c == '~' || line.find('`', i + size) == std::string::npos)) {
                leave();
                paint(i, n, SCE_MARKDOWN_CODEBK);
                s.fence = c == '`' ? 1 : 2;
                s.fenceSize = std::min(size, (size_t)63);
                return;
            }
        }
        bool one;
        size_t end = bullet(i, one);
        if (end && !(open && !outside && (!one || restBlank(end)))) {
            leave();
            paint(i, end, digit(c) ? SCE_MARKDOWN_OLIST_ITEM : SCE_MARKDOWN_ULIST_ITEM);
            unsigned after = column + (unsigned)(end - i);
            i = end;
            column = after;
            skip(i, column);
            s.list = base = std::min(63u, column > after + 4 || i == n ? after + 1 : column);
            if (i == n) return;
            if (i + 3 < n && line[i] == '[' && strchr(" xX", line[i + 1]) && line[i + 2] == ']' && blank(line[i + 3])) {
                paint(i, i + 3, MARKER);        // a task
                i += 3;
                break;
            }
            continue;
        }
        if (c == '<' && !line.compare(i, 4, "<!--")) {
            size_t over = line.find("-->", i + 4);
            if (over == std::string::npos || restBlank(over + 3)) {
                leave();
                paint(i, n, MARKDOWN_COMMENT);
                s.comment = over == std::string::npos;
                return;
            }
        }
        if (c == '<') {
            if (unsigned kind = html(i, open)) {
                leave();
                s.html = kind == 2 && htmlEnds() ? 0 : kind;
                return;
            }
        }
        if (c == '[' && !open) {
            size_t over = line.find(']', i + 2);
            if (over != std::string::npos && over + 1 < n && line[over + 1] == ':') {
                leave();
                bool note = line[i + 1] == '^';
                paint(i, note ? over + 2 : n, SCE_MARKDOWN_LINK);
                if (!note) return;
                i = over + 2;
            }
        }
        break;
    }

    // Text
    if (!s.paragraph) leave();
    if (s.lines == 1 && !s.table && !outside && tableRule(i) && text.find('|') != std::string::npos) {
        flush();
        s.table = 1;
        s.lines = 0;
        paint(i, n, MARKER);
        return;
    }
    s.paragraph = 1;
    for (size_t k = i; k < n; k++) { text += line[k]; where.push_back(start + (Sci_Position)k); }
    text += '\n';
    where.push_back(start + (Sci_Position)n);
    s.lines = s.lines + 1;
    if (s.table || s.lines >= MAX_LINES) { flush(); s.lines = 0; }
}

void Painter::lines(Sci_Position first, Sci_Position end) {
    const Sci_Position length = doc->Length();
    State s = first ? unpack(doc->GetLineState(first - 1)) : State{};
    start = doc->LineStart(first);
    for (Sci_Position at = first;; at++) {
        // Go past the end if needed, to see the paragraph to its end
        if (start >= length || (start >= end && text.empty())) break;
        Sci_Position stop = doc->LineEnd(at), next = doc->LineStart(at + 1);
        if (next <= start) next = length;
        line.resize((size_t)(stop - start));
        if (!line.empty()) doc->GetCharRange(&line[0], start, stop - start);
        styles.resize((size_t)(next - from));
        if (at == 0 && (line == "---" || line == "+++")) {
            // Front matter, and not just a rule, if a name follows
            std::string second((size_t)std::min(length - next, (Sci_Position)200), 0);
            if (!second.empty()) doc->GetCharRange(&second[0], next, (Sci_Position)second.size());
            size_t k = second.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-\"'");
            char want = line[0] == '-' ? ':' : '=';
            if (k != std::string::npos) {
                size_t m = second.find_first_not_of(' ', k);
                if ((k && m != std::string::npos && second[m] == want) || second[0] == '#' || second[0] == '[') s.front = want == ':' ? 1 : 2;
            }
            if (s.front) { paint(0, line.size(), SCE_MARKDOWN_FRONT_MARK); goto done; }
        }
        if (s.front) {
            if (line == (s.front == 1 ? "---" : "+++") || (s.front == 1 && line == "...")) {
                paint(0, line.size(), SCE_MARKDOWN_FRONT_MARK);
                s.front = 0;
            } else {
                size_t k = line.find(s.front == 1 ? ':' : '='), c = line.find_first_not_of(" \t");
                if (c != std::string::npos && line[c] == '#') paint(c, line.size(), MARKDOWN_COMMENT);
                else if (k != std::string::npos && line[c] != '"') paint(c, k, SCE_MARKDOWN_FRONT_KEY);
            }
            goto done;
        }
        block(s);
    done:
        doc->SetLineState(at, pack(s));
        start = next;
    }
    flush();
    doc->StartStyling(from);
    if (!styles.empty()) doc->SetStyles((Sci_Position)styles.size(), styles.data());
}

class MarkdownLexer : public Lexilla::DefaultLexer {
public:
    MarkdownLexer() : DefaultLexer("markdown", SCLEX_MARKDOWN) {}
    void SCI_METHOD Lex(Sci_PositionU at, Sci_Position length, int, IDocument *doc) override {
        Sci_Position line = doc->LineFromPosition((Sci_Position)at), end = (Sci_Position)at + length;
        // Back to the start of the paragraph, as what was typed can change what comes before it
        if (line > 0) line -= std::min(line, (Sci_Position)unpack(doc->GetLineState(line - 1)).lines);
        if (line == 1) line = 0;                // the second line decides about front matter
        Painter(doc, doc->LineStart(line)).lines(line, end);
    }
    static Scintilla::ILexer5 *create() { return new MarkdownLexer; }
};

}

extern const Lexilla::LexerModule markdownLexer;
const Lexilla::LexerModule markdownLexer(SCLEX_MARKDOWN, MarkdownLexer::create, "markdown");
