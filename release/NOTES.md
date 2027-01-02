Papyre is a small, fast text editor **for 64-bit Windows**. This version can comment and uncomment code, and quote in Markdown.

**To run it:** download `Papyre-0.3.0-windows-x64.zip`, unzip it and open `Papyre.exe`. There is nothing to install. If you have an older version, replace its `Papyre.exe` with this one and your settings stay.

**New**
- **Alt+Shift+C** comments the line, or the selected lines, with the marks of the file's language: `//` in C++, `#` in Python, `<!-- -->` in HTML and so on.
- **Ctrl+Shift+Alt+C** uncomments them.
- In Markdown, they add and remove a level of quoting, `>`.

Both are in the Edit menu too. Each press adds or removes one level, and plain `.txt` files are left alone. The [changelog](https://github.com/diogo431107a-dev/papyre/blob/main/CHANGELOG.md) lists what came in earlier versions.

**Good to know**
- A file that mixes languages gets the marks of its main one, so a script inside an HTML page gets `<!-- -->`.
- A block comment written across several lines isn't uncommented.
- This is the optimized MSVC build, compiled and tested on GitHub's Windows machines.
- It isn't signed, so Windows may warn you or Defender may check it the first time.
- Files are read and written as UTF-8. Don't save over UTF-16 or old ANSI files with it.

Free software under the GNU GPL, version 3 or later. The source is the `v0.3.0` tag of this repository.
