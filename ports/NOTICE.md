# Notices

Ultimate Marvel vs. Capcom 2 is a community PC port by
[djultra64](https://github.com/djultra64), based on the
[decompilation and PC port by gibletto and contributors](https://github.com/gibletto/mvc2-naomi-dc).
The [UMVC2 source and build instructions](https://github.com/djultra64/UMVC2)
are available under the terms of the accompanying license. Select your release tag for the matching source.

## No game data

The port reads game assets from the player's own USA Dreamcast disc. The Japanese Capcom vs. SNK 2
Dreamcast disc supplies extra stages, music and the data for Maki, Kyosuke, Vega and Yun in local Ultimate.
The distribution contains the importer and conversion code. It includes no disc files, extracted portraits,
sprites, music or voice recordings.

## port/render/rd_gpu_shaders.h

Compiled from `rd_gpu.hlsl` and `rd_gpu_resolve.hlsl` by Microsoft's fxc and dxc (`port/tools/gpu_shaders.sh`); nothing else.

## Libraries

The PC build links [SDL3](https://libsdl.org) (`SDL3.dll` in the Windows zip, `libSDL3.so.0` in the
Linux AppImage). The zlib license is in `licenses/SDL3.txt`.

Only the Windows zip carries [mingw-w64](https://www.mingw-w64.org/)'s winpthreads runtime
(`libwinpthread-1.dll`). Its MIT-style and BSD licenses are in `licenses/winpthreads.txt`.
The Windows package also includes the MinGW-w64 runtime notices in `licenses/mingw-w64.txt`.

The Linux AppImage starts with [AppImage's type-2 runtime](https://github.com/AppImage/type2-runtime) (release
[20251108](https://github.com/AppImage/type2-runtime/tree/20251108), unchanged, MIT).
The [runtime build scripts](https://github.com/AppImage/type2-runtime/tree/20251108/scripts) include
[libfuse 3.15.0](https://github.com/libfuse/libfuse/tree/fuse-3.15.0) and
[squashfuse 0.5.2](https://github.com/vasi/squashfuse/tree/0.5.2). The Linux archive includes the
runtime notices for these libraries, musl, zlib and Zstandard in `licenses/`, alongside the SDL notice.
It also carries Debian bullseye's [libxkbcommon](https://xkbcommon.org) (MIT), for SDL's Wayland. Its Debian copyright file is in the same directory.

`port/ext/libchdr` is [libchdr](https://github.com/rtissera/libchdr) (BSD-3-Clause), for reading a disc image
in a CHD, with the decoders it carries: the LZMA SDK's (public domain), [miniz](https://github.com/richgel999/miniz/tree/3.1.2) (MIT), [zstd](https://github.com/facebook/zstd/tree/v1.5.7)
(BSD-3-Clause, or GPLv2) and dr_flac (public domain, or MIT-0). Their licenses are in their files there.

The PC port uses David Reid's [dr_libs](https://github.com/mackron/dr_libs/tree/dfbebc36e7a17a0f9511798c1bd77d96f0e74413)
for local music. `dr_flac.h`, `dr_wav.h` and `dr_mp3.h` are in `port/ext/dr_libs` under the Unlicense
or MIT-0. The license is included in `licenses/dr_libs.txt`.

`port/ext/gekkonet` is [GekkoNet](https://github.com/HeatXD/GekkoNet) (BSD-2-Clause, Jamie Meyer), the PC build's
netplay, with the library it carries, [zpp_bits](https://github.com/eyalz800/zpp_bits) (MIT). Their licenses are
in their files there; the Windows release carries both in `licenses`. `port/ext/monocypher` is
[Monocypher](https://monocypher.org) 4.0.2 (CC0 or BSD-2-Clause, Loup Vaillant and others), for netplay and Linux
update signatures;
its license is in `LICENCE.md` there and in the Windows release's `licenses`.

All games, characters, trademarks and audiovisual assets belong to their respective owners.
This project is unaffiliated with Capcom, Marvel, SNK and Sega.
