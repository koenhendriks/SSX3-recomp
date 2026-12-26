#!/usr/bin/env python3
"""A copy of the game's exe whose shaders the graphics driver has never seen.

    python3 tools/cold_shaders.py build/ssx3_recomp.exe build/cold.exe

Drivers keep compiled pipelines on disk, so what a player gets on the first
start of a new version cannot be seen on a PC that ran the build before. This
writes a random number into the generator word of every embedded SPIR-V module
(it has no meaning to the driver, but is part of what the cache is keyed by).
The copy is cold for one run; make another for the next.
"""
import random
import struct
import sys

src, dst = sys.argv[1:3]
exe = bytearray(open(src, "rb").read())
rnd = random.SystemRandom()
at = n = 0
while (at := exe.find(b"\x03\x02\x23\x07", at)) >= 0:
    version, generator, _bound, schema = struct.unpack_from("<4I", exe, at + 4)
    if version & 0xFF0000FF == 0 and version >> 16 == 1 and schema == 0:
        struct.pack_into("<I", exe, at + 8, generator & 0xFFFF0000 | rnd.randrange(1, 65536))
        n += 1
    at += 4
open(dst, "wb").write(exe)
print(f"{n} shader modules changed: {dst}")
