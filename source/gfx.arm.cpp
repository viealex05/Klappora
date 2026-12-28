// SPDX-License-Identifier: GPL-3.0-or-later
#include "gfx.h"
#include <nds.h>
#include <string.h>
#include "schrift_klein_bin.h"
#include "schrift_normal_bin.h"
#include "schrift_titel_bin.h"
#include "schrift_uhr_bin.h"
#include "symbole_bin.h"

alignas(32) Flaeche oben, unten;
Bereich ausschnitt = {0, 0, BB, BH};
Thema th;
u16 *tapete = nullptr;
static int bgOben, bgUnten;

void ausschnittSetzen(int x, int y, int b, int h)
{
    ausschnitt = {x < 0 ? 0 : x, y < 0 ? 0 : y, x + b > BB ? BB : x + b, y + h > BH ? BH : y + h};
}
void ausschnittVoll() { ausschnitt = {0, 0, BB, BH}; }

static const u8 AKZ[AKZENTE][3] = {
    {64, 132, 255}, {140, 96, 250}, {226, 72, 160}, {236, 72, 72},
    {245, 132, 32}, {232, 178, 20}, {36, 176, 104}, {20, 170, 190},
};
u16 akzentFarbe(int i, bool dunkel)
{
    const u8 *a = AKZ[(u32)i % AKZENTE];
    if (dunkel) // etwas heller, damit Text darauf und daneben lesbar bleibt
        return rgb5(a[0] + (255 - a[0]) / 6, a[1] + (255 - a[1]) / 6, a[2] + (255 - a[2]) / 6);
    return rgb5(a[0] * 7 / 8, a[1] * 7 / 8, a[2] * 7 / 8);
}

void themaSetzen(bool dunkel, int akzent)
{
    if (dunkel)
        th = {rgb5(18, 20, 30), rgb5(28, 32, 50), rgb5(40, 44, 62), rgb5(62, 68, 94), rgb5(60, 66, 88),
              rgb5(244, 246, 252), rgb5(160, 168, 190), 0, rgb5(12, 14, 24), rgb5(90, 210, 130), rgb5(255, 120, 110), true};
    else
        th = {rgb5(238, 241, 248), rgb5(214, 222, 238), rgb5(255, 255, 255), rgb5(222, 230, 246), rgb5(200, 208, 224),
              rgb5(24, 28, 40), rgb5(96, 104, 124), 0, rgb5(255, 255, 255), rgb5(24, 140, 70), rgb5(200, 40, 40), false};
    th.akzent = akzentFarbe(akzent, dunkel);
}

