// SPDX-License-Identifier: GPL-3.0-or-later
// Dateiverwaltung mit Zwischenablage, Mehrfachauswahl und Papierkorb.
#include <nds.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <algorithm>
#include <set>
#include "app.h"

// ------------------------------------------------------------- Papierkorb
static const char *KORB = "fat:/_klappora/papierkorb";
static const char *KORB_INI = "fat:/_klappora/papierkorb.ini";

bool systemDatei(const std::string &p)
{
    // Auch alle Ordner darueber sind tabu
    for (const char *s : {"fat:/SCFW.SC", "fat:/BOOT.NDS", "fat:/_klappora/klappora.nds", "fat:/_klappora/papierkorb", "fat:/_klappora/eos/SCFW.SC"})
        if (istUnterhalb(s, p)) return true;
    return false;
}

bool inPapierkorb(const std::string &pfad)
{
    if (!ordnerAnlegen(KORB)) return false;
    std::string ziel = freierName(verbinde(KORB, dateiname(pfad)));
    Ini i;
    i.laden(KORB_INI);
    i.setze(dateiname(ziel), "von", spielSchluessel(pfad));
    if (!i.speichern(KORB_INI) || verschiebe(pfad, ziel) != OK) return false;
    symboleVergessen();
    return true;
}

bool spielUmbenennen(const std::string &alt, const std::string &neu)
{
    bool ordner = istOrdner(alt);
    if (verschiebe(alt, neu) != OK) return false;
    if (!ordner && istRom(alt)) // Spielstaende und Anleitung ziehen mit um
        for (const char *e : {".sav", ".sav1", ".sav2", ".sav3", ".txt"}) {
            std::string q = ohneEndung(alt) + e, z = ohneEndung(neu) + e;
            if (gibtEs(q) && !gibtEs(z)) verschiebe(q, z);
        }
    spielPfadGeaendert(alt, neu);
    return true;
}

void papierkorb()
{
    int wahl = 0;
    while (true) {
        std::vector<Eintrag> l;
        if (gibtEs(KORB)) auflisten(KORB, l, true);
        if (l.empty()) {
            meldung(tx(T_E_KORB), tx(T_KORB_LEER));
            return;
        }
        std::vector<Punkt> p;
        p.push_back({SYM_KORB, tx(T_KORB_LEEREN), true});
        for (auto &e : l) p.push_back({e.ordner ? SYM_ORDNER : SYM_DATEI, e.name});
        wahl = menue(tx(T_E_KORB), p, std::min<int>(wahl, p.size() - 1));
        if (wahl < 0) return;
        Ini i;
        i.laden(KORB_INI);
        if (wahl == 0) {
            if (!frage(tx(T_KORB_LEEREN), tx(T_KORB_FRAGE), T_D_LOESCHEN, T_ABBRECHEN, true)) continue;
            Balken b(tx(T_KORB_LEEREN));
            for (size_t n = 0; n < l.size(); n++) {
                b.zeige(l[n].name, n, l.size(), false);
                std::string von = i.lies(l[n].name, "von");
                if (loesche(verbinde(KORB, l[n].name))) {
                    if (!von.empty() && !gibtEs("fat:" + von)) spielPfadGeaendert("fat:" + von, "");
                    i.entferneAbschnitt(l[n].name);
                }
            }
            i.speichern(KORB_INI);
            continue;
        }
        const Eintrag &e = l[wahl - 1];
        std::string hier = verbinde(KORB, e.name), von = i.lies(e.name, "von", "/" + e.name);
        int n = menue(e.name, {{SYM_ZURUECK, tx(T_KORB_HOLEN)}, {SYM_KORB, tx(T_KORB_WEG), true}});
        if (n == 0) {
            std::string ziel = freierName("fat:" + von);
            if (!ordnerAnlegen(ordnerVon(ziel)) || verschiebe(hier, ziel) != OK) {
                meldung(tx(T_FEHLER), tx(T_D_KAPUTT));
                continue;
            }
            i.entferneAbschnitt(e.name);
            i.speichern(KORB_INI);
            bibliothekLaden(false);
        } else if (n == 1 && frage(tx(T_KORB_WEG), tx(T_KORB_FRAGE), T_D_LOESCHEN, T_ABBRECHEN, true)) {
            if (!loesche(hier)) {
                meldung(tx(T_FEHLER), tx(T_D_KAPUTT));
                continue;
            }
            if (!gibtEs("fat:" + von)) spielPfadGeaendert("fat:" + von, "");
            i.entferneAbschnitt(e.name);
            i.speichern(KORB_INI);
        }
    }
}

