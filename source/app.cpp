// SPDX-License-Identifier: GPL-3.0-or-later
// Hauptprogramm, Startseite und Spieleliste.
#include <fat.h>
#include <nds.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <algorithm>
#include "app.h"
#include "logo_bin.h"

bool obenNeu = true;
static int reiter;

std::string f(Txt t, int n)
{
    char b[256];
    snprintf(b, sizeof(b), tx(t), n);
    return b;
}
std::string f(Txt t, const std::string &s)
{
    std::string r = tx(t);
    size_t i = r.find("%s");
    if (i != std::string::npos) r.replace(i, 2, s);
    return r;
}
std::string wannText(u32 zeit)
{
    if (!zeit) return tx(T_NIE);
    time_t a = zeit, j = time(nullptr);
    tm ta = *localtime(&a), tj = *localtime(&j);
    ta.tm_hour = tj.tm_hour = 12; // nach Kalendertagen, nicht nach 24 Stunden
    ta.tm_min = tj.tm_min = ta.tm_sec = tj.tm_sec = 0;
    int tage = (mktime(&tj) - mktime(&ta) + 43200) / 86400;
    return tage <= 0 ? tx(T_HEUTE) : tage == 1 ? tx(T_GESTERN) : f(T_VOR_TAGEN, tage);
}

// ------------------------------------------------------- Oberer Bildschirm
void obenGrund()
{
    ausschnittVoll();
    hintergrund(oben);
    kopfzeile(oben);
}
void obenHilfe(int sym, const std::string &titel, const std::string &t)
{
    obenGrund();
    rundeck(oben, 104, 36, 48, 48, 14, th.karte);
    symbol(oben, 112, 44, sym, th.akzent, 2);
    bool lang = textBreite(TITEL, titel.c_str()) > 232; // z.B. Cheats mit Tastenkombination im Namen
    int h = absatz(oben, 12, 92, lang ? NORMAL : TITEL, titel.c_str(), th.text, 232, lang ? 3 : 1, MITTE);
    absatz(oben, 20, lang ? 96 + h : 116, NORMAL, t.c_str(), th.matt, 216, lang ? std::max(1, 5 - h / 17) : 4, MITTE);
}
void spielSymbolZeichnen(Flaeche &fl, int x, int y, const std::string &pfad, RomArt art, int faktor)
{
    if (const u16 *p = spielSymbol(pfad)) return bild(fl, x, y, 32, 32, p, faktor);
    int g = 32 * faktor;
    rundeck(fl, x, y, g, g, 7 * faktor, th.linie);
    symbol(fl, x + g / 2 - 8 * faktor, y + g / 2 - 8 * faktor, art == ROM_GBA ? SYM_MODUL : art == ROM_HOMEBREW ? SYM_APP : SYM_SPIELE, th.akzent, faktor);
}

// Cover brauchen einen Moment, deshalb erst laden, wenn die Auswahl stillsteht
static std::string coverVon, coverSoll;
static std::vector<u16> cover;
static int coverB, coverH, ruhe;
bool obenLaden()
{
    if (coverSoll == coverVon || ++ruhe < 12) return false;
    coverVon = coverSoll;
    cover.clear();
    if (coverVon.empty()) return false;
    RomKopf k;
    std::string n = "fat:/_klappora/cover/";
    bool ok = romKopf(coverVon, k);
    for (auto &p : {n + (ok ? k.code : "") + ".bmp", n + ohneEndung(dateiname(coverVon)) + ".bmp"})
        if (gibtEs(p) && bmpLaden(p, 116, 116, coverB, coverH, cover)) return true;
    cover.clear();
    return false;
}

