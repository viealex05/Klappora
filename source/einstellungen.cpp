// SPDX-License-Identifier: GPL-3.0-or-later
#include "einstellungen.h"
#include <nds.h>
#include <time.h>
#include "dateien.h"
#include "gfx.h"
#include "texte.h"

Einstellungen ein;
static Ini ini;
static const char *DATEI = "fat:/_klappora/klappora.ini";
struct Feld { const char *name; int Einstellungen::*wert; int min, max; };
static const Feld FELDER[] = {
    {"sprache", &Einstellungen::sprache, 0, SPRACHEN - 1}, {"design", &Einstellungen::design, 0, 2},
    {"akzent", &Einstellungen::akzent, 0, AKZENTE - 1},    {"helligkeit", &Einstellungen::helligkeit, 0, 4},
    {"ton", &Einstellungen::ton, 0, 1},                    {"startseite", &Einstellungen::startseite, 0, 2},
    {"fragen", &Einstellungen::fragen, 0, 1},              {"sichern", &Einstellungen::sichern, 0, 1},
    {"sparen", &Einstellungen::sparen, 0, 1},              {"versteckte", &Einstellungen::versteckte, 0, 1},
    {"sortierung", &Einstellungen::sortierung, 0, 2},      {"motor", &Einstellungen::motor, 0, 2},
    {"hotkey", &Einstellungen::hotkey, 1, 0xFFF},
};

void einstellungenLaden()
{
    // Erster Start: Sprache der Konsole uebernehmen
    static const int AUS_FIRMWARE[8] = {EN, EN, FR, DE, IT, ES, EN, EN};
    ein.sprache = AUS_FIRMWARE[PersonalData->language];
    if (ini.laden(DATEI))
        for (auto &f : FELDER) {
            int w = ini.zahl("system", f.name, ein.*f.wert);
            if (w >= f.min && w <= f.max) ein.*f.wert = w;
        }
    ein.pin = ini.lies("system", "sperre");
    dezimalzeichen = ein.sprache == EN ? '.' : ',';
}
void einstellungenSpeichern()
{
    for (auto &f : FELDER) ini.setze("system", f.name, ein.*f.wert);
    ini.setze("system", "sperre", ein.pin);
    ini.speichern(DATEI);
    dezimalzeichen = ein.sprache == EN ? '.' : ',';
}
void themaAnwenden()
{
    bool dunkel = ein.design == 0;
    if (ein.design == 2) {
        time_t t = time(nullptr);
        int h = localtime(&t)->tm_hour;
        dunkel = h < 7 || h >= 19;
    }
    themaSetzen(dunkel, ein.akzent);
}
int titelSprache()
{
    static const int NACH_FIRMWARE[SPRACHEN] = {3, 1, 2, 5, 4};
    return NACH_FIRMWARE[ein.sprache];
}
// Kein Geheimnisschutz, nur damit die PIN nicht lesbar in der Datei steht
int pinPruefwert(const std::string &pin)
{
    // Vorsatz aus der Zeit vor der Umbenennung; aendern wuerde bestehende PINs ungueltig machen
    u32 h = 2166136261u;
    for (char c : "lumen" + pin) h = (h ^ (u8)c) * 16777619u;
    return h & 0x7FFFFFFF;
}
