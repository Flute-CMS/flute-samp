#!/usr/bin/env python3
"""Makes every symbol requests.so defines bind to its own copy (STV_PROTECTED in .dynsym), as linking it with
-Bsymbolic --exclude-libs ALL would have.

pawn-requests 0.11.1 links libstdc++ and libgcc statically but exports them. omp-server exports its own static
libstdc++, and the plugin's references bind to that copy first: when a request fails, the plugin's unwinder runs the
server's __gxx_personality_v0, whose libgcc_s accessors abort the process, so a site that is down kills the game
server. Protected symbols are still exported but always resolve inside the plugin, template statics included.
  tools/patch-requests.py <requests.so>
"""
import struct
import sys

path = sys.argv[1]
with open(path, "r+b") as f:
    elf = bytearray(f.read())
    assert elf[:4] == b"\x7fELF" and elf[4] == 1 and elf[5] == 1, "expected a 32-bit little-endian ELF"
    shoff, = struct.unpack_from("<I", elf, 0x20)
    shentsize, shnum = struct.unpack_from("<HH", elf, 0x2E)
    for i in range(shnum):
        sh_type, = struct.unpack_from("<I", elf, shoff + i * shentsize + 4)
        if sh_type != 11:  # SHT_DYNSYM
            continue
        off, size, _, _, _, entsize = struct.unpack_from("<IIIIII", elf, shoff + i * shentsize + 16)
        for sym in range(off + entsize, off + size, entsize):  # entry 0 is the null symbol
            shndx, = struct.unpack_from("<H", elf, sym + 14)
            if shndx != 0:
                elf[sym + 13] = (elf[sym + 13] & ~3) | 3  # STV_PROTECTED
    f.seek(0)
    f.write(elf)
