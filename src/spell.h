// Copyright (C) 2026 Diro <diro@gansoazul.com.br>
// Part of Papyre, free software under the GNU GPL, version 3 or later.

// English spelling, with Windows' own spell checker. While it is off, none of this runs.
#pragma once

#define WM_SPELL    (WM_APP + 1)   // the checker thread has something for the window
#define SPELL_TIMER 1

struct SCNotification;

extern bool spellOn;
void spellToggle();                             // from the menu
void spellNotify(const SCNotification *n);      // every Scintilla notification, while spellOn
void spellTimer();
void spellMessage(WPARAM w, LPARAM l);
void spellContextMenu(LPARAM l);                // right-click, while spellOn
