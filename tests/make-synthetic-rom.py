#!/usr/bin/env python3
"""Writes a synthetic Pac-Man rom set for the tests.

The files have the names and sizes MAME 2003-Plus expects for the machine
"puckman", and contents that are not the real ROMs: MAME loads them and says
its checksums are wrong (a warning, not a missing file), so the machine runs
garbage instead of a game. That is enough to prove the two builds run the
same machine, frame for frame; it is not a claim that Pac-Man plays.

No copyrighted byte is written: every file is a fixed pattern.

usage: make-synthetic-rom.py <workdir>
"""
import hashlib
import json
import os
import sys
import zipfile

# name, size: from ROM_START(puckman) in src/drivers/pacman.c
FILES = [
    ("namcopac.6e", 0x1000),
    ("namcopac.6f", 0x1000),
    ("namcopac.6h", 0x1000),
    ("namcopac.6j", 0x1000),
    ("pacman.5e", 0x1000),
    ("pacman.5f", 0x1000),
    ("82s123.7f", 0x20),
    ("82s126.4a", 0x100),
    ("82s126.1m", 0x100),
    ("82s126.3m", 0x100),
]


def content(name, size):
    out = bytearray()
    counter = 0
    while len(out) < size:
        out += hashlib.sha256(("%s-%d" % (name, counter)).encode()).digest()
        counter += 1
    return bytes(out[:size])


def main():
    work = sys.argv[1]
    os.makedirs(work, exist_ok=True)
    path = os.path.join(work, "puckman.zip")
    with zipfile.ZipFile(path, "w", zipfile.ZIP_STORED) as z:
        for name, size in FILES:
            info = zipfile.ZipInfo(name, (1980, 1, 1, 0, 0, 0))
            info.external_attr = 0o644 << 16
            z.writestr(info, content(name, size))
    with open(os.path.join(work, "slots"), "w") as f:
        json.dump({"game": ["puckman.zip"]}, f)
    with open(os.path.join(work, "settings"), "w") as f:
        json.dump({}, f)
    print("wrote %s and slots" % path)


if __name__ == "__main__":
    main()
