// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <string>
#include "ini.h"

struct Einstellungen {
    int sprache = 1;        // siehe texte.h
    int design = 0;         // 0 dunkel, 1 hell, 2 nach Uhrzeit
    int akzent = 0;
    int helligkeit = 0;     // 0 = Einstellung der Konsole, 1..4
    int ton = 1;
    int startseite = 0;
    int fragen = 0;         // vor dem Start nachfragen
    int sichern = 1;        // Spielstand vor jedem Start sichern
    int sparen = 1;         // Beleuchtung nach einer Minute senken
    int versteckte = 0;     // versteckte Dateien zeigen
    int sortierung = 0;     // 0 Name, 1 zuletzt, 2 oft gespielt
    int motor = 0;          // 0 automatisch, 1 nds-bootstrap, 2 Original-EOS
    int hotkey = 0x284;     // Tasten fuer das Menue im Spiel (Bits wie REG_KEYINPUT)
    std::string pin;        // leer = keine Sperre
};
extern Einstellungen ein;
void einstellungenLaden();
void einstellungenSpeichern();
void themaAnwenden();
int titelSprache();         // Firmware-Nummer fuer Titel in ROM-Dateien
int pinPruefwert(const std::string &pin);
