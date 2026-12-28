#!/usr/bin/env python3
"""Erzeugt daten/*.bin (Schriften, Symbole, Bildmarke, Speichergroessen), icon.png
und bilder/logo.png.

Nur noetig, wenn sich Schrift oder Symbole aendern; die Ergebnisse liegen im
Repository. Braucht Pillow und die Schrift Inter (SIL OFL).
  tools/daten.py [Pfad zu melonDS/src/ROMList.cpp]
"""
import math, os, re, struct, sys
from PIL import Image, ImageDraw, ImageFont, ImageChops

ORDNER = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
INTER = os.environ.get("INTER", "/usr/share/fonts/opentype/inter/")

# ---------------------------------------------------------------- Schriften
TEXT = (list(range(0x20, 0x7F)) + list(range(0xA1, 0x180)) +
        [ord(c) for c in "ȘșȚț–—‘’‚“”„†•…‰‹›€™←↑→↓−×÷✓"])
UHR = [ord(c) for c in "0123456789:"]

def schrift(name, datei, groesse, zeichen, gamma=1.0):
    f = ImageFont.truetype(INTER + datei, groesse)
    fehlt = f.getmask("\uFFFF").getbbox()
    auf, ab = f.getmetrics()
    kopf, bild = [], bytearray()
    for cp in sorted(set(zeichen)):
        c = chr(cp)
        l, o, r, u = f.getbbox(c)
        b, h = r - l, u - o
        breite = round(f.getlength(c))
        im = Image.new("L", (max(b, 1), max(h, 1)))
        ImageDraw.Draw(im).text((-l, -o), c, font=f, fill=255)
        px = im.load()
        if b <= 0 or h <= 0:
            b = h = 0
        kopf.append((cp, len(bild), b, h, l, o, breite))
        for y in range(h):
            zeile = [min(15, round((px[x, y] / 255) ** gamma * 15)) for x in range(b)]
            if b & 1:
                zeile.append(0)
            for i in range(0, len(zeile), 2):
                bild.append(zeile[i] | zeile[i + 1] << 4)
    with open(f"{ORDNER}/daten/{name}.bin", "wb") as d:
        d.write(struct.pack("<HBB", len(kopf), auf + ab, auf))
        for k in kopf:
            d.write(struct.pack("<HHBBbbBx", k[0], k[1], *k[2:]))
        d.write(bild)
    print(name, len(kopf), "Zeichen", os.path.getsize(f"{ORDNER}/daten/{name}.bin"), "Byte")

# ------------------------------------------------------------------ Symbole
S = 16  # Zeichenvergroesserung
class Stift:
    def __init__(s, n):
        s.n = n
        s.im = Image.new("L", (n * S, n * S))
        s.d = ImageDraw.Draw(s.im)
    def p(s, *z): return [v * S for v in z]
    def linie(s, *z, b=1.6, zu=False):
        pt = [(z[i] * S, z[i + 1] * S) for i in range(0, len(z), 2)]
        if zu: pt.append(pt[0])
        s.d.line(pt, fill=255, width=round(b * S), joint="curve")
        for x, y in pt:
            r = b * S / 2
            s.d.ellipse((x - r, y - r, x + r, y + r), fill=255)
    def voll(s, *z, f=255): s.d.polygon([(z[i] * S, z[i + 1] * S) for i in range(0, len(z), 2)], fill=f)
    def rund(s, x, y, X, Y, r, b=None, f=255):
        k = dict(radius=r * S)
        s.d.rounded_rectangle(s.p(x, y, X, Y), fill=f if b is None else None, outline=f if b else None, width=round((b or 0) * S), **k)
    def kreis(s, x, y, r, b=None, f=255):
        s.d.ellipse(s.p(x - r, y - r, x + r, y + r), fill=f if b is None else None, outline=f if b else None, width=round((b or 0) * S))
    def bogen(s, x, y, r, a, e, b=1.6): s.d.arc(s.p(x - r, y - r, x + r, y + r), a, e, fill=255, width=round(b * S))
    def fertig(s): return s.im.resize((s.n, s.n), Image.LANCZOS)

SYM = {}
def symbol(f): SYM[f.__name__] = f; return f

def stern(cx, cy, r, q=0.45):
    z = []
    for i in range(10):
        a = -math.pi / 2 + i * math.pi / 5; k = r if i % 2 == 0 else r * q
        z += [cx + k * math.cos(a), cy + k * math.sin(a)]
    return z

