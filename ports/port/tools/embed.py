"""Embed an immutable binary resource as C initializer bytes without conversion."""

from pathlib import Path
import sys

data = Path(sys.argv[1]).read_bytes()
with Path(sys.argv[2]).open("w", encoding="ascii") as out:
    for index in range(0, len(data), 24):
        out.write("".join(f"0x{byte:02x}," for byte in data[index:index+24]) + "\n")
