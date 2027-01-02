// Copyright (C) 2026 Diro <diro@gansoazul.com.br>
// Part of Papyre, free software under the GNU GPL, version 3 or later.

#include <cstring>
#include <cwchar>
#include "ILexer.h"
#include "LexerModule.h"
#include "SciLexer.h"
#include "languages.h"

// Only these lexers end up in the program
#define LEXERS(X) \
    X(Ada) X(As) X(Asciidoc) X(Asm) X(Bash) X(Batch) X(BibTeX) X(Caml) X(Cmake) X(CoffeeScript) X(CPP) X(Css) X(D) \
    X(Dart) X(Diff) X(Erlang) X(Fortran) X(FSharp) X(Haskell) X(HTML) X(JSON) X(Julia) X(Latex) X(LISP) X(Lua) X(Make) \
    X(Nim) X(Pascal) X(Perl) X(PowerShell) X(Props) X(Python) X(R) X(Registry) X(Ruby) X(Rust) X(SQL) \
    X(TCL) X(TOML) X(VB) X(VBScript) X(Verilog) X(VHDL) X(XML) X(YAML) X(Zig)
#define X(name) extern const Lexilla::LexerModule lm##name;
LEXERS(X)
#undef X
extern const Lexilla::LexerModule markdownLexer;    // ours, in markdown.cpp

// ---- The colors, on white ----

const Look looks[PAINTS - PAINT_END] = {
    {},                                         // PAINT_END
    { 0x4F, 0x7A, 0x4F, false, false },         // COMMENT
    { 0xA3, 0x3B, 0x20, false, false },         // STRING
    { 0xB3, 0x59, 0x00, false, false },         // ESCAPE
    { 0x0B, 0x72, 0x85, false, false },         // NUMBER
    { 0x1F, 0x4F, 0xBF, false, false },         // KEYWORD
    { 0x7B, 0x3F, 0xA0, false, false },         // TYPE
    { 0x7A, 0x52, 0x00, false, false },         // NAME
    { 0x8A, 0x4B, 0x2A, false, false },         // PREPROCESSOR
    { 0x8A, 0x2C, 0x5A, false, false },         // VARIABLE
    { 0x1F, 0x4F, 0xBF, false, false },         // TAG
    { 0x7A, 0x52, 0x00, false, false },         // ATTRIBUTE
    { 0x0B, 0x62, 0xA8, false, false },         // LINK
    { 0xA8, 0x40, 0x0F, true, false },          // HEADING
    { 0x00, 0x00, 0x00, true, false },          // STRONG
    { 0x00, 0x00, 0x00, false, true },          // EMPHASIS
    { 0x00, 0x00, 0x00, true, true },           // STRONG_EMPHASIS
    { 0x76, 0x76, 0x76, false, false },         // STRUCK
    { 0x7B, 0x3F, 0xA0, false, false },         // CODE
    { 0x76, 0x76, 0x76, false, false },         // MARK
    { 0x2E, 0x7D, 0x32, false, false },         // ADDED
    { 0xB3, 0x26, 0x1E, false, false },         // REMOVED
    { 0xD0, 0x00, 0x00, false, false },         // MISTAKE
};

typedef const unsigned char Paints[];
typedef const char *const Words[];

// ---- What the styles mean ----

static Paints cPaint = {
    COMMENT, SCE_C_COMMENT, SCE_C_COMMENTLINE, SCE_C_COMMENTDOC, SCE_C_COMMENTLINEDOC, SCE_C_COMMENTDOCKEYWORD,
        SCE_C_COMMENTDOCKEYWORDERROR, SCE_C_PREPROCESSORCOMMENT, SCE_C_PREPROCESSORCOMMENTDOC, SCE_C_TASKMARKER,
    STRING, SCE_C_STRING, SCE_C_CHARACTER, SCE_C_VERBATIM, SCE_C_REGEX, SCE_C_STRINGRAW, SCE_C_TRIPLEVERBATIM,
        SCE_C_HASHQUOTEDSTRING, SCE_C_STRINGEOL,
    ESCAPE, SCE_C_ESCAPESEQUENCE,
    NUMBER, SCE_C_NUMBER, SCE_C_USERLITERAL, SCE_C_UUID,
    KEYWORD, SCE_C_WORD,
    TYPE, SCE_C_WORD2, SCE_C_GLOBALCLASS,
    PREPROCESSOR, SCE_C_PREPROCESSOR,
    PAINT_END };
static Paints pythonPaint = {
    COMMENT, SCE_P_COMMENTLINE, SCE_P_COMMENTBLOCK,
    STRING, SCE_P_STRING, SCE_P_CHARACTER, SCE_P_TRIPLE, SCE_P_TRIPLEDOUBLE, SCE_P_STRINGEOL, SCE_P_FSTRING,
        SCE_P_FCHARACTER, SCE_P_FTRIPLE, SCE_P_FTRIPLEDOUBLE,
    NUMBER, SCE_P_NUMBER, KEYWORD, SCE_P_WORD, TYPE, SCE_P_WORD2, SCE_P_CLASSNAME, NAME, SCE_P_DEFNAME,
    PREPROCESSOR, SCE_P_DECORATOR, PAINT_END };
static Paints markdownPaint = {
    HEADING, SCE_MARKDOWN_HEADER1, SCE_MARKDOWN_HEADER2, SCE_MARKDOWN_HEADER3, SCE_MARKDOWN_HEADER4, SCE_MARKDOWN_HEADER5,
        SCE_MARKDOWN_HEADER6,
    STRONG, SCE_MARKDOWN_STRONG1, SCE_MARKDOWN_STRONG2, EMPHASIS, SCE_MARKDOWN_EM1, SCE_MARKDOWN_EM2,
    STRONG_EMPHASIS, MARKDOWN_STRONG_EMPHASIS, COMMENT, MARKDOWN_COMMENT,
    STRUCK, SCE_MARKDOWN_STRIKEOUT,
    MARK, SCE_MARKDOWN_PRECHAR, SCE_MARKDOWN_ULIST_ITEM, SCE_MARKDOWN_OLIST_ITEM, SCE_MARKDOWN_BLOCKQUOTE, SCE_MARKDOWN_HRULE,
        SCE_MARKDOWN_FRONT_MARK,
    LINK, SCE_MARKDOWN_LINK, CODE, SCE_MARKDOWN_CODE, SCE_MARKDOWN_CODE2, SCE_MARKDOWN_CODEBK,
    ATTRIBUTE, SCE_MARKDOWN_FRONT_KEY, PAINT_END };
static Paints asciidocPaint = {
    HEADING, SCE_ASCIIDOC_HEADER1, SCE_ASCIIDOC_HEADER2, SCE_ASCIIDOC_HEADER3, SCE_ASCIIDOC_HEADER4, SCE_ASCIIDOC_HEADER5,
        SCE_ASCIIDOC_HEADER6,
    STRONG, SCE_ASCIIDOC_STRONG1, SCE_ASCIIDOC_STRONG2, EMPHASIS, SCE_ASCIIDOC_EM1, SCE_ASCIIDOC_EM2,
    MARK, SCE_ASCIIDOC_ULIST_ITEM, SCE_ASCIIDOC_OLIST_ITEM, SCE_ASCIIDOC_BLOCKQUOTE,
    LINK, SCE_ASCIIDOC_LINK, CODE, SCE_ASCIIDOC_CODEBK, SCE_ASCIIDOC_PASSBK, SCE_ASCIIDOC_LITERAL, SCE_ASCIIDOC_LITERALBK,
    COMMENT, SCE_ASCIIDOC_COMMENT, SCE_ASCIIDOC_COMMENTBK, ATTRIBUTE, SCE_ASCIIDOC_ATTRIB, STRING, SCE_ASCIIDOC_ATTRIBVAL,
    PREPROCESSOR, SCE_ASCIIDOC_MACRO, PAINT_END };
static Paints htmlPaint = {
    TAG, SCE_H_TAG, SCE_H_TAGUNKNOWN, SCE_H_TAGEND,
    ATTRIBUTE, SCE_H_ATTRIBUTE, SCE_H_ATTRIBUTEUNKNOWN,
    STRING, SCE_H_DOUBLESTRING, SCE_H_SINGLESTRING, SCE_H_VALUE, SCE_H_SGML_DOUBLESTRING, SCE_H_SGML_SIMPLESTRING,
        SCE_HJ_DOUBLESTRING, SCE_HJ_SINGLESTRING, SCE_HJ_STRINGEOL, SCE_HJ_REGEX, SCE_HJ_TEMPLATELITERAL,
        SCE_HPHP_HSTRING, SCE_HPHP_SIMPLESTRING, SCE_HBA_STRING, SCE_HBA_STRINGEOL, SCE_HP_STRING, SCE_HP_CHARACTER,
        SCE_HP_TRIPLE, SCE_HP_TRIPLEDOUBLE,
    NUMBER, SCE_H_NUMBER, SCE_H_ENTITY, SCE_HJ_NUMBER, SCE_HPHP_NUMBER, SCE_HBA_NUMBER, SCE_HP_NUMBER,
    COMMENT, SCE_H_COMMENT, SCE_H_XCCOMMENT, SCE_H_SGML_COMMENT, SCE_HJ_COMMENT, SCE_HJ_COMMENTLINE, SCE_HJ_COMMENTDOC,
        SCE_HPHP_COMMENT, SCE_HPHP_COMMENTLINE, SCE_HBA_COMMENTLINE, SCE_HP_COMMENTLINE,
    PREPROCESSOR, SCE_H_XMLSTART, SCE_H_XMLEND, SCE_H_ASP, SCE_H_ASPAT, SCE_H_QUESTION, SCE_H_SGML_DEFAULT, SCE_H_SGML_COMMAND,
        SCE_H_SGML_1ST_PARAM, SCE_H_SGML_SPECIAL, SCE_H_SGML_ENTITY, SCE_H_SGML_BLOCK_DEFAULT,
    KEYWORD, SCE_HJ_KEYWORD, SCE_HPHP_WORD, SCE_HBA_WORD, SCE_HP_WORD,
    VARIABLE, SCE_HPHP_VARIABLE, SCE_HPHP_HSTRING_VARIABLE, SCE_HPHP_COMPLEX_VARIABLE,
    NAME, SCE_HP_DEFNAME, TYPE, SCE_HP_CLASSNAME, PAINT_END };
static Paints cssPaint = {
    TAG, SCE_CSS_TAG, NAME, SCE_CSS_CLASS, SCE_CSS_ID, SCE_CSS_ATTRIBUTE,
    TYPE, SCE_CSS_PSEUDOCLASS, SCE_CSS_UNKNOWN_PSEUDOCLASS, SCE_CSS_PSEUDOELEMENT, SCE_CSS_EXTENDED_PSEUDOCLASS,
        SCE_CSS_EXTENDED_PSEUDOELEMENT,
    ATTRIBUTE, SCE_CSS_IDENTIFIER, SCE_CSS_UNKNOWN_IDENTIFIER, SCE_CSS_IDENTIFIER2, SCE_CSS_IDENTIFIER3, SCE_CSS_EXTENDED_IDENTIFIER,
    COMMENT, SCE_CSS_COMMENT, STRING, SCE_CSS_DOUBLESTRING, SCE_CSS_SINGLESTRING,
    KEYWORD, SCE_CSS_IMPORTANT, SCE_CSS_DIRECTIVE, SCE_CSS_GROUP_RULE, VARIABLE, SCE_CSS_VARIABLE, PAINT_END };