@symbol
def HAUS(s): s.linie(2, 8, 8, 2.4, 14, 8); s.linie(4, 7, 4, 13.4, 12, 13.4, 12, 7); s.linie(8, 13, 8, 10)
@symbol
def SPIELE(s): s.rund(1, 4, 15, 12.6, 4.2, 1.6); s.linie(4.4, 8.3, 7.2, 8.3, b=1.4); s.linie(5.8, 6.9, 5.8, 9.7, b=1.4); s.kreis(10.4, 9.4, 1); s.kreis(12, 7.2, 1)
@symbol
def ORDNER_(s): s.voll(1.5, 3, 6.4, 3, 8, 5, 8, 7, 1.5, 7); s.rund(1.5, 4.8, 14.5, 13, 1.4)
@symbol
def EXTRAS(s):
    for x in (2, 9):
        for y in (2, 9): s.rund(x, y, x + 5, y + 5, 1.3, 1.5)
@symbol
def ZAHNRAD(s):
    for i in range(8):
        a = i * math.pi / 4; s.linie(8 + 4.6 * math.cos(a), 8 + 4.6 * math.sin(a), 8 + 6.3 * math.cos(a), 8 + 6.3 * math.sin(a), b=2.2)
    s.kreis(8, 8, 5.2); s.kreis(8, 8, 2.2, f=0)
