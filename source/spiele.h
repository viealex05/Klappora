// SPDX-License-Identifier: GPL-3.0-or-later
// Spielebibliothek: Liste, Favoriten, Verlauf und Einstellungen je Spiel.
#pragma once
#include <functional>
#include <string>
#include <vector>
#include "ini.h"
#include "rom.h"

struct Spiel {
    std::string pfad, titel, hersteller; // titel einzeilig
    char code[5] = "";
    RomArt art = ROM_UNBEKANNT;
    bool favorit = false;
    u32 zuletzt = 0; // Unixzeit
    int starts = 0;
};
extern std::vector<Spiel> spiele;
extern Ini spielDaten; // /_klappora/spiele.ini, Abschnitt = Pfad ohne "fat:"

std::string spielSchluessel(const std::string &pfad);
bool istRom(const std::string &pfad);
void bibliothekEinlesen(bool allesNeu, const std::function<void(int)> &fortschritt);
Spiel spielAusDatei(const std::string &pfad, int sprache);
Spiel *spielSuchen(const std::string &pfad);
void favoritUmschalten(Spiel &s);
void startVermerken(const std::string &pfad);
void spielPfadGeaendert(const std::string &alt, const std::string &neu); // neu leer = geloescht
bool spielDatenSpeichern();
// 32x32-Symbol aus einem kleinen Zwischenspeicher, nullptr wenn keines vorhanden
const u16 *spielSymbol(const std::string &pfad);
void symboleVergessen();
