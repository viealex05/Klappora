// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui.h"
#include <nds.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <algorithm>
#include <memory>
#include "einstellungen.h"

Eingabe ein_;
bool minuteNeu;
volatile u32 bildZaehler;

// ---------------------------------------------------------------- Eingabe
static int ruheBilder, akku = 15;
static bool gedimmt;

void helligkeitAnwenden()
{
    // Der DS Lite kennt vier Stufen; libnds zaehlt sie als 2 bis 5
    int s = ein.helligkeit ? ein.helligkeit : PersonalData->defaultBrightness + 1;
    systemSetBacklightLevel(gedimmt ? PM_BACKLIGHT_MIN : s + 1);
}

static int tonId = -1, tonAus;
void klang(Klang k)
{
    static const u16 HZ[] = {1400, 1900, 1000, 300};
    if (!ein.ton) return;
    if (tonId >= 0) soundKill(tonId);
    tonId = soundPlayPSG(DutyCycle_50, HZ[k], k == K_WAHL ? 14 : 26, 64);
    tonAus = k == K_WAHL ? 2 : 4;
}
void takt(bool zeichnen, bool auchOben)
{
    if (zeichnen || auchOben) zeigen(auchOben);
    else cothread_yield_irq(IRQ_VBLANK);

    // Toene kurz halten
    if (tonAus && --tonAus == 0 && tonId >= 0) {
        soundKill(tonId);
        tonId = -1;
    }

    scanKeys();
    u32 vorher = ein_.gehalten;
    ein_.neu = keysDown() & ~KEY_TOUCH;
    ein_.gehalten = keysHeld();
    static int wdh;
    ein_.wdh = ein_.neu;
    u32 richtung = ein_.gehalten & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT);
    if (richtung && richtung == (vorher & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT))) {
        if (++wdh >= 18 && wdh % 4 == 2) ein_.wdh |= richtung;
    } else
        wdh = 0;

    static int dauer;
    ein_.tipp = ein_.losgelassen = ein_.lang = false;
    ein_.dy = 0;
    if (ein_.gehalten & KEY_TOUCH) {
        touchPosition t;
        touchRead(&t);
        if (t.px || t.py) { // 0,0 ist eine Fehlmessung beim Loslassen
            if (!ein_.beruehrt) {
                ein_.startX = ein_.x = t.px;
                ein_.startY = ein_.y = t.py;
                ein_.beruehrt = true;
                ein_.zieht = false;
                dauer = 0;
            }
            ein_.dy = t.py - ein_.y;
            ein_.x = t.px;
            ein_.y = t.py;
            if (abs(ein_.y - ein_.startY) > 6 || abs(ein_.x - ein_.startX) > 8) ein_.zieht = true;
            if (++dauer == 36 && !ein_.zieht) ein_.lang = true;
        }
    } else if (ein_.beruehrt) {
        ein_.beruehrt = false;
        ein_.losgelassen = true;
        ein_.tipp = !ein_.zieht && dauer < 36;
    }

    // Beleuchtung senken, wenn eine Minute nichts passiert
    if (ein_.gehalten) {
        ruheBilder = 0;
        if (gedimmt) {
            gedimmt = false;
            helligkeitAnwenden();
        }
    } else if (ein.sparen && ++ruheBilder == 60 * 60) {
        gedimmt = true;
        helligkeitAnwenden();
    }

    static int minute = -1, bilder;
    minuteNeu = false;
    if (++bilder >= 30) {
        bilder = 0;
        time_t z = time(nullptr);
        int m = z / 60;
        if (m != minute) {
            minuteNeu = minute != -1;
            minute = m;
            akku = getBatteryLevel();
            if (ein.design == 2) themaAnwenden();
        }
    }
}

bool getippt(int x, int y, int b, int h)
{
    return ein_.tipp && ein_.startX >= x && ein_.startX < x + b && ein_.startY >= y && ein_.startY < y + h;
}

