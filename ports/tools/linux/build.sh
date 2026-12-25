#!/bin/sh
# usage: tools/linux/build.sh VERSION OUTDIR   (Docker, Podman, or Git Bash with Docker Desktop)
# Builds the 32-bit x86 game in Dockerfile's toolchain (build-linux), then packages it into OUTDIR.
# MVC2_DECOMP selects the source tree (default: the tree around ports/).
# MVC2_CONTAINER_ENGINE overrides Docker-first engine selection.
# MVC2_LINUX_IMAGE uses an existing local image and skips building the toolchain.
# MVC2_LINUX_TESTS=ON runs the disc-free checks before packaging.
# MVC2_TIMING_DISC also runs native animation and collision checks using extracted retail data.
set -eu
v=${1:?usage: build.sh VERSION OUTDIR} out=${2:?usage: build.sh VERSION OUTDIR}
tests=${MVC2_LINUX_TESTS:-OFF}
case "$tests" in
    ON|OFF) ;;
    *) echo 'MVC2_LINUX_TESTS must be ON or OFF' >&2; exit 2 ;;
esac
port=$(cd "$(dirname "$0")/../.." && pwd)
dec=$(cd "${MVC2_DECOMP:-$port/..}" && pwd)
mkdir -p "$out"
out=$(cd "$out" && pwd)
host() { (cd "$1" && { pwd -W 2>/dev/null || pwd; }); }

engine=${MVC2_CONTAINER_ENGINE:-docker}
if [ -z "${MVC2_CONTAINER_ENGINE:-}" ] && ! command -v docker >/dev/null && command -v podman >/dev/null; then
    engine=podman
fi

set --
if [ "${engine##*/}" = podman ] && [ "${MVC2_PODMAN_NO_LABEL:-0}" = 1 ]; then
    # SSHFS sources and local output can be mounted together without relabeling the host files.
    set -- --security-opt label=disable
fi
if [ "$tests" = ON ] && [ -n "${MVC2_TIMING_DISC:-}" ]; then
    set -- "$@" -v "$(host "$MVC2_TIMING_DISC"):/retail:ro" -e MVC2_TIMING_DISC=/retail
fi
image=${MVC2_LINUX_IMAGE:-mvc2-linux-i386}
if [ -n "${MVC2_LINUX_IMAGE:-}" ]; then
    set -- "$@" --pull=never
else
    "$engine" build --platform linux/386 -q -t "$image" "$(host "$port/tools/linux")" > /dev/null
fi

# setarch: cmake takes the processor from uname, which says x86_64 in a 32-bit container
MSYS_NO_PATHCONV=1 "$engine" run --rm --platform linux/386 "$@" -v "$(host "$port"):/port" -v "$(host "$dec"):/decomp:ro" \
    -v "$(host "$out"):/out" -e MVC2_DECOMP=/decomp -w /port "$image" setarch i686 sh -ec \
    'cmake -S . -B build-linux -G Ninja -DCMAKE_PREFIX_PATH=/opt/sdl3 -DMVC2_DECOMP=/decomp -DMVC2_VERSION="$1" -DBUILD_TESTING="$2"
     cmake --build build-linux
     if [ "$2" = ON ]; then
         ctest --test-dir build-linux --output-on-failure --no-tests=error
     fi
     sh tools/linux/package.sh "$1" build-linux /out
     if [ "$2" = ON ]; then
         python3 -B tests/test_package.py /out "$1"
     fi' sh "$v" "$tests"