void obenSpiel(const std::string &pfad)
{
    if (coverSoll != pfad) {
        coverSoll = pfad;
        ruhe = 0;
    }
    Spiel *g = spielSuchen(pfad), eigenes;
    if (!g) {
        eigenes = spielAusDatei(pfad, titelSprache());
        g = &eigenes;
    }
    bool mitCover = coverVon == pfad && !cover.empty();
    int x = 16, b = 224;
    Lage lage = MITTE;
    int y = 108;
    if (mitCover) {
        rundeck(oben, 12, 32 + (124 - coverH) / 2 - 4, coverB + 8, coverH + 8, 6, th.karte);
        bild(oben, 16, 32 + (124 - coverH) / 2, coverB, coverH, cover.data());
        x = coverB + 30;
        b = BB - x - 10;
        lage = LINKS;
        y = 44;
    } else {
        rundeck(oben, 90, 30, 76, 76, 14, th.karte);
        spielSymbolZeichnen(oben, 96, 36, pfad, g->art, 2);
        y = 111;
    }
    y += absatz(oben, x, y, TITEL, g->titel.c_str(), th.text, b, mitCover ? 4 : 2, lage) + 2;
    int mitte = lage == MITTE ? 128 : x;
    if (!g->hersteller.empty()) {
        text(oben, mitte, y, KLEIN, g->hersteller.c_str(), th.matt, b, lage);
        y += 15;
    }
    std::string u = std::string(tx(T_I_ZULETZT)) + ": " + wannText(g->zuletzt);
    std::string pl = g->art == ROM_NDS && platzVon(pfad) ? std::string(tx(T_G_PLATZ)) + " " + std::to_string(platzVon(pfad)) : "";
    if (!pl.empty() && !mitCover) u += "  ·  " + pl;
    if (y < 160) text(oben, mitte, y, KLEIN, u.c_str(), th.matt, b, lage);
    if (!pl.empty() && mitCover && y < 145) text(oben, x, y + 15, KLEIN, pl.c_str(), th.matt, b);
    if (g->favorit) symbol(oben, mitCover ? x : 172, mitCover ? 26 : 34, SYM_STERN, th.akzent);
    fusszeile(oben, {{"A", T_G_STARTEN}, {"X", T_MEHR}});
}

void tapeteLaden()
{
    delete[] tapete;
    tapete = nullptr;
    int b, h;
    std::vector<u16> px;
    if (!bmpLaden("fat:/_klappora/hintergrund.bmp", BB, BH, b, h, px)) return;
    u16 *t = new u16[BB * BH];
    for (int i = 0; i < BB * BH; i++) // kleinere Bilder werden gestreckt
        t[i] = px[(i / BB * h / BH) * b + i % BB * b / BB];
    tapete = t;
}

// ----------------------------------------------------------------- Starten
void startBild(const std::string &pfad, const std::string &titel)
{
    ausschnittVoll();
    hintergrund(oben);
    hintergrund(unten);
    if (!pfad.empty()) {
        Spiel *s = spielSuchen(pfad);
        spielSymbolZeichnen(oben, 96, 52, pfad, s ? s->art : ROM_NDS, 2);
    } else
        symbol(oben, 112, 68, SYM_APP, th.akzent, 2);
    absatz(oben, 16, 128, TITEL, titel.c_str(), th.text, 224, 2, MITTE);
    text(unten, 128, 88, NORMAL, tx(T_STARTET), th.matt, 240, MITTE);
    takt(true, true);
    takt(false, false);
}
void startFehler(Txt grund)
{
    obenNeu = true;
    klang(K_FEHLER);
    meldung(tx(T_FEHLER), tx(grund));
}
void spielOeffnen(const std::string &pfad)
{
    Spiel *s = spielSuchen(pfad);
    std::string titel = s ? s->titel : ohneEndung(dateiname(pfad));
    if (ein.fragen && !frage(titel, tx(T_START_FRAGE), T_G_STARTEN, T_ABBRECHEN)) return;
    startBild(pfad, titel);
    Txt grund = spielStarten(pfad);
    hintergrund(unten);
    startFehler(grund);
}

void bibliothekLaden(bool allesNeu)
{
    Balken b(tx(T_LIEST));
    bibliothekEinlesen(allesNeu, [&](int n) { b.zeige(f(T_N_SPIELE, n), 0, 0, false); });
    symboleVergessen();
    obenNeu = true;
}

// -------------------------------------------------------------- Startseite
class StartSeite : public Seite {
    std::vector<std::string> l; // [0] = weiterspielen, danach bis zu 10 Kacheln
    int wahl = 0;
    Txt ueberschrift = T_LIEBLINGE;