static Paints sqlPaint = {
    COMMENT, SCE_SQL_COMMENT, SCE_SQL_COMMENTLINE, SCE_SQL_COMMENTDOC, SCE_SQL_COMMENTLINEDOC, SCE_SQL_COMMENTDOCKEYWORD,
        SCE_SQL_COMMENTDOCKEYWORDERROR, SCE_SQL_SQLPLUS_COMMENT,
    NUMBER, SCE_SQL_NUMBER, KEYWORD, SCE_SQL_WORD, TYPE, SCE_SQL_WORD2, STRING, SCE_SQL_STRING, SCE_SQL_CHARACTER, SCE_SQL_QOPERATOR,
    PAINT_END };
static Paints jsonPaint = {
    NUMBER, SCE_JSON_NUMBER, STRING, SCE_JSON_STRING, SCE_JSON_STRINGEOL, SCE_JSON_URI, SCE_JSON_COMPACTIRI,
    ATTRIBUTE, SCE_JSON_PROPERTYNAME, ESCAPE, SCE_JSON_ESCAPESEQUENCE, COMMENT, SCE_JSON_LINECOMMENT, SCE_JSON_BLOCKCOMMENT,
    KEYWORD, SCE_JSON_KEYWORD, SCE_JSON_LDKEYWORD, MISTAKE, SCE_JSON_ERROR, PAINT_END };
static Paints yamlPaint = {
    COMMENT, SCE_YAML_COMMENT, ATTRIBUTE, SCE_YAML_IDENTIFIER, KEYWORD, SCE_YAML_KEYWORD, NUMBER, SCE_YAML_NUMBER,
    VARIABLE, SCE_YAML_REFERENCE, MARK, SCE_YAML_DOCUMENT, STRING, SCE_YAML_TEXT, MISTAKE, SCE_YAML_ERROR, PAINT_END };
static Paints tomlPaint = {
    COMMENT, SCE_TOML_COMMENT, KEYWORD, SCE_TOML_KEYWORD, NUMBER, SCE_TOML_NUMBER, SCE_TOML_DATETIME,
    HEADING, SCE_TOML_TABLE, ATTRIBUTE, SCE_TOML_KEY, MISTAKE, SCE_TOML_ERROR, ESCAPE, SCE_TOML_ESCAPECHAR,
    STRING, SCE_TOML_STRING_SQ, SCE_TOML_STRING_DQ, SCE_TOML_TRIPLE_STRING_SQ, SCE_TOML_TRIPLE_STRING_DQ, SCE_TOML_STRINGEOL,
    PAINT_END };
static Paints propsPaint = {
    COMMENT, SCE_PROPS_COMMENT, HEADING, SCE_PROPS_SECTION, ATTRIBUTE, SCE_PROPS_KEY, VARIABLE, SCE_PROPS_DEFVAL, PAINT_END };
static Paints registryPaint = {
    COMMENT, SCE_REG_COMMENT, ATTRIBUTE, SCE_REG_VALUENAME, STRING, SCE_REG_STRING, SCE_REG_STRING_GUID, NUMBER, SCE_REG_HEXDIGIT,
    TYPE, SCE_REG_VALUETYPE, HEADING, SCE_REG_ADDEDKEY, SCE_REG_KEYPATH_GUID, REMOVED, SCE_REG_DELETEDKEY,
    ESCAPE, SCE_REG_ESCAPED, VARIABLE, SCE_REG_PARAMETER, PAINT_END };
static Paints diffPaint = {
    COMMENT, SCE_DIFF_COMMENT, KEYWORD, SCE_DIFF_COMMAND, HEADING, SCE_DIFF_HEADER, NUMBER, SCE_DIFF_POSITION,
    REMOVED, SCE_DIFF_DELETED, SCE_DIFF_PATCH_DELETE, SCE_DIFF_REMOVED_PATCH_ADD,
    ADDED, SCE_DIFF_ADDED, SCE_DIFF_PATCH_ADD, SCE_DIFF_REMOVED_PATCH_DELETE, NAME, SCE_DIFF_CHANGED, PAINT_END };
static Paints latexPaint = {
    KEYWORD, SCE_L_COMMAND, SCE_L_SHORTCMD, TAG, SCE_L_TAG, SCE_L_TAG2, NUMBER, SCE_L_MATH, SCE_L_MATH2,
    COMMENT, SCE_L_COMMENT, SCE_L_COMMENT2, CODE, SCE_L_VERBATIM, ESCAPE, SCE_L_SPECIAL, ATTRIBUTE, SCE_L_CMDOPT,
    MISTAKE, SCE_L_ERROR, PAINT_END };
static Paints bibtexPaint = {
    KEYWORD, SCE_BIBTEX_ENTRY, SCE_BIBTEX_UNKNOWN_ENTRY, NAME, SCE_BIBTEX_KEY, ATTRIBUTE, SCE_BIBTEX_PARAMETER,
    STRING, SCE_BIBTEX_VALUE, COMMENT, SCE_BIBTEX_COMMENT, PAINT_END };
static Paints rustPaint = {
    COMMENT, SCE_RUST_COMMENTBLOCK, SCE_RUST_COMMENTLINE, SCE_RUST_COMMENTBLOCKDOC, SCE_RUST_COMMENTLINEDOC,
    NUMBER, SCE_RUST_NUMBER, KEYWORD, SCE_RUST_WORD, TYPE, SCE_RUST_WORD2, VARIABLE, SCE_RUST_LIFETIME,
    PREPROCESSOR, SCE_RUST_MACRO,
    STRING, SCE_RUST_STRING, SCE_RUST_STRINGR, SCE_RUST_CHARACTER, SCE_RUST_BYTESTRING, SCE_RUST_BYTESTRINGR,
        SCE_RUST_BYTECHARACTER, SCE_RUST_CSTRING, SCE_RUST_CSTRINGR,
    MISTAKE, SCE_RUST_LEXERROR, PAINT_END };
static Paints shellPaint = {
    COMMENT, SCE_SH_COMMENTLINE, NUMBER, SCE_SH_NUMBER, KEYWORD, SCE_SH_WORD,
    STRING, SCE_SH_STRING, SCE_SH_CHARACTER, SCE_SH_HERE_Q, VARIABLE, SCE_SH_SCALAR, SCE_SH_PARAM,
    PREPROCESSOR, SCE_SH_BACKTICKS, SCE_SH_HERE_DELIM, MISTAKE, SCE_SH_ERROR, PAINT_END };
static Paints perlPaint = {
    COMMENT, SCE_PL_COMMENTLINE, SCE_PL_POD, SCE_PL_POD_VERB, SCE_PL_DATASECTION, NUMBER, SCE_PL_NUMBER, KEYWORD, SCE_PL_WORD,
    STRING, SCE_PL_STRING, SCE_PL_CHARACTER, SCE_PL_REGEX, SCE_PL_REGSUBST, SCE_PL_LONGQUOTE, SCE_PL_BACKTICKS, SCE_PL_HERE_Q,
        SCE_PL_HERE_QQ, SCE_PL_HERE_QX, SCE_PL_STRING_Q, SCE_PL_STRING_QQ, SCE_PL_STRING_QX, SCE_PL_STRING_QR, SCE_PL_STRING_QW,
        SCE_PL_XLAT, SCE_PL_FORMAT,
    VARIABLE, SCE_PL_SCALAR, SCE_PL_ARRAY, SCE_PL_HASH, SCE_PL_SYMBOLTABLE, SCE_PL_STRING_VAR, SCE_PL_REGEX_VAR,
        SCE_PL_REGSUBST_VAR, SCE_PL_BACKTICKS_VAR, SCE_PL_HERE_QQ_VAR, SCE_PL_HERE_QX_VAR, SCE_PL_STRING_QQ_VAR,
        SCE_PL_STRING_QX_VAR, SCE_PL_STRING_QR_VAR,
    PREPROCESSOR, SCE_PL_PREPROCESSOR, SCE_PL_HERE_DELIM, SCE_PL_SUB_PROTOTYPE, NAME, SCE_PL_FORMAT_IDENT,
    MISTAKE, SCE_PL_ERROR, PAINT_END };
static Paints rubyPaint = {
    COMMENT, SCE_RB_COMMENTLINE, SCE_RB_POD, SCE_RB_DATASECTION, NUMBER, SCE_RB_NUMBER, KEYWORD, SCE_RB_WORD, SCE_RB_WORD_DEMOTED,
    STRING, SCE_RB_STRING, SCE_RB_CHARACTER, SCE_RB_REGEX, SCE_RB_BACKTICKS, SCE_RB_HERE_Q, SCE_RB_HERE_QQ, SCE_RB_HERE_QX,
        SCE_RB_STRING_Q, SCE_RB_STRING_QQ, SCE_RB_STRING_QX, SCE_RB_STRING_QR, SCE_RB_STRING_QW, SCE_RB_STRING_W, SCE_RB_STRING_I,
        SCE_RB_STRING_QI, SCE_RB_STRING_QS,
    TYPE, SCE_RB_CLASSNAME, SCE_RB_MODULE_NAME, NAME, SCE_RB_DEFNAME, ATTRIBUTE, SCE_RB_SYMBOL,
    VARIABLE, SCE_RB_GLOBAL, SCE_RB_INSTANCE_VAR, SCE_RB_CLASS_VAR, PREPROCESSOR, SCE_RB_HERE_DELIM,
    MISTAKE, SCE_RB_ERROR, PAINT_END };
static Paints luaPaint = {
    COMMENT, SCE_LUA_COMMENT, SCE_LUA_COMMENTLINE, SCE_LUA_COMMENTDOC, NUMBER, SCE_LUA_NUMBER, KEYWORD, SCE_LUA_WORD,
    STRING, SCE_LUA_STRING, SCE_LUA_CHARACTER, SCE_LUA_LITERALSTRING, SCE_LUA_STRINGEOL, TYPE, SCE_LUA_WORD2,
    PREPROCESSOR, SCE_LUA_LABEL, PAINT_END };
static Paints rPaint = {
    COMMENT, SCE_R_COMMENT, KEYWORD, SCE_R_KWORD, TYPE, SCE_R_BASEKWORD, NUMBER, SCE_R_NUMBER,
    STRING, SCE_R_STRING, SCE_R_STRING2, SCE_R_RAWSTRING, SCE_R_RAWSTRING2, ESCAPE, SCE_R_ESCAPESEQUENCE,
    VARIABLE, SCE_R_BACKTICKS, PREPROCESSOR, SCE_R_INFIX, MISTAKE, SCE_R_INFIXEOL, PAINT_END };
