// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
enum Sprache { DE, EN, FR, ES, IT, SPRACHEN };
enum Txt {
#define X(id, de, en, fr, es, it) T_##id,
#include "texte.inc"
#undef X
    T_ANZAHL
};
const char *tx(Txt t);
const char *sprachName(int s);
const char *monat(int m);    // 0..11
const char *wochentag(int t); // 0 = Sonntag
