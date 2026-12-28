// SPDX-License-Identifier: GPL-3.0-or-later
// Anzeige von Texten, Bildern und Eigenschaften.
#include <nds.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include "app.h"

void infoBlatt(int sym, const std::string &titel, const Zeilen &z, int balken)
{
    struct Block { int y, hoehe; };
    std::vector<Block> bl;
    int y = 0;
    for (auto &e : z) {
        int h = std::max(16, absatzHoehe(NORMAL, e.second.c_str(), 140));
        bl.push_back({y, h});
        y += h + 6;
    }
    int oben0 = 34, sicht = 134, max = std::max(0, y - sicht), s = 0;
    bool neu = true;
    ein_.neu = 0;
    ein_.tipp = false;
    while (true) {
        if (neu) {
            hintergrund(unten);
            symbol(unten, 10, 9, sym, th.akzent);
            text(unten, 34, 7, TITEL, titel.c_str(), th.text, 212);
            int o = oben0;
            if (balken >= 0) {
                rundeck(unten, 12, 36, 232, 12, 6, th.linie);
                rundeck(unten, 12, 36, std::max(12, 232 * balken / 100), 12, 6, balken > 95 ? th.warnung : th.akzent);
                o += 24;
            }
            ausschnittSetzen(0, o, BB, oben0 + sicht - o);
            for (size_t i = 0; i < z.size(); i++) {
                int zy = o + bl[i].y - s;
                if (zy > BH || zy + bl[i].hoehe < o) continue;
                text(unten, 12, zy + 1, KLEIN, z[i].first.c_str(), th.matt, 86);
                absatz(unten, 102, zy, NORMAL, z[i].second.c_str(), th.text, 140);
            }
            ausschnittVoll();
            fusszeile(unten, {{"B", T_ZURUECK}});
        }
        takt(neu, false);
        int alt = s;
        if (ein_.gehalten & KEY_DOWN) s += 3;
        if (ein_.gehalten & KEY_UP) s -= 3;
        if (ein_.zieht) s -= ein_.dy;
        s = std::clamp(s, 0, max);
        neu = s != alt;
        if (ein_.neu & (KEY_A | KEY_B) || ein_.tipp) break;
    }
    klang(K_ZURUECK);
    ein_.neu = 0;
    ein_.tipp = false;
}

