// SPDX-License-Identifier: GPL-3.0-or-later
// Kleiner HTTP-Server fuer die WLAN-Uebertragung. Einige feste Faeden
// bedienen die Verbindungen; solange der Server laeuft, darf nur er die Karte
// benutzen, und die Oberflaeche liest den Stand ueber serverStandLesen().
#pragma once
#include <stdint.h>
#include <string>

struct ServerStand {
    std::string name;            // laufende oder letzte Datei
    int64_t fertig = 0, gesamt = 0;
    uint32_t beginn = 0;         // bildZaehler beim Start, ab diesem Stueck
    int64_t beginnBei = 0;
    bool laeuft = false, hoch = false; // hoch = vom Browser zum DS
    int empfangen = 0, gesendet = 0;
    bool geaendert = false;      // Dateien haben sich geaendert
    std::string code;            // sechs Ziffern
};
ServerStand serverStandLesen(); // sichere Kopie fuer die Anzeige
bool serverStart();
void serverStopp();              // bricht Uebertragungen ab und wartet auf alle Faeden
