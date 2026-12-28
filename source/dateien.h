// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <functional>
#include <string>
#include <vector>
#include <stdint.h>

using std::string;
using std::vector;

string dateiname(const string &pfad);      // "fat:/a/b.nds" -> "b.nds"
string ordnerVon(const string &pfad);      // "fat:/a/b.nds" -> "fat:/a", "fat:/a" -> "fat:/"
string verbinde(const string &ordner, const string &name);
string endung(const string &pfad);         // klein, ohne Punkt
string ohneEndung(const string &pfad);
int vergleicheNamen(const string &a, const string &b); // ohne Gross/Klein, Zahlen nach Wert
bool istUnterhalb(const string &pfad, const string &ordner); // gleich oder darin

bool gibtEs(const string &pfad);
bool istOrdner(const string &pfad);
int64_t groesse(const string &pfad);       // -1 wenn nicht vorhanden
extern char dezimalzeichen;                // folgt der Sprache
string groesseText(int64_t n);
bool ordnerAnlegen(const string &pfad);    // samt uebergeordneten

struct Eintrag {
    string name;
    bool ordner;
};
bool auflisten(const string &ordner, vector<Eintrag> &aus, bool versteckte);

// Rueckgabe false = abbrechen. gesamt kann 0 sein.
using Fortschritt = std::function<bool(int64_t fertig, int64_t gesamt)>;
enum Ergebnis { OK, FEHLER, ABGEBROCHEN, KEIN_PLATZ, IN_SICH_SELBST };
Ergebnis kopiere(const string &von, const string &nach, const Fortschritt &f); // Datei oder Ordner
bool loesche(const string &pfad);          // Datei oder ganzer Ordner
Ergebnis verschiebe(const string &von, const string &nach);
int64_t gesamtGroesse(const string &pfad);
bool gleicherInhalt(const string &a, const string &b);
string freierName(const string &pfad);     // haengt " (2)" usw. an
bool platz(int64_t &gesamt, int64_t &frei);

bool lies(const string &pfad, string &aus, size_t max);
