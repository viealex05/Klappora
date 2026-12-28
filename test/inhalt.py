#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Erzeugt eine Test-Speicherkarte mit erfundenen Spielen: inhalt.py ZIEL
import os, struct, sys, zlib, math
from PIL import Image, ImageDraw
Z = sys.argv[1]
def pfad(p):
    p = os.path.join(Z, p); os.makedirs(os.path.dirname(p), exist_ok=True); return p
def symbol(farbe, form):
    im = Image.new("P", (32, 32), 0)
    pal = [255, 0, 255] + list(farbe) + [255, 255, 255] + [max(0, c - 70) for c in farbe] + [0] * (768 - 12)
    im.putpalette(pal); d = ImageDraw.Draw(im)
    d.rounded_rectangle((0, 0, 31, 31), 7, fill=1)
    if form == 0: d.ellipse((8, 8, 23, 23), fill=2)
    if form == 1: d.polygon([(16, 6), (26, 25), (6, 25)], fill=2)
    if form == 2: d.rectangle((8, 8, 23, 23), fill=2); d.rectangle((12, 12, 19, 19), fill=3)
    if form == 3: d.line((6, 24, 13, 10, 19, 20, 26, 7), fill=2, width=4)
    px = im.load(); b = bytearray(512)
    for y in range(32):
        for x in range(32):
            b[(y // 8 * 4 + x // 8) * 32 + (y & 7) * 4 + (x & 7) // 2] |= px[x, y] << ((x & 1) * 4)
    p = b"".join(struct.pack("<H", (pal[i*3] >> 3) | (pal[i*3+1] >> 3) << 5 | (pal[i*3+2] >> 3) << 10) for i in range(16))
    return bytes(b) + p
def nds(p, code, titel, farbe, form, einheit=0):
    h = bytearray(0x200); h[0:12] = titel.upper().encode("ascii", "replace")[:12].ljust(12, b"\0"); h[12:16] = code.encode()
    h[0x12] = einheit
    struct.pack_into("<IIII", h, 0x20, 0x4000, 0x02000000, 0x02000000, 0x100)
    struct.pack_into("<IIII", h, 0x30, 0x4200, 0x02380000, 0x02380000, 0x100)
    struct.pack_into("<I", h, 0x68, 0x4400)
    b = bytearray(0x840); b[0] = 1; b[0x20:0x240] = symbol(farbe, form)
    for s in range(6):
        t = titel if s != 3 else titel.replace("Garden", "Garten").replace("Voyage", "Reise")
        e = (t + "\nKlappora Test Studio").encode("utf-16le"); b[0x240 + s*256: 0x240 + s*256 + len(e)] = e
    open(pfad(p), "wb").write(bytes(h) + bytes(0x4400 - 0x200) + bytes(b) + os.urandom(20000))
    return bytes(h)
F = [(230,90,80),(70,140,230),(60,170,110),(240,170,50),(150,90,210),(40,170,180)]
N = ["Sky Garden","Pixel Voyage\nThe Long Way Home","Mole Miner","Comet Café","Lantern","Quiz Tower 2","Quiz Tower 10","River Run","Ämter & Drachen","Tiny Trains"]
kopf = {}
for i, n in enumerate(N):
    c = "X%c%cE" % (65 + i, 90 - i)
    kopf[c] = nds("Spiele/%s.nds" % n.split("\n")[0], c, n, F[i % 6], i % 4)
nds("Spiele/Only DSi.nds", "XQQE", "Only DSi", F[1], 1, 3)
g = bytearray(0x4000); g[0xA0:0xAC] = b"ROCKETBEAN\0\0"; g[0xAC:0xB0] = b"XRBE"; g[0xB2] = 0x96
open(pfad("GBA/Rocket Bean.gba"), "wb").write(g)
open(pfad("Spiele/kaputt.nds"), "wb").write(b"kein Spiel")
open(pfad("Spiele/Sky Garden.txt"), "w").write("Sky Garden – Anleitung\n\n" + "\n\n".join("Kapitel %d\nGieße die Wolken, bis sie blühen. Danach öffnet sich das Tor zum nächsten Garten, in dem du neue Samen findest." % i for i in range(1, 12)))
open(pfad("Dokumente/latin1.txt"), "wb").write("Größe, Übung, café\r\nzweite Zeile\r\n".encode("latin-1"))
open(pfad("Dokumente/Notiz.xyz"), "w").write("?")
im = Image.new("RGB", (400, 300)); d = im.load()
for y in range(300):
    for x in range(400):
        w = 30 * math.sin(x / 45) + 170
        d[x, y] = (30 + y // 5, 50 + y // 3, 110 + y // 4) if y < w else (20, 60 + (y - int(w)) // 3, 70)
im.save(pfad("Bilder/Bucht.bmp")); im.convert("P", palette=Image.ADAPTIVE).save(pfad("Bilder/Bucht 256 Farben.bmp"))
c = Image.new("RGB", (128, 115), (230, 90, 80)); q = ImageDraw.Draw(c); q.ellipse((30, 24, 98, 92), fill=(255, 235, 200)); q.rectangle((0, 96, 128, 115), fill=(60, 30, 40))
c.save(pfad("_klappora/cover/XAZE.bmp"))
# Cheat-Datenbank: ein Ordner mit "nur einer", zwei einzelne
def s(*t):
    b = b"".join(x.encode() + b"\0" for x in t); return b + bytes(-len(b) % 4)
def cheat(n, note, codes, an=0):
    r = s(n, note) + struct.pack("<I", len(codes)) + struct.pack("<%dI" % len(codes), *codes)
    return struct.pack("<I", len(r) // 4 | an << 24) + r
inhalt = [cheat("Unendlich Samen", "Hält den Vorrat auf 99", [0x02001234, 99])]
o = [cheat("Regen", "", [0x02002000, 1]), cheat("Sonne", "", [0x02002000, 2]), cheat("Sturm", "", [0x02002000, 3])]
inhalt.append(struct.pack("<I", 0x11000000 | len(o)) + s("Wetter", "Nur eines zugleich") + b"".join(o))
inhalt.append(cheat("Alle Tore offen", "", [0x02003000, 0xFFFFFFFF, 0x02003004, 1]))
o = [cheat("Unendlich Wasser", "", [0x02004000, 99], 1), cheat("Doppelte Ernte", "", [0x02004004, 2]), cheat("Schneller wachsen", "", [0x02004008, 1], 1)]
inhalt.append(struct.pack("<I", 0x10000000 | len(o)) + s("Garten", "") + b"".join(o))
o = [cheat("Maximale Münzen", "", [0x02005000, 9999]), cheat("Laden immer offen", "", [0x02005004, 1])]
inhalt.append(struct.pack("<I", 0x10000000 | len(o)) + s("Laden und Münzen", "") + b"".join(o))
spiel = s("Sky Garden") + struct.pack("<I", 13 | 0xF << 28) + bytes(32) + b"".join(inhalt)
crc = zlib.crc32(kopf["XAZE"]) ^ 0xFFFFFFFF
idx = b"XAZE" + struct.pack("<IQ", crc, 0x200) + bytes(16)
db = (b"R4 CheatCode" + struct.pack("<I", 0x100)).ljust(0x100, b"\0") + idx
open(pfad("_klappora/usrcheat.dat"), "wb").write(db.ljust(0x200, b"\0") + spiel)