// ------------------------------------------------------------------ Liste
void Liste::setze(int a)
{
    n = a;
    wahl = std::clamp(wahl, 0, std::max(0, n - 1));
    tempo = 0;
    sichtbar(true);
}
void Liste::sichtbar(bool sofort)
{
    int max = std::max(0, n * zeile - hoehe);
    if (!animiert) ziel = scroll;
    int o = wahl * zeile, rand = std::min(zeile / 2, (hoehe - zeile) / 2);
    if (o - rand < ziel) ziel = o - rand;
    if (o + zeile + rand > ziel + hoehe) ziel = o + zeile + rand - hoehe;
    ziel = std::clamp(ziel, 0, max);
    animiert = !sofort && ziel != scroll;
    if (sofort) scroll = ziel;
}
bool Liste::eingabe(bool &auf)
{
    auf = false;
    if (n == 0) return false;
    int altS = scroll, altW = wahl, max = std::max(0, n * zeile - hoehe);
    int seite = std::max(1, hoehe / zeile - 1);
    if (ein_.wdh & KEY_DOWN) wahl = wahl + 1 < n ? wahl + 1 : ein_.neu & KEY_DOWN ? 0 : wahl;
    if (ein_.wdh & KEY_UP) wahl = wahl > 0 ? wahl - 1 : ein_.neu & KEY_UP ? n - 1 : wahl;
    if (ein_.wdh & KEY_RIGHT) wahl = std::min(n - 1, wahl + seite);
    if (ein_.wdh & KEY_LEFT) wahl = std::max(0, wahl - seite);
    if (wahl != altW) {
        klang(K_WAHL);
        tempo = 0;
        sichtbar();
    }
    if (ein_.neu & KEY_A) auf = true;

    bool drin = ein_.startY >= y0 && ein_.startY < y0 + hoehe;
    if (drin && ein_.beruehrt && ein_.zieht) {
        animiert = false;
        scroll = std::clamp(scroll - ein_.dy, 0, max);
        tempo = tempo * 0.4f - ein_.dy * 0.6f;
    } else if (drin && ein_.beruehrt)
        tempo = 0;
    else if (tempo > 0.4f || tempo < -0.4f) { // ausrollen
        scroll = std::clamp(scroll + (int)tempo, 0, max);
        tempo *= 0.94f;
        if (scroll == 0 || scroll == max) tempo = 0;
    }
    if (ein_.tipp && drin) {
        int i = (ein_.startY - y0 + scroll) / zeile;
        if (i >= 0 && i < n) {
            if (i == wahl) auf = true; // zweiter Tipp oeffnet
            else klang(K_WAHL);
            wahl = i;
        }
    }
    if (animiert) {
        int d = ziel - scroll;
        scroll += d / 3 ? d / 3 : d > 0 ? 1 : -1;
        if (scroll == ziel) animiert = false;
    }
    if (auf) {
        klang(K_OK);
    }
    return scroll != altS || wahl != altW || auf;
}
void Liste::leiste(Flaeche &f) const
{
    int ganz = n * zeile;
    if (ganz <= hoehe) return;
    int h = std::max(14, hoehe * hoehe / ganz), y = y0 + (hoehe - h) * scroll / (ganz - hoehe);
    rundeck(f, BB - 4, y + 1, 3, h - 2, 1, th.matt, 20);
}

