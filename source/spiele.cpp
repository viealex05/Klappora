// SPDX-License-Identifier: GPL-3.0-or-later
#include "spiele.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <algorithm>
#include "dateien.h"
#include "einstellungen.h"

std::vector<Spiel> spiele;
Ini spielDaten;

static const char *VERZEICHNIS = "fat:/_klappora/bibliothek.txt";
static const char *DATEN = "fat:/_klappora/spiele.ini";
static constexpr size_t HOECHSTENS = 2000;

std::string spielSchluessel(const std::string &p) { return p.compare(0, 4, "fat:") == 0 ? p.substr(4) : p; }

bool istRom(const std::string &p)
{
    std::string e = endung(p);
    return e == "nds" || e == "srl" || e == "dsi" || e == "gba" || e == "agb";
}

Spiel spielAusDatei(const std::string &pfad, int sprache)
{
    Spiel s;
    s.pfad = pfad;
    RomKopf k;
    if (romKopf(pfad, k)) {
        s.art = k.art;
        strcpy(s.code, k.code);
        std::string t = romTitel(pfad, k, sprache);
        // Letzte Zeile ist bei DS-Titeln der Hersteller
        size_t z = t.rfind('\n');
        if (z != std::string::npos && k.art != ROM_GBA) {
            s.hersteller = t.substr(z + 1);
            t = t.substr(0, z);
        }
        for (char &c : t) if (c == '\n' || c == '\t') c = ' ';
        for (char &c : s.hersteller) if (c == '\t') c = ' ';
        s.titel = t;
    }
    // GBA-Titel sind oft Kuerzel, der Dateiname ist aussagekraeftiger
    if (s.titel.empty() || s.art == ROM_GBA) s.titel = ohneEndung(dateiname(pfad));
    return s;
}

static void datenUebernehmen(Spiel &s)
{
    std::string k = spielSchluessel(s.pfad);
    s.favorit = spielDaten.zahl(k, "favorit");
    s.starts = spielDaten.zahl(k, "starts");
    s.zuletzt = strtoul(spielDaten.lies(k, "zuletzt", "0").c_str(), nullptr, 10);
}

static void sammle(const std::string &ordner, int tiefe, std::vector<std::string> &aus)
{
    std::vector<Eintrag> l;
    if (tiefe > 8 || !auflisten(ordner, l, false)) return;
    for (auto &e : l) {
        std::string p = verbinde(ordner, e.name);
        if (e.ordner) {
            if (e.name[0] != '_') sammle(p, tiefe + 1, aus);
        } else if (e.name[0] != '.' && istRom(p) && strcasecmp(p.c_str(), "fat:/BOOT.NDS") != 0 && aus.size() < HOECHSTENS)
            aus.push_back(p);
    }
}

void bibliothekEinlesen(bool allesNeu, const std::function<void(int)> &fortschritt)
{
    // Bekannte Titel wiederverwenden, dann muss nur Neues geoeffnet werden
    std::vector<Spiel> alt;
    std::string t, kopf = "Klappora 1 " + std::to_string(titelSprache()) + "\n";
    if (!allesNeu && lies(VERZEICHNIS, t, 1024 * 1024) && t.compare(0, kopf.size(), kopf) == 0) {
        size_t p = kopf.size();
        while (p < t.size()) {
            size_t e = t.find('\n', p);
            if (e == std::string::npos) break;
            std::string f[5];
            for (int i = 0; i < 5; i++) {
                size_t z = i < 4 ? t.find('\t', p) : e;
                if (z == std::string::npos || z > e) z = e;
                f[i] = t.substr(p, z - p);
                p = std::min(z + 1, e);
            }
            p = e + 1;
            Spiel s;
            s.art = (RomArt)atoi(f[0].c_str());
            strncpy(s.code, f[1].c_str(), 4);
            s.pfad = f[2];
            s.titel = f[3];
            s.hersteller = f[4];
            alt.push_back(s);
        }
    }
    auto davor = [](const Spiel &a, const std::string &b) { return a.pfad < b; };
    std::sort(alt.begin(), alt.end(), [](const Spiel &a, const Spiel &b) { return a.pfad < b.pfad; });

    std::vector<std::string> pfade;
    sammle("fat:/", 0, pfade);
    spiele.clear();
    spiele.reserve(pfade.size());
    bool neues = pfade.size() != alt.size();
    int n = 0;
    for (auto &p : pfade) {
        auto i = std::lower_bound(alt.begin(), alt.end(), p, davor);
        if (i != alt.end() && i->pfad == p)
            spiele.push_back(*i);
        else {
            spiele.push_back(spielAusDatei(p, titelSprache()));
            neues = true;
            if (fortschritt && (n & 3) == 0) fortschritt((int)spiele.size());
            n++;
        }
        datenUebernehmen(spiele.back());
    }
    if (neues) {
        FILE *f = fopen(VERZEICHNIS, "wb");
        if (f) {
            std::string a = kopf;
            for (auto &s : spiele) {
                a += std::to_string(s.art) + "\t" + s.code + "\t" + s.pfad + "\t" + s.titel + "\t" + s.hersteller + "\n";
                if (a.size() > 16384) {
                    fwrite(a.data(), 1, a.size(), f);
                    a.clear();
                }
            }
            fwrite(a.data(), 1, a.size(), f);
            fclose(f);
        }
    }
}

