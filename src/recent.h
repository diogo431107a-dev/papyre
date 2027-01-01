// Copyright (C) 2026 Diro <diro@gansoazul.com.br>
// Part of Papyre, free software under the GNU GPL, version 3 or later.

// The recent files in the File menu. The list is one registry value, read only when the
// menu opens, so other windows' files are in it too, and launching costs nothing.
#pragma once

void recentAdd(const wchar_t *path);            // to the top
void recentRemove(const wchar_t *path);
void recentMenu(HMENU file);                    // fills in the File menu as it opens
const wchar_t *recentPath(int id);              // the file behind a menu item, or null