@symbol
def STERN(s): s.voll(*stern(8, 8.5, 7))
@symbol
def STERN_LEER(s): s.linie(*stern(8, 8.5, 6.2), b=1.3, zu=True)
@symbol
def DATEI(s): s.linie(3.5, 2, 9.5, 2, 12.5, 5, 12.5, 14, 3.5, 14, b=1.4, zu=True); s.linie(9.3, 2.4, 9.3, 5.4, 12.3, 5.4, b=1.2)
@symbol
def TEXT_(s): DATEI(s); s.linie(5.8, 8, 10.2, 8, b=1.1); s.linie(5.8, 10.8, 10.2, 10.8, b=1.1)
@symbol
def BILD(s): s.rund(1.6, 2.8, 14.4, 13.2, 1.6, 1.4); s.kreis(5.2, 6.3, 1.3); s.voll(3, 12, 7, 8.4, 9, 10.2, 11, 7.8, 13.2, 10.6, 13.2, 12.2, 3, 12.2)
@symbol
def KARTE(s): s.linie(3, 2, 11.5, 2, 13, 3.5, 13, 14, 3, 14, b=1.4, zu=True); s.rund(5, 4.6, 11, 9, .6); [s.linie(x, 11.4, x, 12.4, b=1) for x in (5.4, 7.2, 9, 10.8)]
@symbol
def MODUL(s): s.rund(1.4, 4, 14.6, 12.6, 1.2, 1.4); s.rund(4, 6.2, 12, 9.4, .5); s.linie(4, 14, 12, 14, b=1.4)
@symbol
def KORB(s): s.linie(2.6, 4.2, 13.4, 4.2, b=1.5); s.linie(6.2, 2.2, 9.8, 2.2, b=1.5); s.linie(4, 4.6, 4.8, 14, 11.2, 14, 12, 4.6, b=1.5); s.linie(6.8, 7, 7, 11.4, b=1.1); s.linie(9.2, 7, 9, 11.4, b=1.1)
@symbol
def KOPIE(s): s.rund(5, 5, 14, 14, 1.4, 1.5); s.linie(10.6, 2.6, 3.4, 2.6, 2.6, 3.4, 2.6, 10.6, b=1.5)
@symbol
def SCHERE(s): s.kreis(4, 12, 2.2, 1.4); s.kreis(12, 12, 2.2, 1.4); s.linie(5.2, 10.4, 11.4, 2, b=1.4); s.linie(10.8, 10.4, 4.6, 2, b=1.4)
@symbol
def EINFUEGEN(s): s.rund(3, 2.8, 13, 14.2, 1.4, 1.5); s.rund(5.6, 1.4, 10.4, 4.6, 1); s.linie(8, 6.6, 8, 11, b=1.4); s.linie(5.9, 9.2, 8, 11.4, 10.1, 9.2, b=1.4)
@symbol
def START(s): s.voll(4.6, 2.4, 13.4, 8, 4.6, 13.6); s.linie(4.6, 3, 12.6, 8, 4.6, 13, b=1.2, zu=True)
@symbol
def SPEICHER(s): s.linie(2.4, 2.4, 11, 2.4, 13.6, 5, 13.6, 13.6, 2.4, 13.6, b=1.5, zu=True); s.rund(5, 2.4, 10, 6, .4); s.rund(4.8, 8.8, 11.2, 13.6, .4, 1.2)
@symbol
def CHEAT(s): s.voll(9.4, 1.2, 3, 9, 7.4, 9, 6.4, 14.8, 13, 6.6, 8.6, 6.6)
@symbol
def SUCHE(s): s.kreis(6.8, 6.8, 4.9, 1.7); s.linie(10.4, 10.4, 14, 14, b=2)
@symbol
def UHR_(s): s.kreis(8, 8, 6.8, 1.5); s.linie(8, 4.4, 8, 8.2, 10.6, 9.6, b=1.4)
@symbol
def SCHLOSS(s): s.rund(2.8, 7, 13.2, 14, 1.6); s.bogen(8, 6.6, 4.4, 180, 360, 1.7); s.kreis(8, 10.4, 1.3, f=0)
@symbol
def ZURUECK(s): s.linie(9.8, 3, 4.8, 8, 9.8, 13, b=1.9)
@symbol
def WEITER(s): s.linie(6.2, 3, 11.2, 8, 6.2, 13, b=1.9)
@symbol
def HOCH(s): s.linie(8, 13.4, 8, 3, b=1.7); s.linie(3.8, 7, 8, 2.8, 12.2, 7, b=1.7)
@symbol
def HAKEN(s): s.linie(2.6, 8.6, 6.4, 12.2, 13.4, 4.4, b=2)
@symbol
def PLUS(s): s.linie(8, 2.8, 8, 13.2, b=1.8); s.linie(2.8, 8, 13.2, 8, b=1.8)
@symbol
def INFO(s): s.kreis(8, 8, 6.8, 1.5); s.kreis(8, 4.9, 1.05); s.linie(8, 7.6, 8, 11.4, b=1.7)
@symbol
def NEU(s): s.bogen(8, 8, 6.1, 330, 250, 1.6); s.voll(8.6, .2, 8.6, 5, 4.4, 2.6)
@symbol
def MOND(s): s.kreis(7.4, 8.4, 6.4); s.kreis(10.6, 5.8, 5.6, f=0)
@symbol
def FARBE(s): s.kreis(8, 8, 6.8); [s.kreis(8 + 3.9 * math.cos(a), 8 + 3.9 * math.sin(a), 1.25, f=0) for a in (-2.6, -1.57, -.5, 2.9)]; s.kreis(10.4, 11, 2.2, f=0)
@symbol
def WELT(s): s.kreis(8, 8, 6.8, 1.3); s.d.ellipse(s.p(5, 1.4, 11, 14.6), outline=255, width=round(1.1 * S)); s.linie(1.6, 8, 14.4, 8, b=1.1)
@symbol
def HELL(s): s.kreis(8, 8, 3.2); [s.linie(8 + 5 * math.cos(i * math.pi / 4), 8 + 5 * math.sin(i * math.pi / 4), 8 + 6.7 * math.cos(i * math.pi / 4), 8 + 6.7 * math.sin(i * math.pi / 4), b=1.4) for i in range(8)]
@symbol
def TON(s): s.voll(1.6, 6, 4.4, 6, 8, 2.8, 8, 13.2, 4.4, 10, 1.6, 10); s.bogen(8, 8, 3.2, -50, 50, 1.4); s.bogen(8, 8, 6, -50, 50, 1.4)
@symbol
def TASTE(s): s.rund(1.4, 5, 14.6, 12, 3.5, 1.4); s.kreis(5, 8.5, 1.3); s.kreis(8, 8.5, 1.3); s.kreis(11, 8.5, 1.3)
@symbol
def BUCH(s): s.linie(8, 4, 5.6, 2.8, 1.8, 2.8, 1.8, 12.4, 5.6, 12.4, 8, 13.6, 10.4, 12.4, 14.2, 12.4, 14.2, 2.8, 10.4, 2.8, 8, 4, 8, 13, b=1.4)
@symbol
def STATISTIK(s): s.rund(2, 8.6, 5, 14, .8); s.rund(6.5, 5, 9.5, 14, .8); s.rund(11, 2, 14, 14, .8)
@symbol
def STIFT(s): s.linie(3, 13, 3.6, 10, 11, 2.8, 13.2, 5, 6, 12.4, b=1.5, zu=True)
@symbol
def PUNKTE(s): [s.kreis(x, 8, 1.5) for x in (3, 8, 13)]
@symbol
def APP(s): s.rund(2, 2, 14, 14, 3.4, 1.5); s.voll(6.2, 5, 11, 8, 6.2, 11)
@symbol
def KREUZ(s): s.linie(3.6, 3.6, 12.4, 12.4, b=1.8); s.linie(12.4, 3.6, 3.6, 12.4, b=1.8)
@symbol
def ENTER(s): s.linie(13, 3.4, 13, 9, 3.4, 9, b=1.6); s.linie(6.4, 5.8, 3.2, 9, 6.4, 12.2, b=1.6)
@symbol
def LOESCHEN(s): s.linie(5.4, 3, 14.4, 3, 14.4, 13, 5.4, 13, 1.2, 8, b=1.4, zu=True); s.linie(7.6, 6, 11.6, 10, b=1.4); s.linie(11.6, 6, 7.6, 10, b=1.4)