    static void lage(int i, int &x, int &y, int &b, int &h)
    {
        if (i == 0) x = 8, y = 22, b = 240, h = 46;
        else x = 8 + (i - 1) % 5 * 49, y = 90 + (i - 1) / 5 * 38, b = 44, h = 36;
    }

public:
    void oeffnen() override
    {
        std::vector<const Spiel *> r;
        for (auto &s : spiele) r.push_back(&s);
        std::stable_sort(r.begin(), r.end(), [](const Spiel *a, const Spiel *b) { return a->zuletzt > b->zuletzt; });
        l.clear();
        if (r.empty()) return;
        l.push_back(r[0]->pfad);
        for (int runde = 0; runde < 3; runde++) // Favoriten, dann Verlauf, dann der Rest
            for (auto *s : r) {
                bool passt = runde == 0 ? s->favorit : runde == 1 ? s->zuletzt > 0 : true;
                if (l.size() < 11 && passt && std::find(l.begin(), l.end(), s->pfad) == l.end()) l.push_back(s->pfad);
            }
        bool eigene = false;
        for (auto *s : r) eigene |= s->favorit || s->zuletzt;
        ueberschrift = eigene ? T_LIEBLINGE : T_ENTDECKEN;
        wahl = std::min<int>(wahl, l.size() - 1);
    }
    bool eingabe() override
    {
        if (l.empty()) return false;
        int alt = wahl, n = l.size();
        if (ein_.wdh & KEY_RIGHT) wahl = std::min(n - 1, wahl + 1);
        if (ein_.wdh & KEY_LEFT) wahl = std::max(0, wahl - 1);
        if (ein_.wdh & KEY_DOWN) wahl = wahl == 0 ? std::min(1, n - 1) : wahl + 5 < n ? wahl + 5 : wahl;
        if (ein_.wdh & KEY_UP) wahl = wahl > 5 ? wahl - 5 : 0;
        if (wahl != alt) klang(K_WAHL);
        bool auf = ein_.neu & KEY_A, blatt = ein_.neu & KEY_X;
        if (ein_.neu & KEY_START) wahl = 0, auf = true;
        for (int i = 0; i < n; i++) {
            int x, y, b, h;
            lage(i, x, y, b, h);
            if (getippt(x, y, b, h)) {
                auf = wahl == i || i == 0;
                wahl = i;
            }
            if (ein_.lang && ein_.x >= x && ein_.x < x + b && ein_.y >= y && ein_.y < y + h) wahl = i, blatt = true;
        }
        if (auf) klang(K_OK), spielOeffnen(l[wahl]);
        else if (blatt) spielBlatt(l[wahl]);
        if (auf || blatt) oeffnen();
        if (wahl == alt && !auf && !blatt) return false;
        obenNeu = true;
        return true;
    }
    void zeichneUnten() override
    {
        if (l.empty()) {
            symbol(unten, 112, 26, SYM_SPIELE, th.akzent, 2);
            text(unten, 128, 66, TITEL, tx(T_LEER_TITEL), th.text, 240, MITTE);
            absatz(unten, 20, 90, NORMAL, tx(T_LEER_TEXT), th.matt, 216, 5, MITTE);
            return;
        }
        Spiel *s = spielSuchen(l[0]);
        text(unten, 10, 5, KLEIN, tx(s && s->zuletzt ? T_WEITERSPIELEN : T_VORSCHLAG), th.matt, 236);
        if (s) {
            karteZeichnen(unten, 8, 22, 240, 46, wahl == 0);
            spielSymbolZeichnen(unten, 16, 29, l[0], s->art);
            text(unten, 58, 28, NORMAL, s->titel.c_str(), th.text, 146);
            text(unten, 58, 46, KLEIN, wannText(s->zuletzt).c_str(), th.matt, 146);
            rundeck(unten, 210, 31, 28, 28, 14, th.akzent);
            symbol(unten, 216, 37, SYM_START, th.aufAkzent);
        }
        if (l.size() > 1) text(unten, 10, 73, KLEIN, tx(ueberschrift), th.matt, 236);
        for (int i = 1; i < (int)l.size(); i++) {
            int x, y, b, h;
            lage(i, x, y, b, h);
            karteZeichnen(unten, x, y, b, h, i == wahl);
            Spiel *k = spielSuchen(l[i]);
            spielSymbolZeichnen(unten, x + 6, y + 2, l[i], k ? k->art : ROM_NDS);
        }
    }
    void zeichneOben() override
    {
        obenGrund();
        time_t z = time(nullptr);
        tm u = *localtime(&z);
        char b[64];
        rechteck(oben, 0, 0, 60, 24, th.grund, 0);
        snprintf(b, sizeof(b), "%02d:%02d", u.tm_hour, u.tm_min);
        text(oben, 128, 34, UHRZEIT, b, th.text, 256, MITTE);
        const char *w = wochentag(u.tm_wday), *m = monat(u.tm_mon);
        static const char *FORM[SPRACHEN] = {"%s, %d. %s", "", "%s %d %s", "%s, %d de %s", "%s %d %s"};
        if (ein.sprache == EN) snprintf(b, sizeof(b), "%s, %s %d", w, m, u.tm_mday);
        else snprintf(b, sizeof(b), FORM[ein.sprache], w, u.tm_mday, m);
        text(oben, 128, 100, NORMAL, b, th.matt, 240, MITTE);
        if (l.empty()) return;
        if (Spiel *s = spielSuchen(l[wahl])) {
            karteZeichnen(oben, 20, 126, 216, 42, false);
            spielSymbolZeichnen(oben, 26, 131, s->pfad, s->art);
            text(oben, 66, 130, NORMAL, s->titel.c_str(), th.text, 164);
            text(oben, 66, 148, KLEIN, (s->hersteller.empty() ? wannText(s->zuletzt) : s->hersteller).c_str(), th.matt, 164);
        }
        fusszeile(oben, {{"A", T_G_STARTEN}, {"X", T_MEHR}, {"START", T_WEITERSPIELEN}});
    }
};
Seite *seiteStart()
{
    static StartSeite s;
    return &s;
}

