"""The game's code id for netplay: a hash of every file that shapes how the game plays, the same for each host built
from one tree (their line ends made the same), so that two sides play together only when their games are the same.

  game_id.py OUT.h LIST.txt     LIST.txt: lines "ROOT_NAME<TAB>ROOT<TAB>FILE"
"""
import hashlib
import os
import sys


def main(out, listing):
    files = []
    with open(listing, encoding="utf-8") as f:
        for line in f:
            name, root, path = line.rstrip("\n").split("\t")
            files.append((name + "/" + os.path.relpath(path, root).replace("\\", "/"), path))
    h = hashlib.sha256()
    for rel, path in sorted(set(files)):
        with open(path, "rb") as f:
            data = f.read().replace(b"\r\n", b"\n")
        h.update(rel.encode() + b"\0" + len(data).to_bytes(8, "little") + data)
    text = f"#define MVC2_GAME_ID 0x{h.hexdigest()[:16]}ull    /* {len(files)} files */\n"
    old = open(out).read() if os.path.exists(out) else None
    if text != old:
        with open(out, "w", newline="\n") as f:
            f.write(text)


main(*sys.argv[1:])