static Paints juliaPaint = {
    COMMENT, SCE_JULIA_COMMENT, SCE_JULIA_DOCSTRING, NUMBER, SCE_JULIA_NUMBER, KEYWORD, SCE_JULIA_KEYWORD1,
    TYPE, SCE_JULIA_KEYWORD2, SCE_JULIA_TYPEANNOT,
    STRING, SCE_JULIA_CHAR, SCE_JULIA_STRING, SCE_JULIA_STRINGLITERAL, SCE_JULIA_COMMAND, SCE_JULIA_COMMANDLITERAL,
    VARIABLE, SCE_JULIA_STRINGINTERP, ATTRIBUTE, SCE_JULIA_SYMBOL, PREPROCESSOR, SCE_JULIA_MACRO,
    MISTAKE, SCE_JULIA_LEXERROR, PAINT_END };
static Paints powershellPaint = {
    COMMENT, SCE_POWERSHELL_COMMENT, SCE_POWERSHELL_COMMENTSTREAM, SCE_POWERSHELL_COMMENTDOCKEYWORD,
    STRING, SCE_POWERSHELL_STRING, SCE_POWERSHELL_CHARACTER, SCE_POWERSHELL_HERE_STRING, SCE_POWERSHELL_HERE_CHARACTER,
    NUMBER, SCE_POWERSHELL_NUMBER, VARIABLE, SCE_POWERSHELL_VARIABLE, KEYWORD, SCE_POWERSHELL_KEYWORD,
    NAME, SCE_POWERSHELL_CMDLET, SCE_POWERSHELL_ALIAS, SCE_POWERSHELL_FUNCTION, PAINT_END };
static Paints batchPaint = {
    COMMENT, SCE_BAT_COMMENT, SCE_BAT_AFTER_LABEL, KEYWORD, SCE_BAT_WORD, NAME, SCE_BAT_LABEL, PREPROCESSOR, SCE_BAT_HIDE,
    VARIABLE, SCE_BAT_IDENTIFIER, PAINT_END };
static Paints makePaint = {
    COMMENT, SCE_MAKE_COMMENT, PREPROCESSOR, SCE_MAKE_PREPROCESSOR, VARIABLE, SCE_MAKE_IDENTIFIER, NAME, SCE_MAKE_TARGET,
    MISTAKE, SCE_MAKE_IDEOL, PAINT_END };
static Paints cmakePaint = {
    COMMENT, SCE_CMAKE_COMMENT, STRING, SCE_CMAKE_STRINGDQ, SCE_CMAKE_STRINGLQ, SCE_CMAKE_STRINGRQ, KEYWORD, SCE_CMAKE_COMMANDS,
        SCE_CMAKE_WHILEDEF, SCE_CMAKE_FOREACHDEF, SCE_CMAKE_IFDEFINEDEF, SCE_CMAKE_MACRODEF,
    TYPE, SCE_CMAKE_PARAMETERS, VARIABLE, SCE_CMAKE_VARIABLE, SCE_CMAKE_STRINGVAR, NUMBER, SCE_CMAKE_NUMBER, PAINT_END };
static Paints haskellPaint = {
    KEYWORD, SCE_HA_KEYWORD, SCE_HA_RESERVED_OPERATOR, NUMBER, SCE_HA_NUMBER, STRING, SCE_HA_STRING, SCE_HA_CHARACTER, SCE_HA_STRINGEOL,
    TYPE, SCE_HA_CLASS, SCE_HA_MODULE, SCE_HA_CAPITAL, SCE_HA_DATA, SCE_HA_INSTANCE, SCE_HA_IMPORT,
    COMMENT, SCE_HA_COMMENTLINE, SCE_HA_COMMENTBLOCK, SCE_HA_COMMENTBLOCK2, SCE_HA_COMMENTBLOCK3,
    PREPROCESSOR, SCE_HA_PRAGMA, SCE_HA_PREPROCESSOR, PAINT_END };
static Paints camlPaint = {
    KEYWORD, SCE_CAML_KEYWORD, TYPE, SCE_CAML_KEYWORD2, SCE_CAML_KEYWORD3, NAME, SCE_CAML_TAGNAME, PREPROCESSOR, SCE_CAML_LINENUM,
    NUMBER, SCE_CAML_NUMBER, STRING, SCE_CAML_CHAR, SCE_CAML_STRING,
    COMMENT, SCE_CAML_COMMENT, SCE_CAML_COMMENT1, SCE_CAML_COMMENT2, SCE_CAML_COMMENT3, PAINT_END };
static Paints lispPaint = {
    COMMENT, SCE_LISP_COMMENT, SCE_LISP_MULTI_COMMENT, NUMBER, SCE_LISP_NUMBER, KEYWORD, SCE_LISP_KEYWORD,
    TYPE, SCE_LISP_KEYWORD_KW, ATTRIBUTE, SCE_LISP_SYMBOL, STRING, SCE_LISP_STRING, SCE_LISP_STRINGEOL,
    PREPROCESSOR, SCE_LISP_SPECIAL, PAINT_END };
static Paints fsharpPaint = {
    KEYWORD, SCE_FSHARP_KEYWORD, TYPE, SCE_FSHARP_KEYWORD3, NAME, SCE_FSHARP_KEYWORD2, COMMENT, SCE_FSHARP_COMMENT, SCE_FSHARP_COMMENTLINE,
    PREPROCESSOR, SCE_FSHARP_PREPROCESSOR, SCE_FSHARP_LINENUM, SCE_FSHARP_ATTRIBUTE, SCE_FSHARP_QUOTATION, NUMBER, SCE_FSHARP_NUMBER,
    STRING, SCE_FSHARP_CHARACTER, SCE_FSHARP_STRING, SCE_FSHARP_VERBATIM, ESCAPE, SCE_FSHARP_FORMAT_SPEC, PAINT_END };
static Paints erlangPaint = {
    COMMENT, SCE_ERLANG_COMMENT, SCE_ERLANG_COMMENT_FUNCTION, SCE_ERLANG_COMMENT_MODULE, SCE_ERLANG_COMMENT_DOC,
        SCE_ERLANG_COMMENT_DOC_MACRO,
    VARIABLE, SCE_ERLANG_VARIABLE, NUMBER, SCE_ERLANG_NUMBER, KEYWORD, SCE_ERLANG_KEYWORD, STRING, SCE_ERLANG_STRING, SCE_ERLANG_CHARACTER,
    NAME, SCE_ERLANG_FUNCTION_NAME, TYPE, SCE_ERLANG_RECORD, SCE_ERLANG_RECORD_QUOTED, SCE_ERLANG_BIFS,
    PREPROCESSOR, SCE_ERLANG_MACRO, SCE_ERLANG_MACRO_QUOTED, SCE_ERLANG_PREPROC, SCE_ERLANG_MODULES_ATT, PAINT_END };
static Paints pascalPaint = {
    COMMENT, SCE_PAS_COMMENT, SCE_PAS_COMMENT2, SCE_PAS_COMMENTLINE, PREPROCESSOR, SCE_PAS_PREPROCESSOR, SCE_PAS_PREPROCESSOR2,
    NUMBER, SCE_PAS_NUMBER, SCE_PAS_HEXNUMBER, KEYWORD, SCE_PAS_WORD,
    STRING, SCE_PAS_STRING, SCE_PAS_STRINGEOL, SCE_PAS_CHARACTER, SCE_PAS_MULTILINESTRING, CODE, SCE_PAS_ASM, PAINT_END };
static Paints adaPaint = {
    KEYWORD, SCE_ADA_WORD, NUMBER, SCE_ADA_NUMBER, STRING, SCE_ADA_CHARACTER, SCE_ADA_CHARACTEREOL, SCE_ADA_STRING, SCE_ADA_STRINGEOL,
    NAME, SCE_ADA_LABEL, COMMENT, SCE_ADA_COMMENTLINE, MISTAKE, SCE_ADA_ILLEGAL, PAINT_END };
static Paints fortranPaint = {
    COMMENT, SCE_F_COMMENT, NUMBER, SCE_F_NUMBER, STRING, SCE_F_STRING1, SCE_F_STRING2, SCE_F_STRINGEOL,
    KEYWORD, SCE_F_WORD, TYPE, SCE_F_WORD2, PREPROCESSOR, SCE_F_PREPROCESSOR, SCE_F_OPERATOR2, NAME, SCE_F_LABEL, PAINT_END };
static Paints verilogPaint = {
    COMMENT, SCE_V_COMMENT, SCE_V_COMMENTLINE, SCE_V_COMMENTLINEBANG, SCE_V_COMMENT_WORD, NUMBER, SCE_V_NUMBER, KEYWORD, SCE_V_WORD,
    STRING, SCE_V_STRING, SCE_V_STRINGEOL, TYPE, SCE_V_WORD2, NAME, SCE_V_WORD3, PREPROCESSOR, SCE_V_PREPROCESSOR, PAINT_END };
static Paints vhdlPaint = {
    COMMENT, SCE_VHDL_COMMENT, SCE_VHDL_COMMENTLINEBANG, SCE_VHDL_BLOCK_COMMENT, NUMBER, SCE_VHDL_NUMBER,
    STRING, SCE_VHDL_STRING, SCE_VHDL_STRINGEOL, KEYWORD, SCE_VHDL_KEYWORD, SCE_VHDL_STDOPERATOR, NAME, SCE_VHDL_ATTRIBUTE,
        SCE_VHDL_STDFUNCTION, TYPE, SCE_VHDL_STDPACKAGE, SCE_VHDL_STDTYPE, PAINT_END };
static Paints asmPaint = {
    COMMENT, SCE_ASM_COMMENT, SCE_ASM_COMMENTBLOCK, SCE_ASM_COMMENTDIRECTIVE, NUMBER, SCE_ASM_NUMBER,
    STRING, SCE_ASM_STRING, SCE_ASM_CHARACTER, SCE_ASM_STRINGEOL, SCE_ASM_STRINGBACKQUOTE,
    KEYWORD, SCE_ASM_CPUINSTRUCTION, SCE_ASM_MATHINSTRUCTION, SCE_ASM_EXTINSTRUCTION, VARIABLE, SCE_ASM_REGISTER,
    PREPROCESSOR, SCE_ASM_DIRECTIVE, TYPE, SCE_ASM_DIRECTIVEOPERAND, PAINT_END };
static Paints dPaint = {
    COMMENT, SCE_D_COMMENT, SCE_D_COMMENTLINE, SCE_D_COMMENTDOC, SCE_D_COMMENTNESTED, SCE_D_COMMENTLINEDOC,
        SCE_D_COMMENTDOCKEYWORD, SCE_D_COMMENTDOCKEYWORDERROR,
    NUMBER, SCE_D_NUMBER, KEYWORD, SCE_D_WORD, TYPE, SCE_D_WORD2,
    STRING, SCE_D_STRING, SCE_D_STRINGEOL, SCE_D_CHARACTER, SCE_D_STRINGB, SCE_D_STRINGR, PAINT_END };
