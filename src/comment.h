// Copyright (C) 2026 Diro <diro@gansoazul.com.br>
// Part of Papyre, free software under the GNU GPL, version 3 or later.

// Commenting lines out and back in, with the marks of the file's language. In Markdown they
// are quoted instead. Nothing here runs until the command is used.
#pragma once

bool canComment(const wchar_t *path);           // false for plain text, and for formats without comments
bool comment(const wchar_t *path, bool add);    // the lines of the selection. False if nothing changed