// ------------------------------------------------------------------ Spiele
std::string einfach(const std::string &t) // klein und ohne Akzente, fuer die Suche
{
    static const char *OHNE = "aaaaaaaceeeeiiiidnooooo/ouuuuytsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
    std::string r;
    for (const char *p = t.c_str(); *p;) {
        u32 c = utf8Lesen(p);
        if (c >= 'A' && c <= 'Z') c += 32;
        if (c >= 0xC0 && c <= 0xFF) c = OHNE[c - 0xC0];
        if (c < 0x80) r += (char)c;
        else {
            char b[5], *e = b;
            utf8Anhaengen(e, c);
            r.append(b, e - b);
        }
    }
    return r;
}
class SpieleSeite : public Seite {
    std::vector<int> l;
    int filter = 0;
    std::string suche;
    Liste li;
    struct Chip { int x, b; };
    Chip chips[5];

    void aufbauen()
    {
        std::string merke = l.empty() || li.wahl >= (int)l.size() || l[li.wahl] >= (int)spiele.size() ? "" : spiele[l[li.wahl]].pfad;
        aufbauen(merke);
    }
    void aufbauen(const std::string &merke)
    {
        l.clear();
        std::string s = einfach(suche);
        for (int i = 0; i < (int)spiele.size(); i++) {
            const Spiel &g = spiele[i];
            bool passt = filter == 0 || (filter == 1 && g.favorit) || (filter == 2 && g.art == ROM_NDS) || (filter == 3 && g.art == ROM_GBA) ||
                         (filter == 4 && g.art == ROM_HOMEBREW);
            if (passt && (s.empty() || einfach(g.titel).find(s) != std::string::npos || einfach(dateiname(g.pfad)).find(s) != std::string::npos))
                l.push_back(i);
        }
        // Vergleichsnamen einmal bilden, "Ä" soll bei "A" stehen
        std::vector<std::string> name(spiele.size());
        for (int i : l) name[i] = einfach(spiele[i].titel);
        std::stable_sort(l.begin(), l.end(), [&](int a, int b) {
            const Spiel &x = spiele[a], &y = spiele[b];
            if (ein.sortierung == 1 && x.zuletzt != y.zuletzt) return x.zuletzt > y.zuletzt;
            if (ein.sortierung == 2 && x.starts != y.starts) return x.starts > y.starts;
            return vergleicheNamen(name[a], name[b]) < 0;
        });
        li.wahl = 0;
        for (size_t i = 0; i < l.size(); i++)
            if (spiele[l[i]].pfad == merke) li.wahl = i;
        li.y0 = 30;
        li.hoehe = INHALT - 32;
        li.zeile = 40;
        li.setze(l.size());
        obenNeu = true;
    }
    std::string pfad() const { return l.empty() ? "" : spiele[l[li.wahl]].pfad; }
    void suchen()
    {
        if (tastatur(tx(T_SUCHEN), suche, 30)) aufbauen("");
    }
    void mehr()
    {
        int n = auswahl(tx(T_SORTIEREN), {tx(T_SORT_NAME), tx(T_SORT_ZULETZT), tx(T_SORT_OFT)}, ein.sortierung);
        if (n < 0) return;
        ein.sortierung = n;
        einstellungenSpeichern();
        aufbauen("");
    }

public:
    void oeffnen() override { aufbauen(); }
    bool eingabe() override
    {
        bool auf, neu = li.eingabe(auf);
        if (neu) obenNeu = true;
        if (auf) {
            spielOeffnen(pfad());
            aufbauen();
            return true;
        }
        for (int i = 0; i < 5; i++)
            if (getippt(chips[i].x, 0, chips[i].b, 28)) {
                klang(K_WAHL);
                filter = i;
                aufbauen();
                return true;
            }
        if (ein_.neu & KEY_SELECT || getippt(200, 0, 27, 28)) {
            suchen();
            return true;
        }
        if (getippt(228, 0, 28, 28)) {
            mehr();
            return true;
        }
        if (ein_.neu & KEY_START) {
            filter = (filter + 1) % 5;
            aufbauen();
            return true;
        }
        if (ein_.neu & KEY_B && !suche.empty()) {
            suche.clear();
            aufbauen();
            return true;
        }
        if (l.empty()) return neu;
        if (ein_.lang && ein_.startY >= li.y0 && ein_.startY < li.y0 + li.hoehe) {
            int i = (ein_.startY - li.y0 + li.scroll) / li.zeile;
            if (i < li.n) li.wahl = i, ein_.neu |= KEY_X;
        }
        if (ein_.neu & KEY_X) {
            spielBlatt(pfad());
            aufbauen();
            return true;
        }
        if (ein_.neu & KEY_Y) {
            klang(K_OK);
            favoritUmschalten(spiele[l[li.wahl]]);
            aufbauen();
            return true;
        }
        return neu;
    }
    void zeichneUnten() override
    {
        const char *n[5] = {tx(T_ALLE), "", "DS", "GBA", tx(T_APPS)};
        int x = 6;
        for (int i = 0; i < 5; i++) {
            int b = i == 1 ? 25 : textBreite(NORMAL, n[i]) + 12;
            chips[i] = {x, b + 4};
            rundeck(unten, x, 5, b, 20, 10, i == filter ? th.akzent : th.karte);
            u16 c = i == filter ? th.aufAkzent : th.text;
            if (i == 1) symbol(unten, x + 5, 7, SYM_STERN, c);
            else text(unten, x + 6, 7, NORMAL, n[i], c);
            x += b + 3;
        }
        symbol(unten, 208, 7, SYM_SUCHE, suche.empty() ? th.text : th.akzent);
        symbol(unten, 232, 7, SYM_PUNKTE, th.text);
        if (l.empty()) {
            symbol(unten, 112, 62, spiele.empty() ? SYM_SPIELE : SYM_SUCHE, th.linie, 2);
            text(unten, 128, 100, NORMAL, tx(spiele.empty() ? T_LEER_TITEL : T_NICHTS), th.matt, 240, MITTE);
            if (!suche.empty()) text(unten, 128, 120, KLEIN, ("\"" + suche + "\"").c_str(), th.matt, 240, MITTE);
        }
        ausschnittSetzen(0, li.y0, BB, li.hoehe);
        for (int i = li.erste(); i < li.n && li.yVon(i) < li.y0 + li.hoehe; i++) {
            int y = li.yVon(i);
            const Spiel &s = spiele[l[i]];
            karteZeichnen(unten, 6, y + 1, 241, 38, i == li.wahl);
            spielSymbolZeichnen(unten, 11, y + 4, s.pfad, s.art);
            text(unten, 50, y + 4, NORMAL, s.titel.c_str(), th.text, s.favorit ? 170 : 190);
            text(unten, 50, y + 21, KLEIN, (s.hersteller.empty() ? dateiname(s.pfad) : s.hersteller).c_str(), th.matt, 170);
            if (s.favorit) symbol(unten, 226, y + 4, SYM_STERN, th.akzent);
        }
        ausschnittVoll();
        li.leiste(unten);
    }
    void zeichneOben() override
    {
        obenGrund();
        if (!l.empty()) obenSpiel(pfad());
    }
};
Seite *seiteSpiele()
{
    static SpieleSeite s;
    return &s;
}