static Paints dartPaint = {
    COMMENT, SCE_DART_COMMENTLINE, SCE_DART_COMMENTLINEDOC, SCE_DART_COMMENTBLOCK, SCE_DART_COMMENTBLOCKDOC,
    STRING, SCE_DART_STRING_SQ, SCE_DART_STRING_DQ, SCE_DART_TRIPLE_STRING_SQ, SCE_DART_TRIPLE_STRING_DQ, SCE_DART_RAWSTRING_SQ,
        SCE_DART_RAWSTRING_DQ, SCE_DART_TRIPLE_RAWSTRING_SQ, SCE_DART_TRIPLE_RAWSTRING_DQ, SCE_DART_STRINGEOL,
    ESCAPE, SCE_DART_ESCAPECHAR, VARIABLE, SCE_DART_IDENTIFIER_STRING, SCE_DART_OPERATOR_STRING, NUMBER, SCE_DART_NUMBER,
    ATTRIBUTE, SCE_DART_SYMBOL_IDENTIFIER, SCE_DART_KEY, PREPROCESSOR, SCE_DART_METADATA,
    KEYWORD, SCE_DART_KW_PRIMARY, TYPE, SCE_DART_KW_SECONDARY, SCE_DART_KW_TYPE, PAINT_END };
static Paints nimPaint = {
    COMMENT, SCE_NIM_COMMENT, SCE_NIM_COMMENTDOC, SCE_NIM_COMMENTLINE, SCE_NIM_COMMENTLINEDOC, NUMBER, SCE_NIM_NUMBER,
    STRING, SCE_NIM_STRING, SCE_NIM_CHARACTER, SCE_NIM_TRIPLE, SCE_NIM_TRIPLEDOUBLE, SCE_NIM_STRINGEOL, KEYWORD, SCE_NIM_WORD,
    NAME, SCE_NIM_FUNCNAME, SCE_NIM_BACKTICKS, MISTAKE, SCE_NIM_NUMERROR, PAINT_END };
static Paints zigPaint = {
    COMMENT, SCE_ZIG_COMMENTLINE, SCE_ZIG_COMMENTLINEDOC, SCE_ZIG_COMMENTLINETOP, NUMBER, SCE_ZIG_NUMBER,
    STRING, SCE_ZIG_CHARACTER, SCE_ZIG_STRING, SCE_ZIG_MULTISTRING, SCE_ZIG_STRINGEOL, ESCAPE, SCE_ZIG_ESCAPECHAR,
    NAME, SCE_ZIG_FUNCTION, PREPROCESSOR, SCE_ZIG_BUILTIN_FUNCTION, KEYWORD, SCE_ZIG_KW_PRIMARY,
    TYPE, SCE_ZIG_KW_SECONDARY, SCE_ZIG_KW_TYPE, PAINT_END };
static Paints tclPaint = {
    COMMENT, SCE_TCL_COMMENT, SCE_TCL_COMMENTLINE, SCE_TCL_COMMENT_BOX, SCE_TCL_BLOCK_COMMENT, NUMBER, SCE_TCL_NUMBER,
    STRING, SCE_TCL_IN_QUOTE, SCE_TCL_WORD_IN_QUOTE, VARIABLE, SCE_TCL_SUBSTITUTION, SCE_TCL_SUB_BRACE,
    KEYWORD, SCE_TCL_WORD, ATTRIBUTE, SCE_TCL_MODIFIER, PAINT_END };
static Paints coffeePaint = {
    COMMENT, SCE_COFFEESCRIPT_COMMENT, SCE_COFFEESCRIPT_COMMENTLINE, SCE_COFFEESCRIPT_COMMENTDOC, SCE_COFFEESCRIPT_COMMENTBLOCK,
        SCE_COFFEESCRIPT_VERBOSE_REGEX_COMMENT,
    NUMBER, SCE_COFFEESCRIPT_NUMBER, KEYWORD, SCE_COFFEESCRIPT_WORD, TYPE, SCE_COFFEESCRIPT_WORD2, SCE_COFFEESCRIPT_GLOBALCLASS,
    STRING, SCE_COFFEESCRIPT_STRING, SCE_COFFEESCRIPT_CHARACTER, SCE_COFFEESCRIPT_STRINGEOL, SCE_COFFEESCRIPT_REGEX,
        SCE_COFFEESCRIPT_VERBOSE_REGEX, SCE_COFFEESCRIPT_VERBATIM, SCE_COFFEESCRIPT_TRIPLEVERBATIM, SCE_COFFEESCRIPT_STRINGRAW,
    VARIABLE, SCE_COFFEESCRIPT_INSTANCEPROPERTY, PAINT_END };
static Paints basicPaint = {
    COMMENT, SCE_B_COMMENT, SCE_B_COMMENTBLOCK, SCE_B_DOCLINE, SCE_B_DOCBLOCK, NUMBER, SCE_B_NUMBER, SCE_B_HEXNUMBER, SCE_B_BINNUMBER,
        SCE_B_DATE,
    KEYWORD, SCE_B_KEYWORD, TYPE, SCE_B_KEYWORD2, STRING, SCE_B_STRING, SCE_B_STRINGEOL, PREPROCESSOR, SCE_B_PREPROCESSOR, PAINT_END };

// ---- Keywords ----

#define C_WORDS "auto break case const continue default do else enum extern for goto if inline register restrict return sizeof " \
    "static struct switch typedef union volatile while "
#define C_TYPES "bool char double float int long short signed unsigned void " \
    "int8_t int16_t int32_t int64_t uint8_t uint16_t uint32_t uint64_t intptr_t uintptr_t ptrdiff_t size_t ssize_t wchar_t "
static Words cWords = { C_WORDS "_Alignas _Alignof _Atomic _Generic _Noreturn _Static_assert _Thread_local alignas alignof constexpr "
    "static_assert thread_local typeof typeof_unqual asm",
    C_TYPES "_Bool _Complex FILE NULL nullptr true false", nullptr };
static Words cppWords = { C_WORDS "alignas alignof and and_eq asm bitand bitor catch class co_await co_return co_yield compl concept "
    "const_cast consteval constexpr constinit decltype delete dynamic_cast explicit export final friend import module mutable namespace "
    "new noexcept not not_eq operator or or_eq override private protected public reinterpret_cast requires static_assert static_cast "
    "template this thread_local throw try typeid typename using virtual xor xor_eq",
    C_TYPES "char8_t char16_t char32_t nullptr nullptr_t true false NULL std string string_view wstring vector map unordered_map set "
    "unordered_set array deque list pair tuple optional variant function unique_ptr shared_ptr weak_ptr", nullptr };
static Words objcWords = { C_WORDS "class self super in out inout bycopy byref oneway @interface @implementation @end @protocol @property "
    "@synthesize @dynamic @class @selector @encode @try @catch @finally @throw @synchronized @autoreleasepool @import @optional @required "
    "@public @private @protected @package @available nonatomic strong weak copy assign readonly readwrite",
    C_TYPES "id instancetype BOOL YES NO nil Nil SEL IMP Class NSInteger NSUInteger CGFloat NSString NSArray NSDictionary NSObject NSNumber",
    nullptr };
static Words csharpWords = { "abstract add alias and as ascending async await base break by case catch checked class const continue default "
    "delegate descending do else enum equals event explicit extern field file finally fixed for foreach from get global goto group if implicit in "
    "init interface internal into is join let lock nameof namespace new not notnull on operator or orderby out override params partial private "
    "protected public readonly record ref remove required return scoped sealed select set sizeof stackalloc static struct switch this throw try "
    "typeof unchecked unmanaged unsafe using value virtual volatile when where while with yield",
    "bool byte char decimal double dynamic float int long nint nuint object sbyte short string uint ulong ushort var void true false null",
    nullptr };
static Words javaWords = { "abstract assert break case catch class const continue default do else enum exports extends final finally for goto if "
    "implements import instanceof interface module native new non-sealed opens package permits private protected provides public record requires "
    "return sealed static strictfp super switch synchronized this throw throws transient try uses volatile when while with yield",
    "boolean byte char double float int long short var void true false null String Object Integer Long Double Boolean List Map Set", nullptr };
static Words kotlinWords = { "abstract actual annotation as break by catch class companion const constructor continue crossinline data do else enum "
    "expect external final finally for fun get if import in infix init inline inner interface internal is lateinit noinline object open operator "
    "out override package private protected public reified return sealed set super suspend tailrec this throw try typealias val value var vararg "
    "when where while",
    "Any Array Boolean Byte Char Double Float Int List Long Map MutableList MutableMap MutableSet Nothing Set Short String UByte UInt ULong Unit "
    "true false null", nullptr };
static Words scalaWords = { "abstract case catch class def derives do else end enum export extends extension final finally for forSome given if "
    "implicit import infix inline lazy match new object opaque open override package private protected return sealed super then this throw "
    "trait transparent try type using val var while with yield",
    "Any AnyRef Array Boolean Byte Char Double Either Float Int List Long Map Nothing Option Seq Set Short String Unit true false null", nullptr };
static Words groovyWords = { "abstract as assert break case catch class const continue def default do else enum extends final finally for goto if "
    "implements import in instanceof interface native new package private protected public return static super switch synchronized this throw "
    "throws trait transient try var void volatile while",
    "boolean byte char double float int long short true false null String Object List Map", nullptr };
static Words goWords = { "break case chan const continue default defer else fallthrough for func go goto if import interface map package range "
    "return select struct switch type var",
    "any bool byte comparable complex64 complex128 error float32 float64 int int8 int16 int32 int64 rune string uint uint8 uint16 uint32 "
    "uint64 uintptr true false nil iota append cap clear close complex copy delete imag len make max min new panic print println real recover",
    nullptr };
static Words swiftWords = { "actor as associatedtype async await borrowing break case catch class consuming continue convenience default defer "
    "deinit didSet do dynamic else enum extension fallthrough fileprivate final for func get guard if import in indirect infix init inout "
    "internal is isolated lazy let macro mutating nonisolated nonmutating open operator optional override package postfix precedencegroup prefix "
    "private protocol public repeat required rethrows return self set some static struct subscript super switch throw throws try typealias "
    "unowned var weak where while willSet",
    "Any AnyObject Array Bool Character Dictionary Double Float Int Int8 Int16 Int32 Int64 Never Optional Result Self Set String UInt UInt8 "
    "UInt16 UInt32 UInt64 Void true false nil", nullptr };
static Words protoWords = { "syntax edition package import public weak option message enum service rpc returns stream repeated optional required oneof "
    "map extend extensions reserved to max group",
    "double float int32 int64 uint32 uint64 sint32 sint64 fixed32 fixed64 sfixed32 sfixed64 bool string bytes true false", nullptr };
