// SPDX-License-Identifier: GPL-3.0-or-later
// Alles zu einem einzelnen Spiel.
#include <nds.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <memory>
#include "app.h"
#include "cheats.h"

int auswahl(const std::string &titel, const std::vector<std::string> &w, int jetzt)
{
    std::vector<Punkt> p;
    for (size_t i = 0; i < w.size(); i++) p.push_back({(int)i == jetzt ? SYM_HAKEN : SYM_KEINS, w[i]});
    return menue(titel, p, std::max(0, jetzt));
}

static void setzeOderEntferne(const std::string &schl, const char *name, int wert, int normal)
{
    if (wert == normal) spielDaten.entferne(schl, name);
    else spielDaten.setze(schl, name, wert);
    if (!spielDatenSpeichern()) meldung(tx(T_FEHLER), tx(T_F_PLATZ));
}

// Uebliche Speicherbausteine: 4K, 64K, 256K, 512K, 2M, 4M, 8M Bit
static const int GROESSEN[] = {0, -1, 512, 8192, 32768, 65536, 262144, 524288, 1048576};
static const int GROESSEN_N = sizeof(GROESSEN) / sizeof(*GROESSEN);
static std::string groesseName(int g)
{
    return g == 0 ? tx(T_AUTO) : g < 0 ? tx(T_SPEICHERT_NICHT) : groesseText(g);
}
static std::string motorName(int m) { return m == MOTOR_BOOTSTRAP ? "nds-bootstrap" : m == MOTOR_EOS ? tx(T_ORIGINAL) : tx(T_AUTO); }
static const char *spielSpracheName(int s)
{
    static const char *N[] = {"日", "English", "Français", "Deutsch", "Italiano", "Español"};
    return s < 0 || s > 5 ? tx(T_AUTO) : s == 0 ? "Japanese" : N[s];
}

