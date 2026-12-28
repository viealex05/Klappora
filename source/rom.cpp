// SPDX-License-Identifier: GPL-3.0-or-later
#include "rom.h"
#include <stdio.h>
#include <string.h>
#include "dateien.h"
#include "gfx.h"
#include "savetypen_bin.h"

static u32 crc32(const u8 *p, size_t n)
{
    u32 c = 0xFFFFFFFF;
    while (n--) {
        c ^= *p++;
        for (int i = 0; i < 8; i++)
            c = c >> 1 ^ (c & 1 ? 0xEDB88320 : 0);
    }
    return c; // die Cheat-Datenbank erwartet den Wert ohne abschliessendes Invertieren
}

static u32 le32(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }

bool romKopf(const std::string &pfad, RomKopf &k)
{
    k = RomKopf();
    std::string e = endung(pfad);
    FILE *f = fopen(pfad.c_str(), "rb");
    if (!f) return false;
    alignas(4) u8 h[512];
    bool ok = fread(h, 1, sizeof(h), f) == sizeof(h);
    fclose(f);
    if (!ok) return false;
    if (e == "gba" || e == "agb") {
        if (h[0xB2] != 0x96) return false;
        k.art = ROM_GBA;
        memcpy(k.code, h + 0xAC, 4);
    } else {
        u32 arm9 = le32(h + 0x20), arm7Start = le32(h + 0x34);
        if (arm9 < 0x200 || le32(h + 0x28) < 0x02000000 || le32(h + 0x28) >= 0x03000000) return false;
        memcpy(k.code, h + 0x0C, 4);
        bool gueltig = true;
        for (int i = 0; i < 4; i++)
            gueltig &= (k.code[i] >= 'A' && k.code[i] <= 'Z') || (k.code[i] >= '0' && k.code[i] <= '9');
        // Kaufspiele: gueltiger Code, ARM9-Teil ab 0x4000, ARM7 startet im Hauptspeicher
        bool kauf = gueltig && arm9 >= 0x4000 && arm7Start < 0x03000000;
        k.art = kauf ? ROM_NDS : ROM_HOMEBREW;
        k.bannerOffset = le32(h + 0x68);
        k.dsi = kauf && h[0x12] == 3;
        k.kopfCrc = crc32(h, sizeof(h));
    }
    for (int i = 0; i < 4; i++)
        if (k.code[i] < 0x20 || k.code[i] > 0x7E) k.code[i] = '-';
    return true;
}

std::string romTitel(const std::string &pfad, const RomKopf &k, int sprache)
{
    FILE *f = fopen(pfad.c_str(), "rb");
    if (!f) return "";
    char aus[128 * 3 + 1];
    char *p = aus;
    *p = 0;
    if (k.art == ROM_GBA) {
        fseek(f, 0xA0, SEEK_SET);
        if (fread(aus, 1, 12, f) == 12) {
            aus[12] = 0;
            for (int i = 0; i < 12; i++)
                if (aus[i] && (aus[i] < 0x20 || aus[i] > 0x7E)) aus[i] = ' ';
        }
    } else if (k.bannerOffset) {
        u16 t[128];
        for (int s : {sprache, 1}) { // sonst Englisch
            if (s < 0 || s > 5) continue;
            fseek(f, k.bannerOffset + 0x240 + s * 256, SEEK_SET);
            if (fread(t, 2, 128, f) != 128) continue;
            if (t[0] == 0 || t[0] == 0xFFFF) continue;
            for (int i = 0; i < 128 && t[i]; i++)
                if (t[i] != '\r') utf8Anhaengen(p, t[i] >= 0x20 || t[i] == '\n' ? t[i] : ' ');
            break;
        }
    }
    fclose(f);
    std::string r = aus;
    while (!r.empty() && (r.back() == ' ' || r.back() == '\n')) r.pop_back();
    return r;
}

bool romSymbol(const std::string &pfad, const RomKopf &k, u16 *px)
{
    if (!k.bannerOffset) return false;
    FILE *f = fopen(pfad.c_str(), "rb");
    if (!f) return false;
    static u8 b[0x220];
    fseek(f, k.bannerOffset + 0x20, SEEK_SET);
    bool ok = fread(b, 1, sizeof(b), f) == sizeof(b);
    fclose(f);
    if (!ok) return false;
    const u16 *pal = (const u16 *)(b + 0x200);
    bool leer = true;
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++) {
            int v = b[(y / 8 * 4 + x / 8) * 32 + (y & 7) * 4 + (x & 7) / 2] >> ((x & 1) * 4) & 15;
            px[y * 32 + x] = v ? (pal[v] | 0x8000) : 0;
            leer &= !v;
        }
    return !leer;
}

int speicherGroesse(const char *code)
{
    static const int G[] = {0, 512, 8192, 65536, 128 * 1024, 256 * 1024, 512 * 1024, 1024 * 1024, 8192 * 1024, 16384 * 1024, 65536 * 1024};
    const u32 *t = (const u32 *)savetypen_bin;
    int n = t[0];
    const u8 *typ = (const u8 *)(t + 1 + n);
    u32 c = le32((const u8 *)code);
    int l = 0, r = n - 1;
    while (l <= r) {
        int m = (l + r) / 2;
        if (t[1 + m] == c) return G[typ[m]];
        if (t[1 + m] < c) l = m + 1; else r = m - 1;
    }
    return -1;
}