static Words solidityWords = { "abstract anonymous as assembly break calldata case catch constant constructor continue contract default delete do else "
    "emit enum error event external fallback final for from function if immutable import indexed interface internal is let library memory "
    "modifier new override payable pragma private public pure receive return returns revert storage struct switch this throw transient try type "
    "unchecked using view virtual while",
    "address bool bytes bytes1 bytes4 bytes20 bytes32 int int8 int128 int256 mapping string uint uint8 uint16 uint32 uint64 uint96 uint128 uint256 "
    "true false wei gwei ether seconds minutes hours days weeks", nullptr };
static Words shaderWords = { "attribute binding break buffer case cbuffer centroid coherent const continue default discard do else enable extern flat fn for "
    "groupshared if in inout invariant layout let location loop nointerpolation noperspective out override packoffset patch precise precision "
    "private ps readonly register return restrict row_major sample shared smooth static struct subroutine switch technique technique11 "
    "pass typedef uniform var varying volatile while workgroup writeonly highp mediump lowp",
    "void bool int uint half float double f16 f32 i32 u32 array atomic ptr vec2 vec3 vec4 bvec2 bvec3 bvec4 ivec2 ivec3 ivec4 uvec2 uvec3 uvec4 "
    "dvec2 dvec3 dvec4 mat2 mat3 mat4 mat2x2 mat2x3 mat2x4 mat3x2 mat3x3 mat3x4 mat4x2 mat4x3 mat4x4 vec2f vec3f vec4f mat3x3f mat4x4f "
    "float2 float3 float4 float2x2 float3x3 float4x4 float3x4 float4x3 half2 half3 half4 int2 int3 int4 uint2 uint3 uint4 bool2 bool3 bool4 "
    "sampler sampler1D sampler2D sampler3D samplerCube sampler2DShadow sampler2DArray image2D texture_2d texture_depth_2d texture_cube "
    "texture_storage_2d Texture2D Texture3D TextureCube Texture2DArray RWTexture2D Buffer RWBuffer StructuredBuffer RWStructuredBuffer "
    "ByteAddressBuffer SamplerState SamplerComparisonState matrix vector true false", nullptr };
static Words rcWords = { "ACCELERATORS AUTOCHECKBOX AUTORADIOBUTTON BEGIN BITMAP BLOCK CAPTION CHARACTERISTICS CHECKBOX CLASS COMBOBOX CONTROL CTEXT "
    "CURSOR DEFPUSHBUTTON DIALOG DIALOGEX DISCARDABLE EDITTEXT END EXSTYLE FILEFLAGS FILEFLAGSMASK FILEOS FILESUBTYPE FILETYPE FILEVERSION FONT "
    "GROUPBOX ICON LANGUAGE LISTBOX LTEXT MENU MENUEX MENUITEM POPUP PRODUCTVERSION PUSHBUTTON RADIOBUTTON RCDATA RTEXT SCROLLBAR SEPARATOR "
    "STRINGTABLE STYLE TEXTINCLUDE VALUE VERSIONINFO VIRTKEY ALT SHIFT NOT", "", nullptr };
static Words idlWords = { C_WORDS "import importlib interface dispinterface coclass library module cpp_quote in out retval uuid object version "
    "pointer_default helpstring dual oleautomation propget propput propputref id size_is length_is string unique ref ptr iid_is local async",
    C_TYPES "boolean byte hyper small handle_t HRESULT BSTR VARIANT VARIANT_BOOL IUnknown IDispatch DWORD LONG ULONG", nullptr };

#define JS_WORDS "as async await break case catch class const continue debugger default delete do else export extends finally for from function get " \
    "if import in instanceof let new of return set static super switch this throw try typeof using var void while with yield "
#define JS_VALUES "true false null undefined NaN Infinity globalThis Array BigInt Boolean Date Error JSON Map Math Number Object Promise Proxy " \
    "Reflect RegExp Set String Symbol WeakMap WeakSet "
#define TS_WORDS JS_WORDS "abstract accessor asserts declare enum implements infer interface is keyof module namespace override private protected " \
    "public readonly satisfies type unique "
#define TS_TYPES JS_VALUES "any bigint boolean never number object string symbol unknown Record Partial Required Readonly Pick Omit Exclude " \
    "Extract NonNullable ReturnType Parameters Awaited"
static Words jsWords = { JS_WORDS, JS_VALUES, nullptr };
static Words tsWords = { TS_WORDS, TS_TYPES, nullptr };
#define PHP_WORDS "__class__ __dir__ __file__ __function__ __line__ __method__ __namespace__ __trait__ abstract and array as bool break callable " \
    "case catch class clone const continue declare default die do echo else elseif empty enddeclare endfor endforeach endif endswitch endwhile " \
    "enum eval exit extends false final finally float fn for foreach function global goto if implements include include_once instanceof insteadof " \
    "int interface isset iterable list match mixed namespace never new null or parent print private protected public readonly require " \
    "require_once return self static string switch this throw trait true try unset use var void while xor yield"
// Anything that looks like a tag is colored as one, so HTML needs no list of them
static Words htmlWords = { "", JS_WORDS "true false null undefined", "", "", PHP_WORDS, "ELEMENT DOCTYPE ATTLIST ENTITY NOTATION", nullptr };
static Words templateWords = { "", TS_WORDS "true false null undefined", "", "", PHP_WORDS, "ELEMENT DOCTYPE ATTLIST ENTITY NOTATION", nullptr };
static Words xmlWords = { "", "", "", "", "", "ELEMENT DOCTYPE ATTLIST ENTITY NOTATION", nullptr };
static Words noWords = { nullptr };
static Words jsonWords = { "true false null Infinity NaN", "", nullptr };
static Words yamlWords = { "true false yes no on off null True False Yes No On Off Null TRUE FALSE YES NO ON OFF NULL ~", nullptr };
static Words tomlWords = { "true false inf nan", nullptr };

static Words pythonWords = { "and as assert async await break class continue def del elif else except finally for from global if import in is lambda "
    "nonlocal not or pass raise return try while with yield True False None",
    "ArithmeticError AssertionError AttributeError BaseException Exception FileNotFoundError ImportError IndexError KeyError KeyboardInterrupt "
    "NotImplementedError OSError RuntimeError StopIteration SystemExit TypeError ValueError ZeroDivisionError abs all any bool bytearray bytes "
    "callable chr classmethod complex dict dir divmod enumerate eval exec filter float format frozenset getattr globals hasattr hash hex id input "
    "int isinstance issubclass iter len list locals map max memoryview min next object oct open ord pow print property range repr reversed round "
    "self cls set setattr slice sorted staticmethod str sum super tuple type vars zip", nullptr };
static Words graphqlWords = { "directive enum extend fragment implements input interface mutation on query repeatable scalar schema subscription type "
    "union true false null", "Boolean Float ID Int String", nullptr };
static Words rustWords = { "as async await break const continue crate dyn else enum extern fn for gen if impl in let loop macro_rules match mod move mut "
    "pub raw ref return self static struct super trait type union unsafe use where while yield",
    "bool char f32 f64 i8 i16 i32 i64 i128 isize str u8 u16 u32 u64 u128 usize Self Box Option Result String Vec Some None Ok Err true false "
    "Arc Rc RefCell Cell HashMap HashSet", nullptr };
static Words shellWords = { "alias bg bind break builtin case cd command continue coproc declare dirs disown do done echo elif else enable esac eval exec "
    "exit export false fc fg fi for function getopts hash help history if in jobs kill let local logout mapfile popd printf pushd pwd read "
    "readarray readonly return select set shift shopt source suspend test then time times trap true type typeset ulimit umask unalias unset until "
    "wait while", nullptr };
static Words fishWords = { "and abbr argparse begin break builtin case command commandline complete contains continue count echo else emit end eval exec exit "
    "false for function functions if in math not or printf random read return set set_color source status string switch test time true type while",
    nullptr };
static Words dockerWords = { "ADD ARG AS CMD COPY ENTRYPOINT ENV EXPOSE FROM HEALTHCHECK LABEL MAINTAINER ONBUILD RUN SHELL STOPSIGNAL USER VOLUME WORKDIR "
    "if then else elif fi for in do done case esac while until function export set cd echo exit", nullptr };
static Words perlWords = { "BEGIN END __DATA__ __END__ __FILE__ __LINE__ __PACKAGE__ abs and bless chomp chop chr close cmp continue defined delete die do each "
    "else elsif eof eq eval exists exit for foreach ge given glob goto grep gt hex if int join keys last lc lcfirst le length local lt map my ne next no "
    "not oct open opendir or ord our pack package pop pos print printf push quotemeta read readline redo ref require return reverse rindex say "
    "scalar shift sort splice split sprintf state sub substr tie tr uc ucfirst undef unless unlink unpack unshift until use values wantarray warn when "
    "while x xor", nullptr };
static Words rubyWords = { "BEGIN END __ENCODING__ __FILE__ __LINE__ alias and attr_accessor attr_reader attr_writer begin break case class def defined? do "
    "else elsif end ensure extend false for if in include loop module next nil not or prepend private protected public raise redo require "
    "require_relative rescue retry return self super then true undef unless until when while yield", nullptr };
static Words crystalWords = { "abstract alias annotation as as? asm begin break case class def do else elsif end ensure enum extend false for fun if in include "
    "instance_sizeof is_a? lib macro module next nil nil? of offsetof out pointerof private property getter setter protected require rescue responds_to? "
    "return select self sizeof struct super then true type typeof uninitialized union unless until verbatim when while with yield", nullptr };
static Words luaWords = { "and break do else elseif end for function global goto if in local not or repeat return then until while nil true false",
    "_G _VERSION assert collectgarbage dofile error getmetatable ipairs load loadfile next pairs pcall print rawequal rawget rawlen rawset "
    "require select self setmetatable tonumber tostring type xpcall coroutine debug io math os package string table utf8", nullptr };
static Words rWords = { "if else repeat while function for in next break TRUE FALSE NULL NA NA_integer_ NA_real_ NA_character_ Inf NaN return library require",
    "abs all any apply as.character as.numeric c cat character colnames data.frame dim factor is.na lapply length list matrix max mean "
    "min names ncol nrow numeric paste paste0 plot print range read.csv rep rownames sapply seq stop sum summary table unique vapply vector "
    "warning which write.csv", nullptr };
static Words juliaWords = { "abstract baremodule begin break catch const continue do else elseif end export finally for function global if import in isa let local "
    "macro module mutable outer primitive public quote return struct try type using where while true false nothing missing",
    "Any AbstractArray AbstractFloat AbstractString AbstractVector Array Bool Char Complex Dict Float16 Float32 Float64 Int Int8 Int16 Int32 Int64 "
    "Integer Matrix Missing NamedTuple Nothing Number Rational Real Set String Symbol Tuple Type UInt UInt8 UInt16 UInt32 UInt64 Union Vector", nullptr };