static void cheatSeite(const std::string &pfad, const RomKopf &k)
{
    CheatListe c;
    const std::string datei = cheatDatei();
    CheatErgebnis r = c.laden(datei, k.code, k.kopfCrc);
    if (r != CHEATS_DA) {
        meldung(tx(T_G_CHEATS), tx(r == CHEATS_DATEI_FEHLT ? T_KEINE_CHEATS : r == CHEATS_SPIEL_FEHLT ? T_CHEATS_FEHLEN : T_CHEATS_VERSION));
        return;
    }
    const bool eos = motorFuer(pfad) == MOTOR_EOS;
    if (eos) meldung(tx(T_G_CHEATS), tx(T_CHEATS_MOTOR));
    // Ordner sind zunaechst zugeklappt
    std::vector<bool> offen(c.c.size(), false);
    std::vector<int> sicht;
    std::string suche;
    Liste l;
    l.y0 = 32;
    l.hoehe = 136;
    l.zeile = 27;
    auto aufbauen = [&] {
        sicht.clear();
        bool auf = true;
        std::string s = einfach(suche);
        if (!s.empty()) { // Treffer ohne Ordner, als eine Liste
            for (size_t i = 0; i < c.c.size(); i++)
                if (!c.c[i].ordner && einfach(c.c[i].name).find(s) != std::string::npos) sicht.push_back(i);
            return;
        }
        for (size_t i = 0; i < c.c.size(); i++) {
            if (c.c[i].ordner) auf = offen[i];
            else if (!c.c[i].inOrdner) auf = true;
            if (c.c[i].ordner || auf) sicht.push_back(i);
        }
    };
    aufbauen();
    l.setze(sicht.size());
    bool neu = true, geaendert = false;
    ein_.neu = ein_.wdh = 0;
    ein_.tipp = false;
    while (true) {
        if (neu) {
            hintergrund(unten);
            symbol(unten, 10, 8, SYM_CHEAT, th.akzent);
            text(unten, 34, 6, TITEL, suche.empty() ? tx(T_G_CHEATS) : suche.c_str(), th.text, 104);
            int an = c.aktive();
            std::string stand = f(T_CHEATS_AN, an);
            if (an && !eos) { // wie voll der Platz in nds-bootstrap ist
                char b[24];
                snprintf(b, sizeof(b), " · %d %%", (c.bytes() * 100 + CheatListe::PLATZ - 1) / CheatListe::PLATZ);
                stand += b;
            }
            text(unten, 246, 9, KLEIN, stand.c_str(), th.matt, 110, RECHTS);
            ausschnittSetzen(0, l.y0, BB, l.hoehe);
            for (int i = l.erste(); i < l.n && l.yVon(i) < l.y0 + l.hoehe; i++) {
                const Cheat &x = c.c[sicht[i]];
                int y = l.yVon(i), e = x.inOrdner && !x.ordner && suche.empty() ? 14 : 0;
                karteZeichnen(unten, 8 + e, y + 1, 238 - e, 24, i == l.wahl);
                int an = 0;
                if (x.ordner) {
                    symbol(unten, 14, y + 5, SYM_ORDNER, th.akzent);
                    for (size_t j = sicht[i] + 1; j < c.c.size() && c.c[j].inOrdner && !c.c[j].ordner; j++) an += c.c[j].an;
                    if (an) {
                        rundeck(unten, 200, y + 6, 22, 14, 7, th.akzent);
                        text(unten, 211, y + 6, KLEIN, std::to_string(an).c_str(), th.aufAkzent, 22, MITTE);
                    }
                    symbol(unten, 226, y + 5, offen[sicht[i]] ? SYM_HOCH : SYM_WEITER, th.matt);
                } else {
                    rundeck(unten, 14 + e, y + 6, 26, 14, 7, x.an ? th.akzent : th.grund);
                    rundeck(unten, 16 + e + (x.an ? 12 : 0), y + 8, 10, 10, 5, x.an ? th.aufAkzent : th.matt);
                }
                text(unten, (x.ordner ? 36 : 46) + e, y + 5, NORMAL, x.name, th.text, (x.ordner ? an ? 160 : 186 : 194) - e);
            }
            ausschnittVoll();
            l.leiste(unten);
            fusszeile(unten, {{"X", T_SUCHEN}, {"Y", T_ALLE_AUS}, {"B", T_ZURUECK}});
            if (sicht.empty()) {
                text(unten, 128, 92, NORMAL, tx(T_NICHTS), th.matt, 236, MITTE);
                obenHilfe(SYM_CHEAT, c.spiel, "");
            } else {
                const Cheat &x = c.c[sicht[l.wahl]];
                std::string t = x.notiz;
                if (!suche.empty() && x.inOrdner) { // zu welchem Ordner der Treffer gehoert
                    int o = sicht[l.wahl];
                    while (o > 0 && !c.c[o].ordner) o--;
                    t = std::string(c.c[o].name) + (t.empty() ? "" : "\n") + t;
                }
                obenHilfe(SYM_CHEAT, x.name, t);
            }
        }
        takt(neu, neu);
        bool auf;
        neu = l.eingabe(auf);
        if (auf) {
            int i = sicht[l.wahl];
            if (c.c[i].ordner) {
                offen[i] = !offen[i];
                int w = l.wahl;
                aufbauen();
                l.wahl = w;
                l.setze(sicht.size());
            } else {
                bool vorher = c.c[i].an;
                c.umschalten(i);
                if (!vorher && !eos && c.bytes() > CheatListe::PLATZ) {
                    c.umschalten(i);
                    klang(K_FEHLER);
                    meldung(tx(T_G_CHEATS), tx(T_CHEATS_VOLL));
                } else
                    geaendert = true;
            }
            neu = true;
        }
        if (ein_.neu & KEY_X || getippt(0, 170, 85, 22)) {
            std::string t = suche;
            if (tastatur(tx(T_SUCHEN), t, 30)) {
                suche = t;
                aufbauen();
                l.wahl = 0;
                l.setze(sicht.size());
            }
            neu = true;
            continue;
        }
        if (ein_.neu & KEY_Y || getippt(90, 170, 70, 22)) {
            c.alleAus();
            geaendert = neu = true;
        }
        if (ein_.neu & KEY_B || getippt(165, 170, 91, 22)) {
            if (suche.empty()) break;
            suche.clear(); // erst zurueck zur ganzen Liste
            aufbauen();
            l.wahl = 0;
            l.setze(sicht.size());
            neu = true;
        }
    }
    klang(K_ZURUECK);
    if (geaendert && !c.speichern(datei)) meldung(tx(T_FEHLER), tx(T_F_PLATZ));
    ein_.neu = 0;
    ein_.tipp = false;
    obenNeu = true;
}