// ------------------------------------------------------------------ Seite
class DateiSeite : public Seite {
    std::string ordner = "fat:/";
    std::vector<Eintrag> l;
    std::set<std::string> markiert;
    std::vector<std::string> ablage;
    bool ausschneiden = false, gelesen = false;
    Liste li;

    std::string pfad() const { return l.empty() ? "" : verbinde(ordner, l[li.wahl].name); }

    void laden(const std::string &auswaehlen = "")
    {
        std::string merke = !auswaehlen.empty() ? auswaehlen : l.empty() ? "" : l[li.wahl].name;
        l.clear();
        auflisten(ordner, l, ein.versteckte);
        if (ordner == "fat:/" && !ein.versteckte) // Systemdateien stoeren im Alltag nur
            std::erase_if(l, [](const Eintrag &e) { return strcasecmp(e.name.c_str(), "SCFW.SC") == 0 || strcasecmp(e.name.c_str(), "BOOT.NDS") == 0; });
        li.y0 = 28;
        li.hoehe = INHALT - 30;
        li.zeile = 24;
        for (size_t i = 0; i < l.size(); i++)
            if (l[i].name == merke) li.wahl = i;
        li.setze(l.size());
        obenNeu = true;
    }
    void wechsle(const std::string &neu, const std::string &auswaehlen = "")
    {
        ordner = neu;
        markiert.clear();
        l.clear();
        li.wahl = 0;
        laden(auswaehlen);
    }
    static int symbolFuer(const Eintrag &e)
    {
        if (e.ordner) return SYM_ORDNER;
        std::string x = endung(e.name);
        if (x == "gba" || x == "agb") return SYM_MODUL;
        if (istRom(e.name)) return SYM_SPIELE;
        if (x == "txt" || x == "ini" || x == "md" || x == "log" || x == "nfo") return SYM_TEXT;
        if (x == "bmp") return SYM_BILD;
        if (x.compare(0, 3, "sav") == 0) return SYM_SPEICHER;
        if (x == "plg" || x == "sc") return SYM_APP;
        if (x == "dpg" || x == "avi" || x == "mp4") return SYM_START;
        return SYM_DATEI;
    }
    std::vector<std::string> ziele() const
    {
        std::vector<std::string> r;
        for (auto &n : markiert) r.push_back(verbinde(ordner, n));
        if (r.empty() && !l.empty()) r.push_back(pfad());
        return r;
    }
    static bool nameGueltig(const std::string &n)
    {
        return !n.empty() && n != "." && n != ".." && n.find_first_of("\\/:*?\"<>|") == std::string::npos && n.back() != '.' && n.back() != ' ';
    }

    void oeffnenDatei()
    {
        if (l.empty()) return;
        std::string p = pfad(), x = endung(p);
        if (l[li.wahl].ordner) return wechsle(p);
        if (istRom(p)) spielOeffnen(p);
        else if (x == "bmp") bildAnzeigen(p);
        else {
            std::string prog = programmFuer(p);
            if (!prog.empty()) {
                startBild("", dateiname(p));
                startFehler(programmOeffnen(prog, p));
            } else if (symbolFuer(l[li.wahl]) == SYM_TEXT)
                textAnzeigen(p, dateiname(p));
            else
                meldung(dateiname(p), f(T_D_KEIN_PROGRAMM, x));
        }
        obenNeu = true;
    }

