// SPDX-License-Identifier: GPL-3.0-or-later
// Liest Titel, Symbol und Eckdaten aus NDS- und GBA-Dateien.
#pragma once
#include <nds/ndstypes.h>
#include <string>

enum RomArt { ROM_NDS, ROM_HOMEBREW, ROM_GBA, ROM_UNBEKANNT };
struct RomKopf {
    RomArt art = ROM_UNBEKANNT;
    char code[5] = "";       // z.B. "ABCD"
    u32 kopfCrc = 0;         // fuer die Cheat-Datenbank
    u32 bannerOffset = 0;
    bool dsi = false;        // laeuft nur auf dem DSi
};
bool romKopf(const std::string &pfad, RomKopf &k);
// sprache: Firmware-Nummer (1 = Englisch, 3 = Deutsch ...)
std::string romTitel(const std::string &pfad, const RomKopf &k, int sprache); // Zeilen mit \n getrennt
bool romSymbol(const std::string &pfad, const RomKopf &k, u16 *px32x32);

// Speichergroesse laut Tabelle; -1 = Spiel unbekannt, 0 = speichert nicht
int speicherGroesse(const char *code);