// ------------------------------------------------------------- Bausteine
void kopfzeile(Flaeche &f)
{
    char t[40];
    time_t z = time(nullptr);
    tm *u = localtime(&z);
    snprintf(t, sizeof(t), "%02d:%02d", u->tm_hour, u->tm_min);
    text(f, 10, 5, NORMAL, t, th.text);
    text(f, 128, 6, KLEIN, "Klappora", th.matt, 100, MITTE);
    bool netz = akku & BATTERY_CHARGER_CONNECTED, voll = (akku & 15) > 3;
    u16 c = voll ? th.text : th.warnung;
    rahmen(f, 222, 7, 21, 11, 3, c, th.grund);
    rechteck(f, 243, 10, 2, 5, c);
    rundeck(f, 224, 9, voll ? 17 : 5, 7, 1, netz ? th.gut : c);
}
void fusszeile(Flaeche &f, std::initializer_list<std::pair<const char *, Txt>> l)
{
    int b = 0;
    for (auto &e : l) b += textBreite(KLEIN, e.first) + textBreite(KLEIN, tx(e.second)) + 22;
    int x = (BB - b + 10) / 2;
    for (auto &e : l) {
        int w = textBreite(KLEIN, e.first) + 8;
        rundeck(f, x, 173, w, 14, 5, th.linie);
        text(f, x + 4, 173, KLEIN, e.first, th.text);
        x += w + 4;
        x += text(f, x, 173, KLEIN, tx(e.second), th.matt) + 10;
    }
}
void karteZeichnen(Flaeche &f, int x, int y, int b, int h, bool an)
{
    if (an) rahmen(f, x, y, b, h, 7, th.akzent, th.karteAn, 2);
    else rundeck(f, x, y, b, h, 7, th.karte);
}
void knopf(Flaeche &f, int x, int y, int b, int h, const char *t, bool an, int sym)
{
    rundeck(f, x, y, b, h, 7, an ? th.akzent : th.karte);
    u16 c = an ? th.aufAkzent : th.text;
    int w = std::min(textBreite(NORMAL, t), b - (sym >= 0 ? 28 : 8)), s = sym >= 0 ? 20 : 0;
    if (sym >= 0) symbol(f, x + (b - w - s) / 2, y + (h - 16) / 2, sym, c);
    text(f, x + (b - w - s) / 2 + s, y + (h - 16) / 2, NORMAL, t, c, w);
}

// ---------------------------------------------------------------- Dialoge
// Merkt sich das Bild unter einem Dialog und stellt es am Ende wieder her
struct Unterlage {
    std::unique_ptr<Flaeche[]> f{new Flaeche[2]};
    Unterlage()
    {
        ausschnittVoll();
        memcpy(&f[0], &unten, sizeof(Flaeche));
        abdunkeln(unten, 16);
        memcpy(&f[1], &unten, sizeof(Flaeche));
    }
    ~Unterlage() { memcpy(&unten, &f[0], sizeof(Flaeche)); }
    void zurueck() { memcpy(&unten, &f[1], sizeof(Flaeche)); }
};
static void eingabeVerbrauchen() { ein_.neu = ein_.wdh = 0; ein_.tipp = false; }

int menue(const std::string &titel, const std::vector<Punkt> &p, int wahl)
{
    Unterlage u;
    eingabeVerbrauchen();
    int sicht = std::min<int>(p.size(), 6), h = sicht * 23, y = BH - h - 34;
    Liste l;
    l.zeile = 23;
    l.y0 = y + 28;
    l.hoehe = h;
    l.wahl = wahl;
    l.setze(p.size());
    bool neu = true;
    for (int schub = 40;; schub = schub * 2 / 3) {
        if (neu || schub) {
            u.zurueck();
            rundeck(unten, 4, y + schub, BB - 8, BH + 20, 12, th.grund2);
            text(unten, 16, y + 7 + schub, NORMAL, titel.c_str(), th.matt, 200);
            symbol(unten, 230, y + 7 + schub, SYM_KREUZ, th.matt);
            ausschnittSetzen(0, l.y0, BB, BH - l.y0 - 2);
            for (int i = l.erste(); i < l.n && l.yVon(i) < BH; i++) {
                int zy = l.yVon(i) + schub;
                bool an = i == l.wahl;
                if (an) rundeck(unten, 10, zy, BB - 20, 22, 6, th.akzent);
                u16 c = an ? th.aufAkzent : p[i].rot ? th.warnung : th.text;
                symbol(unten, 18, zy + 3, p[i].sym, c);
                text(unten, 42, zy + 3, NORMAL, p[i].text.c_str(), c, 194);
            }
            ausschnittVoll();
            l.leiste(unten);
        }
        takt(neu || schub, false);
        bool auf;
        neu = l.eingabe(auf);
        if (auf) {
            eingabeVerbrauchen();
            return l.wahl;
        }
        if (ein_.neu & (KEY_B | KEY_X) || (ein_.tipp && ein_.startY < y + 26)) {
            klang(K_ZURUECK);
            eingabeVerbrauchen();
            return -1;
        }
    }
}