static Words powershellWords = { "begin break catch class clean continue data default define do dynamicparam else elseif end enum exit filter finally for foreach "
    "from function hidden if in param process return static switch throw trap try until using var while",
    "add-content add-member add-type clear-content clear-host compare-object convertfrom-csv convertfrom-json convertto-csv convertto-html "
    "convertto-json copy-item export-csv export-modulemember foreach-object format-list format-table get-acl get-childitem get-ciminstance "
    "get-command get-content get-credential get-date get-help get-item get-itemproperty get-location get-member get-process get-random "
    "get-service get-variable group-object import-csv import-module install-module invoke-command invoke-expression invoke-restmethod "
    "invoke-webrequest join-path measure-command measure-object move-item new-item new-itemproperty new-object out-file out-host out-null "
    "out-string read-host register-scheduledtask remove-item remove-itemproperty rename-item resolve-path restart-service select-object "
    "select-string set-content set-executionpolicy set-item set-itemproperty set-location set-strictmode set-variable sort-object split-path "
    "start-job start-process start-service start-sleep stop-process stop-service tee-object test-connection test-path where-object "
    "write-debug write-error write-host write-information write-output write-progress write-verbose write-warning", nullptr };
static Words batchWords = { "assoc break call cd chcp chdir choice cls color copy date defined del dir do echo else endlocal equ erase errorlevel exist exit "
    "find findstr for forfiles ftype geq goto gtr icacls if in label leq lss md mkdir mklink mode more move neq net nul not path pause popd prompt "
    "pushd rd reg ren rename robocopy rmdir sc schtasks set setlocal setx shift sort start taskkill tasklist time timeout title tree type ver "
    "verify vol where xcopy", "", nullptr };
static Words makeWords = { "define endef else endif export ifdef ifeq ifndef ifneq include -include override private sinclude undefine unexport vpath "
    "!include !if !ifdef !ifndef !else !elseif !elseifdef !elseifndef !endif !error !message !undef !cmdswitches", nullptr };
static Words cmakeWords = { "add_compile_definitions add_compile_options add_custom_command add_custom_target add_definitions add_dependencies add_executable "
    "add_library add_link_options add_subdirectory add_test aux_source_directory block break cmake_language cmake_minimum_required "
    "cmake_parse_arguments cmake_path cmake_policy configure_file continue else elseif enable_language enable_testing endblock endforeach endfunction "
    "endif endmacro endwhile execute_process export fetchcontent_declare fetchcontent_makeavailable file find_library find_package find_path "
    "find_program foreach function get_directory_property get_filename_component get_property get_target_property if include include_directories "
    "include_guard install link_directories link_libraries list macro mark_as_advanced math message option project return separate_arguments set "
    "set_directory_properties set_property set_source_files_properties set_target_properties set_tests_properties source_group string "
    "target_compile_definitions target_compile_features target_compile_options target_include_directories target_link_directories "
    "target_link_libraries target_link_options target_precompile_headers target_sources try_compile try_run unset while",
    "ALIAS ALL AND APPEND ARCHIVE BOOL CACHE COMMAND COMPONENTS CONFIG DEFINED DEPENDS DESTINATION EQUAL EXCLUDE_FROM_ALL EXISTS FALSE FATAL_ERROR FORCE GLOB "
    "GLOB_RECURSE GREATER IMPORTED IN INTERFACE INTERNAL ITEMS LANGUAGES LESS LIBRARY LISTS MATCHES MODULE NAME NAMES NOT OBJECT OFF ON OPTIONAL OR OUTPUT "
    "PARENT_SCOPE PATH PATHS POST_BUILD PRIVATE PROPERTIES PROPERTY PUBLIC QUIET REGEX REPLACE REQUIRED RUNTIME SHARED STATIC STATUS STREQUAL STRING "
    "TARGET TARGETS TRUE VERSION VERSION_GREATER VERSION_GREATER_EQUAL VERSION_LESS WARNING WIN32 WORKING_DIRECTORY", "", nullptr };
static Words sqlWords = { "action add after all alter always analyze and any as asc authorization autoincrement auto_increment backup before begin between both break "
    "by call cascade case cast check close cluster collate column comment commit conflict constraint continue copy create cross current cursor database "
    "deallocate declare default deferrable deferred delete desc describe distinct do drop each else elseif elsif end escape except exception exec "
    "execute exists exit explain fetch filter first following for foreign from full function generated go grant group handler having identity if ignore "
    "ilike immediate in index inner insert instead intersect interval into is isnull iterate join key language last lateral leading leave left like "
    "limit local lock loop match materialized merge minus natural next no not notnull null nulls of off offset on only open option or order outer over "
    "partition percent pivot pragma preceding primary print prior procedure raise range read recursive references refresh reindex release rename "
    "repeat replace restrict return returning returns revoke right rollback row rows savepoint schema security select sequence set show signal some "
    "start table temp temporary then to top trailing transaction trigger truncate unbounded union unique unlock until unpivot update use user using "
    "vacuum values view when where while window with within without work write true false",
    "bigint bigserial binary bit blob boolean bool bytea char character clob cidr date datetime datetime2 decimal double enum float geography geometry "
    "inet int int2 int4 int8 integer json jsonb longblob longtext mediumint mediumtext money nchar ntext number numeric nvarchar precision real serial "
    "smallint text time timestamp timestamptz tinyint uniqueidentifier uuid varbinary varchar varchar2 varying xml year "
    "avg coalesce concat count current_date current_time current_timestamp dense_rank getdate greatest ifnull isnull lag lead least length lower "
    "max min now nullif rank round row_number substring sum trim upper", nullptr };
static Words haskellWords = { "case class data default deriving do else family forall foreign if import in infix infixl infixr instance let mdo module newtype "
    "of pattern proc qualified rec then type where", "ccall capi export import prim safe stdcall unsafe", ":: => -> <- = | @ \\ ~ ..", nullptr };
static Words camlWords = { "and as assert asr begin class constraint do done downto effect else end exception external for fun function functor if in include inherit "
    "initializer land lazy let lor lsl lsr lxor match method mod module mutable new nonrec object of open or private rec sig struct then to try type "
    "val virtual when while with", "false true None Some Ok Error ref not ignore raise failwith invalid_arg fst snd",
    "array bool bytes char exn float format int int32 int64 lazy_t list nativeint option result string unit", nullptr };
static Words lispWords = { "and assoc begin block call-with-current-continuation call/cc car case catch cdr cl-defun cl-loop cond cons declare defclass defconst "
    "defconstant defcustom defgeneric define define-key define-record-type define-struct define-syntax defmacro defmethod defpackage defparameter defstruct "
    "deftype defun defvar delay do dolist dotimes else eq equal error eval flet format funcall function go handler-case if in-package interactive "
    "labels lambda length let let* let-syntax let-values letrec list loop macrolet map mapc mapcar match module multiple-value-bind nil not null or "
    "progn prog1 provide quasiquote quote require return return-from save-excursion set! setf setq struct syntax-case syntax-rules tagbody throw unless "
    "unquote unwind-protect values when while with-open-file with-output-to-string", "", nullptr };
static Words clojureWords = { "and apply assoc assoc-in atom binding case catch comment cond cond-> cond->> condp conj cons count dec def definline defmacro defmethod "
    "defmulti defn defn- defonce defprotocol defrecord deref deftype dissoc do doall dorun doseq dosync dotimes doto extend-protocol extend-type false "
    "filter finally first fn for get get-in if if-let if-not if-some import in-ns inc into keys let letfn loop map mapv merge monitor-enter "
    "monitor-exit new nil nil? not ns or partial println quote range recur reduce ref reify remove require reset! rest second seq set! some some-> str "
    "swap! take throw true try update update-in use vals var vec when when-first when-let when-not when-some while with-open -> ->>", "", nullptr };
static Words fsharpWords = { "abstract and as assert async base begin class default delegate do done downcast downto elif else end exception extern false finally "
    "fixed for fun function global if in inherit inline interface internal lazy let let! match match! member module mutable namespace new not null of open "
    "or override private public rec return return! select sig static struct task then to true try type upcast use use! val void when while with yield yield!",
    "box failwith failwithf fst id ignore invalidArg printf printfn raise ref snd sprintf unbox Array List Map Option Seq Set String Some None Ok Error",
    "bigint bool byte char decimal double exn float float32 int int16 int64 list nativeint obj option sbyte seq single string uint uint16 uint32 uint64 unit",
    nullptr };
static Words erlangWords = { "after and andalso band begin bnot bor bsl bsr bxor case catch cond div else end fun if let maybe not of or orelse receive rem try when xor",
    "abs apply atom_to_list binary_to_list element erase error exit float get hd integer_to_list is_atom is_binary is_float is_function is_integer is_list "
    "is_map is_number is_pid is_record is_tuple length list_to_atom list_to_binary list_to_integer list_to_tuple make_ref map_size monitor node now pid_to_list "
    "process_flag processes put register round self setelement size spawn spawn_link spawn_monitor throw time tl trunc tuple_size tuple_to_list unregister "
    "whereis", "-define -else -endif -ifdef -ifndef -include -include_lib -undef",
    "-author -behaviour -behavior -callback -compile -copyright -doc -export -export_type -file -import -module -moduledoc -on_load -opaque -record -spec -type -vsn",
    "", "", nullptr };
static Words pascalWords = { "absolute abstract and array as asm assembler automated begin boolean byte cardinal case cdecl char class const constructor contains default "
    "deprecated destructor dispinterface div do double downto dynamic else end except export exports external far file final finalization finally for forward "
    "function goto helper if implementation implements in index inherited initialization inline integer int64 interface is label library longint message mod name "
    "near nil nodefault not object of on operator or out overload override package packed pascal pointer private procedure program property protected public "
    "published raise read readonly real record register reintroduce repeat requires resourcestring result safecall sealed self set shl shortint shr single "
    "smallint static stdcall stored strict string then threadvar to true false try type unit unsafe until uses var varargs virtual while with word write "
    "writeonly xor", nullptr };
static Words adaWords = { "abort abs abstract accept access aliased all and array at begin body case constant declare delay delta digits do else elsif end entry "
    "exception exit for function generic goto if in interface is limited loop mod new not null of or others out overriding package parallel pragma private "
    "procedure protected raise range record rem renames requeue return reverse select separate some subtype synchronized tagged task terminate then type until "
    "use when while with xor", nullptr };
static Words fortranWords = { "abstract allocatable allocate associate asynchronous backspace bind block call case character class close codimension common complex "
    "concurrent contains contiguous continue critical cycle data deallocate deferred dimension do double elemental else elseif elsewhere end endassociate "
    "enddo endfile endforall endfunction endif endinterface endmodule endprogram endselect endsubroutine endtype endwhere entry enum enumerator equivalence "
    "error exit extends external final flush forall format function generic go goto if implicit import impure in include inout inquire integer intent "
    "interface intrinsic kind len logical module namelist none non_overridable nopass nullify only open operator optional out parameter pass pause pointer "
    "precision private procedure program protected public pure read real recursive result return rewind save select sequence stop submodule subroutine "
    "sync target then to type use value volatile wait where while write",
    "abs acos aimag all allocated any asin associated atan atan2 ceiling char cmplx conjg cos cosh count cshift dble dot_product epsilon exp floor "
    "huge iachar ichar index int lbound len_trim log log10 matmul max maxloc maxval merge min minloc minval mod modulo nint null pack present product "
    "random_number reshape shape sign sin sinh size spread sqrt sum tan tanh tiny transfer transpose trim ubound unpack", "", nullptr };