// ------------------------------------------------------------------- Text
static bool istUtf8(const std::string &t)
{
    for (size_t i = 0; i < t.size();) {
        u8 c = t[i];
        int n = c < 0x80 ? 0 : (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;
        if (n < 0) return false;
        if (i + n >= t.size()) return true; // am Ende abgeschnitten
        for (int k = 1; k <= n; k++)
            if ((t[i + k] & 0xC0) != 0x80) return false;
        i += n + 1;
    }
    return true;
}

// Beide Bildschirme bilden eine durchgehende Seite
void textAnzeigen(const std::string &pfad, const std::string &titel)
{
    std::string t;
    if (!lies(pfad, t, 512 * 1024)) {
        meldung(tx(T_FEHLER), tx(T_D_KAPUTT));
        return;
    }
    if (t.compare(0, 3, "\xEF\xBB\xBF") == 0) t.erase(0, 3);
    if (!istUtf8(t)) { // aeltere Texte sind meist Latin-1
        std::string u;
        u.reserve(t.size() + t.size() / 8);
        for (char c : t) {
            char b[5], *e = b;
            utf8Anhaengen(e, (u8)c);
            u.append(b, e - b);
        }
        t.swap(u);
    }
    // Zeilenanfaenge bestimmen. Laengen werden je Zeichen zusammengezaehlt.
    constexpr int BREITE = 240, ZH = 17, OBEN = 9, UNTEN = 9;
    u8 breite[256];
    for (int c = 0; c < 256; c++) {
        char b[5], *e = b;
        utf8Anhaengen(e, c < 32 ? 32 : c);
        *e = 0;
        breite[c] = textBreite(NORMAL, b);
    }
    std::vector<std::pair<u32, u32>> z; // Anfang, Laenge
    const char *start = t.c_str(), *ende = start + t.size(), *p = start;
    while (p < ende) {
        const char *a = p, *luecke = nullptr;
        int w = 0;
        while (p < ende && *p != '\n') {
            const char *vor = p;
            u32 c = utf8Lesen(p);
            if (p == vor) p++; // Nullbytes nicht als Ende werten
            int cb = c == '\t' ? breite[32] * 4 : c < 256 ? breite[c] : 10;
            if (c == ' ') luecke = p;
            if (w + cb > BREITE && vor > a) {
                p = luecke && c != ' ' ? luecke : c == ' ' ? p : vor;
                break;
            }
            w += cb;
        }
        const char *e = p;
        if (p < ende && *p == '\n' && (e == a || e[-1] != '\n')) p++;
        while (e > a && (e[-1] == '\r' || e[-1] == ' ' || e[-1] == '\n')) e--;
        z.push_back({(u32)(a - start), (u32)(e - a)});
    }

    std::string schl = spielSchluessel(pfad);
    int n = z.size(), max = std::max(0, n - OBEN - UNTEN);
    int s = std::clamp(spielDaten.zahl(schl, "zeile"), 0, max), start0 = s, rest = 0;
    bool neu = true;
    ein_.neu = ein_.wdh = 0;
    ein_.tipp = false;
    auto zeile = [&](Flaeche &fl, int y, int i) {
        if (i >= n) return;
        std::string q = t.substr(z[i].first, z[i].second);
        for (size_t k; (k = q.find('\t')) != std::string::npos;) q.replace(k, 1, "    ");
        text(fl, 8, y, NORMAL, q.c_str(), th.text, 246);
    };
    while (true) {
        if (neu) {
            rechteck(oben, 0, 0, BB, BH, th.grund);
            rechteck(unten, 0, 0, BB, BH, th.grund);
            symbol(oben, 8, 6, SYM_BUCH, th.akzent);
            text(oben, 30, 6, NORMAL, titel.c_str(), th.matt, 170);
            char b[16];
            snprintf(b, sizeof(b), "%d %%", max ? s * 100 / max : 100);
            text(oben, 248, 6, NORMAL, b, th.matt, 50, RECHTS);
            rechteck(oben, 8, 28, 240, 1, th.linie);
            for (int i = 0; i < OBEN; i++) zeile(oben, 34 + i * ZH, s + i);
            for (int i = 0; i < UNTEN; i++) zeile(unten, 6 + i * ZH, s + OBEN + i);
            fusszeile(unten, {{"B", T_ZURUECK}});
            if (max) {
                rechteck(unten, 253, 0, 2, 166, th.linie);
                rechteck(unten, 253, 150 * s / max, 2, 16, th.akzent);
            }
        }
        takt(neu, neu);
        int alt = s;
        if (ein_.wdh & KEY_DOWN) s++;
        if (ein_.wdh & KEY_UP) s--;
        if (ein_.wdh & (KEY_RIGHT | KEY_A) || ein_.neu & KEY_R) s += OBEN + UNTEN - 1;
        if (ein_.wdh & KEY_LEFT || ein_.neu & KEY_L) s -= OBEN + UNTEN - 1;
        if (ein_.zieht) {
            rest -= ein_.dy;
            s += rest / ZH;
            rest %= ZH;
        } else
            rest = 0;
        s = std::clamp(s, 0, max);
        neu = s != alt;
        if (ein_.neu & KEY_B || (ein_.tipp && ein_.startY > 168)) break;
    }
    if (s != start0) { // beim naechsten Oeffnen dort weiterlesen
        spielDaten.setze(schl, "zeile", s);
        spielDatenSpeichern();
    }
    klang(K_ZURUECK);
    ein_.neu = 0;
    ein_.tipp = false;
    obenNeu = true;
}

// ------------------------------------------------------------------- Bild
static u32 le(const u8 *p, int n)
{
    u32 r = 0;
    for (int i = n - 1; i >= 0; i--) r = r << 8 | p[i];
    return r;
}
bool bmpLaden(const std::string &pfad, int maxB, int maxH, int &b, int &h, std::vector<u16> &px)
{
    FILE *fl = fopen(pfad.c_str(), "rb");
    if (!fl) return false;
    u8 k[54], pal[1024];
    bool ok = fread(k, 1, 54, fl) == 54 && k[0] == 'B' && k[1] == 'M';
    int bits = le(k + 28, 2), kompr = le(k + 30, 4), w = (int)le(k + 18, 4), ho = (int)le(k + 22, 4);
    bool kopfueber = ho > 0;
    if (ho < 0) ho = -ho;
    ok = ok && w > 0 && w <= 8192 && ho > 0 && ho <= 8192 && (bits == 4 || bits == 8 || bits == 16 || bits == 24 || bits == 32) &&
         (kompr == 0 || kompr == 3);
    bool f565 = false;
    if (ok && bits <= 8) {
        u32 farben = le(k + 46, 4);
        if (!farben || farben > 256) farben = 1 << bits;
        memset(pal, 0, sizeof(pal));
        fseek(fl, 14 + le(k + 14, 4), SEEK_SET);
        ok = fread(pal, 4, farben, fl) == farben;
    } else if (ok && kompr == 3) {
        u8 maske[12];
        fseek(fl, 54, SEEK_SET);
        ok = fread(maske, 1, 12, fl) == 12;
        f565 = bits == 16 && le(maske + 4, 4) == 0x07E0;
    }
    if (!ok) {
        fclose(fl);
        return false;
    }
    // Verkleinern, bis es passt; nie vergroessern
    int nenner = 256;
    if (w > maxB) nenner = w * 256 / maxB;
    if (ho > maxH) nenner = std::max(nenner, ho * 256 / maxH);
    b = std::clamp(w * 256 / nenner, 1, maxB);
    h = std::clamp(ho * 256 / nenner, 1, maxH);
    u32 anfang = le(k + 10, 4), schritt = (w * bits + 31) / 32 * 4;
    std::vector<u8> z(schritt);
    std::vector<u32> summe(b * 4);
    px.assign(b * h, 0);
    int stufe = 1; // bei starker Verkleinerung nicht jede Quellzeile lesen
    while (nenner / 256 / stufe > 3) stufe++;
    for (int y = 0; y < h && ok; y++) {
        std::fill(summe.begin(), summe.end(), 0);
        int von = y * ho / h, bis = std::max(von + 1, (y + 1) * ho / h);
        for (int q = von; q < bis && ok; q += stufe) {
            fseek(fl, anfang + (u32)(kopfueber ? ho - 1 - q : q) * schritt, SEEK_SET);
            ok = fread(z.data(), 1, schritt, fl) == schritt;
            for (int x = 0; x < b; x++) {
                int xv = x * w / b, xb = std::max(xv + 1, (x + 1) * w / b);
                for (int s = xv; s < xb; s++) {
                    u32 r, g, bl;
                    if (bits <= 8) {
                        int i = bits == 8 ? z[s] : s & 1 ? z[s / 2] & 15 : z[s / 2] >> 4;
                        bl = pal[i * 4], g = pal[i * 4 + 1], r = pal[i * 4 + 2];
                    } else if (bits == 16) {
                        u32 v = le(&z[s * 2], 2);
                        bl = (v & 31) << 3;
                        g = f565 ? (v >> 5 & 63) << 2 : (v >> 5 & 31) << 3;
                        r = f565 ? (v >> 11) << 3 : (v >> 10 & 31) << 3;
                    } else {
                        const u8 *q3 = &z[s * bits / 8];
                        bl = q3[0], g = q3[1], r = q3[2];
                    }
                    u32 *a = &summe[x * 4];
                    a[0] += r, a[1] += g, a[2] += bl, a[3]++;
                }
            }
        }
        for (int x = 0; x < b; x++) {
            u32 *a = &summe[x * 4];
            if (a[3]) px[y * b + x] = rgb5(a[0] / a[3], a[1] / a[3], a[2] / a[3]);
        }
    }
    fclose(fl);
    return ok;
}

void bildAnzeigen(const std::string &pfad)
{
    // Mit links und rechts durch alle Bilder des Ordners
    std::vector<Eintrag> l;
    std::vector<std::string> bilder;
    auflisten(ordnerVon(pfad), l, false);
    int i = 0;
    for (auto &e : l)
        if (!e.ordner && endung(e.name) == "bmp") {
            if (e.name == dateiname(pfad)) i = bilder.size();
            bilder.push_back(verbinde(ordnerVon(pfad), e.name));
        }
    if (bilder.empty()) return;
    bool neu = true;
    ein_.neu = 0;
    ein_.tipp = false;
    while (true) {
        if (neu) {
            int b, h;
            std::vector<u16> px;
            rechteck(unten, 0, 0, BB, BH, 0x8000);
            if (bmpLaden(bilder[i], BB, BH, b, h, px)) bild(unten, (BB - b) / 2, (BH - h) / 2, b, h, px.data());
            else absatz(unten, 20, 60, NORMAL, tx(T_D_BILD_FALSCH), rgb5(255, 255, 255), 216, 9, MITTE);
            obenHilfe(SYM_BILD, dateiname(bilder[i]), std::to_string(i + 1) + " / " + std::to_string(bilder.size()));
        }
        takt(neu, neu);
        neu = false;
        int n = bilder.size();
        bool wisch = ein_.losgelassen && ein_.zieht && abs(ein_.x - ein_.startX) > 40;
        if (n > 1 && (ein_.neu & (KEY_RIGHT | KEY_A) || (wisch && ein_.x < ein_.startX))) i = (i + 1) % n, neu = true;
        if (n > 1 && (ein_.neu & KEY_LEFT || (wisch && ein_.x > ein_.startX))) i = (i + n - 1) % n, neu = true;
        if (ein_.neu & KEY_B || ein_.tipp) break;
    }
    ein_.neu = 0;
    ein_.tipp = false;
    obenNeu = true;
}
