// Copyright (C) 2026 Diro <diro@gansoazul.com.br>
// Part of Papyre, free software under the GNU GPL, version 3 or later.

// Shared by main.cpp and res\app.rc. build.ps1 also reads APP_NAME from here.
#pragma once

#define APP_NAME "Papyre"
#define APP_EXE  "Papyre.exe"
#define APP_VERSION "0.3.0"
#define APP_COPYRIGHT "Copyright (C) 2026 Diro <diro@gansoazul.com.br>"

#define ID_APP         1     // the lowest icon is the one Windows shows for the program
#define ID_DOCUMENT    2     // for the files it opens

#define CMD_NEW        100
#define CMD_OPEN       101
#define CMD_SAVE       102
#define CMD_SAVEAS     103
#define CMD_EXIT       104

#define CMD_UNDO       200
#define CMD_REDO       201
#define CMD_CUT        202
#define CMD_COPY       203
#define CMD_PASTE      204
#define CMD_SELECTALL  205
#define CMD_DELETE     206
#define CMD_DATETIME   207
#define CMD_DATE       208
#define CMD_TIME       209
#define CMD_COMMENT    210
#define CMD_UNCOMMENT  211

#define CMD_ZOOMIN     300
#define CMD_ZOOMOUT    301
#define CMD_ZOOMRESET  302

#define CMD_WRAP       400
#define CMD_SPELLING   401
#define CMD_FONT       402
#define CMD_HIGHLIGHT  403

#define CMD_KEYS       500
#define CMD_ABOUT      501

#define CMD_ADDWORD    590
#define CMD_SUGGESTION 600   // and the few after it

#define CMD_RECENT     700   // and the ten after it
