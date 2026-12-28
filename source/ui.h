// SPDX-License-Identifier: GPL-3.0-or-later
// Bedienelemente und Eingabe.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "dateien.h"
#include "gfx.h"
#include "texte.h"

struct Unterlage;
struct Eingabe {
    u32 neu = 0, gehalten = 0, wdh = 0; // Tasten: frisch, gehalten, mit Wiederholung
    bool beruehrt = false, tipp = false, zieht = false, losgelassen = false, lang = false;
    int x = 0, y = 0, startX = 0, startY = 0, dy = 0;
};
extern Eingabe ein_;
extern volatile u32 bildZaehler; // 60 je Sekunde
extern bool minuteNeu; // die Uhr ist weitergesprungen
void takt(bool zeichnen, bool auchOben); // zeigt das Bild und liest die naechste Eingabe
bool getippt(int x, int y, int b, int h);

enum Klang { K_WAHL, K_OK, K_ZURUECK, K_FEHLER };
void klang(Klang k);
void helligkeitAnwenden();

struct Liste {
    int y0 = 0, hoehe = BH, zeile = 24;
    int n = 0, wahl = 0;
    int scroll = 0;             // Pixel
    void setze(int anzahl);     // behaelt die Auswahl im gueltigen Bereich
    // true, wenn neu gezeichnet werden muss; `auf` = Eintrag wurde bestaetigt
    bool eingabe(bool &auf);
    void sichtbar(bool sofort = false);
    int erste() const { return scroll / zeile; }
    int yVon(int i) const { return y0 + i * zeile - scroll; }
    void leiste(Flaeche &f) const;
private:
    int ziel = 0;
    float tempo = 0;
    bool animiert = false;
};

void kopfzeile(Flaeche &f);                    // Uhr, Datum, Akku
void fusszeile(Flaeche &f, std::initializer_list<std::pair<const char *, Txt>> t);
void karteZeichnen(Flaeche &f, int x, int y, int b, int h, bool an);
void knopf(Flaeche &f, int x, int y, int b, int h, const char *t, bool an, int sym = SYM_KEINS);

struct Punkt { int sym; std::string text; bool rot = false; };
int menue(const std::string &titel, const std::vector<Punkt> &p, int wahl = 0); // -1 = abgebrochen
bool frage(const std::string &titel, const std::string &t, Txt ja = T_JA, Txt nein = T_NEIN, bool rot = false);
void meldung(const std::string &titel, const std::string &t);
bool tastatur(const std::string &titel, std::string &t, int hoechstens = 60);
bool pinEingabe(const std::string &titel, std::string &pin, bool abbrechbar);

class Balken {
public:
    explicit Balken(const std::string &titel);
    ~Balken();
    bool zeige(const std::string &t, int64_t fertig, int64_t gesamt, bool abbrechbar = true);
private:
    std::string titel;
    u32 letztes = 0;
    std::unique_ptr<Unterlage> u;
};