static int dialog(const std::string &titel, const std::string &t, const char *ja, const char *nein, bool rot)
{
    Unterlage u;
    eingabeVerbrauchen();
    int th_ = std::min(absatzHoehe(NORMAL, t.c_str(), 208), 96), h = 34 + th_ + 42, y = (BH - h) / 2;
    int an = rot ? 1 : 0; // bei Gefahr steht "Nein" vorn
    bool neu = true;
    while (true) {
        if (neu) {
            u.zurueck();
            rundeck(unten, 12, y, 232, h, 12, th.grund2);
            text(unten, 24, y + 10, TITEL, titel.c_str(), rot ? th.warnung : th.text, 208);
            absatz(unten, 24, y + 33, NORMAL, t.c_str(), th.text, 208, 6);
            if (nein) {
                knopf(unten, 20, y + h - 34, 104, 26, nein, an == 1);
                knopf(unten, 132, y + h - 34, 104, 26, ja, an == 0);
            } else
                knopf(unten, 76, y + h - 34, 104, 26, ja, true);
        }
        takt(neu, false);
        neu = false;
        if (nein && ein_.neu & (KEY_LEFT | KEY_RIGHT)) an ^= 1, neu = true;
        int r = -1;
        if (ein_.neu & KEY_A) r = an == 0;
        if (ein_.neu & KEY_B) r = 0;
        if (nein && getippt(20, y + h - 34, 104, 26)) r = 0;
        if (nein ? getippt(132, y + h - 34, 104, 26) : ein_.tipp) r = 1;
        if (r >= 0) {
            klang(r ? K_OK : K_ZURUECK);
            eingabeVerbrauchen();
            return r;
        }
    }
}
bool frage(const std::string &titel, const std::string &t, Txt ja, Txt nein, bool rot)
{
    return dialog(titel, t, tx(ja), tx(nein), rot);
}
void meldung(const std::string &titel, const std::string &t) { dialog(titel, t, tx(T_GUT), nullptr, false); }

