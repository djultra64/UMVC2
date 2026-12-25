#!/bin/sh
# usage: tools/linux/package.sh VERSION BUILD OUTDIR   (in Dockerfile's toolchain)
# The Linux package: OUTDIR/umvc2-linux-VERSION.tar.gz, as the Windows zip with umvc2-VERSION-i686.AppImage in place of
# the executable (umvc2, libSDL3.so.0 and libxkbcommon.so.0 in it, with umvc2.desktop and the icon; umvc2-relay beside it), and its .sha256. The game keeps its
# data, umvc2.cfg and saves beside the AppImage ($APPIMAGE, port/sdl/start.c).
set -eu
v=${1:?usage: package.sh VERSION BUILD OUTDIR} build=${2:?} out=${3:?}
port=$(cd "$(dirname "$0")/../.." && pwd)
name=umvc2-linux-$v
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
s=$stage/$name
cmake --install "$build" --prefix "$s" > /dev/null
app=$stage/AppDir
mkdir "$app"
mv "$s/umvc2" "$s/libSDL3.so.0" "$app/"
# SDL's Wayland needs libxkbcommon, which SteamOS lacks in 32 bits; SDL loads it from its own folder first
cp -L /usr/lib/i386-linux-gnu/libxkbcommon.so.0 "$app/libxkbcommon.so.0"
ln -s umvc2 "$app/AppRun"
cp "$port/tools/linux/umvc2.desktop" "$app/umvc2.desktop"
printf 'X-AppImage-Version=%s\n' "$v" >> "$app/umvc2.desktop"
# A launcher can unpack just the AppImage and seed a separate profile from it.
cp "$s/recomplauncher.json" "$s/umvc2.cfg" "$app/"
# the icon: umvc2.ico's largest picture, which is a PNG
python3 - "$port/port/sdl/umvc2.ico" "$app/umvc2.png" <<'EOF'
import struct, sys
b = open(sys.argv[1], "rb").read()
pics = [struct.unpack_from("<BBBBHHII", b, 6 + 16 * i) for i in range(struct.unpack_from("<H", b, 4)[0])]
w, h, _, _, _, _, size, at = max(pics, key=lambda p: p[0] or 256)
assert b[at:at + 4] == b"\x89PNG"
open(sys.argv[2], "wb").write(b[at:at + size])
EOF
ln -s umvc2.png "$app/.DirIcon"
chmod 644 "$app/umvc2.desktop" "$app/umvc2.png" "$app/libSDL3.so.0" "$app/libxkbcommon.so.0" "$app/recomplauncher.json" "$app/umvc2.cfg"
# Host SELinux labels cannot be restored when the launcher extracts the image.
mksquashfs "$app" "$stage/app.squashfs" -root-owned -noappend -no-xattrs -comp zstd -all-time 0 -quiet > /dev/null
cat /opt/runtime-i686 "$stage/app.squashfs" > "$s/umvc2-$v-i686.AppImage"
chmod 755 "$s/umvc2-$v-i686.AppImage"
mkdir -p "$s/disc"
cat > "$s/disc/README.txt" <<'EOF'
Disc Setup requires your two Dreamcast discs.

  Marvel vs. Capcom 2 (USA)
  Capcom vs. SNK 2 (Japan)

Choose each disc in the game or place both images here.
Keep GDI and CUE files with their tracks. For loose files, use
separate folders such as disc/mvc2/ and disc/cvs2/.

Keep the data folder after setup. You can play without either image
once the game has imported both discs. See PLAYING.md for details.
EOF
lic=$port/LICENSE; [ -f "$lic" ] || lic=${MVC2_DECOMP:-$port/..}/LICENSE    # the public tree has it at its root
cp "$lic" "$s/LICENSE.txt"
cp "$port/NOTICE.md" "$s/NOTICE.md"
# Ship the notices for the exact libraries bundled by the Linux toolchain.
cp /opt/sdl3/share/licenses/SDL3/LICENSE.txt "$s/licenses/SDL3.txt"
cp /usr/share/doc/libxkbcommon0/copyright "$s/licenses/libxkbcommon.txt"
cp "$port"/tools/linux/licenses/*.txt "$s/licenses/"
chmod 644 "$s"/*.md "$s/LICENSE.txt" "$s/umvc2.cfg" "$s"/disc/*.txt
for license in "$s"/licenses/*.txt; do
    [ -f "$license" ] || continue
    chmod 644 "$license"
done
tar --format=ustar --sort=name --owner=0 --group=0 --numeric-owner -C "$stage" -czf "$out/$name.tar.gz" "$name"
(cd "$out" && sha256sum "$name.tar.gz" > "$name.tar.gz.sha256")
ls -l "$out/$name.tar.gz"