static void eigenschaften(const Spiel &s, const RomKopf &k)
{
    Zeilen z;
    z.push_back({tx(T_I_NAME), s.titel});
    if (!s.hersteller.empty()) z.push_back({tx(T_I_HERSTELLER), s.hersteller});
    if (k.code[0]) z.push_back({tx(T_I_CODE), k.code});
    z.push_back({tx(T_I_GROESSE), groesseText(groesse(s.pfad))});
    if (k.art == ROM_NDS) {
        int g = speicherGroesse(k.code);
        z.push_back({tx(T_G_GROESSE), g < 0 ? "?" : g == 0 ? tx(T_SPEICHERT_NICHT) : groesseText(g)});
    }
    z.push_back({tx(T_I_GESPIELT), f(T_MAL, s.starts)});
    z.push_back({tx(T_I_ZULETZT), wannText(s.zuletzt)});
    z.push_back({tx(T_I_ORT), spielSchluessel(s.pfad)});
    infoBlatt(SYM_INFO, tx(T_G_INFO), z);
}

bool spielBlatt(const std::string &pfad)
{
    enum { STARTEN, FAV, PLATZ, CHEAT, BUCH, SICHERN, HOLEN, GROESSE, MOTOR, SPRACHE, EOS, INFO, LOESCHEN };
    int wahl = 0;
    // Unterseiten uebermalen beide Bildschirme; das Menue soll wieder ueber der Liste liegen
    std::unique_ptr<Flaeche[]> bild(new Flaeche[2]);
    memcpy(&bild[0], &unten, sizeof(Flaeche));
    memcpy(&bild[1], &oben, sizeof(Flaeche));
    while (true) {
        memcpy(&unten, &bild[0], sizeof(Flaeche));
        memcpy(&oben, &bild[1], sizeof(Flaeche));
        zeigen(true);
        Spiel *gefunden = spielSuchen(pfad);
        Spiel s = gefunden ? *gefunden : spielAusDatei(pfad, titelSprache());
        RomKopf k;
        if (!romKopf(pfad, k)) {
            startFehler(gibtEs(pfad) ? T_F_KAPUTT : T_F_NICHT_DA);
            return false;
        }
        std::string schl = spielSchluessel(pfad);
        bool nds = k.art == ROM_NDS, speichert = nds || k.art == ROM_GBA;
        std::vector<Punkt> p;
        std::vector<int> id;
        auto dazu = [&](int i, int sym, std::string t, bool rot = false) {
            id.push_back(i);
            p.push_back({sym, t, rot});
        };
        dazu(STARTEN, SYM_START, tx(T_G_STARTEN));
        if (gefunden) dazu(FAV, s.favorit ? SYM_STERN : SYM_STERN_LEER, tx(s.favorit ? T_G_FAV_WEG : T_G_FAV));
        if (nds) dazu(PLATZ, SYM_SPEICHER, std::string(tx(T_G_PLATZ)) + ": " + std::to_string(platzVon(pfad)));
        if (nds) dazu(CHEAT, SYM_CHEAT, tx(T_G_CHEATS));
        dazu(BUCH, SYM_BUCH, tx(T_G_BUCH));
        if (speichert) dazu(SICHERN, SYM_KOPIE, tx(T_G_SICHERN));
        if (speichert) dazu(HOLEN, SYM_UHR, tx(T_G_HOLEN));
        if (nds) {
            dazu(GROESSE, SYM_MODUL, std::string(tx(T_G_GROESSE)) + ": " + groesseName(spielDaten.zahl(schl, "speicher", 0)));
            dazu(MOTOR, SYM_ZAHNRAD, std::string(tx(T_G_MOTOR)) + ": " + motorName(spielDaten.zahl(schl, "motor", 0)));
            dazu(SPRACHE, SYM_WELT, std::string(tx(T_G_SPRACHE)) + ": " + spielSpracheName(spielDaten.zahl(schl, "sprache", -1)));
            dazu(EOS, SYM_APP, tx(T_G_EOS));
        }
        dazu(INFO, SYM_INFO, tx(T_G_INFO));
        dazu(LOESCHEN, SYM_KORB, tx(T_D_LOESCHEN), true);

        wahl = menue(s.titel, p, std::min<int>(wahl, p.size() - 1));
        if (wahl < 0) return false;
        switch (id[wahl]) {
        case STARTEN:
            spielOeffnen(pfad);
            return false;
        case FAV:
            favoritUmschalten(*gefunden);
            obenNeu = true;
            return true;
        case PLATZ: {
            std::vector<std::string> w;
            for (int i = 0; i < 4; i++)
                w.push_back(std::string(tx(T_G_PLATZ)) + " " + std::to_string(i) + "  (" +
                            tx(gibtEs(standPfad(pfad, i)) ? T_BELEGT_PLATZ : T_FREI_PLATZ) + ")");
            int n = auswahl(tx(T_G_PLATZ), w, platzVon(pfad));
            if (n >= 0) setzeOderEntferne(schl, "platz", n, 0);
            obenNeu = true;
            break;
        }
        case CHEAT: cheatSeite(pfad, k); break;
        case BUCH: {
            std::string b = ohneEndung(pfad) + ".txt";
            if (gibtEs(b)) textAnzeigen(b, s.titel);
            else meldung(tx(T_G_BUCH), tx(T_KEIN_BUCH));
            break;
        }
        case SICHERN:
            if (!gibtEs(standPfad(pfad, platzVon(pfad)))) meldung(tx(T_G_SICHERN), tx(T_KEIN_STAND));
            else if (sichern(pfad, true)) meldung(tx(T_G_SICHERN), tx(T_GESICHERT));
            else meldung(tx(T_FEHLER), tx(T_F_PLATZ));
            break;
        case HOLEN: {
            auto l = sicherungen(pfad);
            if (l.empty()) {
                meldung(tx(T_G_HOLEN), tx(T_KEINE_SICHERUNG));
                break;
            }
            std::vector<Punkt> q;
            for (auto &x : l) {
                std::string t = x.name; // 2026-12-28 20.15.00
                if (t.size() >= 16) t = t.substr(8, 2) + "." + t.substr(5, 2) + "." + t.substr(0, 4) + "  " + t.substr(11, 2) + ":" + t.substr(14, 2);
                q.push_back({SYM_UHR, t});
            }
            int n = menue(tx(T_G_HOLEN), q);
            if (n >= 0 && frage(tx(T_G_HOLEN), tx(T_HOLEN_FRAGE))) {
                if (wiederherstellen(pfad, l[n])) meldung(tx(T_G_HOLEN), tx(T_FERTIG));
                else meldung(tx(T_FEHLER), tx(T_F_PLATZ));
            }
            break;
        }
        case GROESSE: {
            std::vector<std::string> w;
            int jetzt = spielDaten.zahl(schl, "speicher", 0), j = 0;
            for (int i = 0; i < GROESSEN_N; i++) {
                w.push_back(groesseName(GROESSEN[i]));
                if (GROESSEN[i] == jetzt) j = i;
            }
            int n = auswahl(tx(T_G_GROESSE), w, j);
            if (n >= 0) {
                setzeOderEntferne(schl, "speicher", GROESSEN[n], 0);
                if (n != j && gibtEs(standPfad(pfad, platzVon(pfad)))) meldung(tx(T_G_GROESSE), tx(T_GROESSE_HINWEIS));
            }
            break;
        }
        case MOTOR: {
            int n = auswahl(tx(T_G_MOTOR), {motorName(0), motorName(1), motorName(2)}, spielDaten.zahl(schl, "motor", 0));
            if (n >= 0) setzeOderEntferne(schl, "motor", n, 0);
            break;
        }
        case SPRACHE: {
            std::vector<std::string> w;
            for (int i = -1; i < 6; i++) w.push_back(spielSpracheName(i));
            int n = auswahl(tx(T_G_SPRACHE), w, spielDaten.zahl(schl, "sprache", -1) + 1);
            if (n >= 0) setzeOderEntferne(schl, "sprache", n - 1, -1);
            break;
        }
        case EOS:
            if (ein.sichern) sichern(pfad, true);
            startVermerken(pfad);
            startBild(pfad, s.titel);
            startFehler(eosStarten(pfad));
            return true;
        case INFO: eigenschaften(s, k); break;
        case LOESCHEN:
            if (!frage(tx(T_D_LOESCHEN), f(T_D_WEG_FRAGE, "\"" + s.titel + "\""), T_D_LOESCHEN, T_ABBRECHEN, true)) break;
            if (!inPapierkorb(pfad)) {
                meldung(tx(T_FEHLER), tx(T_D_KAPUTT));
                break;
            }
            for (size_t i = 0; i < spiele.size(); i++)
                if (spiele[i].pfad == pfad) spiele.erase(spiele.begin() + i--);
            obenNeu = true;
            return true;
        }
    }
}
