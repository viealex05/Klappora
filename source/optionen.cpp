// SPDX-License-Identifier: GPL-3.0-or-later
// Seiten "Extras" und "Optionen": Listen, deren Eintraege oben erklaert werden.
#include <nds.h>
#include <stdio.h>
#include <algorithm>
#include "app.h"
#include "cheats.h"

struct Zeile {
    int sym;
    Txt name, hilfe;
};
class ListenSeite : public Seite {
protected:
    Liste li;
    const Zeile *z;
    ListenSeite(const Zeile *zeilen, int n) : z(zeilen)
    {
        li.y0 = 4;
        li.hoehe = INHALT - 6;
        li.zeile = 27;
        li.n = n;
    }
    virtual std::string wert(int) { return ""; }
    virtual void waehle(int i) = 0;
    virtual void verstelle(int, int) {}

public:
    void oeffnen() override { li.setze(li.n); }
    bool eingabe() override
    {
        // Links und rechts aendern hier den Wert statt zu blaettern
        int r = ein_.neu & KEY_RIGHT ? 1 : ein_.neu & KEY_LEFT ? -1 : 0;
        ein_.wdh &= ~(KEY_LEFT | KEY_RIGHT);
        bool auf, neu = li.eingabe(auf);
        if (neu) obenNeu = true;
        if (auf) waehle(li.wahl);
        else if (r) verstelle(li.wahl, r), neu = true;
        if (auf || r) obenNeu = true;
        return neu || auf;
    }
    void zeichneUnten() override
    {
        ausschnittSetzen(0, li.y0, BB, li.hoehe);
        for (int i = li.erste(); i < li.n && li.yVon(i) < li.y0 + li.hoehe; i++) {
            int y = li.yVon(i);
            karteZeichnen(unten, 8, y + 1, 238, 25, i == li.wahl);
            symbol(unten, 16, y + 5, z[i].sym, i == li.wahl ? th.akzent : th.matt);
            std::string w = wert(i);
            int b = std::min(textBreite(NORMAL, w.c_str()), 112);
            text(unten, 40, y + 5, NORMAL, tx(z[i].name), th.text, 190 - b);
            if (!w.empty()) text(unten, 238, y + 5, NORMAL, w.c_str(), th.matt, 112, RECHTS);
            extra(i, y);
        }
        ausschnittVoll();
        li.leiste(unten);
    }
    virtual void extra(int, int) {}
    void zeichneOben() override { obenHilfe(z[li.wahl].sym, tx(z[li.wahl].name), tx(z[li.wahl].hilfe)); }
};

// ----------------------------------------------------------------- Extras
static const Zeile EXTRAS[] = {
    {SYM_WELT, T_E_WLAN, T_EH_WLAN},
    {SYM_MODUL, T_E_SLOT2, T_EH_SLOT2},      {SYM_APP, T_E_EOS, T_EH_EOS},     {SYM_STATISTIK, T_E_STATISTIK, T_EH_STATISTIK},
    {SYM_KARTE, T_E_KARTE, T_EH_KARTE},      {SYM_KORB, T_E_KORB, T_EH_KORB},  {SYM_NEU, T_E_NEU, T_EH_NEU},
    {SYM_BUCH, T_E_HILFE, T_EH_HILFE},       {SYM_INFO, T_E_UEBER, T_EH_UEBER}, {SYM_KREUZ, T_E_ENDE, T_EH_ENDE},
};