// ------------------------------------------------------------- Hauptschleife
static void reiterLeiste()
{
    static const int SYM[5] = {SYM_HAUS, SYM_SPIELE, SYM_ORDNER, SYM_EXTRAS, SYM_ZAHNRAD};
    static const Txt NAME[5] = {T_R_START, T_R_SPIELE, T_R_DATEIEN, T_R_EXTRAS, T_R_EINST};
    rechteck(unten, 0, INHALT, BB, BH - INHALT, th.grund2);
    rechteck(unten, 0, INHALT, BB, 1, th.linie);
    // Der aktive Reiter zeigt Symbol und Namen, die anderen nur das Symbol
    int x = 4;
    for (int i = 0; i < 5; i++) {
        int b = i == reiter ? 92 : 39;
        if (i == reiter) {
            rundeck(unten, x + 1, INHALT + 3, b - 2, 21, 10, th.akzent);
            int w = std::min(textBreite(NORMAL, tx(NAME[i])), 62), l = x + (b - w - 20) / 2;
            symbol(unten, l, INHALT + 6, SYM[i], th.aufAkzent);
            text(unten, l + 20, INHALT + 6, NORMAL, tx(NAME[i]), th.aufAkzent, 64);
        } else
            symbol(unten, x + 12, INHALT + 6, SYM[i], th.matt);
        x += b;
    }
}

