// SPDX-License-Identifier: GPL-3.0-or-later
// Bis Version 1.2.0 hiess Klappora LumenOS und lag in /_lumen. Beim ersten Start ziehen
// Einstellungen, Sicherungen, Cover usw. um. Verschoben wird nur innerhalb der Karte, und
// jeder Schritt laesst sich nach einem Stromausfall wiederholen.
#include <stdio.h>
#include <unistd.h>
#include "app.h"

static const char *ALT = "fat:/_lumen", *NEU = "fat:/_klappora";

static void ordnerUmziehen(const std::string &alt, const std::string &neu)
{
    std::vector<Eintrag> l;
    if (!auflisten(alt, l, true)) return;
    for (auto &e : l) {
        std::string q = verbinde(alt, e.name), z = verbinde(neu, e.name);
        if (e.ordner && istOrdner(z)) {
            ordnerUmziehen(q, z);
            continue;
        }
        // Eigenes geht vor: Was das neue Paket mitbringt, ist nur die Vorgabe
        if (!e.ordner && gibtEs(z)) remove(z.c_str());
        if (!gibtEs(z)) rename(q.c_str(), z.c_str());
    }
    rmdir(alt.c_str()); // gelingt nur, wenn nichts mehr darin liegt
}

void umzug()
{
    if (!istOrdner(ALT) || !ordnerAnlegen(NEU)) return;
    std::string alt = ALT, neu = NEU;
    // Programmteile der alten Fassung, das neue Paket bringt eigene mit
    for (const char *d : {"lumenos.nds", "LICENSE.txt", "LIESMICH.txt", "cheats.txt", "cheats-LICENSE.txt", "bibliothek.txt",
                          "hilfe/de.txt", "hilfe/en.txt", "cover/LIESMICH.txt", "eos/HIER-ORIGINAL-SCFW.SC-ABLEGEN.txt"})
        remove((alt + "/" + d).c_str());
    if (gibtEs(alt + "/lumenos.ini") && !gibtEs(neu + "/klappora.ini"))
        rename((alt + "/lumenos.ini").c_str(), (neu + "/klappora.ini").c_str());
    ordnerUmziehen(alt, neu);
}