void gfxStart()
{
    lcdMainOnBottom();
    videoSetMode(MODE_5_2D);
    videoSetModeSub(MODE_5_2D);
    vramSetBankA(VRAM_A_MAIN_BG);
    vramSetBankC(VRAM_C_SUB_BG);
    bgUnten = bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    bgOben = bgInitSub(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    dmaFillHalfWords(0x8000, bgGetGfxPtr(bgOben), 256 * 192 * 2);
    dmaFillHalfWords(0x8000, bgGetGfxPtr(bgUnten), 256 * 192 * 2);
}

void zeigen(bool auchOben)
{
    DC_FlushRange(&unten, sizeof(unten));
    if (auchOben)
        DC_FlushRange(&oben, sizeof(oben));
    cothread_yield_irq(IRQ_VBLANK);
    // Beginnt mit der Austastluecke und bleibt damit vor dem Bildaufbau
    dmaCopyWords(3, &unten, bgGetGfxPtr(bgUnten), sizeof(unten));
    if (auchOben)
        dmaCopyWords(3, &oben, bgGetGfxPtr(bgOben), sizeof(oben));
}

static inline u16 mix(u32 u, u32 v, u32 a)
{
    u = (u | u << 16) & 0x03E07C1F;
    v = (v | v << 16) & 0x03E07C1F;
    u = (u + (((v - u) * a) >> 5)) & 0x03E07C1F;
    return (u | u >> 16) | 0x8000;
}
u16 mische(u16 u, u16 v, int a) { return mix(u, v, a); }

ITCM_CODE static void zeile(u16 *z, int n, u32 farbe, u32 a)
{
    if (a >= 32) {
        while (n-- > 0)
            *z++ = farbe;
    } else {
        for (; n-- > 0; z++)
            *z = mix(*z, farbe, a);
    }
}

void rechteck(Flaeche &f, int x, int y, int b, int h, u16 farbe, int a)
{
    int X = x + b, Y = y + h;
    if (x < ausschnitt.x) x = ausschnitt.x;
    if (y < ausschnitt.y) y = ausschnitt.y;
    if (X > ausschnitt.X) X = ausschnitt.X;
    if (Y > ausschnitt.Y) Y = ausschnitt.Y;
    for (; y < Y; y++)
        zeile(f.px + y * BB + x, X - x, farbe, a);
}

// Deckung einer Ecke mit Radius r, 4x4-fach abgetastet
static const u8 *ecke(int r)
{
    static u8 tab[17][16 * 16];
    static bool da[17];
    if (r > 16) r = 16;
    if (!da[r]) {
        da[r] = true;
        for (int y = 0; y < r; y++)
            for (int x = 0; x < r; x++) {
                int n = 0;
                for (int j = 0; j < 4; j++)
                    for (int i = 0; i < 4; i++) {
                        int dx = r * 8 - (x * 8 + i * 2 + 1), dy = r * 8 - (y * 8 + j * 2 + 1);
                        n += dx * dx + dy * dy <= r * r * 64;
                    }
                tab[r][y * 16 + x] = n * 2;
            }
    }
    return tab[r];
}

static inline void punkt(Flaeche &f, int x, int y, u16 farbe, int a)
{
    if (a > 0 && x >= ausschnitt.x && x < ausschnitt.X && y >= ausschnitt.y && y < ausschnitt.Y) {
        u16 *z = &f.px[y * BB + x];
        *z = a >= 32 ? farbe : mix(*z, farbe, a);
    }
}

void rundeck(Flaeche &f, int x, int y, int b, int h, int r, u16 farbe, int a)
{
    if (b <= 0 || h <= 0)
        return;
    if (r * 2 > h) r = h / 2;
    if (r * 2 > b) r = b / 2;
    if (r > 16) r = 16;
    if (r <= 0) {
        rechteck(f, x, y, b, h, farbe, a);
        return;
    }
    rechteck(f, x, y + r, b, h - 2 * r, farbe, a);
    rechteck(f, x + r, y, b - 2 * r, r, farbe, a);
    rechteck(f, x + r, y + h - r, b - 2 * r, r, farbe, a);
    const u8 *e = ecke(r);
    for (int j = 0; j < r; j++)
        for (int i = 0; i < r; i++) {
            int d = e[j * 16 + i] * a / 32;
            if (!d)
                continue;
            punkt(f, x + i, y + j, farbe, d);
            punkt(f, x + b - 1 - i, y + j, farbe, d);
            punkt(f, x + i, y + h - 1 - j, farbe, d);
            punkt(f, x + b - 1 - i, y + h - 1 - j, farbe, d);
        }
}

void rahmen(Flaeche &f, int x, int y, int b, int h, int r, u16 farbe, u16 innen, int d)
{
    rundeck(f, x, y, b, h, r, farbe);
    rundeck(f, x + d, y + d, b - 2 * d, h - 2 * d, r - d, innen);
}

void hintergrund(Flaeche &f)
{
    if (tapete) {
        memcpy(f.px, tapete, sizeof(f.px));
        // Eigenes Bild zuruecknehmen, damit Text lesbar bleibt
        abdunkeln(f, 0);
        return;
    }
    // Verlauf mit 4x4-Raster je Farbkanal, sonst sieht man bei 15 Bit Streifen
    static const u8 RASTER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    for (int y = 0; y < BH; y++) {
        u16 p[4] = {0x8000, 0x8000, 0x8000, 0x8000};
        for (int k = 0; k < 15; k += 5) {
            int von = th.grund >> k & 31, bis = th.grund2 >> k & 31;
            int w = von * 16 + (bis - von) * 16 * y / BH; // vier Bit Nachkommastellen
            for (int i = 0; i < 4; i++) p[i] |= ((w + RASTER[y & 3][i]) >> 4) << k;
        }
        u32 a = p[0] | p[1] << 16, b = p[2] | p[3] << 16;
        u32 *z = (u32 *)(f.px + y * BB);
        for (int x = 0; x < BB / 2; x += 2) z[x] = a, z[x + 1] = b;
    }
}

void abdunkeln(Flaeche &f, int a)
{
    if (a > 0) {
        zeile(f.px, BB * BH, rgb5(0, 0, 0), a);
        return;
    }
    zeile(f.px, BB * BH, th.grund, 12);
}

static const u8 NACH32[16] = {0, 2, 4, 6, 9, 11, 13, 15, 17, 19, 21, 23, 26, 28, 30, 32};

ITCM_CODE static void maske4(Flaeche &f, int x, int y, int b, int h, const u8 *q, u32 farbe)
{
    int schritt = (b + 1) / 2;
    int y0 = y < ausschnitt.y ? ausschnitt.y - y : 0, y1 = y + h > ausschnitt.Y ? ausschnitt.Y - y : h;
    int x0 = x < ausschnitt.x ? ausschnitt.x - x : 0, x1 = x + b > ausschnitt.X ? ausschnitt.X - x : b;
    for (int j = y0; j < y1; j++) {
        const u8 *p = q + j * schritt;
        u16 *z = f.px + (y + j) * BB + x;
        for (int i = x0; i < x1; i++) {
            u32 a = p[i >> 1] >> ((i & 1) * 4) & 15;
            if (a == 15)
                z[i] = farbe;
            else if (a)
                z[i] = mix(z[i], farbe, NACH32[a]);
        }
    }
}

void symbol(Flaeche &f, int x, int y, int s, u16 farbe, int faktor)
{
    if (s < 0 || s >= SYM_ANZAHL)
        return;
    const u8 *q = symbole_bin + s * 128;
    if (faktor == 1) {
        maske4(f, x, y, 16, 16, q, farbe);
        return;
    }
    // Vergroessert mit bilinearer Glaettung
    int n = 16 * faktor;
    auto a = [&](int i, int j) { return i < 0 || j < 0 || i > 15 || j > 15 ? 0 : q[j * 8 + i / 2] >> ((i & 1) * 4) & 15; };
    for (int j = 0; j < n; j++)
        for (int i = 0; i < n; i++) {
            int u = (i * 2 + 1) * 8 / faktor - 8, v = (j * 2 + 1) * 8 / faktor - 8; // 1/16
            int iu = u >> 4, iv = v >> 4, fu = u & 15, fv = v & 15;
            int w = (a(iu, iv) * (16 - fu) + a(iu + 1, iv) * fu) * (16 - fv) + (a(iu, iv + 1) * (16 - fu) + a(iu + 1, iv + 1) * fu) * fv;
            punkt(f, x + i, y + j, farbe, w * 32 / (15 * 256));
        }
}

void bild(Flaeche &f, int x, int y, int b, int h, const u16 *px, int faktor)
{
    for (int j = 0; j < h * faktor; j++) {
        int zy = y + j;
        if (zy < ausschnitt.y || zy >= ausschnitt.Y)
            continue;
        const u16 *q = px + j / faktor * b;
        u16 *z = f.px + zy * BB;
        for (int i = 0; i < b * faktor; i++) {
            u16 p = q[faktor == 1 ? i : i / faktor];
            int zx = x + i;
            if (p & 0x8000 && zx >= ausschnitt.x && zx < ausschnitt.X)
                z[zx] = p;
        }
    }
}

// ------------------------------------------------------------------- Text
struct Zeichen {
    u16 code, offset;
    u8 b, h;
    s8 x, y;
    u8 vor, frei;
};
struct SchriftKopf {
    u16 anzahl;
    u8 hoehe, auf;
    Zeichen z[];
};
static const u8 *const DATEN[] = {schrift_klein_bin, schrift_normal_bin, schrift_titel_bin, schrift_uhr_bin};
static inline const SchriftKopf &kopf(Schrift s) { return *(const SchriftKopf *)DATEN[s]; }

static const Zeichen *finde(const SchriftKopf &k, u32 c)
{
    int l = 0, r = k.anzahl - 1;
    if (c >= 0x20 && c < 0x7F && k.z[0].code == 0x20)
        return &k.z[c - 0x20];
    while (l <= r) {
        int m = (l + r) / 2;
        if (k.z[m].code == c) return &k.z[m];
        if (k.z[m].code < c) l = m + 1; else r = m - 1;
    }
    return nullptr;
}
static const Zeichen *zeichen(const SchriftKopf &k, u32 c)
{
    if (c == 0xA0 || c == 0x2002 || c == 0x3000) c = ' ';
    const Zeichen *z = finde(k, c);
    if (!z) z = finde(k, 0x2022); // unbekannt: Punkt
    return z ? z : &k.z[0];
}

u32 utf8Lesen(const char *&p)
{
    u8 c = *p;
    if (!c) return 0;
    p++;
    if (c < 0x80) return c;
    int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    if (!n) return '?';
    u32 w = c & (0x3F >> n);
    while (n-- && (*p & 0xC0) == 0x80)
        w = w << 6 | (*p++ & 0x3F);
    return w ? w : '?';
}
void utf8Anhaengen(char *&p, u32 c)
{
    if (c < 0x80) *p++ = c;
    else if (c < 0x800) { *p++ = 0xC0 | c >> 6; *p++ = 0x80 | (c & 63); }
    else { *p++ = 0xE0 | c >> 12; *p++ = 0x80 | (c >> 6 & 63); *p++ = 0x80 | (c & 63); }
    *p = 0;
}

int schriftHoehe(Schrift s) { return kopf(s).hoehe; }

static int breiteBis(const SchriftKopf &k, const char *p, const char *ende)
{
    int b = 0;
    while (p != ende) {
        u32 c = utf8Lesen(p);
        if (!c) break;
        b += zeichen(k, c)->vor;
    }
    return b;
}
int textBreite(Schrift s, const char *t) { return breiteBis(kopf(s), t, nullptr); }

static int schreibe(Flaeche &f, const SchriftKopf &k, int x, int y, const char *p, const char *ende, u16 farbe)
{
    const u8 *bits = (const u8 *)&k.z[k.anzahl];
    while (p != ende) {
        u32 c = utf8Lesen(p);
        if (!c) break;
        const Zeichen *z = zeichen(k, c);
        maske4(f, x + z->x, y + z->y, z->b, z->h, bits + z->offset, farbe);
        x += z->vor;
    }
    return x;
}

int text(Flaeche &f, int x, int y, Schrift s, const char *t, u16 farbe, int maxB, Lage l)
{
    const SchriftKopf &k = kopf(s);
    int b = textBreite(s, t);
    const char *ende = nullptr;
    int punkte = 0;
    if (b > maxB) {
        punkte = zeichen(k, 0x2026)->vor;
        b = 0;
        const char *p = t;
        while (*p) {
            const char *q = p;
            int v = zeichen(k, utf8Lesen(q))->vor;
            if (b + v + punkte > maxB)
                break;
            b += v;
            p = q;
        }
        while (p > t && p[-1] == ' ') {
            p--;
            b -= zeichen(k, ' ')->vor;
        }
        ende = p;
        b += punkte;
    }
    if (l == MITTE) x -= b / 2;
    if (l == RECHTS) x -= b;
    if (ende != t)
        x = schreibe(f, k, x, y, t, ende, farbe);
    if (punkte)
        schreibe(f, k, x, y, "\u2026", nullptr, farbe);
    return b;
}

// Findet das Ende der naechsten Zeile; `weiter` zeigt auf den Rest
static const char *umbruch(const SchriftKopf &k, const char *p, int b, const char *&weiter)
{
    const char *wort = nullptr;
    int w = 0;
    while (*p && *p != '\n') {
        const char *q = p;
        u32 c = utf8Lesen(q);
        if (c == ' ') wort = p;
        w += zeichen(k, c)->vor;
        if (w > b) {
            if (wort) {
                weiter = wort + 1;
                return wort;
            }
            weiter = p;
            return p;
        }
        if (c == '-' || c == '/') { // nach Bindestrich trennen erlaubt
            if (*q && *q != ' ' && w + 12 > b) { weiter = q; return q; }
        }
        p = q;
    }
    weiter = *p == '\n' ? p + 1 : p;
    return p;
}

int absatz(Flaeche &f, int x, int y, Schrift s, const char *t, u16 farbe, int b, int maxZ, Lage l)
{
    const SchriftKopf &k = kopf(s);
    int n = 0;
    while (*t && n < maxZ) {
        const char *rest, *e = umbruch(k, t, b, rest);
        int zx = l == MITTE ? x + (b - breiteBis(k, t, e)) / 2 : x;
        if (n == maxZ - 1 && *rest)
            text(f, l == MITTE ? x + b / 2 : x, y + n * k.hoehe, s, t, farbe, b, l);
        else if (e != t)
            schreibe(f, k, zx, y + n * k.hoehe, t, e, farbe);
        if (rest == t) break; // Spalte schmaler als ein Zeichen
        t = rest;
        n++;
    }
    return n * k.hoehe;
}
int absatzHoehe(Schrift s, const char *t, int b)
{
    const SchriftKopf &k = kopf(s);
    int n = 0;
    while (*t) {
        const char *rest;
        umbruch(k, t, b, rest);
        if (rest == t) break;
        t = rest;
        n++;
    }
    return n * k.hoehe;
}