// ---------------------------------------------------------------- Tastatur
bool tastatur(const std::string &titel, std::string &t, int hoechstens)
{
    static const char *EBENEN[2][4] = {
        {"1234567890", "qwertzuiopü", "asdfghjklöä", "yxcvbnmß-_"},
        {"!'()[]{}&%", "@#+=~$€;,.", "éèêàâçñóíú", "°–áìòùëïô"},
    };
    static const char *QWERTY[4] = {"1234567890", "qwertyuiop'", "asdfghjkl.-", "zxcvbnm_&+"};
    static const char *AZERTY[4] = {"1234567890", "azertyuiopé", "qsdfghjklmè", "wxcvbn'-_à"};
    Unterlage u;
    eingabeVerbrauchen();
    std::string alt = t;
    bool gross = false, neu = true;
    int ebene = 0, z = 1, s = 0;
    while (true) {
        const char *const *reihe = ebene ? EBENEN[1] : ein.sprache == DE ? EBENEN[0] : ein.sprache == FR ? AZERTY : QWERTY;
        std::vector<std::string> taste[4];
        for (int r = 0; r < 4; r++)
            for (const char *p = reihe[r]; *p;) {
                char q[5], *e = q;
                u32 c = utf8Lesen(p);
                if (gross && ((c >= 'a' && c <= 'z') || (c >= 0xE0 && c <= 0xFE))) c -= 32;
                utf8Anhaengen(e, c);
                taste[r].push_back(q);
            }
        auto lage = [&](int r, int i, int &x, int &y, int &b) {
            y = 60 + r * 26;
            if (r < 4) {
                int n = taste[r].size();
                b = 22;
                x = (BB - n * 23 + 1) / 2 + i * 23;
            } else {
                static const int X[5] = {4, 45, 86, 173, 214}, B[5] = {38, 38, 84, 38, 38};
                x = X[i];
                b = B[i];
            }
        };
        if (neu) {
            u.zurueck();
            rechteck(unten, 0, 0, BB, BH, th.grund);
            text(unten, 8, 5, KLEIN, titel.c_str(), th.matt, 240);
            rahmen(unten, 6, 22, 244, 26, 7, th.akzent, th.karte, 1);
            // Bei langen Namen das Ende zeigen
            const char *a = t.c_str();
            while (textBreite(NORMAL, a) > 226) utf8Lesen(a);
            int w = text(unten, 13, 27, NORMAL, a, th.text, 230);
            rechteck(unten, 14 + w, 27, 1, 16, th.akzent);
            for (int r = 0; r < 5; r++)
                for (int i = 0; i < (r < 4 ? (int)taste[r].size() : 5); i++) {
                    int x, y, b;
                    lage(r, i, x, y, b);
                    bool an = r == z && i == s;
                    rundeck(unten, x, y, b, 24, 5, an ? th.akzent : th.karte);
                    u16 c = an ? th.aufAkzent : th.text;
                    if (r < 4) text(unten, x + b / 2, y + 4, NORMAL, taste[r][i].c_str(), c, b, MITTE);
                    else if (i == 0) symbol(unten, x + 11, y + 4, SYM_HOCH, gross && !an ? th.akzent : c);
                    else if (i == 1) text(unten, x + b / 2, y + 4, NORMAL, ebene ? "abc" : "#é+", c, b, MITTE);
                    else if (i == 3) symbol(unten, x + 11, y + 4, SYM_LOESCHEN, c);
                    else if (i == 4) symbol(unten, x + 11, y + 4, SYM_HAKEN, an ? c : th.gut);
                }
        }
        takt(neu, false);
        neu = false;
        auto breite = [&](int r) { return r < 4 ? (int)taste[r].size() : 5; };
        int altZ = z;
        if (ein_.wdh & KEY_DOWN) z = (z + 1) % 5, neu = true;
        if (ein_.wdh & KEY_UP) z = (z + 4) % 5, neu = true;
        if (altZ != z) s = std::min(breite(z) - 1, s * breite(z) / breite(altZ));
        if (ein_.wdh & KEY_RIGHT) s = (s + 1) % breite(z), neu = true;
        if (ein_.wdh & KEY_LEFT) s = (s + breite(z) - 1) % breite(z), neu = true;
        bool druck = ein_.neu & KEY_A;
        // Beim Beruehren sofort reagieren, das fuehlt sich schneller an
        static bool war;
        if (ein_.beruehrt && !war)
            for (int r = 0; r < 5; r++)
                for (int i = 0; i < breite(r); i++) {
                    int x, y, b;
                    lage(r, i, x, y, b);
                    if (ein_.x >= x && ein_.x <= x + b && ein_.y >= y && ein_.y < y + 26) z = r, s = i, druck = neu = true;
                }
        war = ein_.beruehrt;
        bool weg = ein_.neu & KEY_B, fertig = ein_.neu & KEY_START;
        if (ein_.neu & KEY_L) gross = !gross, neu = true;
        if (ein_.neu & KEY_R) ebene ^= 1, s = std::min(s, 8), neu = true;
        std::string dazu;
        if (ein_.neu & KEY_Y) dazu = " ";
        if (druck) {
            klang(K_WAHL);
            if (z < 4) dazu = taste[z][s];
            else if (s == 0) gross = !gross;
            else if (s == 1) ebene ^= 1;
            else if (s == 2) dazu = " ";
            else if (s == 3) weg = true;
            else fertig = true;
            neu = true;
        }
        if (!dazu.empty() && (int)(t.size() + dazu.size()) <= hoechstens) {
            t += dazu;
            if (gross && z < 4) gross = false;
            neu = true;
        }
        if (weg) {
            if (t.empty() && ein_.neu & KEY_B) {
                t = alt;
                eingabeVerbrauchen();
                return false;
            }
            while (!t.empty() && (t.back() & 0xC0) == 0x80) t.pop_back();
            if (!t.empty()) t.pop_back();
            neu = true;
        }
        if (ein_.neu & KEY_SELECT) {
            t = alt;
            eingabeVerbrauchen();
            return false;
        }
        if (fertig) {
            eingabeVerbrauchen();
            ein_.zieht = true; // das Loslassen des Hakens soll nicht die Seite darunter antippen
            return true;
        }
    }
}

