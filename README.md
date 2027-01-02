<img src="res/app.png" width="96" alt="">

# Papyre

PAPYRE's A Plain, Yet Rapid Editor: a text editor for Windows, built to launch and save faster than classic Notepad. It is an early version: that speed goal has not been measured yet.

It is a single `.exe` written in C++ with the plain Win32 API and the [Scintilla](https://www.scintilla.org) edit control, with Lexilla for syntax highlighting.

## Download

Papyre is for **64-bit Windows** only. Get the zip from the [latest release](https://github.com/diogo431107a-dev/papyre/releases/latest), unzip it and run `Papyre.exe`. There is nothing to install.

The released program is the optimized MSVC build, compiled and tested on GitHub's Windows machines from the source in this repository. It isn't signed, so Windows may warn you the first time.

## Keys

The menus show the common commands. Help > Keyboard Shortcuts lists the rest, such as duplicating or swapping lines.

| Key | Action |
| --- | --- |
| Ctrl+N | New |
| Ctrl+O | Open |
| Ctrl+S | Save |
| Ctrl+Shift+S | Save as |
| Ctrl+Z | Undo, without limit |
| Ctrl+Y | Redo |
| F5 | Insert the date and time, as 2026-01-02 10:07 |
| Shift+F5 | Insert the date |
| Alt+Shift+F5 | Insert the time |
| Alt+Shift+C | Comment the line, or the selected lines |
| Ctrl+Shift+Alt+C | Uncomment them |
| Ctrl+= | Zoom in |
| Ctrl+- | Zoom out |
| Ctrl+0 | Reset zoom |
| Ctrl+mouse wheel | Zoom |
| F1 | Keyboard shortcuts |
| F12 | About |

No shortcut needs a numeric keypad.

Papyre reopens with the window size, position and maximized state it had when you last closed it. If another Papyre window is already there, the new one opens shifted from it. It also remembers Format > Word Wrap and Check Spelling, which are off at first and apply to every file. All of this is kept in the registry, under `HKEY_CURRENT_USER\Software\Papyre`.

When you choose Papyre in Windows' "Open with", your files get a plain page as their icon. Papyre sets this as it closes, and never changes which program opens a file.

Format > Syntax Highlighting colors Markdown, source code and data files such as JSON and YAML. The file's extension picks the language. It starts on, and plain `.txt` files never use it.

Comment and Uncomment, in the Edit menu, use the marks of the file's language, such as `//` in C++ and `#` in Python. In Markdown they add or remove a quote mark, `>`. Each press adds or removes one level. They do nothing in plain text. A file that mixes languages gets the marks of its main one, so a script inside an HTML page gets `<!-- -->`.

Format > Font sets the font and its size for every file. Papyre starts with Consolas 11 and remembers what you pick.

Format > Check Spelling underlines misspelled English words with the spell checker built into Windows, so English has to be installed there. It checks the text on screen about half a second after you press Enter or type punctuation. Right-click an underlined word for corrections, or to add it to your Windows dictionary, which other programs use too. While it's off, none of it is loaded.

The Open dialog shows common text formats at first, such as `.txt`, `.md`, `.json` and `.csv`. You can switch it to source code or to all files.

The File menu lists the last 10 files. Choosing one opens it in the same window, or in a new one if you have unsaved changes.

You can also drop a file onto `Papyre.exe`. Files are read and written as UTF-8. Don't save over UTF-16 or old ANSI files with it.

## Build

You need the Visual Studio Build Tools with the C++ workload:

```powershell
winget install -e --id Microsoft.VisualStudio.BuildTools --override "--passive --wait --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
```

Then, in PowerShell, from this folder:

```powershell
.\build.ps1
```

It prints each command before running it and leaves the program in `build\Papyre.exe`.

### Windows Defender

Windows Defender may hold a freshly built `Papyre.exe` and send it for a cloud check before letting it run. Papyre doesn't change any Defender settings. If it happens to you, one option is an exclusion for the `build` folder, in a PowerShell window run as administrator, from this folder:

```powershell
Add-MpPreference -ExclusionPath "$PWD\build"
```

Defender then stops scanning everything in that folder, so whether to do it is your decision. `Remove-MpPreference` with the same path undoes it.

### Releases

When `APP_VERSION` in `src/app.h` changes on the main branch, GitHub builds, tests, tags and publishes that version. The steps are in [release.yml](.github/workflows/release.yml).

[CHANGELOG.md](CHANGELOG.md) lists what changed in each version.

### With GCC

`build-gcc.sh` makes a zip for Windows on Linux, with the MinGW-w64 cross-compiler. On Ubuntu or Debian: `sudo apt install g++-mingw-w64-x86-64 zip`.

### By hand

These are the commands `build.ps1` runs, in order, all in the same PowerShell window.

**1. Load the MSVC environment.** It lasts until you close the window.

```powershell
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
& "$vs\Common7\Tools\Launch-VsDevShell.ps1" -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
```

**2. Compile Scintilla into a static library.** This is only needed once, or after changing Scintilla.

```powershell
New-Item -ItemType Directory -Force build, scintilla\bin
cd scintilla\win32
nmake /nologo -f scintilla.mak ..\bin\libscintilla.lib
cd ..\..
```

**3. Build Lexilla,** which does the syntax highlighting.

```powershell
New-Item -ItemType Directory -Force lexilla\bin
cd lexilla
nmake /nologo -f build.mak
cd ..
```

**4. Compile the icons, menu and version info.**

```powershell
rc /nologo /fo build\app.res res\app.rc
```

**5. Compile and link Papyre.**

```powershell
cl /nologo /O2 /GL /MT /EHsc /std:c++17 /utf-8 /DNDEBUG /Iscintilla\include /Ilexilla\include /Ilexilla\lexlib src\main.cpp src\spell.cpp src\recent.cpp src\fileicon.cpp src\highlight.cpp src\languages.cpp src\markdown.cpp src\comment.cpp build\app.res scintilla\bin\libscintilla.lib lexilla\bin\lexilla.lib /Fo:build\ /Fe:build\Papyre.exe /link /LTCG /OPT:REF /OPT:ICF /SUBSYSTEM:WINDOWS user32.lib gdi32.lib imm32.lib ole32.lib oleaut32.lib comdlg32.lib shell32.lib advapi32.lib
```

| Flag | What it does |
| --- | --- |
| `/O2` | Optimizes for speed |
| `/GL`, `/LTCG` | Optimizes across all source files, Scintilla included |
| `/MT` | Builds the C++ runtime in, so there is no extra DLL to load |
| `/OPT:REF`, `/OPT:ICF` | Drops unused and duplicate code |
| `/SUBSYSTEM:WINDOWS` | Makes a window program, with no console |

## Folders

| Path | Contents |
| --- | --- |
| `src` | Papyre's source. The name is set in `app.h` |
| `res` | Icons, menu and version info |
| `scintilla` | Scintilla 5.4.1 source, unmodified apart from line endings, with only the files the build needs |
| `lexilla` | Lexilla 5.6.0 source, with only the lexers Papyre uses. `build.mak` is Papyre's, and `LexBibTeX.cxx` has one fix. Papyre's own Markdown lexer is in `src` |
| `release` | Notes, scripts and extra files for releases |
| `build` | Build output, not committed |

## Author

Diro <diro@gansoazul.com.br>

## License

Copyright (C) 2026 Diro <diro@gansoazul.com.br>

Papyre is free software: you can redistribute it and change it under the terms of the GNU General Public License, version 3 or, at your option, any later version. It comes with no warranty. See [LICENSE.txt](LICENSE.txt).

Scintilla and Lexilla are by Neil Hodgson and have their own permissive license, in [THIRD-PARTY-NOTICES.txt](THIRD-PARTY-NOTICES.txt). Include that file and `LICENSE.txt` whenever you give someone `Papyre.exe`. A GCC build also needs [GCC-BUILD-NOTICES.txt](release/GCC-BUILD-NOTICES.txt).
