// Copyright (C) 2026 Diro <diro@gansoazul.com.br>
// Part of Papyre, free software under the GNU GPL, version 3 or later.

// How it stays out of the way:
// - Nothing is loaded until the first check, so it costs nothing at launch.
// - A check is asked for by Enter or punctuation, and waits DELAY ms before it starts.
// - Only the text on screen is checked, on another thread. The window thread copies that
//   text, goes on, and later draws the underlines.

#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#define NOMINMAX
#undef _WIN32_WINNT
#undef NTDDI_VERSION
#define _WIN32_WINNT 0x0602
#define NTDDI_VERSION 0x06020000
#include <windows.h>
#include <objbase.h>
#include <spellcheck.h>
#include <cwchar>
#include <cstdint>
#include <string>
#include <vector>
#include "Scintilla.h"
#include "app.h"
#include "spell.h"

extern HWND hMain, hSci;
void command(int id);
void saveSpelling(DWORD on);

static const UINT DELAY = 500;                  // ms between the trigger and the check
static const Sci_Position MAX_CHECK = 65536;    // bytes, for screens with enormous lines
static const int INDICATOR = INDICATOR_CONTAINER;
static const size_t MAX_SUGGESTIONS = 5;

bool spellOn;

static sptr_t sci(unsigned m, uptr_t w = 0, sptr_t l = 0) { return SendMessageW(hSci, m, w, l); }

// ---- The checker thread ----------------------------------------------------------------

struct Mistake { Sci_Position start, length; };
struct Check { Sci_Position start; std::string text; std::vector<Mistake> mistakes; };

enum { DONE, READY, MISSING };                  // wParam of WM_SPELL

static SRWLOCK lock = SRWLOCK_INIT;
static CONDITION_VARIABLE wake = CONDITION_VARIABLE_INIT, answered = CONDITION_VARIABLE_INIT;
static Check *waiting;                          // guarded by lock, as are the next five
static std::vector<std::wstring> newWords;      // for the dictionary
static std::wstring question;
static std::vector<std::wstring> answer;
static unsigned asked, replied;
static bool started;                            // window thread only

// The user's own English if they have one, then American, then any other
static bool pickEnglish(ISpellCheckerFactory *factory, wchar_t *language) {
    wchar_t own[LOCALE_NAME_MAX_LENGTH];
    BOOL ok = FALSE;
    if (GetUserDefaultLocaleName(own, LOCALE_NAME_MAX_LENGTH) && !_wcsnicmp(own, L"en-", 3) &&
        SUCCEEDED(factory->IsSupported(own, &ok)) && ok) {
        lstrcpynW(language, own, LOCALE_NAME_MAX_LENGTH);
        return true;
    }
    if (SUCCEEDED(factory->IsSupported(L"en-US", &ok)) && ok) {
        lstrcpynW(language, L"en-US", LOCALE_NAME_MAX_LENGTH);
        return true;
    }
    IEnumString *all;
    if (FAILED(factory->get_SupportedLanguages(&all))) return false;
    bool found = false;
    LPOLESTR s;
    while (!found && all->Next(1, &s, 0) == S_OK) {
        if (!_wcsnicmp(s, L"en", 2) && (s[2] == L'-' || !s[2])) {
            lstrcpynW(language, s, LOCALE_NAME_MAX_LENGTH);
            found = true;
        }
        CoTaskMemFree(s);
    }
    all->Release();
    return found;
}

// UTF-8 to UTF-16, noting the byte that each UTF-16 unit came from
static void widen(const std::string &in, std::wstring &out, std::vector<uint32_t> &from) {
    out.reserve(in.size());
    from.reserve(in.size() + 1);
    for (size_t i = 0; i < in.size();) {
        unsigned char c = (unsigned char)in[i];
        size_t n = c < 0x80 ? 1 : (c >= 0xC2 && c < 0xE0) ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c >= 0xF0 && c < 0xF5) ? 4 : 0;
        uint32_t u = n == 1 ? c : n == 2 ? c & 0x1F : n == 3 ? c & 0x0F : c & 0x07;
        bool good = n && i + n <= in.size();
        for (size_t k = 1; good && k < n; k++) {
            unsigned char d = (unsigned char)in[i + k];
            good = (d & 0xC0) == 0x80;
            u = u << 6 | (d & 0x3F);
        }
        if (!good || !u) { u = 0xFFFD; n = 1; }
        if (u >= 0x10000) {
            out += (wchar_t)(0xD800 + ((u - 0x10000) >> 10));
            from.push_back((uint32_t)i);
            u = 0xDC00 + ((u - 0x10000) & 0x3FF);
        }
        out += (wchar_t)u;
        from.push_back((uint32_t)i);
        i += n;
    }
    from.push_back((uint32_t)in.size());
}