static Words verilogWords = { "accept_on alias always always_comb always_ff always_latch and assert assign assume automatic before begin bind break buf bufif0 bufif1 "
    "case casex casez checker class clocking config constraint continue cover covergroup coverpoint cross deassign default defparam disable dist do edge else end "
    "endcase endchecker endclass endclocking endconfig endfunction endgenerate endgroup endinterface endmodule endpackage endprimitive endprogram endproperty "
    "endsequence endspecify endtable endtask enum event export extends extern final first_match for force foreach forever fork function generate genvar if iff "
    "ifnone illegal_bins import initial inout input inside interface intersect join join_any join_none local localparam matches modport module nand negedge new "
    "nor not notif0 notif1 null or output package packed parameter posedge primitive priority program property protected pulldown pullup pure rand randc "
    "randcase randomize ref release repeat return sequence solve specify static struct super supply0 supply1 table tagged task this throughout timeprecision "
    "timeunit typedef union unique unique0 until use var virtual wait wait_order while wildcard with within xnor xor",
    "bit byte chandle int integer logic longint real realtime reg shortint shortreal signed string time tri tri0 tri1 triand trior trireg uwire unsigned void wand "
    "wire wor",
    "$bits $clog2 $countones $display $dumpfile $dumpvars $error $fatal $fclose $fdisplay $finish $fopen $fwrite $info $monitor $past $random $readmemb "
    "$readmemh $realtime $rose $fell $signed $stable $stop $strobe $time $unsigned $urandom $urandom_range $warning $write", "", "", "", nullptr };
static Words vhdlWords = { "access after alias all architecture array assert attribute begin block body buffer bus case component configuration constant context "
    "disconnect downto else elsif end entity exit file for force function generate generic group guarded if impure in inertial inout is label library linkage "
    "literal loop map new next null of on open others out package parameter port postponed procedure process property protected pure range record register "
    "reject release report return select sequence severity shared signal subtype then to transport type unaffected units until use variable wait when while with",
    "abs and mod nand nor not or rem rol ror sla sll sra srl xnor xor",
    "left right low high ascending image value pos val succ pred range reverse_range length delayed stable quiet transaction event active last_event last_active "
    "last_value driving driving_value",
    "now readline read writeline write endfile resolved to_bit to_bitvector to_stdulogic to_stdlogicvector rising_edge falling_edge is_x shift_left shift_right "
    "resize to_integer to_unsigned to_signed std_match to_01 conv_integer",
    "std ieee work standard textio std_logic_1164 std_logic_arith std_logic_unsigned std_logic_signed numeric_bit numeric_std math_real",
    "boolean bit character severity_level integer real time delay_length natural positive string bit_vector file_open_kind line text side width std_ulogic "
    "std_ulogic_vector std_logic std_logic_vector unsigned signed", "", nullptr };
static Words asmWords = { "aaa aad aam aas adc adcx add adox and andn bextr blsi blsmsk blsr bound bsf bsr bswap bt btc btr bts bzhi call cbw cdq cdqe clc cld cli "
    "clflush cmc cmova cmovae cmovb cmovbe cmovc cmove cmovg cmovge cmovl cmovle cmovna cmovnae cmovnb cmovnbe cmovnc cmovne cmovng cmovnge cmovnl cmovnle "
    "cmovno cmovnp cmovns cmovnz cmovo cmovp cmovs cmovz cmp cmps cmpsb cmpsd cmpsq cmpsw cmpxchg cmpxchg8b cmpxchg16b cpuid cqo cwd cwde daa das dec div "
    "endbr64 enter hlt idiv imul in inc int int3 iret iretd iretq ja jae jb jbe jc jcxz je jecxz jg jge jl jle jmp jna jnae jnb jnbe jnc jne jng jnge jnl jnle "
    "jno jnp jns jnz jo jp jpe jpo jrcxz js jz lahf lds lea leave les lfence lgdt lidt lock lods lodsb lodsd lodsq lodsw loop loope loopne loopnz loopz lzcnt "
    "mfence mov movabs movbe movs movsb movsq movsw movsx movsxd movzx mul mulx neg nop not or out pause pdep pext pop popa popad popcnt popf popfd popfq "
    "prefetch prefetchnta push pusha pushad pushf pushfd pushfq rcl rcr rdrand rdseed rdtsc rdtscp rep repe repne repnz repz ret retf retn rol ror rorx sahf sal "
    "sar sarx sbb scas scasb scasd scasq scasw seta setae setb setbe setc sete setg setge setl setle setna setnae setnb setne setng setnl setno setnp setns setnz "
    "seto setp sets setz sfence shl shld shlx shr shrd shrx stc std sti stos stosb stosd stosq stosw sub syscall sysenter sysexit sysret test tzcnt ud2 "
    "wait xadd xchg xlat xlatb xor "
    "addl addq andl andq callq cmpb cmpl cmpq decl incl leal leaq movb movl movq movw movzbl popq pushq retq subl subq testl testq xorl xorq",
    "fabs fadd faddp fchs fcom fcomp fcos fdiv fdivp fdivr fiadd fild finit fist fistp fld fld1 fldcw fldpi fldz fmul fmulp fninit fprem fptan frndint fsin "
    "fsincos fsqrt fst fstcw fstp fsub fsubp fsubr fucom fucomi fwait fxch fyl2x",
    "ah al ax bh bl bp bpl bx ch cl cr0 cr2 cr3 cr4 cs cx dh di dil dl ds dx eax ebp ebx ecx edi edx eip es esi esp fs gs r8 r8b r8d r8w r9 r9b r9d r9w r10 r10b r10d "
    "r10w r11 r11b r11d r11w r12 r12b r12d r12w r13 r13b r13d r13w r14 r14b r14d r14w r15 r15b r15d r15w rax rbp rbx rcx rdi rdx rip rsi rsp si sil sp spl ss st "
    "st0 st1 st2 st3 st4 st5 st6 st7 mm0 mm1 mm2 mm3 mm4 mm5 mm6 mm7 xmm0 xmm1 xmm2 xmm3 xmm4 xmm5 xmm6 xmm7 xmm8 xmm9 xmm10 xmm11 xmm12 xmm13 xmm14 xmm15 "
    "ymm0 ymm1 ymm2 ymm3 ymm4 ymm5 ymm6 ymm7 ymm8 ymm9 ymm10 ymm11 ymm12 ymm13 ymm14 ymm15",
    ".align .ascii .asciz .bss .byte .cfi_endproc .cfi_startproc .code .comm .data .endm .equ .file .global .globl .include .int .intel_syntax .long .macro .model "
    ".p2align .quad .rodata .section .set .short .size .skip .space .stack .string .text .type .word .zero %assign %define %elif %else %endif %endmacro %if %ifdef "
    "%ifndef %include %macro align assume bits common db dd default dq dt dw end endm endp ends equ extern extrn global include includelib invoke local macro org "
    "proc proto public resb resd resq resw section segment struc struct times use32 use64",
    "byte dword far near noprefix offset oword ptr qword rel short tbyte word xmmword ymmword .text .data .bss .rodata noexec nowrite exec write",
    "addpd addps addsd addss aesdec aesenc andnps andpd andps cmppd cmpps cmpss comisd comiss cvtdq2pd cvtdq2ps cvtps2dq cvtsd2si cvtsd2ss cvtsi2sd cvtsi2ss "
    "cvtss2sd cvtss2si cvttsd2si cvttss2si divpd divps divsd divss emms haddpd haddps ldmxcsr maxpd maxps maxsd maxss minpd minps minsd minss movapd movaps movd "
    "movdqa movdqu movhlps movhps movlhps movlps movmskpd movmskps movntdq movntps movsd movss movupd movups mulpd mulps mulsd mulss orpd orps packssdw paddb paddd "
    "paddq paddw pand pandn pcmpeqb pcmpeqd pcmpeqw pinsrd pmaddwd pmovmskb pmulld pmullw por pshufb pshufd pslld psllq psrld psrlq psubb psubd psubq psubw ptest "
    "punpckldq pxor rcpps rsqrtps shufpd shufps sqrtpd sqrtps sqrtsd sqrtss subpd subps subsd subss ucomisd ucomiss unpckhps unpcklps vaddpd vaddps vbroadcastss "
    "vdivps vfmadd231pd vfmadd231ps vmovaps vmovdqa vmovdqu vmovups vmulpd vmulps vpaddd vpxor vsubps vxorps vzeroupper xorpd xorps", "", "", nullptr };
static Words dWords = { "abstract alias align asm assert auto body break case cast catch class const continue debug default delegate delete deprecated do else enum export "
    "extern final finally for foreach foreach_reverse function goto if immutable import in inout interface invariant is lazy mixin module new nothrow out override "
    "package pragma private protected public pure ref return scope shared static struct super switch synchronized template this throw try typeid typeof union "
    "unittest version while with __FILE__ __LINE__ __gshared __traits",
    "bool byte cdouble cfloat char creal dchar double dstring float idouble ifloat int ireal long null real short size_t string true false ubyte uint ulong ushort void "
    "wchar wstring", "", "", "", "", "", nullptr };
static Words dartWords = { "abstract as assert async await base break case catch class const continue covariant default deferred do dynamic else enum export extends extension "
    "external factory final finally for get hide if implements import in interface is late library mixin new of on operator part required rethrow return sealed "
    "set show static super switch sync this throw try typedef var when while with yield",
    "true false null", "", "bool double Duration DateTime Function Future int Iterable List Map Never Null num Object Set Stream String void", nullptr };
static Words nimWords = { "addr and as asm bind block break case cast concept const continue converter defer discard distinct div do elif else end enum except export finally "
    "for from func if import in include interface is isnot iterator let macro method mixin mod nil not notin object of or out proc ptr raise ref return shl shr "
    "static template try tuple type using var when while xor yield true false result", nullptr };
static Words zigWords = { "addrspace align allowzero and anyframe anytype asm async await break callconv catch comptime const continue defer else enum errdefer error export "
    "extern fn for if inline linksection noalias noinline nosuspend opaque or orelse packed pub resume return struct suspend switch test threadlocal try union "
    "unreachable usingnamespace var volatile while", "true false null undefined", "",
    "anyerror anyopaque bool c_char c_int c_long c_short c_uint c_ulong comptime_float comptime_int f16 f32 f64 f80 f128 i8 i16 i32 i64 i128 isize noreturn type u8 u16 "
    "u32 u64 u128 usize void", nullptr };
