// SPDX-License-Identifier: GPL-3.0-or-later
// Cheat-Datenbank im ueblichen Format "usrcheat.dat" (R4 CheatCode).
#pragma once
#include <stdint.h>
#include <string>
#include <vector>

struct Cheat {
    const char *name, *notiz; // zeigen in CheatListe::roh
    bool ordner = false;      // Ueberschrift, enthaelt die folgenden Eintraege mit inOrdner
    bool inOrdner = false;
    bool nurEiner = false;    // im Ordner darf nur einer aktiv sein
    bool an = false, warAn = false; // warAn = so steht es in der Datei
    uint32_t schalter = 0;    // Dateiposition des An/Aus-Bytes
    uint32_t daten = 0, worte = 0; // Stelle in roh, Anzahl 32-Bit-Worte
};
enum CheatErgebnis { CHEATS_DA, CHEATS_DATEI_FEHLT, CHEATS_SPIEL_FEHLT, CHEATS_ANDERE_VERSION };

// Fuer grosse Spiele stehen ueber 5000 Cheats in der Datenbank. Darum bleibt der
// Abschnitt am Stueck im Speicher, und die Eintraege verweisen nur hinein.
struct CheatListe {
    std::string spiel;
    std::vector<Cheat> c;
    CheatListe() = default;
    CheatListe(const CheatListe &) = delete;
    CheatErgebnis laden(const std::string &datei, const char *code, uint32_t kopfCrc);
    bool speichern(const std::string &datei); // Geaendertes An/Aus in die Datenbank zurueckschreiben
    void umschalten(size_t i);
    void alleAus();
    int aktive() const;
    // So viel nimmt nds-bootstrap auf dem DS Lite an. Ist es mehr, laesst es ohne
    // Meldung alle Cheats weg.
    static constexpr int PLATZ = 0x1C00;
    int bytes() const;        // Groesse von cheatData.bin
    bool schreibeFuerStart(const std::string &ziel) const; // cheatData.bin fuer nds-bootstrap
private:
    std::vector<uint8_t> roh;
};
std::string cheatDatei();     // Datenbank von Klappora oder die des Original-Systems
