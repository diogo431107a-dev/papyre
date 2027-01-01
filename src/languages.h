// Copyright (C) 2026 Diro <diro@gansoazul.com.br>
// Part of Papyre, free software under the GNU GPL, version 3 or later.

// Which Lexilla lexer colors a file, going by its name, and what each of the lexer's styles means
#pragma once

namespace Lexilla { class LexerModule; }

// What a piece of text is. looks gives each one its color. Lexilla's styles end
// at 127, so in a Language's paint a number from here on starts the list of styles it covers.
enum Paint : unsigned char {
    PAINT_END = 200,
    COMMENT, STRING, ESCAPE, NUMBER, KEYWORD, TYPE, NAME, PREPROCESSOR, VARIABLE, TAG, ATTRIBUTE, LINK,
    HEADING, STRONG, EMPHASIS, STRONG_EMPHASIS, STRUCK, CODE, MARK, ADDED, REMOVED, MISTAKE,
    PAINTS
};

// Styles that Papyre's Markdown lexer has on top of Lexilla's
enum { MARKDOWN_STRONG_EMPHASIS = 25, MARKDOWN_COMMENT };

struct Look {
    unsigned char red, green, blue;
    bool bold, italic;
};
extern const Look looks[PAINTS - PAINT_END];    // for paint p, looks[p - PAINT_END]

struct Language {
    const char *files;                          // extensions and whole names, in lower case: " .py .pyw "
    const Lexilla::LexerModule *lexer;
    const unsigned char *paint;
    const char *const *words;                   // the lexer's keyword lists, up to a null
    const char *options;                        // "name=value name=value", or null
};

// The language of a file with this name, in lower case and without its folder, or null for plain text
const Language *languageOf(const char *name);