static void statistik()
{
    std::vector<const Spiel *> l;
    int summe = 0;
    for (auto &s : spiele) {
        summe += s.starts;
        if (s.starts) l.push_back(&s);
    }
    std::sort(l.begin(), l.end(), [](const Spiel *a, const Spiel *b) { return a->starts > b->starts; });
    if (l.empty()) return meldung(tx(T_E_STATISTIK), tx(T_NICHTS_GESPIELT));
    hintergrund(unten);
    symbol(unten, 10, 9, SYM_STATISTIK, th.akzent);
    text(unten, 34, 7, TITEL, tx(T_E_STATISTIK), th.text, 212);
    std::string kopf = f(T_N_SPIELE, spiele.size()) + "  ·  " + tx(T_I_STARTS) + ": " + std::to_string(summe);
    text(unten, 10, 28, KLEIN, kopf.c_str(), th.matt, 236);
    for (size_t i = 0; i < l.size() && i < 4; i++) {
        int y = 46 + i * 31, b = std::max(6, 150 * l[i]->starts / l[0]->starts);
        text(unten, 10, y, NORMAL, l[i]->titel.c_str(), th.text, 236);
        rundeck(unten, 10, y + 18, b, 8, 4, th.akzent);
        text(unten, 16 + b, y + 15, KLEIN, f(T_MAL, l[i]->starts).c_str(), th.matt);
    }
    fusszeile(unten, {{"B", T_ZURUECK}});
    ein_.neu = 0;
    ein_.tipp = false;
    takt(true, false);
    while (!(ein_.neu & (KEY_A | KEY_B)) && !ein_.tipp) takt(false, false);
    ein_.neu = 0;
    ein_.tipp = false;
}

class ExtraSeite : public ListenSeite {
public:
    ExtraSeite() : ListenSeite(EXTRAS, sizeof(EXTRAS) / sizeof(*EXTRAS)) {}
    std::string wert(int i) override { return i == 2 && eosPfad().empty() ? tx(T_FEHLT) : ""; }
    void waehle(int i) override
    {
        switch (i - 1) {
        case -1: wlanSeite(); break;
        case 0: {
            std::string t;
            if (!slot2Vorhanden(t)) return startFehler(T_F_SLOT2_LEER);
            if (frage(tx(T_E_SLOT2), t + "\n" + tx(T_EH_SLOT2), T_G_STARTEN, T_ABBRECHEN)) startFehler(slot2Starten());
            break;
        }
        case 1:
            if (!eosPfad().empty()) startBild("", tx(T_E_EOS));
            startFehler(eosStarten(""));
            break;
        case 2: statistik(); break;
        case 3: {
            int64_t g = 0, fr = 0;
            Balken *b = new Balken(tx(T_E_KARTE)); // die Zaehlung dauert auf grossen Karten etwas
            b->zeige("", 0, 0, false);
            bool ok = platz(g, fr);
            delete b;
            if (!ok || !g) return meldung(tx(T_FEHLER), tx(T_D_KAPUTT));
            infoBlatt(SYM_KARTE, tx(T_E_KARTE),
                      {{tx(T_I_BELEGT), groesseText(g - fr)}, {tx(T_I_FREI), groesseText(fr)}, {tx(T_I_GESAMT), groesseText(g)}, {tx(T_R_SPIELE), std::to_string(spiele.size())}},
                      (g - fr) * 100 / g);
            break;
        }
        case 4: papierkorb(); break;
        case 5: bibliothekLaden(true); break;
        case 6: {
            std::string p = ein.sprache == DE ? "fat:/_klappora/hilfe/de.txt" : "fat:/_klappora/hilfe/en.txt";
            textAnzeigen(p, tx(T_E_HILFE));
            break;
        }
        case 7: {
            auto da = [](const std::string &p) { return std::string(tx(p.empty() ? T_FEHLT : T_VORHANDEN)); };
            infoBlatt(SYM_INFO, "Klappora " VERSION,
                      {{"nds-bootstrap", da(bootstrapPfad())},
                       {"GBARunner2", da(gbaPfad())},
                       {"Evolution OS", da(eosPfad())},
                       {"Cheats", da(cheatDatei())},
                       {"Open Source", "GPL-3.0-or-later. BlocksDS, nds-bootloader (chishm), DLDI (lifehackerhansol), DSWiFi, lwIP, Inter (SIL OFL), melonDS. Cheats: DeadSkullzJr (AGPL-3.0)."}});
            break;
        }
        case 8:
            systemShutDown();
            while (true) swiWaitForVBlank();
        }
    }
};
Seite *seiteExtras()
{
    static ExtraSeite s;
    return &s;
}