static void findMistakes(ISpellChecker *checker, Check *c) {
    std::wstring text;
    std::vector<uint32_t> from;
    widen(c->text, text, from);
    IEnumSpellingError *errors;
    if (FAILED(checker->Check(text.c_str(), &errors))) return;
    ISpellingError *e;
    while (errors->Next(&e) == S_OK) {
        ULONG at, n;
        CORRECTIVE_ACTION action;
        // A repeated word isn't a spelling mistake
        if (SUCCEEDED(e->get_StartIndex(&at)) && SUCCEEDED(e->get_Length(&n)) &&
            SUCCEEDED(e->get_CorrectiveAction(&action)) && action != CORRECTIVE_ACTION_DELETE &&
            n && (size_t)at + n < from.size())
            c->mistakes.push_back({ (Sci_Position)from[at], (Sci_Position)(from[at + n] - from[at]) });
        e->Release();
    }
    errors->Release();
}

static std::vector<std::wstring> suggest(ISpellChecker *checker, const std::wstring &word) {
    std::vector<std::wstring> out;
    IEnumString *all;
    if (FAILED(checker->Suggest(word.c_str(), &all))) return out;
    LPOLESTR s;
    while (out.size() < MAX_SUGGESTIONS && all->Next(1, &s, 0) == S_OK) {
        if (word != s) out.push_back(s);
        CoTaskMemFree(s);
    }
    all->Release();
    return out;
}

static DWORD WINAPI checkerThread(void *) {
    ISpellCheckerFactory *factory = 0;
    ISpellChecker *checker = 0;
    wchar_t language[LOCALE_NAME_MAX_LENGTH];
    if (SUCCEEDED(CoInitializeEx(0, COINIT_MULTITHREADED)) &&
        SUCCEEDED(CoCreateInstance(__uuidof(SpellCheckerFactory), 0, CLSCTX_INPROC_SERVER, __uuidof(ISpellCheckerFactory), (void **)&factory)) &&
        pickEnglish(factory, language))
        factory->CreateSpellChecker(language, &checker);
    PostMessageW(hMain, WM_SPELL, checker ? READY : MISSING, 0);
    if (!checker) return 1;                     // Windows frees the rest when Papyre closes
    for (;;) {
        AcquireSRWLockExclusive(&lock);
        while (!waiting && asked == replied && newWords.empty()) SleepConditionVariableSRW(&wake, &lock, INFINITE, 0);
        if (!newWords.empty()) {                // before the next check, which should know them
            std::vector<std::wstring> words;
            words.swap(newWords);
            ReleaseSRWLockExclusive(&lock);
            for (const std::wstring &word : words) {
                checker->Add(word.c_str());
                checker->Ignore(word.c_str());  // Windows takes a while to use the new word
            }
            continue;
        }
        if (asked != replied) {                 // a menu is waiting for this one, so it goes first
            unsigned id = asked;
            std::wstring word = question;
            ReleaseSRWLockExclusive(&lock);
            std::vector<std::wstring> words = suggest(checker, word);
            AcquireSRWLockExclusive(&lock);
            answer = words;
            replied = id;
            ReleaseSRWLockExclusive(&lock);
            WakeAllConditionVariable(&answered);
            continue;
        }
        Check *c = waiting;
        waiting = 0;
        ReleaseSRWLockExclusive(&lock);
        findMistakes(checker, c);
        if (!PostMessageW(hMain, WM_SPELL, DONE, (LPARAM)c)) delete c;
    }
}

