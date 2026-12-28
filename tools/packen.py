#!/usr/bin/env python3
"""Macht aus dem Starter ein SCFW.SC, wie es der SuperCard-Kernel erwartet.

BlocksDS legt den ARM9-Einsprung auf 0x02000800, der Original-Kernel auf den
Anfang des ARM9-Teils (0x02000000). Ein Sprungbefehl am Anfang bedient beides.
"""
import struct, sys

datei = sys.argv[1]
d = bytearray(open(datei, "rb").read())
offset, einsprung, laden, _ = struct.unpack_from("<4I", d, 0x20)
if einsprung != laden:
    if any(d[offset:offset + 4]):
        sys.exit("packen.py: Anfang des ARM9-Teils ist nicht frei")
    struct.pack_into("<I", d, offset, 0xEA000000 | ((einsprung - laden - 8) // 4))
    struct.pack_into("<I", d, 0x24, laden)
crc = 0xFFFF
for b in d[:0x15E]:
    crc ^= b
    for _ in range(8):
        crc = (crc >> 1) ^ (0xA001 if crc & 1 else 0)
struct.pack_into("<H", d, 0x15E, crc)
open(datei, "wb").write(d)
