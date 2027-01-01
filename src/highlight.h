// Copyright (C) 2026 Diro <diro@gansoazul.com.br>
// Part of Papyre, free software under the GNU GPL, version 3 or later.

// Syntax highlighting, with Lexilla. The file's name picks the language. Plain text files,
// and launching, never get to any of this.
#pragma once

void highlightFile(const wchar_t *path);        // the window now has this file
void highlightColors();                         // after the font or its size changed
void highlightToggle();                         // from the menu
bool highlightOn();