// --------------------------------------------------------------- Optionen
enum { O_DESIGN, O_AKZENT, O_BILD, O_SPRACHE, O_HELL, O_SPAREN, O_TON, O_START, O_FRAGEN, O_SICHERN, O_MOTOR, O_HOTKEY, O_PIN, O_VERSTECKTE, O_ANZAHL };
static const Zeile OPTIONEN[O_ANZAHL] = {
    {SYM_MOND, T_S_DESIGN, T_SH_DESIGN},      {SYM_FARBE, T_S_AKZENT, T_SH_AKZENT},      {SYM_BILD, T_S_BILD, T_SH_BILD},
    {SYM_WELT, T_S_SPRACHE, T_SH_SPRACHE},    {SYM_HELL, T_S_HELL, T_SH_HELL},           {SYM_UHR, T_S_SPAREN, T_SH_SPAREN},
    {SYM_TON, T_S_TON, T_SH_TON},             {SYM_HAUS, T_S_STARTSEITE, T_SH_STARTSEITE}, {SYM_ENTER, T_S_FRAGEN, T_SH_FRAGEN},
    {SYM_SPEICHER, T_S_SICHERN, T_SH_SICHERN}, {SYM_START, T_S_MOTOR, T_SH_MOTOR},       {SYM_TASTE, T_S_HOTKEY, T_SH_HOTKEY},
    {SYM_SCHLOSS, T_S_PIN, T_SH_PIN},         {SYM_DATEI, T_S_VERSTECKTE, T_SH_VERSTECKTE},
};
static const char *TAPETE = "fat:/_klappora/hintergrund.bmp";

static std::string tastenText(int k)
{
    static const char *N[] = {"A", "B", "Select", "Start", "→", "←", "↑", "↓", "R", "L", "X", "Y"};
    std::string r;
    for (int i = 0; i < 12; i++)
        if (k >> i & 1) r += (r.empty() ? "" : "+") + std::string(N[i]);
    return r;
}

static void hotkeyFragen()
{
    int k = 0;
    hintergrund(unten);
    symbol(unten, 112, 40, SYM_TASTE, th.akzent, 2);
    absatz(unten, 20, 84, NORMAL, tx(T_HOTKEY_FRAGE), th.text, 216, 5, MITTE);
    bool neu = true;
    while (ein_.gehalten) takt(false, false);
    while (true) {
        takt(neu, false);
        neu = false;
        int g = ein_.gehalten & 0xFFF;
        if (__builtin_popcount(g) > __builtin_popcount(k)) {
            k = g;
            rechteck(unten, 0, 150, BB, 20, th.grund);
            text(unten, 128, 152, NORMAL, tastenText(k).c_str(), th.akzent, 240, MITTE);
            neu = true;
        }
        if (!g && k) {
            int n = __builtin_popcount(k);
            if (n >= 2 && n <= 4) {
                ein.hotkey = k;
                klang(K_OK);
                break;
            }
            k = 0;
            klang(K_FEHLER);
        }
        if (ein_.tipp) break;
    }
    ein_.neu = ein_.wdh = 0;
    ein_.tipp = false;
}

