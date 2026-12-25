#!/bin/sh
# usage: tools/windows/package.sh VERSION INSTALLED OUTDIR SDL3
# The Windows package: OUTDIR/umvc2-windows-VERSION.zip and its .sha256, from the folder `cmake --install` filled
# (INSTALLED, which is left as it is) and SDL3, the folder given to CMake as CMAKE_PREFIX_PATH (.../i686-w64-mingw32).
# In MSYS2 (.github/workflows/release.yml) and in a Linux cross toolchain alike. It holds the files listed below and no
# others: one that is missing, empty or not known, a disc's file say, stops it.
set -eu
v=${1:?usage: package.sh VERSION INSTALLED OUTDIR SDL3} from=${2:?} out=${3:?} sdl=${4:?}
v=${v#v}        # a tag's
port=$(cd "$(dirname "$0")/../.." && pwd)
name=umvc2-windows-$v
die() { echo "package.sh: $*" >&2; exit 1; }

files="LICENSE.txt
NOTICE.md
PLAYING.md
SDL3.dll
disc/README.txt
libwinpthread-1.dll
licenses/GekkoNet.txt
licenses/Monocypher.txt
licenses/SDL3.txt
licenses/dr_libs.txt
licenses/libchdr.txt
licenses/lzma.txt
licenses/mingw-w64.txt
licenses/miniz.txt
licenses/winpthreads.txt
licenses/zpp_bits.txt
licenses/zstd.txt
recomplauncher.json
umvc2-relay.exe
umvc2.cfg
umvc2.exe"
folders="disc
licenses
mods
mods/fighters
mods/music
mods/music/stages
mods/stages"

[ -f "$from/umvc2.exe" ] || die "$from: not a folder cmake --install filled"
links=$(find "$from" -type l)
[ -z "$links" ] || die "symbolic links, which the package does not take:
$links"
mkdir -p "$out"
out=$(cd "$out" && pwd)
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
s=$stage/$name
cp -R "$from" "$s"
mkdir -p "$s/disc" "$s/licenses"
cat > "$s/disc/README.txt" <<'END'
Disc Setup requires your two Dreamcast discs.

  Marvel vs. Capcom 2 (USA)
  Capcom vs. SNK 2 (Japan)

Choose each disc in the game or place both images here.
Keep GDI and CUE files with their tracks. For loose files, use
separate folders such as disc\mvc2\ and disc\cvs2\.

Keep the data folder after setup. You can play without either image
once the game has imported both discs. See PLAYING.md for details.
END
lic=$port/LICENSE; [ -f "$lic" ] || lic=${MVC2_DECOMP:-$port/..}/LICENSE    # the public tree has it at its root
cp "$lic" "$s/LICENSE.txt"
cp "$port/NOTICE.md" "$s/NOTICE.md"
cp "$port/port/dist/umvc2.cfg" "$s/umvc2.cfg"      # cmake --install leaves one already there, maybe a player's

# the licences of the two DLLs, from where each came
cp "$sdl/share/licenses/SDL3/LICENSE.txt" "$s/licenses/SDL3.txt"
threads=$s/licenses/winpthreads.txt
debian=/usr/share/doc/mingw-w64-i686-dev/copyright
# Keep the CRT notices alongside those for the separately shipped thread DLL.
crt=$s/licenses/mingw-w64.txt
if [ -s "$debian" ]; then
    cp "$debian" "$crt"
else
    for f in "${MINGW_PREFIX:-/mingw32}"/share/licenses/*crt*/COPYING* \
             "${MINGW_PREFIX:-/mingw32}"/share/licenses/*crt*/DISCLAIMER*; do
        if [ -s "$f" ] && [ -f "$f" ]; then cat "$f" >> "$crt"; printf '\n' >> "$crt"; fi
    done
fi
[ -s "$crt" ] || die "no mingw-w64 CRT notices in this toolchain"
for f in "${MINGW_PREFIX:-/mingw32}"/share/licenses/libwinpthread*/COPYING \
         "${MINGW_PREFIX:-/mingw32}"/share/licenses/winpthreads*/COPYING; do
    if [ -f "$f" ]; then cp "$f" "$threads"; break; fi
done
if [ ! -f "$threads" ] && [ -f "$debian" ]; then
    # Debian has one file for all of mingw-w64: winpthreads' paragraphs of it, and the licences they name
    awk 'BEGIN { RS = ""; ORS = "\n\n" }
         NR == 1 || (/^Files: [^\n]*\/winpthreads\// && !/\/tests_pthread\//) || /^License: (expat|BSD-3-clause)\n/' \
        "$debian" > "$threads"
fi
[ -f "$threads" ] || die "no licence of winpthreads in this toolchain"
for text in 'Permission is hereby granted, free of charge' 'Lockless Inc'; do
    grep -q "$text" "$threads" || die "winpthreads' licence lacks \"$text\""
done

for f in $files; do
    [ -s "$s/$f" ] || die "$f is missing or empty"
done
for f in $folders; do
    [ -d "$s/$f" ] || die "$f is missing"
done
printf '%s\n' "$files" "$folders" | LC_ALL=C sort > "$stage/known"
(cd "$s" && find . ! -name . | sed 's|^\./||' | LC_ALL=C sort) > "$stage/there"
other=$(LC_ALL=C comm -13 "$stage/known" "$stage/there")
[ -z "$other" ] || die "not part of the package, and maybe a disc's:
$other"
# what --version prints (main_sdl.c), up to the NUL that ends it: 0.3.20 and 0.3.2-dev are not 0.3.2
exact=$(printf '%s\n' "$v" | sed 's/[][\.*^$]/\\&/g')
LC_ALL=C tr '\0' '\n' < "$s/umvc2.exe" | LC_ALL=C grep -a "umvc2 $exact\$" > "$stage/version" ||
    die "umvc2.exe was not built as version $v (cmake -DMVC2_VERSION)"

# the same files make the same zip: their order, times (UTC) and modes are set. zip keeps no owner or time zone (-X)
find "$s" -type d -exec chmod 755 {} +
find "$s" -type f -exec chmod 644 {} +
chmod 755 "$s"/*.exe "$s"/*.dll
TZ=UTC find "$s" -exec touch -t 202612230000.00 {} +
rm -f "$out/$name.zip" "$out/$name.zip.sha256"
(cd "$stage" && find "$name" | LC_ALL=C sort | TZ=UTC zip -q -X -9 "$out/$name.zip" -@)
(cd "$out" && sha256sum "$name.zip" > "$name.zip.sha256")
ls -l "$out/$name.zip"
