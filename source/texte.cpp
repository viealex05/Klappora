// SPDX-License-Identifier: GPL-3.0-or-later
#include "texte.h"
#include "einstellungen.h"

static const char *const TEXTE[][SPRACHEN] = {
#define X(id, de, en, fr, es, it) {de, en, fr, es, it},
#include "texte.inc"
#undef X
};
const char *tx(Txt t) { return TEXTE[t][ein.sprache]; }
const char *sprachName(int s)
{
    static const char *N[SPRACHEN] = {"Deutsch", "English", "Français", "Español", "Italiano"};
    return N[s];
}
const char *monat(int m)
{
    static const char *const M[SPRACHEN][12] = {
        {"Januar", "Februar", "März", "April", "Mai", "Juni", "Juli", "August", "September", "Oktober", "November", "Dezember"},
        {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"},
        {"janvier", "février", "mars", "avril", "mai", "juin", "juillet", "août", "septembre", "octobre", "novembre", "décembre"},
        {"enero", "febrero", "marzo", "abril", "mayo", "junio", "julio", "agosto", "septiembre", "octubre", "noviembre", "diciembre"},
        {"gennaio", "febbraio", "marzo", "aprile", "maggio", "giugno", "luglio", "agosto", "settembre", "ottobre", "novembre", "dicembre"},
    };
    return M[ein.sprache][m];
}
const char *wochentag(int t)
{
    static const char *const W[SPRACHEN][7] = {
        {"Sonntag", "Montag", "Dienstag", "Mittwoch", "Donnerstag", "Freitag", "Samstag"},
        {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"},
        {"dimanche", "lundi", "mardi", "mercredi", "jeudi", "vendredi", "samedi"},
        {"domingo", "lunes", "martes", "miércoles", "jueves", "viernes", "sábado"},
        {"domenica", "lunedì", "martedì", "mercoledì", "giovedì", "venerdì", "sabato"},
    };
    return W[ein.sprache][t];
}
