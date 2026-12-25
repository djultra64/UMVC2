#!/usr/bin/env python3
"""Manage UMVC2's Ed25519 update signatures with OpenSSL 3."""
import argparse
import hashlib
import os
from pathlib import Path
import re
import stat
import subprocess
import tempfile

PRIVATE = Path.home() / ".config/umvc2-release/update_key"
PUBLIC = Path(__file__).resolve().parents[2] / "port/dist/update_key.pub"
ED25519_SPKI = bytes.fromhex("302a300506032b6570032100")
PACKAGE_LIMIT = 64 * 1024 * 1024
DOMAIN = b"umvc2-update\n"
TAG = r"(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)(?:-[0-9A-Za-z-]+(?:\.[0-9A-Za-z-]+)*)?(?:\+[0-9A-Za-z-]+(?:\.[0-9A-Za-z-]+)*)?"


def openssl(*args, **kwargs):
    return subprocess.run(["openssl", *args], check=True, **kwargs)


def local_key():
    if PRIVATE.parent.is_symlink() or stat.S_IMODE(PRIVATE.parent.stat().st_mode) != 0o700:
        raise ValueError("The private key directory must have mode 700.")
    info = PRIVATE.lstat()
    if not stat.S_ISREG(info.st_mode) or stat.S_IMODE(info.st_mode) != 0o600:
        raise ValueError("The private key must be a regular file with mode 600.")
    return str(PRIVATE)


def generate():
    PRIVATE.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
    if PRIVATE.parent.is_symlink() or stat.S_IMODE(PRIVATE.parent.stat().st_mode) != 0o700:
        raise ValueError("The private key directory must have mode 700.")
    if PRIVATE.exists() or PUBLIC.exists():
        raise ValueError("An update key already exists. Use the existing key to sign releases.")
    fd = os.open(PRIVATE, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o600)
    try:
        with os.fdopen(fd, "wb") as key:
            openssl("genpkey", "-algorithm", "ED25519", stdout=key)
            key.flush()
            os.fsync(key.fileno())
    except BaseException:
        PRIVATE.unlink()
        raise
    der = openssl("pkey", "-in", local_key(), "-pubout", "-outform", "DER",
                  stdout=subprocess.PIPE).stdout
    if len(der) != len(ED25519_SPKI) + 32 or not der.startswith(ED25519_SPKI):
        raise ValueError("OpenSSL returned an unexpected public key.")
    with PUBLIC.open("x", encoding="ascii") as pub:
        pub.write(der[len(ED25519_SPKI):].hex() + "\n")
    print("Created the UMVC2 update key and public key.")


def message(package):
    match = re.fullmatch(r"umvc2-linux-(" + TAG + r")\.tar\.gz", package.name)
    if not match or len(match[1]) >= 64:
        raise ValueError("Expected a package named umvc2-linux-<version>.tar.gz.")
    pre = match[1].partition("+")[0].partition("-")[2]
    if any(s.isdigit() and len(s) > 1 and s[0] == "0" for s in pre.split(".")):
        raise ValueError("Numeric prerelease identifiers cannot start with zero.")
    digest = hashlib.blake2b()
    size = 0
    with package.open("rb") as contents:
        for block in iter(lambda: contents.read(1024 * 1024), b""):
            size += len(block)
            if size > PACKAGE_LIMIT:
                raise ValueError("Package exceeds the updater's size limit.")
            digest.update(block)
    if not size:
        raise ValueError("Package is empty.")
    return DOMAIN + package.name.encode("ascii") + b"\n" + digest.digest()


def verify(text, workdir):
    if not re.fullmatch(r"[0-9a-fA-F]{128}\n?", text):
        raise ValueError("Expected a 64-byte hexadecimal signature.")
    pub = bytes.fromhex(PUBLIC.read_text(encoding="ascii").strip())
    if len(pub) != 32:
        raise ValueError("Expected a 32-byte public key.")
    public = workdir / "public.der"
    binary = workdir / "signature"
    public.write_bytes(ED25519_SPKI + pub)
    binary.write_bytes(bytes.fromhex(text))
    openssl("pkeyutl", "-verify", "-pubin", "-keyform", "DER", "-inkey", str(public),
            "-rawin", "-in", str(workdir / "message"), "-sigfile", str(binary))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("generate")
    for command in ("sign", "verify"):
        commands.add_parser(command).add_argument("package", type=Path)
    args = parser.parse_args()
    if args.command == "generate":
        generate()
        return
    package = args.package
    signature = package.with_name(package.name + ".sig")
    with tempfile.TemporaryDirectory(prefix="umvc2-sign-") as directory:
        workdir = Path(directory)
        payload = workdir / "message"
        payload.write_bytes(message(package))
        if args.command == "sign":
            result = openssl("pkeyutl", "-sign", "-rawin", "-inkey", local_key(), "-in",
                             str(payload), stdout=subprocess.PIPE).stdout
            text = result.hex() + "\n"
            verify(text, workdir)
            with signature.open("x", encoding="ascii") as output:
                output.write(text)
            print(f"Signed {package.name}.")
        else:
            verify(signature.read_text(encoding="ascii"), workdir)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        raise SystemExit(str(error)) from None
