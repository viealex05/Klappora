#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Erzeugt daten/usrcheat.dat.xz aus einer neuen und beliebig vielen aelteren Datenbanken.

  cheatdb.py NEU.dat [ALT.dat ...] ZIEL.dat.xz

Alles aus NEU bleibt, dazu kommen die Spielfassungen (Code + Kopf-CRC), die nur in ALT
stehen. Voreingeschaltete Cheats werden ausgeschaltet, kaputte Zeichen ersetzt, Codes gegen
Kopierschutz (siehe WEG) entfernt.
"""
import lzma
import re
import struct
import sys


# Codes, die einen Kopierschutz umgehen, gehoeren nicht in ein oeffentliches Paket
WEG = re.compile(rb"pirac|ique ds region lock", re.I)


def rund(p):
    return (p + 3) & ~3


class Zaehler:
    cheats = an = zeichen = weg = 0


def text(b, p, z):
    e = b.index(0, p)
    t = b[p:e]
    try:
        t.decode()
    except UnicodeDecodeError:
        t = t.replace(b"\xb3\xd5", b"'s").decode("ascii", "replace").replace("\ufffd", "?").encode()
        z.zeichen += 1
    return t, e + 1


def saeubern(b, z):
    """Gibt den bereinigten Abschnitt eines Spiels zurueck, None wenn nichts uebrig bleibt."""
    def u32(p):
        return struct.unpack_from("<I", b, p)[0]

    def voll(t):
        return t + bytes(-len(t) % 4)

    vorher = z.weg
    name, p = text(b, 0, z)
    p = rund(p)
    marke, anzahl = u32(p) & 0xF0000000, u32(p) & 0x0FFFFFFF
    kopf = b[p + 4:p + 36]
    p += 36
    aus, n, neu, echte = [], 0, 0, 0
    while n < anzahl:
        art, inhalt, ordner, teile = u32(p) >> 24, 1, None, []
        if art >> 4 & 1:
            inhalt = u32(p) & 0xFFFFFF
            t1, q = text(b, p + 4, z)
            t2, q = text(b, q, z)
            ordner, p = voll(t1 + b"\0" + t2 + b"\0"), rund(q)
            n += 1
        for _ in range(inhalt):
            laenge = u32(p) & 0xFFFFFF
            t1, q = text(b, p + 4, z)
            t2, q = text(b, q, z)
            q = rund(q)
            ende = q + 4 + u32(q) * 4
            assert ende <= p + (laenge + 1) * 4 <= len(b)
            if WEG.search(t1) or WEG.search(t2):
                z.weg += 1
            else:
                z.an += b[p + 3] != 0
                echte += u32(q) > 0
                r = voll(t1 + b"\0" + t2 + b"\0") + b[q:ende]
                teile.append(struct.pack("<I", len(r) // 4) + r)
            p += (laenge + 1) * 4
            n += 1
        if ordner is not None and (teile or not inhalt):
            aus.append(struct.pack("<I", art << 24 | len(teile)) + ordner)
            neu += 1
        aus += teile
        neu += len(teile)
        z.cheats += len(teile)
    if not echte and z.weg > vorher: # reine Texteintraege wie die Danksagungen bleiben
        return None
    return voll(name + b"\0") + struct.pack("<I", marke | neu) + kopf + b"".join(aus)


def lesen(pfad):
    d = open(pfad, "rb").read()
    assert d[:12] == b"R4 CheatCode", pfad
    zeilen = []
    while True:
        code, crc, pos = struct.unpack_from("<4sII", d, 0x100 + 16 * len(zeilen))
        if not pos:
            break
        zeilen.append((code, crc, pos))
    ende = [z[2] for z in zeilen[1:]] + [len(d)]
    return d[:0x100], [((c, crc), d[p:e]) for (c, crc, p), e in zip(zeilen, ende)]


def main():
    quellen, ziel = sys.argv[1:-1], sys.argv[-1]
    kopf, da, spiele = None, set(), []
    for q in quellen:
        k, liste = lesen(q)
        kopf = kopf or k
        neu = [(s, b) for s, b in liste if s not in da]
        da.update(s for s, _ in neu)
        spiele += neu
        print(f"{q}: {len(neu)} von {len(liste)} Spielfassungen")
    z = Zaehler()
    spiele = [(s, b) for s, b in ((s, saeubern(b, z)) for s, b in spiele) if b]
    pos = 0x100 + 16 * (len(spiele) + 1)
    index = b""
    for (code, crc), b in spiele:
        index += struct.pack("<4sIII", code, crc, pos, 0)
        pos += len(b)
    aus = kopf + index + bytes(16) + b"".join(b for _, b in spiele)
    with open(ziel, "wb") as f:
        f.write(lzma.compress(aus, preset=9 | lzma.PRESET_EXTREME))
    print(f"{len(spiele)} Spielfassungen, {len({s[0] for s, _ in spiele})} Spielcodes, {z.cheats} Cheats, "
          f"{len(aus)} Bytes; entfernt {z.weg}, ausgeschaltet {z.an}, Zeichen ersetzt {z.zeichen}")


main()
