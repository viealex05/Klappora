// SPDX-License-Identifier: GPL-3.0-or-later
// Seiten der Oberflaeche und was sie gemeinsam nutzen.
#pragma once
#include <string>
#include <utility>
#include <vector>
#include "dateien.h"
#include "einstellungen.h"
#include "gfx.h"
#include "spiele.h"
#include "start.h"
#include "ui.h"

constexpr int INHALT = 166; // Hoehe ueber der Reiterleiste

struct Seite {
    virtual void oeffnen() {}
    virtual bool eingabe() = 0;   // true = neu zeichnen
    virtual void zeichneUnten() = 0;
    virtual void zeichneOben() = 0;
};
extern bool obenNeu;              // oberen Bildschirm neu zeichnen
Seite *seiteStart();
Seite *seiteSpiele();
Seite *seiteDateien();
Seite *seiteExtras();
Seite *seiteEinstellungen();

// app.cpp
void spielOeffnen(const std::string &pfad);              // fragt bei Bedarf nach und startet
void startFehler(Txt grund);
void startBild(const std::string &pfad, const std::string &titel);
void bibliothekLaden(bool allesNeu);
void obenGrund();                                        // Hintergrund und Kopfzeile
void obenSpiel(const std::string &pfad);                 // Cover, Titel, Eckdaten
void obenHilfe(int sym, const std::string &titel, const std::string &t);
void spielSymbolZeichnen(Flaeche &f, int x, int y, const std::string &pfad, RomArt art, int faktor = 1);
bool obenLaden();                                        // Cover erst laden, wenn die Auswahl ruht
std::string f(Txt t, int n);
std::string f(Txt t, const std::string &s);
std::string wannText(u32 zeit);
void tapeteLaden();

// spielblatt.cpp
bool spielBlatt(const std::string &pfad);                // true, wenn die Bibliothek sich geaendert hat
int auswahl(const std::string &titel, const std::vector<std::string> &w, int jetzt);

// betrachter.cpp
using Zeilen = std::vector<std::pair<std::string, std::string>>;
void infoBlatt(int sym, const std::string &titel, const Zeilen &z, int balken = -1); // balken in Prozent
void textAnzeigen(const std::string &pfad, const std::string &titel);
bool bmpLaden(const std::string &pfad, int maxB, int maxH, int &b, int &h, std::vector<u16> &px);
void bildAnzeigen(const std::string &pfad);

// dateiseite.cpp
bool inPapierkorb(const std::string &pfad);
void papierkorb();
bool spielUmbenennen(const std::string &alt, const std::string &neu); // samt Spielstaenden und Anleitung

bool systemDatei(const std::string &pfad);
std::string einfach(const std::string &t); // klein und ohne Akzente, fuer die Suche

// umzug.cpp
void umzug(); // uebernimmt die Daten von LumenOS (/_lumen), so hiess Klappora bis 1.2.0

// wlan.cpp
void wlanSeite();
