// SPDX-License-Identifier: GPL-3.0-or-later
// Eigene Umsetzung des Dateiformats; alle Laengenangaben werden geprueft, weil
// beschaedigte Datenbanken sonst den Speicher ueberschreiben koennten.
#include "cheats.h"
#include <algorithm>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static uint32_t w32(const std::vector<uint8_t> &d, size_t p)
{
    return p + 4 <= d.size() ? d[p] | d[p + 1] << 8 | d[p + 2] << 16 | (uint32_t)d[p + 3] << 24 : 0;
}
static const char *wort(const std::vector<uint8_t> &d, size_t &p) // d endet immer mit 0
{
    if (p >= d.size()) return "";
    const char *s = (const char *)&d[p];
    p += strlen(s) + 1;
    return s;
}

std::string cheatDatei()
{
    for (const char *p : {"fat:/_klappora/usrcheat.dat", "fat:/_dsone/usrcheat.dat"})
        if (access(p, F_OK) == 0) return p;
    return "";
}

CheatErgebnis CheatListe::laden(const std::string &datei, const char *code, uint32_t crc)
{
    std::vector<uint8_t> &d = roh;
    d.clear();
    c.clear();
    spiel.clear();
    FILE *f = fopen(datei.c_str(), "rb");
    if (!f) return CHEATS_DATEI_FEHLT;
    char kopf[12];
    if (fread(kopf, 1, 12, f) != 12 || memcmp(kopf, "R4 CheatCode", 12) != 0) {
        fclose(f);
        return CHEATS_DATEI_FEHLT;
    }
    fseek(f, 0, SEEK_END);
    long ende = ftell(f), start = 0;
    uint32_t gesucht;
    memcpy(&gesucht, code, 4);

    // Verzeichnis ab 0x100: Code, CRC, Position (64 Bit); endet mit Position 0
    fseek(f, 0x100, SEEK_SET);
    struct Zeile { uint32_t code, crc, pos, frei; } z[32];
    bool fertig = false, gefunden = false, andere = false;
    long bis = ende;
    while (!fertig) {
        size_t n = fread(z, sizeof(Zeile), 32, f);
        if (n == 0) break;
        for (size_t i = 0; i < n && !fertig; i++) {
            if (gefunden) {
                if (z[i].pos) bis = z[i].pos;
                fertig = true;
            } else if (!z[i].pos)
                fertig = true;
            else if (z[i].code == gesucht && z[i].crc == crc) {
                gefunden = true;
                start = z[i].pos;
            } else if (z[i].code == gesucht)
                andere = true;
        }
    }
    if (!gefunden || start <= 0 || bis <= start || bis > ende || bis - start > 512 * 1024) {
        fclose(f);
        return andere ? CHEATS_ANDERE_VERSION : CHEATS_SPIEL_FEHLT;
    }
    d.assign(bis - start + 1, 0);
    fseek(f, start, SEEK_SET);
    size_t gelesen = fread(d.data(), 1, bis - start, f);
    fclose(f);
    if (gelesen != (size_t)(bis - start)) return CHEATS_SPIEL_FEHLT;

    size_t p = 0;
    spiel = wort(d, p);
    p = (p + 3) & ~(size_t)3;
    uint32_t anzahl = w32(d, p) & 0x0FFFFFFF;
    p += 36;

    c.reserve(std::min<size_t>(anzahl, d.size() / 16));
    uint32_t n = 0;
    while (n < anzahl && p + 4 <= d.size()) {
        uint32_t marke = w32(d, p);
        uint32_t inhalt = 1;
        bool imOrdner = false, einer = false;
        if (marke >> 28 & 1) {
            imOrdner = true;
            einer = marke >> 24 == 0x11;
            inhalt = marke & 0xFFFFFF;
            size_t q = p + 4;
            Cheat o;
            o.name = wort(d, q);
            o.notiz = wort(d, q);
            o.ordner = true;
            o.nurEiner = einer;
            c.push_back(o);
            n++;
            p = (q + 3) & ~(size_t)3;
        }
        for (uint32_t i = 0; i < inhalt && p + 4 <= d.size(); i++) {
            marke = w32(d, p);
            size_t q = p + 4;
            Cheat e;
            e.name = wort(d, q);
            e.notiz = wort(d, q);
            q = (q + 3) & ~(size_t)3;
            uint32_t worte = w32(d, q);
            q += 4;
            e.inOrdner = imOrdner;
            e.nurEiner = einer;
            e.an = e.warAn = marke >> 24;
            e.schalter = start + (long)p + 3;
            if (worte && q <= d.size() && worte <= (d.size() - q) / 4) {
                e.daten = q;
                e.worte = worte;
                c.push_back(e);
            }
            n++;
            p += ((marke & 0xFFFFFF) + 1) * 4;
        }
    }
    return c.empty() ? CHEATS_SPIEL_FEHLT : CHEATS_DA;
}

void CheatListe::umschalten(size_t i)
{
    if (i >= c.size() || c[i].ordner) return;
    bool neu = !c[i].an;
    if (neu && c[i].nurEiner && c[i].inOrdner) {
        size_t a = i;
        while (a > 0 && !c[a].ordner) a--;
        for (a++; a < c.size() && c[a].inOrdner && !c[a].ordner; a++) c[a].an = false;
    }
    c[i].an = neu;
}
void CheatListe::alleAus() { for (auto &x : c) x.an = false; }
int CheatListe::aktive() const
{
    int n = 0;
    for (auto &x : c) n += x.an && !x.ordner;
    return n;
}

int CheatListe::bytes() const
{
    int n = 4;
    for (auto &x : c)
        if (x.an && !x.ordner) n += x.worte * 4;
    return n;
}

bool CheatListe::speichern(const std::string &datei)
{
    FILE *f = fopen(datei.c_str(), "r+b");
    if (!f) return false;
    bool ok = true;
    for (auto &x : c) {
        if (x.ordner || x.an == x.warAn) continue;
        char b = x.an;
        ok &= fseek(f, x.schalter, SEEK_SET) == 0 && fwrite(&b, 1, 1, f) == 1;
        x.warAn = x.an;
    }
    return fclose(f) == 0 && ok;
}

bool CheatListe::schreibeFuerStart(const std::string &ziel) const
{
    if (!aktive()) {
        remove(ziel.c_str());
        return true;
    }
    FILE *f = fopen(ziel.c_str(), "wb");
    if (!f) return false;
    bool ok = true;
    for (auto &x : c)
        if (x.an && !x.ordner)
            ok &= fwrite(&roh[x.daten], 4, x.worte, f) == x.worte;
    ok &= fwrite("\0\0\0\xCF", 4, 1, f) == 1;
    return fclose(f) == 0 && ok;
}
