// SPDX-License-Identifier: GPL-3.0-or-later
// Softwaregrafik: zwei 256x192-Puffer im Hauptspeicher, 15 Bit Farbe.
#pragma once
#include <nds/ndstypes.h>
#include "symbole.h"

constexpr int BB = 256, BH = 192;
struct Flaeche {
    u16 px[BB * BH];
};
extern Flaeche oben, unten;

struct Bereich {
    int x, y, X, Y; // X, Y ausschliesslich
};
extern Bereich ausschnitt; // Zeichnungen werden darauf begrenzt
void ausschnittSetzen(int x, int y, int b, int h);
void ausschnittVoll();

struct Thema {
    u16 grund, grund2, karte, karteAn, linie, text, matt, akzent, aufAkzent, gut, warnung;
    bool dunkel;
};
extern Thema th;
void themaSetzen(bool dunkel, int akzent);
constexpr int AKZENTE = 8;
u16 akzentFarbe(int i, bool dunkel);

enum Schrift { KLEIN, NORMAL, TITEL, UHRZEIT };
enum Lage { LINKS, MITTE, RECHTS };

constexpr u16 rgb5(int r, int g, int b) { return 0x8000 | (b >> 3) << 10 | (g >> 3) << 5 | r >> 3; }
u16 mische(u16 unterlage, u16 farbe, int alpha32); // 0..32

void gfxStart();
void zeigen(bool auchOben);           // auf das naechste Bild warten und anzeigen
void rechteck(Flaeche &f, int x, int y, int b, int h, u16 farbe, int alpha32 = 32);
void rundeck(Flaeche &f, int x, int y, int b, int h, int r, u16 farbe, int alpha32 = 32);
void rahmen(Flaeche &f, int x, int y, int b, int h, int r, u16 farbe, u16 innen, int dicke = 1);
void hintergrund(Flaeche &f);         // Verlauf oder Hintergrundbild
void abdunkeln(Flaeche &f, int alpha32);
void symbol(Flaeche &f, int x, int y, int s, u16 farbe, int faktor = 1);
void bild(Flaeche &f, int x, int y, int b, int h, const u16 *px, int faktor = 1); // Bit 15 = sichtbar

int schriftHoehe(Schrift s);
int textBreite(Schrift s, const char *t);
// Gibt die gezeichnete Breite zurueck; zu lange Texte enden mit "…"
int text(Flaeche &f, int x, int y, Schrift s, const char *t, u16 farbe, int maxB = 256, Lage l = LINKS);
// Mehrzeilig mit Wortumbruch, gibt die Hoehe zurueck
int absatz(Flaeche &f, int x, int y, Schrift s, const char *t, u16 farbe, int b, int maxZeilen = 99, Lage l = LINKS);
int absatzHoehe(Schrift s, const char *t, int b);

u32 utf8Lesen(const char *&p); // naechstes Zeichen, 0 am Ende
void utf8Anhaengen(char *&p, u32 c);

extern u16 *tapete; // 256x192 oder nullptr
