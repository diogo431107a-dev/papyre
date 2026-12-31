The first release of Papyre, a small, plain text editor **for 64-bit Windows**.

**To run it:** download `Papyre-0.1.0-windows-x64.zip`, unzip it and open `Papyre.exe`. There is nothing to install, and no compiler is needed.

**What's in it**
- New, open, save and save as, with unlimited undo and redo
- Word wrap
- Zoom with Ctrl+=, Ctrl+- and Ctrl+0
- Line shortcuts, such as duplicate, delete and swap (F1 lists them)
- Remembers the window size and position, and word wrap

**Good to know**
- This is the optimized MSVC build, compiled on GitHub's Windows machines. An automatic test there covers opening, typing, saving, and remembering the window and word wrap.
- It isn't signed, so Windows may warn you or Defender may check it the first time.
- Files are read and written as UTF-8. Don't save over UTF-16 or old ANSI files with it.

Free software under the GNU GPL, version 3 or later. The source is the `v0.1.0` tag of this repository.