Spiel *spielSuchen(const std::string &pfad)
{
    for (auto &s : spiele)
        if (strcasecmp(s.pfad.c_str(), pfad.c_str()) == 0) return &s;
    return nullptr;
}

bool spielDatenSpeichern() { return spielDaten.speichern(DATEN); }

void favoritUmschalten(Spiel &s)
{
    s.favorit = !s.favorit;
    if (s.favorit) spielDaten.setze(spielSchluessel(s.pfad), "favorit", 1);
    else spielDaten.entferne(spielSchluessel(s.pfad), "favorit");
    spielDatenSpeichern();
}

void startVermerken(const std::string &pfad)
{
    std::string k = spielSchluessel(pfad);
    u32 jetzt = time(nullptr);
    spielDaten.setze(k, "starts", spielDaten.zahl(k, "starts") + 1);
    spielDaten.setze(k, "zuletzt", std::to_string(jetzt));
    spielDatenSpeichern();
    if (Spiel *s = spielSuchen(pfad)) {
        s->starts++;
        s->zuletzt = jetzt;
    }
}

void spielPfadGeaendert(const std::string &alt, const std::string &neu)
{
    std::string ka = spielSchluessel(alt), kn = spielSchluessel(neu);
    bool geaendert = false;
    for (auto &x : spielDaten.a) // auch alles unterhalb eines Ordners
        if (istUnterhalb(x.name, ka) && !x.name.empty()) {
            x.name = neu.empty() ? "" : kn + x.name.substr(ka.size());
            geaendert = true;
        }
    if (neu.empty()) spielDaten.entferneAbschnitt("");
    if (geaendert) spielDatenSpeichern();
    symboleVergessen();
}

// ---------------------------------------------------------------- Symbole
struct Platz {
    std::string pfad;
    bool da;
    u32 benutzt;
    u16 px[32 * 32];
};
static constexpr int PLAETZE = 28;
static Platz *puffer;
static u32 zaehler;

const u16 *spielSymbol(const std::string &pfad)
{
    if (!puffer) puffer = new Platz[PLAETZE]();
    Platz *alt = &puffer[0];
    for (int i = 0; i < PLAETZE; i++) {
        Platz &p = puffer[i];
        if (p.pfad == pfad) {
            p.benutzt = ++zaehler;
            return p.da ? p.px : nullptr;
        }
        if (p.benutzt < alt->benutzt) alt = &p;
    }
    RomKopf k;
    alt->pfad = pfad;
    alt->benutzt = ++zaehler;
    alt->da = romKopf(pfad, k) && romSymbol(pfad, k, alt->px);
    return alt->da ? alt->px : nullptr;
}
void symboleVergessen()
{
    if (puffer)
        for (int i = 0; i < PLAETZE; i++) puffer[i].pfad.clear(), puffer[i].benutzt = 0;
}
