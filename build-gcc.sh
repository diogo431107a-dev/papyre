#!/bin/sh
# Builds a zip for 64-bit Windows with the MinGW-w64 cross-compiler.
# build.ps1 is the MSVC build.
set -eu
cd "$(dirname "$0")"

version=$(sed -n 's/^#define APP_VERSION "\(.*\)"/\1/p' src/app.h)
cross=x86_64-w64-mingw32
# Speed, with whole-program optimization, and unused code dropped at
# the end. -ffunction-sections is left out: it made the .exe bigger.
flags="-std=c++17 -O2 -flto=auto -DNDEBUG -Iscintilla/include -Iscintilla/src"
lexflags="-std=c++20 -O2 -flto=auto -DNDEBUG -w -Ilexilla/include -Ilexilla/lexlib -Iscintilla/include"
out=build/gcc
dir="Papyre-$version"
mkdir -p "$out/obj"

# The win32 thread model needs no extra thread library
cxx=$cross-g++-win32
command -v "$cxx" >/dev/null || cxx=$cross-g++

ls scintilla/src/*.cxx scintilla/win32/*.cxx | grep -v ScintillaDLL |
    xargs -P "$(nproc)" -I{} sh -c '"$1" $2 -c "$3" -o "$4/obj/$(basename "$3" .cxx).o"' _ "$cxx" "$flags" {} "$out"
ls lexilla/lexers/*.cxx lexilla/lexlib/*.cxx |
    xargs -P "$(nproc)" -I{} sh -c '"$1" $2 -c "$3" -o "$4/obj/$(basename "$3" .cxx).o"' _ "$cxx" "$lexflags" {} "$out"
$cross-windres res/app.rc -o "$out/obj/app.res.o"
"$cxx" $flags -municode -mwindows -static -s -Wl,--gc-sections -Ilexilla/include -Ilexilla/lexlib src/main.cpp src/spell.cpp src/recent.cpp src/fileicon.cpp src/highlight.cpp src/languages.cpp src/markdown.cpp src/comment.cpp "$out"/obj/*.o -o "$out/Papyre.exe" \
    -lcomdlg32 -limm32 -lole32 -loleaut32 -luuid -lgdi32 -lshell32 -ladvapi32

rm -rf "$out/$dir" "$out/$dir-windows-x64-gcc.zip"
mkdir "$out/$dir"
cp "$out/Papyre.exe" "$out/$dir/"
for f in LICENSE.txt THIRD-PARTY-NOTICES.txt release/README.txt release/GCC-BUILD-NOTICES.txt; do
    sed 's/\r*$/\r/' "$f" > "$out/$dir/$(basename "$f")"
done
(cd "$out" && zip -qr "$dir-windows-x64-gcc.zip" "$dir")
echo "Done: $out/$dir-windows-x64-gcc.zip"