    void einfuegen()
    {
        bool geaendert = false;
        Balken b(tx(T_D_KOPIERT));
        std::string letzter;
        for (auto &von : ablage) {
            std::string nach = verbinde(ordner, dateiname(von));
            if (!gibtEs(von)) continue;
            if (von == nach) {
                if (ausschneiden) continue;
                nach = freierName(nach);
            } else if (gibtEs(nach)) {
                // Einen Ordner durch sich selbst zu ersetzen wuerde die Quelle loeschen
                bool ueber = !istUnterhalb(von, nach) && !systemDatei(nach);
                std::vector<Punkt> w = {{SYM_KOPIE, tx(T_D_BEIDE)}, {SYM_WEITER, tx(T_D_AUSLASSEN)}};
                if (ueber) w.push_back({SYM_EINFUEGEN, tx(T_D_ERSETZEN), true});
                int n = menue(std::string(tx(T_D_DA_TITEL)) + ": " + dateiname(von), w);
                if (n < 0) break;
                if (n == 1) continue;
                if (n == 0) nach = freierName(nach);
                else if (!inPapierkorb(nach)) { // ersetzt wird umkehrbar
                    meldung(tx(T_FEHLER), tx(T_D_KAPUTT));
                    break;
                }
            }
            Ergebnis r;
            if (ausschneiden) {
                r = istUnterhalb(nach, von) ? IN_SICH_SELBST : verschiebe(von, nach);
                if (r == OK) spielPfadGeaendert(von, nach);
            } else
                r = kopiere(von, nach, [&](int64_t a, int64_t g) { return b.zeige(dateiname(von), a, g); });
            if (r != OK) {
                if (r != ABGEBROCHEN)
                    meldung(tx(T_FEHLER), tx(r == KEIN_PLATZ ? T_D_VOLL : r == IN_SICH_SELBST ? T_D_SELBST : T_D_KAPUTT));
                break;
            }
            letzter = dateiname(nach);
            geaendert = true;
        }
        if (ausschneiden) ablage.clear();
        laden(letzter);
        if (geaendert) bibliothekLaden(false);
    }

    void umbenennen()
    {
        std::string alt = pfad(), n = l[li.wahl].name;
        if (systemDatei(alt)) return meldung(n, tx(T_D_SYSTEM));
        // Die Endung bleibt, sonst oeffnet sich die Datei nicht mehr. Wer versteckte
        // Dateien anzeigt, darf auch sie aendern.
        std::string ende;
        if (!l[li.wahl].ordner && !ein.versteckte && ohneEndung(n) != n) ende = n.substr(ohneEndung(n).size());
        n = n.substr(0, n.size() - ende.size());
        if (!tastatur(tx(T_D_UMBENENNEN), n, 120)) return;
        n += ende;
        if (n == l[li.wahl].name) return;
        std::string neu = verbinde(ordner, n);
        if (!nameGueltig(n) || n == ende) return meldung(tx(T_D_UMBENENNEN), tx(T_D_NAME_FALSCH));
        // Nur andere Gross- und Kleinschreibung ist fuer FAT dieselbe Datei
        if (gibtEs(neu) && strcasecmp(alt.c_str(), neu.c_str()) != 0) return meldung(tx(T_D_UMBENENNEN), tx(T_D_DA_TITEL));
        if (!spielUmbenennen(alt, neu)) return meldung(tx(T_FEHLER), tx(T_D_KAPUTT));
        laden(n);
        bibliothekLaden(false);
    }

    void loeschen()
    {
        auto z = ziele();
        for (auto &p : z)
            if (systemDatei(p)) return meldung(dateiname(p), tx(T_D_SYSTEM));
        std::string was = z.size() == 1 ? "\"" + dateiname(z[0]) + "\"" : f(T_D_OBJEKTE, z.size());
        if (!frage(tx(T_D_LOESCHEN), f(T_D_WEG_FRAGE, was), T_D_LOESCHEN, T_ABBRECHEN, true)) return;
        for (auto &p : z)
            if (!inPapierkorb(p)) {
                meldung(tx(T_FEHLER), tx(T_D_KAPUTT));
                break;
            }
        markiert.clear();
        laden();
        bibliothekLaden(false);
    }

