// SPDX-License-Identifier: GPL-3.0-or-later
#include "qr.h"
#include <string.h>

static u8 mal(u8 a, u8 b) // im Koerper GF(256) mit 0x11D
{
    int r = 0;
    for (int i = 7; i >= 0; i--) {
        r = r << 1 ^ (r >> 7 & 1 ? 0x11D : 0);
        if (b >> i & 1) r ^= a;
    }
    return r;
}

bool qrErzeugen(const std::string &t, u8 q[QR_N][QR_N])
{
    constexpr int DATEN = 34, PRUEF = 10;
    if (t.size() > 32) return false;
    // Kennung 0100 (Bytes), 8 Bit Laenge, Inhalt, Abschluss, Fuellbytes
    u8 w[DATEN + PRUEF] = {};
    int bit = 0;
    auto schreibe = [&](int v, int n) {
        for (int i = n - 1; i >= 0; i--, bit++) w[bit / 8] |= (v >> i & 1) << (7 - bit % 8);
    };
    schreibe(4, 4);
    schreibe(t.size(), 8);
    for (char c : t) schreibe((u8)c, 8);
    for (int i = (bit + 4 + 7) / 8, k = 0; i < DATEN; i++, k++) w[i] = k & 1 ? 0x11 : 0xEC;

    // Reed-Solomon
    u8 g[PRUEF] = {};
    g[PRUEF - 1] = 1;
    u8 wurzel = 1;
    for (int i = 0; i < PRUEF; i++) {
        for (int j = 0; j < PRUEF; j++) {
            g[j] = mal(g[j], wurzel);
            if (j + 1 < PRUEF) g[j] ^= g[j + 1];
        }
        wurzel = mal(wurzel, 2);
    }
    u8 *rest = w + DATEN;
    for (int i = 0; i < DATEN; i++) {
        u8 k = w[i] ^ rest[0];
        memmove(rest, rest + 1, PRUEF - 1);
        rest[PRUEF - 1] = 0;
        for (int j = 0; j < PRUEF; j++) rest[j] ^= mal(g[j], k);
    }

    // Feste Muster
    bool fest[QR_N][QR_N] = {};
    memset(q, 0, QR_N * QR_N);
    auto setze = [&](int x, int y, bool d) {
        if (x < 0 || y < 0 || x >= QR_N || y >= QR_N) return;
        q[y][x] = d;
        fest[y][x] = true;
    };
    for (int i = 0; i < QR_N; i++) setze(6, i, !(i & 1)), setze(i, 6, !(i & 1));
    auto abstand = [](int a, int b) { a = a < 0 ? -a : a, b = b < 0 ? -b : b; return a > b ? a : b; };
    for (int k = 0; k < 3; k++) {
        int mx = k == 1 ? QR_N - 4 : 3, my = k == 2 ? QR_N - 4 : 3;
        for (int dy = -4; dy <= 4; dy++)
            for (int dx = -4; dx <= 4; dx++) {
                int a = abstand(dx, dy);
                setze(mx + dx, my + dy, a != 2 && a != 4);
            }
    }
    for (int dy = -2; dy <= 2; dy++)
        for (int dx = -2; dx <= 2; dx++) setze(18 + dx, 18 + dy, abstand(dx, dy) != 1);
    // Formatangabe: Stufe L (01), Maske 0
    int daten = 1 << 3, r = daten;
    for (int i = 0; i < 10; i++) r = r << 1 ^ (r >> 9) * 0x537;
    int f = (daten << 10 | r) ^ 0x5412;
    auto fb = [&](int i) { return f >> i & 1; };
    for (int i = 0; i <= 5; i++) setze(8, i, fb(i));
    setze(8, 7, fb(6));
    setze(8, 8, fb(7));
    setze(7, 8, fb(8));
    for (int i = 9; i < 15; i++) setze(14 - i, 8, fb(i));
    for (int i = 0; i < 8; i++) setze(QR_N - 1 - i, 8, fb(i));
    for (int i = 8; i < 15; i++) setze(8, QR_N - 15 + i, fb(i));
    setze(8, QR_N - 8, true);

    // Daten im Zickzack, Maske 0
    int n = 0;
    for (int rechts = QR_N - 1; rechts >= 1; rechts -= 2) {
        if (rechts == 6) rechts = 5;
        for (int v = 0; v < QR_N; v++)
            for (int j = 0; j < 2; j++) {
                int x = rechts - j, y = (rechts + 1) & 2 ? v : QR_N - 1 - v;
                if (fest[y][x]) continue;
                bool d = n < (DATEN + PRUEF) * 8 && (w[n / 8] >> (7 - n % 8) & 1);
                n++;
                q[y][x] = d ^ ((x + y) % 2 == 0);
            }
    }
    return true;
}
