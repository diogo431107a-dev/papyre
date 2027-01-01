Papyre is a small, fast text editor **for 64-bit Windows**. This version adds spelling, syntax highlighting, recent files and a choice of font.

**To run it:** download `Papyre-0.2.0-windows-x64.zip`, unzip it and open `Papyre.exe`. There is nothing to install. If you have 0.1.0, replace its `Papyre.exe` with this one and your settings stay.

**New**
- **Check Spelling**, in the Format menu: underlines misspelled English words with Windows' own spell checker, after you press Enter or type punctuation. Right-click a word for corrections or to add it to your dictionary. It's off until you turn it on.
- **Syntax Highlighting**, in the Format menu: colors Markdown, C and C++, Python, JavaScript, Rust and many more, plus data files such as JSON and YAML. Plain `.txt` files never use it.
- **Recent files**: the last 10, in the File menu
- **Font and size**, in the Format menu
- **The Open dialog** shows text files in general, then source code, then all files. Save As keeps a file's extension.
- **A calmer icon**, a plain page, for the files you open with Papyre

**Speed:** on GitHub's Windows machine, launching takes about as long as 0.1.0 did, around 63 ms.

**Good to know**
- This is the optimized MSVC build, compiled and tested on GitHub's Windows machines.
- It isn't signed, so Windows may warn you or Defender may check it the first time.
- Files are read and written as UTF-8. Don't save over UTF-16 or old ANSI files with it.
- Highlighting still slips in a few places, such as an apostrophe in JSX text.

Free software under the GNU GPL, version 3 or later. The source is the `v0.2.0` tag of this repository.
