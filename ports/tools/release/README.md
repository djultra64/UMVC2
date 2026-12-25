# UMVC2 release packages

Download the two game archives from [djultra64/UMVC2](https://github.com/djultra64/UMVC2/releases).
Use the source tag that matches your download. A release version is a plain SemVer tag such as `0.3.2`.

## Verify a download

On Windows, place the ZIP and its matching `.sha256` file in the same directory and open PowerShell there.

```powershell
$archive = 'umvc2-windows-0.3.2.zip'
$expected = ((Get-Content -LiteralPath "$archive.sha256" -Raw) -split '\s+')[0]
if ((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash -ne $expected) {
    throw 'The ZIP does not match its checksum.'
}
```

On Linux, put the archive, checksum and signature together. Run the first command in the download directory.
To check the signature with Python 3 and OpenSSL 3, run the other command from the matching source tree
with the path to your archive. Leave the original archive name intact.

```sh
sha256sum -c umvc2-linux-0.3.2.tar.gz.sha256
python3 ports/tools/release/update.py verify /path/to/umvc2-linux-0.3.2.tar.gz
```

## Build both archives

Run the following commands from the repository root. The Linux script uses Docker or Podman.
The Windows example cross-compiles with MinGW-w64 in a Debian container. The
[MSYS2 build](../../README.md#pc-windows-msys2-mingw32) also works with the Windows packaging script.

```sh
version=0.3.2
mkdir -p dist
MVC2_LINUX_TESTS=ON sh ports/tools/linux/build.sh "$version" dist
podman build -t localhost/umvc2-mingw-i686 -f ports/tools/windows/Containerfile ports/tools/windows
podman run --rm --network none -v "$PWD:/decomp:ro" -v "$PWD/dist:/out" \
    -w /decomp/ports localhost/umvc2-mingw-i686 sh -ec '
    cmake -G Ninja -S . -B /build -DBUILD_TESTING=OFF \
        -DCMAKE_TOOLCHAIN_FILE=/decomp/ports/tools/windows/mingw-i686.cmake \
        -DCMAKE_PREFIX_PATH=/opt/sdl3/i686-w64-mingw32 -DMVC2_VERSION="$1"
    cmake --build /build
    cmake --install /build --prefix /build/installed
    sh tools/windows/package.sh "$1" /build/installed /out /opt/sdl3/i686-w64-mingw32
' sh "$version"
(cd dist && sha256sum -c ./*.sha256)
```

Use an isolated source checkout. Keep discs, imports, player files and signing material outside the build context.
The [release workflow](../../../.github/workflows/release.yml) makes test artifacts. The maintainer publishes the reviewed packages.

## Sign Linux updates

The existing private signing key lives outside the repository in `~/.config/umvc2-release/update_key` with mode 600.
Keep its directory at mode 700. Existing installations trust the public key in
[`ports/port/dist/update_key.pub`](../../port/dist/update_key.pub). A new keypair is only appropriate for a separate distribution.

```sh
archive="dist/umvc2-linux-$version.tar.gz"
python3 ports/tools/release/update.py sign "$archive"
python3 ports/tools/release/update.py verify "$archive"
```

The signature covers the `umvc2-update` domain, the archive basename and its BLAKE2b-512 digest.
For an offline test, set `UMVC2_UPDATE_FROM` to a directory with the signed archive and its `.sig` and run an older AppImage.
A DEV AppImage also needs `UMVC2_UPDATE_TEST_VERSION` set to the SemVer it should report.
The updater offers only newer versions. On Windows, **Online Mode → Check for Updates** opens the releases page.

## Publish a regular release

Before tagging, check the repository’s effective Git author, committer and active GitHub account.
All three must identify `djultra64`. Review the source, check both packages and publish the tag on the matching commit.
With the tag already present, run the following for a **new** version.

```sh
set -eu
repo=djultra64/UMVC2
test "$(gh api user --jq .login)" = djultra64
for role in GIT_AUTHOR_IDENT GIT_COMMITTER_IDENT; do
    case "$(git var "$role")" in
        'djultra64 <329694832+djultra64@users.noreply.github.com> '*) ;;
        *) exit 1 ;;
    esac
done
windows="dist/umvc2-windows-$version.zip"
linux="dist/umvc2-linux-$version.tar.gz"
gh release create "$version" "$windows" "$windows.sha256" "$linux" "$linux.sha256" "$linux.sig" \
    --repo "$repo" --verify-tag --title "Ultimate Marvel vs. Capcom 2 $version" \
    --notes-file "docs/releases/$version.md" --prerelease=false
gh api "repos/$repo/releases/tags/$version" --jq '{tag_name, draft, prerelease}'
```

Both `draft` and `prerelease` must be `false`. Put experimental limitations in the release notes.
Download the files from the release and recheck their hashes and the Linux signature.