// ---- The window thread -----------------------------------------------------------------

static bool announce;                           // just ticked: say so if there is no English
static Sci_Position editStart = -1, editDelta;  // typing since the last check was handed over
static Sci_Position touched = -1;               // last edit, to take the underline off that word
static Sci_Position touchedLength;
static bool touchedSides;

static bool startThread() {
    if (started) return true;
    HANDLE t = CreateThread(0, 0, checkerThread, 0, 0, 0);
    if (!t) return false;
    SetThreadPriority(t, THREAD_PRIORITY_BELOW_NORMAL);   // typing comes first
    CloseHandle(t);
    sci(SCI_INDICSETSTYLE, INDICATOR, INDIC_SQUIGGLEPIXMAP);
    sci(SCI_INDICSETFORE, INDICATOR, RGB(220, 0, 0));
    sci(SCI_USEPOPUP, SC_POPUP_NEVER);          // ours has the corrections in it
    return started = true;
}

static std::string textAt(Sci_Position start, Sci_Position end) {
    std::string s((size_t)(end - start) + 1, 0);
    Sci_TextRangeFull r = { { start, end }, &s[0] };
    sci(SCI_GETTEXTRANGEFULL, 0, (sptr_t)&r);
    s.pop_back();
    return s;
}

static bool isSpace(sptr_t c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

static void checkScreen() {
    if (!startThread()) return;
    RECT r;
    GetClientRect(hSci, &r);
    Sci_Position end = sci(SCI_POSITIONFROMPOINT, r.right, r.bottom), start = sci(SCI_POSITIONFROMPOINT, 0, 0);
    Sci_Position length = sci(SCI_GETLENGTH);
    // Out to whole words, but not forever if there are no spaces
    for (int i = 0; i < 200 && start > 0 && !isSpace(sci(SCI_GETCHARAT, start - 1)); i++) start--;
    for (int i = 0; i < 200 && end < length && !isSpace(sci(SCI_GETCHARAT, end)); i++) end++;
    if (end - start > MAX_CHECK) end = sci(SCI_POSITIONBEFORE, start + MAX_CHECK);
    if (end <= start) return;
    Check *c = new Check{ start, textAt(start, end), {} };
    editStart = -1;
    editDelta = 0;
    AcquireSRWLockExclusive(&lock);
    Check *old = waiting;
    waiting = c;
    ReleaseSRWLockExclusive(&lock);
    WakeAllConditionVariable(&wake);
    delete old;
}

static void clearAll() {
    sci(SCI_SETINDICATORCURRENT, INDICATOR);
    sci(SCI_INDICATORCLEARRANGE, 0, sci(SCI_GETLENGTH));
}

// Where a place in the checked text is now, after any typing since
static Sci_Position now(Sci_Position p) { return editStart >= 0 && p >= editStart ? p + editDelta : p; }

static void underline(const Check *c) {
    Sci_Position length = sci(SCI_GETLENGTH), caret = sci(SCI_GETCURRENTPOS);
    Sci_Position start = c->start, end = now(c->start + (Sci_Position)c->text.size());
    if (end > length) end = length;
    std::vector<Mistake> wanted;
    for (const Mistake &m : c->mistakes) {
        Sci_Position s = now(c->start + m.start), e = s + m.length;
        if (s < 0 || e > length || (caret > s && caret <= e)) continue;   // still being typed
        if (c->text.compare((size_t)m.start, (size_t)m.length, textAt(s, e))) continue;
        wanted.push_back({ s, m.length });
    }
    // Change only what is different, so that an unchanged screen isn't drawn again
    sci(SCI_SETINDICATORCURRENT, INDICATOR);
    size_t next = 0;
    for (Sci_Position p = start; p < end;) {
        Sci_Position e = sci(SCI_INDICATOREND, INDICATOR, p);
        if (e <= p) break;                      // no underlines at all
        if (sci(SCI_INDICATORVALUEAT, INDICATOR, p)) {
            Sci_Position s = sci(SCI_INDICATORSTART, INDICATOR, p);
            while (next < wanted.size() && wanted[next].start < s) next++;
            if (next < wanted.size() && wanted[next].start == s && wanted[next].length == e - s) wanted[next].length = 0;
            else sci(SCI_INDICATORCLEARRANGE, s, e - s);
        }
        p = e;
    }
    for (const Mistake &m : wanted)
        if (m.length) sci(SCI_INDICATORFILLRANGE, m.start, m.length);
}

void spellToggle() {
    spellOn = !spellOn;
    if (spellOn) {
        announce = !started;
        if (startThread()) checkScreen();
    } else {
        KillTimer(hMain, SPELL_TIMER);
        if (started) {
            clearAll();
            sci(SCI_USEPOPUP, SC_POPUP_ALL);
        }
    }
    if (spellOn && started) sci(SCI_USEPOPUP, SC_POPUP_NEVER);
    saveSpelling(spellOn);
}

void spellTimer() {
    KillTimer(hMain, SPELL_TIMER);
    if (spellOn) checkScreen();
}

void spellMessage(WPARAM w, LPARAM l) {
    if (w == DONE) {
        Check *c = (Check *)l;
        if (spellOn) underline(c);
        delete c;
    } else if (w == READY) {
        announce = false;
    } else {
        started = false;                        // so that ticking it again tries again
        bool say = announce;
        announce = spellOn = false;
        KillTimer(hMain, SPELL_TIMER);
        sci(SCI_USEPOPUP, SC_POPUP_ALL);
        if (!say) return;                       // was on from last time: stay quiet, keep the choice
        saveSpelling(0);
        MessageBoxW(hMain,
            L"Windows has no English spell checker installed.\n\n"
            L"You can add English in Windows Settings, under Time & language > Language & region. "
            L"Then tick Check Spelling again.",
            L"Check Spelling", MB_ICONINFORMATION);
    }
}

static bool isTrigger(int c) {
    switch (c) {
    case '\r': case '\n': case '.': case ',': case ';': case ':': case '!': case '?':
    case ')': case ']': case '}': case '"': case 0x2026: case 0x2014: case 0x201D: return true;
    }
    return false;
}

static bool isWordByte(unsigned char c) {
    return c >= 0x80 || c == '\'' || (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

void spellNotify(const SCNotification *n) {
    switch (n->nmhdr.code) {
    case SCN_CHARADDED:
        if (isTrigger(n->ch)) SetTimer(hMain, SPELL_TIMER, DELAY, 0);   // starts the wait again
        break;
    case SCN_MODIFIED:
        if (n->modificationType & (SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT)) {
            bool insert = n->modificationType & SC_MOD_INSERTTEXT;
            if (editStart < 0 || n->position < editStart) editStart = n->position;
            editDelta += insert ? n->length : -n->length;
            touched = n->position;
            touchedLength = insert ? n->length : 0;
            touchedSides = !insert || (n->text && isWordByte((unsigned char)n->text[0]));
        }
        break;
    case SCN_UPDATEUI:                          // the text can't be marked during SCN_MODIFIED
        if (touched >= 0 && started) {
            Sci_Position at[] = { touched, touchedSides ? touched - 1 : -1, touchedSides ? touched + touchedLength : -1 };
            for (Sci_Position p : at) {
                if (p < 0 || !sci(SCI_INDICATORVALUEAT, INDICATOR, p)) continue;
                Sci_Position s = sci(SCI_INDICATORSTART, INDICATOR, p), e = sci(SCI_INDICATOREND, INDICATOR, p);
                sci(SCI_SETINDICATORCURRENT, INDICATOR);
                sci(SCI_INDICATORCLEARRANGE, s, e - s);
            }
        }
        touched = -1;
        break;
    }
}

static std::wstring wide(const std::string &s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), 0, 0);
    std::wstring w((size_t)n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}

static std::string utf8(const std::wstring &w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), 0, 0, 0, 0);
    std::string s((size_t)n, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, 0, 0);
    return s;
}