def symbole():
    bild = bytearray()
    for name, f in SYM.items():
        s = Stift(16); f(s); im = s.fertig(); px = im.load()
        for y in range(16):
            for x in range(0, 16, 2):
                bild.append(round(px[x, y] / 17) | round(px[x + 1, y] / 17) << 4)
    open(f"{ORDNER}/daten/symbole.bin", "wb").write(bild)
    with open(f"{ORDNER}/source/symbole.h", "w") as h:
        h.write("// Erzeugt von tools/daten.py\n#pragma once\nenum Symbol {\n")
        h.writelines(f"    SYM_{n.rstrip('_')},\n" for n in SYM)
        h.write("    SYM_ANZAHL,\n    SYM_KEINS = -1\n};\n")
    print("symbole", len(SYM))

# ------------------------------------------------------------------ Bildmarke
# Ein K, dessen Arme ein aufgeklapptes Gehaeuse sind, vor einem Polarlicht
def marke(g):
    """Bildmarke mit g x g Punkten (RGBA). Entworfen auf einem Raster von 32."""
    stufen = ((38, 214, 186), (62, 120, 250), (158, 66, 232))
    klein = Image.new("RGB", (64, 64))
    for y in range(64):
        for x in range(64):
            t = (x + y) / 126 * 2
            i = min(int(t), 1)
            klein.putpixel((x, y), tuple(round(a + (b - a) * (t - i)) for a, b in zip(stufen[i], stufen[i + 1])))
    n, k = g * 8, g * 8 / 32
    im = klein.resize((n, n), Image.BICUBIC)
    z = ImageDraw.Draw(im)
    def strich(x1, y1, x2, y2, w=3.6):
        z.line([v * k for v in (x1, y1, x2, y2)], fill=(255, 255, 255), width=round(w * k))
        for x, y in ((x1, y1), (x2, y2)):
            z.ellipse([v * k for v in (x - w / 2, y - w / 2, x + w / 2, y + w / 2)], fill=(255, 255, 255))
    strich(9.5, 8.3, 9.5, 23.7)
    strich(14.8, 16, 22.6, 8.3)
    strich(14.8, 16, 22.6, 23.7)
    z.ellipse([v * k for v in (20.9, 14.3, 24.3, 17.7)], fill=(255, 255, 255))
    maske = Image.new("L", (n, n))
    ImageDraw.Draw(maske).rounded_rectangle((k, k, n - k, n - k), 8 * k, fill=255)
    im.putalpha(maske)
    return im.resize((g, g), Image.LANCZOS)

def hart(im):  # ohne halbdurchsichtige Raender, die kennt der DS hier nicht
    maske = im.getchannel("A").point(lambda v: 255 if v > 127 else 0)
    return im.convert("RGB"), maske

def marken():
    im, maske = hart(marke(32))
    im = im.quantize(15, dither=0).convert("RGB")  # DS-Symbole haben 15 Farben und Transparenz
    im.putalpha(maske)
    Image.composite(im, Image.new("RGBA", im.size), maske).save(f"{ORDNER}/icon.png")
    im, maske = hart(marke(64))
    with open(f"{ORDNER}/daten/logo.bin", "wb") as d:  # fuer den Startbildschirm
        for (r, g, b), m in zip(im.get_flattened_data(), maske.get_flattened_data()):
            d.write(struct.pack("<H", 0x8000 | b >> 3 << 10 | g >> 3 << 5 | r >> 3 if m else 0))
    marke(256).save(f"{ORDNER}/bilder/logo.png", optimize=True)

def speichertypen(quelle):
    e = sorted({(int(a, 16), int(c, 16)) for a, c in re.findall(r"\{(0x\w+), 0x\w+, (0x\w+)\}", open(quelle).read()) if int(c, 16) <= 10})
    e = list(dict(e).items())
    with open(f"{ORDNER}/daten/savetypen.bin", "wb") as d:
        d.write(struct.pack("<I", len(e)) + b"".join(struct.pack("<I", a) for a, _ in e) + bytes(c for _, c in e))
    print("savetypen", len(e))

schrift("schrift_klein", "Inter-Medium.otf", 11, TEXT, 0.85)
schrift("schrift_normal", "Inter-Medium.otf", 13, TEXT, 0.85)
schrift("schrift_titel", "Inter-Bold.otf", 16, TEXT, 0.9)
schrift("schrift_uhr", "InterDisplay-Light.otf", 58, UHR)
symbole(); marken()
if len(sys.argv) > 1: speichertypen(sys.argv[1])
