// Startet eine andere NDS-Datei von der Speicherkarte.
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
enum { START_OK = 0, START_NICHT_GEFUNDEN = 1, START_KEIN_DLDI = 2, START_ARGUMENTE = 3 };
// argv[0] ist der Pfad des Programms ("fat:/..."). Kehrt nur bei Fehlern zurueck.
int programmStarten(const char *datei, int argc, const char **argv);
#ifdef __cplusplus
}
#endif
