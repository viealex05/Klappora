// SPDX-License-Identifier: GPL-3.0-or-later
// Kleine INI-Datei. Unbekannte Eintraege bleiben beim Speichern erhalten.
#pragma once
#include <string>
#include <vector>

class Ini {
public:
    bool laden(const std::string &datei);
    bool speichern(const std::string &datei) const; // erst .neu schreiben, dann ersetzen
    std::string lies(const std::string &abschnitt, const std::string &name, const std::string &sonst = "") const;
    int zahl(const std::string &abschnitt, const std::string &name, int sonst = 0) const;
    void setze(const std::string &abschnitt, const std::string &name, const std::string &wert);
    void setze(const std::string &abschnitt, const std::string &name, int wert) { setze(abschnitt, name, std::to_string(wert)); }
    void entferne(const std::string &abschnitt, const std::string &name);
    void entferneAbschnitt(const std::string &abschnitt);
    void umbenennen(const std::string &alt, const std::string &neu);
    bool hat(const std::string &abschnitt) const;
    struct Eintrag { std::string name, wert; };
    struct Abschnitt { std::string name; std::vector<Eintrag> e; };
    std::vector<Abschnitt> a;
private:
    const Abschnitt *finde(const std::string &n) const;
};
