// Copyright (C) 2026 Diro <diro@gansoazul.com.br>
// Part of Papyre, free software under the GNU GPL, version 3 or later.

#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#define NOMINMAX
#include <windows.h>
#include <string>
#include <vector>
#include "app.h"
#include "recent.h"

extern const wchar_t *const REG_KEY;

static const size_t MAX_FILES = 10;
static const size_t MAX_SHOWN = 60;             // characters in a menu line

typedef std::vector<std::wstring> List;
static List shown;                              // what the menu items stand for

static bool same(const std::wstring &a, const std::wstring &b) {
    return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_EQUAL;
}

static List read() {
    List list;
    DWORD bytes = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, REG_KEY, L"Recent", RRF_RT_REG_MULTI_SZ, 0, 0, &bytes) != ERROR_SUCCESS) return list;
    std::vector<wchar_t> all(bytes / sizeof(wchar_t) + 2);
    bytes = (DWORD)(all.size() * sizeof(wchar_t));
    if (RegGetValueW(HKEY_CURRENT_USER, REG_KEY, L"Recent", RRF_RT_REG_MULTI_SZ, 0, all.data(), &bytes) != ERROR_SUCCESS) return list;
    for (const wchar_t *p = all.data(); *p && list.size() < MAX_FILES; p += list.back().size() + 1) list.push_back(p);
    return list;
}

static void write(const List &list) {
    std::wstring all;
    for (const std::wstring &s : list) all.append(s.c_str(), s.size() + 1);
    all += L'\0';
    RegSetKeyValueW(HKEY_CURRENT_USER, REG_KEY, L"Recent", REG_MULTI_SZ, all.data(), (DWORD)(all.size() * sizeof(wchar_t)));
}

static bool take(List &list, const std::wstring &path) {
    for (size_t i = 0; i < list.size(); i++)
        if (same(list[i], path)) { list.erase(list.begin() + (ptrdiff_t)i); return true; }
    return false;
}

void recentAdd(const wchar_t *path) {
    List list = read();
    if (!list.empty() && list[0] == path) return;
    take(list, path);
    list.insert(list.begin(), path);
    if (list.size() > MAX_FILES) list.resize(MAX_FILES);
    write(list);
}

void recentRemove(const wchar_t *path) {
    List list = read();
    if (take(list, path)) write(list);
}

// C:\...\folder\file.txt: the drive, and as many folders before the name as fit
static std::wstring shorten(const std::wstring &path) {
    if (path.size() <= MAX_SHOWN) return path;
    size_t root = path.compare(0, 2, L"\\\\") ? path.find(L'\\') : path.find(L'\\', 2);
    std::wstring head = root == std::wstring::npos || root > 20 ? L"...\\" : path.substr(0, root + 1) + L"...\\";
    size_t name = path.rfind(L'\\') + 1, room = MAX_SHOWN - head.size();
    if (path.size() - name > room) {            // even the name is too long: keep both its ends
        size_t end = room / 3, start = room - 3 - end;
        return head + path.substr(name, start) + L"..." + path.substr(path.size() - end);
    }
    size_t from = name;
    while (from > 1) {
        size_t slash = path.rfind(L'\\', from - 2);
        if (slash == std::wstring::npos || path.size() - slash - 1 > room) break;
        from = slash + 1;
    }
    return head + path.substr(from);
}

void recentMenu(HMENU file) {
    for (int i = 0; i <= (int)MAX_FILES; i++) DeleteMenu(file, CMD_RECENT + i, MF_BYCOMMAND);
    shown = read();
    for (size_t i = 0; i < shown.size(); i++) {
        std::wstring text;
        for (wchar_t c : shorten(shown[i])) text.append(c == L'&' ? 2 : 1, c);   // a lone & would underline
        InsertMenuW(file, CMD_EXIT, MF_BYCOMMAND | MF_STRING, CMD_RECENT + i, text.c_str());
    }
    if (!shown.empty()) InsertMenuW(file, CMD_EXIT, MF_BYCOMMAND | MF_SEPARATOR, CMD_RECENT + MAX_FILES, 0);
}

const wchar_t *recentPath(int id) {
    size_t i = (size_t)(id - CMD_RECENT);
    return id >= CMD_RECENT && i < shown.size() ? shown[i].c_str() : 0;
}