static void sperre()
{
    std::string p;
    while (!ein.pin.empty()) {
        obenHilfe(SYM_SCHLOSS, "Klappora", tx(T_PIN_JETZT));
        zeigen(true);
        pinEingabe(tx(T_PIN_JETZT), p, false);
        if (std::to_string(pinPruefwert(p)) == ein.pin) return;
        klang(K_FEHLER);
        meldung(tx(T_S_PIN), tx(T_PIN_FALSCH));
    }
}

static void bildZaehlen() { bildZaehler = bildZaehler + 1; }

static void startbild()
{
    bild(oben, 96, 46, 64, 64, (const u16 *)logo_bin);
    text(oben, 128, 122, TITEL, "Klappora", th.text, 256, MITTE);
}

int main(int, char **)
{
    gfxStart();
    irqSet(IRQ_VBLANK, bildZaehlen);
    irqEnable(IRQ_VBLANK);
    soundEnable();
    themaSetzen(true, 0);
    hintergrund(oben);
    hintergrund(unten);
    startbild();
    zeigen(true);

    if (!fatInitDefault()) {
        while (true) meldung("Klappora", tx(T_F_KARTE));
    }
    umzug();
    ordnerAnlegen("fat:/_klappora");
    einstellungenLaden();
    themaAnwenden();
    helligkeitAnwenden();
    tapeteLaden();
    spielDaten.laden("fat:/_klappora/spiele.ini");
    obenGrund();
    startbild();
    hintergrund(unten);
    zeigen(true);
    scanKeys();
    bool sofort = keysHeld() & KEY_START;
    sperre();
    hintergrund(unten);
    bibliothekLaden(false);

    if (sofort) { // START beim Einschalten: direkt ins letzte Spiel
        Spiel *s = nullptr;
        for (auto &g : spiele)
            if (g.zuletzt && (!s || g.zuletzt > s->zuletzt)) s = &g;
        if (s) spielOeffnen(std::string(s->pfad));
    }

    Seite *seiten[5] = {seiteStart(), seiteSpiele(), seiteDateien(), seiteExtras(), seiteEinstellungen()};
    reiter = ein.startseite;
    seiten[reiter]->oeffnen();
    bool neu = true;
    while (true) {
        if (neu) {
            hintergrund(unten);
            seiten[reiter]->zeichneUnten();
            reiterLeiste();
        }
        bool o = obenNeu;
        if (o) {
            obenNeu = false;
            seiten[reiter]->zeichneOben();
        }
        takt(neu, o);
        neu = false;
        int alt = reiter;
        if (ein_.neu & KEY_R) reiter = (reiter + 1) % 5;
        if (ein_.neu & KEY_L) reiter = (reiter + 4) % 5;
        if (ein_.tipp && ein_.startY >= INHALT) {
            int x = 4;
            for (int i = 0; i < 5; i++) {
                int b = i == alt ? 92 : 39;
                if (ein_.startX >= x && ein_.startX < x + b) reiter = i;
                x += b;
            }
        }
        if (reiter != alt) {
            klang(K_WAHL);
            seiten[reiter]->oeffnen();
            neu = obenNeu = true;
            continue;
        }
        neu = seiten[reiter]->eingabe();
        if (minuteNeu) neu = obenNeu = true;
        if (obenLaden()) obenNeu = true;
    }
}