    void eigenschaften()
    {
        std::string p = pfad();
        Zeilen z = {{tx(T_I_NAME), dateiname(p)}, {tx(T_I_ORT), spielSchluessel(ordner)}};
        z.push_back({tx(T_I_GROESSE), groesseText(gesamtGroesse(p))});
        struct stat s;
        if (stat(p.c_str(), &s) == 0) {
            char b[32];
            strftime(b, sizeof(b), "%d.%m.%Y %H:%M", localtime(&s.st_mtime));
            z.push_back({tx(T_I_GEAENDERT), b});
        }
        infoBlatt(SYM_INFO, tx(T_G_INFO), z);
    }

    void aktionen()
    {
        enum { AUF, BLATT, KOPIE, SCHNITT, EIN, NAME, ORDNER, ALLES, NICHTS, BILD, INFO, WEG };
        std::vector<Punkt> p;
        std::vector<int> id;
        auto dazu = [&](int i, int sym, std::string t, bool rot = false) { id.push_back(i), p.push_back({sym, t, rot}); };
        bool da = !l.empty(), mehrere = !markiert.empty();
        if (da && !mehrere) dazu(AUF, SYM_ENTER, tx(T_D_OEFFNEN));
        if (da && !mehrere && istRom(pfad()) && !l[li.wahl].ordner) dazu(BLATT, SYM_PUNKTE, tx(T_MEHR));
        if (!ablage.empty()) dazu(EIN, SYM_EINFUEGEN, f(T_D_EINFUEGEN, ablage.size()));
        if (da) dazu(KOPIE, SYM_KOPIE, tx(T_D_KOPIEREN));
        if (da) dazu(SCHNITT, SYM_SCHERE, tx(T_D_AUSSCHNEIDEN));
        if (da && !mehrere) dazu(NAME, SYM_STIFT, tx(T_D_UMBENENNEN));
        dazu(ORDNER, SYM_PLUS, tx(T_D_ORDNER));
        if (da && !mehrere && endung(pfad()) == "bmp") dazu(BILD, SYM_BILD, tx(T_D_HINTERGRUND));
        if (da) dazu(ALLES, SYM_HAKEN, tx(T_D_ALLES));
        if (mehrere) dazu(NICHTS, SYM_KREUZ, tx(T_D_NICHTS));
        if (da && !mehrere) dazu(INFO, SYM_INFO, tx(T_G_INFO));
        if (da) dazu(WEG, SYM_KORB, tx(T_D_LOESCHEN), true);
        int w = menue(mehrere ? f(T_D_MARKIERT, markiert.size()) : da ? l[li.wahl].name : tx(T_R_DATEIEN), p);
        if (w < 0) return;
        switch (id[w]) {
        case AUF: oeffnenDatei(); break;
        case BLATT:
            if (spielBlatt(pfad())) laden();
            break;
        case KOPIE:
        case SCHNITT: {
            auto z = ziele();
            if (id[w] == SCHNITT)
                for (auto &q : z)
                    if (systemDatei(q)) return meldung(dateiname(q), tx(T_D_SYSTEM));
            ablage = z;
            ausschneiden = id[w] == SCHNITT;
            markiert.clear();
            break;
        }
        case EIN: einfuegen(); break;
        case NAME: umbenennen(); break;
        case ORDNER: {
            std::string n;
            if (!tastatur(tx(T_D_ORDNER), n, 60) || n.empty()) break;
            if (!nameGueltig(n)) meldung(tx(T_D_ORDNER), tx(T_D_NAME_FALSCH));
            else if (gibtEs(verbinde(ordner, n))) meldung(tx(T_D_ORDNER), tx(T_D_DA_TITEL));
            else if (!ordnerAnlegen(verbinde(ordner, n))) meldung(tx(T_FEHLER), tx(T_D_KAPUTT));
            else laden(n);
            break;
        }
        case ALLES:
            for (auto &e : l) markiert.insert(e.name);
            break;
        case NICHTS: markiert.clear(); break;
        case BILD: {
            std::string z = "fat:/_klappora/hintergrund.bmp";
            int b, h;
            std::vector<u16> px;
            if (!bmpLaden(pfad(), 8, 8, b, h, px)) return meldung(tx(T_FEHLER), tx(T_D_BILD_FALSCH));
            if (pfad() != z) {
                loesche(z + ".neu");
                if (kopiere(pfad(), z + ".neu", nullptr) != OK) return meldung(tx(T_FEHLER), tx(T_D_VOLL));
                if (gibtEs(z)) loesche(z);
                verschiebe(z + ".neu", z);
            }
            tapeteLaden();
            obenNeu = true;
            break;
        }
        case INFO: eigenschaften(); break;
        case WEG: loeschen(); break;
        }
    }

public:
    void oeffnen() override
    {
        if (!gibtEs(ordner)) ordner = "fat:/";
        laden();
    }
    bool eingabe() override
    {
        bool auf, neu = li.eingabe(auf);
        if (neu) obenNeu = true;
        if (auf) {
            if (!markiert.empty() && !l[li.wahl].ordner) ein_.neu |= KEY_Y; // im Markiermodus umschalten
            else {
                oeffnenDatei();
                return true;
            }
        }
        if (ein_.neu & KEY_Y && !l.empty()) {
            const std::string &n = l[li.wahl].name;
            if (!markiert.erase(n)) markiert.insert(n);
            obenNeu = true;
            return true;
        }
        if (ein_.neu & KEY_X || ein_.lang || getippt(222, 0, 34, 27)) {
            if (ein_.lang && ein_.startY >= li.y0 && ein_.startY < li.y0 + li.hoehe) {
                int i = (ein_.startY - li.y0 + li.scroll) / li.zeile;
                if (i < li.n) li.wahl = i;
            }
            aktionen();
            obenNeu = true;
            return true;
        }
        if (ein_.neu & KEY_B || getippt(0, 0, 200, 27)) {
            if (!markiert.empty()) markiert.clear();
            else if (ordner != "fat:/") {
                klang(K_ZURUECK);
                std::string kind = dateiname(ordner);
                wechsle(ordnerVon(ordner), kind);
            }
            return true;
        }
        return neu;
    }
    void zeichneUnten() override
    {
        bool wurzel = ordner == "fat:/";
        symbol(unten, 8, 6, wurzel ? SYM_KARTE : SYM_ZURUECK, th.akzent);
        std::string titel = !markiert.empty() ? f(T_D_MARKIERT, markiert.size()) : wurzel ? tx(T_E_KARTE) : dateiname(ordner);
        text(unten, 30, 4, TITEL, titel.c_str(), th.text, 180);
        symbol(unten, 230, 6, SYM_PUNKTE, th.text);
        if (l.empty()) {
            symbol(unten, 112, 66, SYM_ORDNER, th.linie, 2);
            text(unten, 128, 104, NORMAL, tx(T_D_LEER), th.matt, 240, MITTE);
        }
        ausschnittSetzen(0, li.y0, BB, li.hoehe);
        for (int i = li.erste(); i < li.n && li.yVon(i) < li.y0 + li.hoehe; i++) {
            int y = li.yVon(i);
            const Eintrag &e = l[i];
            bool an = i == li.wahl, m = markiert.count(e.name);
            if (an) karteZeichnen(unten, 6, y + 1, 242, 22, true);
            symbol(unten, 14, y + 4, m ? SYM_HAKEN : symbolFuer(e), m || e.ordner ? th.akzent : th.matt);
            text(unten, 38, y + 4, NORMAL, e.name.c_str(), th.text, 196);
        }
        ausschnittVoll();
        li.leiste(unten);
    }
    void zeichneOben() override
    {
        obenGrund();
        if (l.empty()) return;
        std::string p = pfad();
        const Eintrag &e = l[li.wahl];
        if (!e.ordner && istRom(p)) return obenSpiel(p);
        symbol(oben, 112, 52, symbolFuer(e), th.akzent, 2);
        absatz(oben, 16, 94, NORMAL, e.name.c_str(), th.text, 224, 3, MITTE);
        if (!e.ordner) text(oben, 128, 146, KLEIN, groesseText(groesse(p)).c_str(), th.matt, 224, MITTE);
        fusszeile(oben, {{"X", T_MEHR}, {"Y", T_MARKIEREN}, {"B", T_ZURUECK}});
    }
};
Seite *seiteDateien()
{
    static DateiSeite s;
    return &s;
}