static Words tclWords = { "after append array break catch cd close concat continue dict error eval exec exit expr fconfigure file flush for foreach format gets glob global if "
    "else elseif incr info interp join lappend lassign lindex linsert list llength lrange lreplace lsearch lset lsort namespace oo::class open package proc puts read "
    "regexp regsub rename return scan seek set source split string subst switch then time trace try unset update uplevel upvar variable vwait while", "", nullptr };
static Words coffeeWords = { "and await break by case catch class continue debugger default delete do else extends finally for from if import export in instanceof is isnt loop new "
    "no not of off on or own return super switch then this throw try typeof unless until when while yes yield true false null undefined", JS_VALUES, nullptr };
static Words vbWords = { "addhandler addressof aggregate alias and andalso as async attribute await byref byval call case catch class const continue declare default delegate dim "
    "directcast distinct do each else elseif end endif enum erase error event exit explicit finally for friend from function get gettype global gosub goto group "
    "handles if implements imports in inherits interface into is isnot iterator join let lib like loop me mod module mustinherit mustoverride mybase myclass "
    "namespace narrowing new next not nothing notinheritable notoverridable of off on operator option optional or order orelse overloads overridable overrides "
    "paramarray partial preserve private property protected public raiseevent randomize readonly redim rem removehandler resume return select set shadows shared "
    "skip static step stop strict structure sub synclock take then throw to try trycast typeof using wend when where while widening with withevents writeonly xor "
    "yield true false empty null",
    "boolean byte char currency date decimal double integer long object sbyte short single string uinteger ulong ushort variant", "", "", nullptr };

// ---- Which file is what ----

// None of Lexilla's guesses about which #if branches are in use
#define CPP "lexer.cpp.track.preprocessor=0"
#define CPP_MORE CPP " lexer.cpp.escape.sequence=1"

static const Language languages[] = {
    { " .md .markdown .mdown ", &markdownLexer, markdownPaint, noWords, nullptr },
    { " .adoc .asciidoc ", &lmAsciidoc, asciidocPaint, noWords, nullptr },
    { " .json .jsonl .jsonc .json5 ", &lmJSON, jsonPaint, jsonWords, "lexer.json.escape.sequence=1 lexer.json.allow.comments=1" },
    { " .xml .opml .config .svg .xaml ", &lmXML, htmlPaint, xmlWords, "lexer.xml.allow.scripts=0" },
    { " .yaml .yml ", &lmYAML, yamlPaint, yamlWords, nullptr },
    { " .toml ", &lmTOML, tomlPaint, tomlWords, nullptr },
    { " .ini .cfg .conf .properties .env .inf .editorconfig ", &lmProps, propsPaint, noWords, nullptr },
    { " .reg ", &lmRegistry, registryPaint, noWords, nullptr },
    { " .diff .patch ", &lmDiff, diffPaint, noWords, nullptr },
    { " .tex ", &lmLatex, latexPaint, noWords, nullptr },
    { " .bib ", &lmBibTeX, bibtexPaint, noWords, nullptr },

    { " .c ", &lmCPP, cPaint, cWords, CPP_MORE },
    { " .h .cc .cpp .cxx .hh .hpp .hxx .inl .ixx ", &lmCPP, cPaint, cppWords, CPP_MORE },
    { " .cs ", &lmCPP, cPaint, csharpWords, CPP_MORE " lexer.cpp.triplequoted.strings=1 lexer.cpp.digit.separator=_" },
    { " .java ", &lmCPP, cPaint, javaWords, CPP_MORE " lexer.cpp.triplequoted.strings=1 lexer.cpp.digit.separator=_" },
    { " .js .mjs .cjs .jsx ", &lmCPP, cPaint, jsWords, CPP_MORE " lexer.cpp.allow.hashes=1 lexer.cpp.backquoted.strings=2 lexer.cpp.digit.separator=_" },
    { " .ts .mts .cts .tsx ", &lmCPP, cPaint, tsWords, CPP_MORE " lexer.cpp.allow.hashes=1 lexer.cpp.backquoted.strings=2 lexer.cpp.digit.separator=_" },
    { " .go ", &lmCPP, cPaint, goWords, CPP_MORE " lexer.cpp.backquoted.strings=1 lexer.cpp.digit.separator=_" },
    { " .py .pyw .pyi ", &lmPython, pythonPaint, pythonWords, "lexer.python.keywords2.no.sub.identifiers=1" },
    { " .rs ", &lmRust, rustPaint, rustWords, nullptr },
    { " .html .htm ", &lmHTML, htmlPaint, htmlWords, nullptr },
    { " .php ", &lmHTML, htmlPaint, htmlWords, nullptr },
    { " .css ", &lmCss, cssPaint, noWords, nullptr },
    { " .scss ", &lmCss, cssPaint, noWords, "lexer.css.scss.language=1" },
    { " .less ", &lmCss, cssPaint, noWords, "lexer.css.less.language=1" },
    { " .sql ", &lmSQL, sqlPaint, sqlWords, nullptr },
    { " .sh .bash .zsh ", &lmBash, shellPaint, shellWords, "lexer.bash.styling.inside.string=1 lexer.bash.styling.inside.heredoc=1 "
        "lexer.bash.styling.inside.parameter=1 lexer.bash.command.substitution=1" },
    { " .ps1 .psm1 .psd1 ", &lmPowerShell, powershellPaint, powershellWords, nullptr },
    { " .bat .cmd ", &lmBatch, batchPaint, batchWords, nullptr },
    { " .rb ", &lmRuby, rubyPaint, rubyWords, nullptr },
    { " .pl .pm ", &lmPerl, perlPaint, perlWords, nullptr },
    { " .lua ", &lmLua, luaPaint, luaWords, nullptr },
    { " .r ", &lmR, rPaint, rWords, "lexer.r.escape.sequence=1" },
    { " .jl ", &lmJulia, juliaPaint, juliaWords, nullptr },
    { " .d ", &lmD, dPaint, dWords, nullptr },
    { " .dart ", &lmDart, dartPaint, dartWords, nullptr },
    { " .nim ", &lmNim, nimPaint, nimWords, nullptr },
    { " .zig ", &lmZig, zigPaint, zigWords, nullptr },
    { " .hs ", &lmHaskell, haskellPaint, haskellWords, "lexer.haskell.allow.hash=1" },
    { " .ml .mli ", &lmCaml, camlPaint, camlWords, nullptr },
    { " .fs .fsi .fsx ", &lmFSharp, fsharpPaint, fsharpWords, nullptr },
    { " .erl .hrl ", &lmErlang, erlangPaint, erlangWords, nullptr },
    { " .lisp .el .scm .rkt ", &lmLISP, lispPaint, lispWords, nullptr },
    { " .pas .dpr ", &lmPascal, pascalPaint, pascalWords, nullptr },
    { " .ada .adb .ads ", &lmAda, adaPaint, adaWords, nullptr },
    { " .f90 .f95 ", &lmFortran, fortranPaint, fortranWords, nullptr },
    { " .v .sv ", &lmVerilog, verilogPaint, verilogWords, "lexer.verilog.track.preprocessor=0" },
    { " .vhd .vhdl ", &lmVHDL, vhdlPaint, vhdlWords, nullptr },
    { " .asm ", &lmAsm, asmPaint, asmWords, nullptr },
    { " .s ", &lmAs, asmPaint, asmWords, nullptr },
    { " .vb ", &lmVB, basicPaint, vbWords, nullptr },
    { " .vbs ", &lmVBScript, basicPaint, vbWords, nullptr },
    { " .tcl ", &lmTCL, tclPaint, tclWords, nullptr },
    { " .coffee ", &lmCoffeeScript, coffeePaint, coffeeWords, nullptr },
    { " .cmake cmakelists.txt ", &lmCmake, cmakePaint, cmakeWords, nullptr },
    { " .mak .mk makefile gnumakefile ", &lmMake, makePaint, makeWords, nullptr },

    // These have no lexer of their own, and borrow that of a close relative
    { " .m .mm ", &lmCPP, cPaint, objcWords, CPP_MORE },
    { " .kt .kts ", &lmCPP, cPaint, kotlinWords, CPP_MORE " lexer.cpp.triplequoted.strings=1 lexer.cpp.digit.separator=_" },
    { " .scala ", &lmCPP, cPaint, scalaWords, CPP_MORE " lexer.cpp.triplequoted.strings=1 lexer.cpp.digit.separator=_" },
    { " .groovy .gradle ", &lmCPP, cPaint, groovyWords, CPP_MORE " lexer.cpp.triplequoted.strings=1 lexer.cpp.digit.separator=_" },
    { " .swift ", &lmCPP, cPaint, swiftWords, CPP_MORE " lexer.cpp.hashquoted.strings=1 lexer.cpp.triplequoted.strings=1 lexer.cpp.digit.separator=_" },
    { " .proto ", &lmCPP, cPaint, protoWords, CPP_MORE },
    { " .sol ", &lmCPP, cPaint, solidityWords, CPP_MORE " lexer.cpp.digit.separator=_" },
    { " .glsl .hlsl .wgsl .vert .frag ", &lmCPP, cPaint, shaderWords, CPP_MORE },
    { " .rc ", &lmCPP, cPaint, rcWords, CPP_MORE },
    { " .idl ", &lmCPP, cPaint, idlWords, CPP_MORE },
    { " .vue .svelte .astro ", &lmHTML, htmlPaint, templateWords, nullptr },
    { " .graphql .gql ", &lmPython, pythonPaint, graphqlWords, nullptr },
    { " .cr ", &lmRuby, rubyPaint, crystalWords, nullptr },
    { " .clj .cljs ", &lmLISP, lispPaint, clojureWords, nullptr },
    { " .fish ", &lmBash, shellPaint, fishWords, "lexer.bash.styling.inside.string=1" },
    { " dockerfile .dockerfile ", &lmBash, shellPaint, dockerWords, "lexer.bash.styling.inside.string=1" },
};

FileName::FileName(const wchar_t *path) {
    const wchar_t *slash = wcsrchr(path, L'\\'), *name = slash ? slash + 1 : path;
    const wchar_t *from[] = { wcsrchr(name, L'.'), name };
    for (int i = 0; i < 2; i++) {
        size_t n = from[i] ? wcslen(from[i]) : 0;
        if (!n || n >= 30 || wcschr(from[i], L' ')) continue;
        char *to = parts[i];
        *to++ = ' ';
        for (const wchar_t *c = from[i]; *c; c++) *to++ = *c >= L'A' && *c <= L'Z' ? (char)(*c | 32) : *c < 128 ? (char)*c : '?';
        *to = ' ';
    }
}

bool FileName::in(const char *files) const {
    for (const char *part : parts) if (part[0] && strstr(files, part)) return true;
    return false;
}

const Language *languageOf(const FileName &name) {
    for (const Language &l : languages) if (name.in(l.files)) return &l;
    return nullptr;
}