static std::vector<std::wstring> askSuggestions(const std::wstring &word) {
    std::vector<std::wstring> out;
    AcquireSRWLockExclusive(&lock);
    question = word;
    unsigned id = ++asked;
    WakeAllConditionVariable(&wake);
    ULONGLONG until = GetTickCount64() + 1000;  // the menu opens without them if it takes longer
    while (replied != id) {
        ULONGLONG t = GetTickCount64();
        if (t >= until || !SleepConditionVariableSRW(&answered, &lock, (DWORD)(until - t), 0)) break;
    }
    if (replied == id) out = answer;
    ReleaseSRWLockExclusive(&lock);
    return out;
}

void spellContextMenu(LPARAM l) {
    POINT pt = { (short)LOWORD(l), (short)HIWORD(l) };
    Sci_Position p;
    if (l == -1) {                              // the menu key: at the caret
        p = sci(SCI_GETCURRENTPOS);
        pt.x = (LONG)sci(SCI_POINTXFROMPOSITION, 0, p);
        pt.y = (LONG)(sci(SCI_POINTYFROMPOSITION, 0, p) + sci(SCI_TEXTHEIGHT, 0));
        ClientToScreen(hSci, &pt);
        if (p > 0 && !sci(SCI_INDICATORVALUEAT, INDICATOR, p)) p--;
    } else {
        POINT c = pt;
        ScreenToClient(hSci, &c);
        p = sci(SCI_CHARPOSITIONFROMPOINTCLOSE, c.x, c.y);
    }
    HMENU m = CreatePopupMenu();
    std::vector<std::wstring> words;
    Sci_Position start = 0, end = 0;
    if (p >= 0 && sci(SCI_INDICATORVALUEAT, INDICATOR, p)) {
        start = sci(SCI_INDICATORSTART, INDICATOR, p);
        end = sci(SCI_INDICATOREND, INDICATOR, p);
        words = askSuggestions(wide(textAt(start, end)));
        for (size_t i = 0; i < words.size(); i++) AppendMenuW(m, MF_STRING, CMD_SUGGESTION + i, words[i].c_str());
        if (words.empty()) AppendMenuW(m, MF_STRING | MF_GRAYED, 0, L"No suggestions");
        AppendMenuW(m, MF_STRING, CMD_ADDWORD, L"Add to Dictionary");
        AppendMenuW(m, MF_SEPARATOR, 0, 0);
    }
    UINT selection = sci(SCI_GETSELECTIONEMPTY) ? MF_GRAYED : MF_ENABLED;
    AppendMenuW(m, sci(SCI_CANUNDO) ? MF_ENABLED : MF_GRAYED, CMD_UNDO, L"Undo");
    AppendMenuW(m, sci(SCI_CANREDO) ? MF_ENABLED : MF_GRAYED, CMD_REDO, L"Redo");
    AppendMenuW(m, MF_SEPARATOR, 0, 0);
    AppendMenuW(m, selection, CMD_CUT, L"Cut");
    AppendMenuW(m, selection, CMD_COPY, L"Copy");
    AppendMenuW(m, sci(SCI_CANPASTE) ? MF_ENABLED : MF_GRAYED, CMD_PASTE, L"Paste");
    AppendMenuW(m, selection, CMD_DELETE, L"Delete");
    AppendMenuW(m, MF_SEPARATOR, 0, 0);
    AppendMenuW(m, MF_STRING, CMD_SELECTALL, L"Select All");
    int id = TrackPopupMenu(m, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hMain, 0);
    DestroyMenu(m);
    size_t i = (size_t)(id - CMD_SUGGESTION);
    if (id >= CMD_SUGGESTION && i < words.size()) {
        std::string s = utf8(words[i]);
        sci(SCI_SETINDICATORCURRENT, INDICATOR);
        sci(SCI_INDICATORCLEARRANGE, start, end - start);
        sci(SCI_SETTARGETRANGE, start, end);
        sci(SCI_REPLACETARGET, s.size(), (sptr_t)s.data());
        sci(SCI_GOTOPOS, start + (Sci_Position)s.size());
    } else if (id == CMD_ADDWORD) {
        AcquireSRWLockExclusive(&lock);
        newWords.push_back(wide(textAt(start, end)));
        ReleaseSRWLockExclusive(&lock);
        checkScreen();                          // wakes the thread, and takes the underlines off
    } else if (id) {
        command(id);
    }
}
