// Copyright (C) 2026 Diro <diro@gansoazul.com.br>
// Part of Papyre, free software under the GNU GPL, version 3 or later.

#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
#include <string>
#include "app.h"
#include "fileicon.h"

#define TEXT2(x) #x
#define TEXT1(x) TEXT2(x)

static std::wstring self;                       // this program's path
static std::wstring selfName;                   // and "\Papyre.exe"

static std::wstring readText(HKEY k, const std::wstring &sub) {
    wchar_t s[1024];
    DWORD bytes = sizeof s;
    return RegGetValueW(k, sub.c_str(), 0, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, 0, s, &bytes) == ERROR_SUCCESS ? s : L"";
}

static bool contains(const std::wstring &s, const std::wstring &part) {
    return FindStringOrdinal(FIND_FROMSTART, s.c_str(), (int)s.size(), part.c_str(), (int)part.size(), TRUE) >= 0;
}

// One kind of file, as Windows recorded it after an "Open with". True if its icon changed.
static bool setIcon(HKEY classes, const std::wstring &type) {
    std::wstring command = readText(classes, type + L"\\shell\\open\\command");
    if (command.empty()) return false;
    std::wstring iconKey = type + L"\\DefaultIcon", icon = readText(classes, iconKey);
    if (!contains(command, selfName)) {
        // Another program has taken over since, so its own icon should show
        return contains(icon, selfName) && RegDeleteKeyW(classes, iconKey.c_str()) == ERROR_SUCCESS;
    }
    // Any other icon stays, unless it came from a Papyre that is gone
    if (!icon.empty()) {
        size_t comma = icon.rfind(L',');
        if (!contains(icon, selfName) || GetFileAttributesW(icon.substr(0, comma).c_str()) != INVALID_FILE_ATTRIBUTES) return false;
    }
    icon = self + L",-" TEXT1(ID_DOCUMENT);
    return RegSetKeyValueW(classes, iconKey.c_str(), 0, REG_SZ, icon.c_str(), (DWORD)((icon.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}

void setFileIcon() {
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(0, path, MAX_PATH);
    if (!n || n == MAX_PATH) return;
    self = path;
    selfName = self.substr(self.rfind(L'\\'));
    HKEY classes;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Classes", 0, KEY_READ | KEY_WRITE, &classes) != ERROR_SUCCESS) return;
    bool changed = setIcon(classes, L"Applications" + selfName);
    // Kinds of files that had no program before are recorded apart, such as md_auto_file
    static const wchar_t SUFFIX[] = L"_auto_file";
    const DWORD suffix = ARRAYSIZE(SUFFIX) - 1;
    wchar_t name[256];
    for (DWORD i = 0; n = ARRAYSIZE(name), RegEnumKeyExW(classes, i, name, &n, 0, 0, 0, 0) == ERROR_SUCCESS; i++)
        if (n > suffix && !lstrcmpiW(name + n - suffix, SUFFIX)) changed |= setIcon(classes, name);
    RegCloseKey(classes);
    if (changed) SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, 0, 0);
}