class OptionenSeite : public ListenSeite {
public:
    OptionenSeite() : ListenSeite(OPTIONEN, O_ANZAHL) {}
    std::vector<std::string> werte(int i)
    {
        std::string an = tx(T_AN), aus = tx(T_AUS);
        switch (i) {
        case O_DESIGN: return {tx(T_DUNKEL), tx(T_HELL), tx(T_NACH_UHR)};
        case O_SPRACHE: return {sprachName(0), sprachName(1), sprachName(2), sprachName(3), sprachName(4)};
        case O_HELL: return {tx(T_KONSOLE), f(T_STUFE, 1), f(T_STUFE, 2), f(T_STUFE, 3), f(T_STUFE, 4)};
        case O_START: return {tx(T_R_START), tx(T_R_SPIELE), tx(T_R_DATEIEN)};
        case O_MOTOR: return {tx(T_AUTO), "nds-bootstrap", tx(T_ORIGINAL)};
        case O_SPAREN: case O_TON: case O_FRAGEN: case O_SICHERN: case O_VERSTECKTE: return {aus, an};
        case O_AKZENT: return std::vector<std::string>(AKZENTE);
        }
        return {};
    }
    static int *feld(int i)
    {
        switch (i) {
        case O_DESIGN: return &ein.design;
        case O_AKZENT: return &ein.akzent;
        case O_SPRACHE: return &ein.sprache;
        case O_HELL: return &ein.helligkeit;
        case O_SPAREN: return &ein.sparen;
        case O_TON: return &ein.ton;
        case O_START: return &ein.startseite;
        case O_FRAGEN: return &ein.fragen;
        case O_SICHERN: return &ein.sichern;
        case O_MOTOR: return &ein.motor;
        case O_VERSTECKTE: return &ein.versteckte;
        }
        return nullptr;
    }
    std::string wert(int i) override
    {
        if (i == O_AKZENT) return "";
        if (i == O_HOTKEY) return tastenText(ein.hotkey);
        if (i == O_PIN) return tx(ein.pin.empty() ? T_AUS : T_AN);
        if (i == O_BILD) return tx(tapete ? T_AN : T_KEINER);
        return werte(i)[*feld(i)];
    }
    void extra(int i, int y) override
    {
        if (i != O_AKZENT) return;
        for (int a = 0; a < AKZENTE; a++) {
            int x = 136 + a * 13;
            if (a == ein.akzent) rundeck(unten, x - 2, y + 7, 13, 13, 6, th.text);
            rundeck(unten, x, y + 9, 9, 9, 4, akzentFarbe(a, th.dunkel));
        }
    }
    void uebernehmen(int i, int neu)
    {
        int *w = feld(i), alt = *w;
        *w = neu;
        if (i == O_DESIGN || i == O_AKZENT) themaAnwenden();
        if (i == O_HELL) helligkeitAnwenden();
        einstellungenSpeichern();
        if (i == O_SPRACHE && neu != alt) bibliothekLaden(false); // Titel in der neuen Sprache
        obenNeu = true;
    }
    void verstelle(int i, int r) override
    {
        if (int *w = feld(i); w && i != O_SPRACHE) {
            int n = werte(i).size();
            uebernehmen(i, (*w + r + n) % n);
            klang(K_WAHL);
        }
    }
    void waehle(int i) override
    {
        if (i == O_AKZENT) return uebernehmen(i, (ein.akzent + 1) % AKZENTE);
        if (int *w = feld(i)) {
            auto l = werte(i);
            if (l.size() == 2) return uebernehmen(i, !*w);
            int n = auswahl(tx(OPTIONEN[i].name), l, *w);
            if (n >= 0) uebernehmen(i, n);
        } else if (i == O_HOTKEY) {
            hotkeyFragen();
            einstellungenSpeichern();
        } else if (i == O_BILD) {
            if (!tapete) return meldung(tx(T_S_BILD), tx(T_SH_BILD));
            if (frage(tx(T_S_BILD), tx(T_BILD_WEG))) {
                loesche(TAPETE);
                tapeteLaden();
            }
        } else if (i == O_PIN) {
            std::string a, b;
            if (!ein.pin.empty()) {
                if (!pinEingabe(tx(T_PIN_JETZT), a, true)) return;
                if (std::to_string(pinPruefwert(a)) != ein.pin) return meldung(tx(T_S_PIN), tx(T_PIN_FALSCH));
                ein.pin.clear();
            } else {
                if (!pinEingabe(tx(T_PIN_NEU), a, true) || !pinEingabe(tx(T_PIN_NOCHMAL), b, true)) return;
                if (a != b) return meldung(tx(T_S_PIN), tx(T_PIN_FALSCH));
                ein.pin = std::to_string(pinPruefwert(a));
            }
            einstellungenSpeichern();
        }
    }
};
Seite *seiteEinstellungen()
{
    static OptionenSeite s;
    return &s;
}