bool pinEingabe(const std::string &titel, std::string &pin, bool abbrechbar)
{
    pin.clear();
    eingabeVerbrauchen();
    int w = 4;
    bool neu = true;
    while (true) {
        // 0-8 = Ziffern 1-9, 9 = Abbruch, 10 = 0, 11 = Loeschen
        if (neu) {
            hintergrund(unten);
            symbol(unten, 120, 8, SYM_SCHLOSS, th.akzent);
            text(unten, 128, 27, NORMAL, titel.c_str(), th.text, 230, MITTE);
            for (int i = 0; i < 4; i++)
                rundeck(unten, 98 + i * 17, 49, 10, 10, 5, i < (int)pin.size() ? th.akzent : th.linie);
            for (int i = 0; i < 12; i++) {
                int x = 53 + i % 3 * 51, y = 67 + i / 3 * 31;
                if (i == 9 && !abbrechbar) continue;
                rundeck(unten, x, y, 48, 28, 8, i == w ? th.akzent : th.karte);
                u16 c = i == w ? th.aufAkzent : th.text;
                char z[2] = {(char)(i == 10 ? '0' : '1' + i), 0};
                if (i == 9) symbol(unten, x + 16, y + 6, SYM_KREUZ, c);
                else if (i == 11) symbol(unten, x + 16, y + 6, SYM_LOESCHEN, c);
                else text(unten, x + 24, y + 4, TITEL, z, c, 40, MITTE);
            }
        }
        takt(neu, false);
        neu = false;
        if (ein_.wdh & KEY_RIGHT) w = w / 3 * 3 + (w + 1) % 3, neu = true;
        if (ein_.wdh & KEY_LEFT) w = w / 3 * 3 + (w + 2) % 3, neu = true;
        if (ein_.wdh & KEY_DOWN) w = (w + 3) % 12, neu = true;
        if (ein_.wdh & KEY_UP) w = (w + 9) % 12, neu = true;
        int d = ein_.neu & KEY_A ? w : -1;
        for (int i = 0; i < 12; i++)
            if (getippt(53 + i % 3 * 51, 67 + i / 3 * 31, 48, 28)) d = w = i;
        if (ein_.neu & KEY_B) d = pin.empty() ? 9 : 11;
        if (d < 0) continue;
        klang(K_WAHL);
        neu = true;
        if (d == 9) {
            if (!abbrechbar) continue;
            eingabeVerbrauchen();
            return false;
        }
        if (d == 11) {
            if (!pin.empty()) pin.pop_back();
        } else
            pin += d == 10 ? '0' : '1' + d;
        if (pin.size() == 4) {
            eingabeVerbrauchen();
            return true;
        }
    }
}

// -------------------------------------------------------------- Fortschritt
Balken::Balken(const std::string &t) : titel(t), u(new Unterlage) {}
Balken::~Balken() {}
bool Balken::zeige(const std::string &t, int64_t fertig, int64_t gesamt, bool abbrechbar)
{
    if (letztes && bildZaehler - letztes < 6 && fertig != gesamt) return true;
    letztes = bildZaehler | 1;
    rundeck(unten, 12, 52, 232, abbrechbar ? 96 : 80, 12, th.grund2);
    text(unten, 24, 62, TITEL, titel.c_str(), th.text, 208);
    text(unten, 24, 84, KLEIN, t.c_str(), th.matt, 208);
    rundeck(unten, 24, 104, 208, 8, 4, th.linie);
    if (gesamt > 0) rundeck(unten, 24, 104, std::max<int>(8, 208 * fertig / gesamt), 8, 4, th.akzent);
    else rundeck(unten, 24 + (letztes / 2) % 160, 104, 48, 8, 4, th.akzent);
    if (abbrechbar) text(unten, 128, 124, KLEIN, tx(T_B_ABBRECHEN), th.matt, 208, MITTE);
    takt(true, false);
    return !(abbrechbar && ein_.gehalten & KEY_B);
}
