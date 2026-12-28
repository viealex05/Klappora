// SPDX-License-Identifier: GPL-3.0-or-later
// Alles rund um das Starten: Engines, Speicherstaende, Sicherungen, Slot-2.
#pragma once
#include <string>
#include <vector>
#include "texte.h"

enum Motor { MOTOR_AUTO, MOTOR_BOOTSTRAP, MOTOR_EOS };
std::string bootstrapPfad(); // leer, wenn nicht installiert
std::string eosPfad();
std::string gbaPfad();
Motor motorFuer(const std::string &rom); // aufgeloest; AUTO = keiner vorhanden

std::string standPfad(const std::string &rom, int platz);
int platzVon(const std::string &rom);

// Kehren nur im Fehlerfall zurueck und nennen den Grund
Txt spielStarten(const std::string &rom);
Txt programmOeffnen(const std::string &programm, const std::string &datei); // z.B. Player mit Datei
Txt eosStarten(const std::string &rom); // rom darf leer sein
Txt slot2Starten();
bool slot2Vorhanden(std::string &titel);
std::string programmFuer(const std::string &datei); // aus /_klappora/programme.ini

struct Sicherung { std::string pfad, name; };
bool sichern(const std::string &rom, bool nurWennNeu);
std::vector<Sicherung> sicherungen(const std::string &rom); // neueste zuerst
bool wiederherstellen(const std::string &rom, const Sicherung &s);
