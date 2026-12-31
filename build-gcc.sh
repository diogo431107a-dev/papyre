#!/bin/sh
# Builds the release zip for 64-bit Windows with the MinGW-w64 cross-compiler.
# Speed matters more in the MSVC build: see build.ps1.
set -eu
cd "$(dirname "$0")"

version=$(sed -n 's/^#define APP_VERSION "\(.*\)"/\1/p' src/app.h)
cross=x86_64-w64-mingw32
flags="-std=c++17 -O2 -DNDEBUG -Iscintilla/include -Iscintilla/src"
out=build/gcc
dir="Papyre-$version"
mkdir -p "$out/obj"

# The win32 thread model needs no extra thread library
cxx=$cross-g++-win32
command -v "$cxx" >/dev/null || cxx=$cross-g++

ls scintilla/src/*.cxx scintilla/win32/*.cxx | grep -v ScintillaDLL |
    xargs -P "$(nproc)" -I{} sh -c '"$1" $2 -c "$3" -o "$4/obj/$(basename "$3" .cxx).o"' _ "$cxx" "$flags" {} "$out"
$cross-windres res/app.rc -o "$out/obj/app.res.o"
"$cxx" $flags -municode -mwindows -static -s src/main.cpp "$out"/obj/*.o -o "$out/Papyre.exe" \
    -lcomdlg32 -limm32 -lole32 -loleaut32 -luuid -lgdi32 -lshell32 -ladvapi32

rm -rf "$out/$dir" "$out/$dir-windows-x64.zip"
mkdir "$out/$dir"
cp "$out/Papyre.exe" "$out/$dir/"
for f in LICENSE.txt THIRD-PARTY-NOTICES.txt release/README.txt release/GCC-BUILD-NOTICES.txt; do
    sed 's/\r*$/\r/' "$f" > "$out/$dir/$(basename "$f")"
done
(cd "$out" && zip -qr "$dir-windows-x64.zip" "$dir")
echo "Done: $out/$dir-windows-x64.zip"
