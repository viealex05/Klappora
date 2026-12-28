// SPDX-License-Identifier: GPL-3.0-or-later
#include "ini.h"
#include <stdio.h>
#include <stdlib.h>
#include <algorithm>

static std::string kurz(const std::string &s)
{
    size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

bool Ini::laden(const std::string &datei)
{
    a.clear();
    FILE *f = fopen(datei.c_str(), "rb");
    if (!f) // Stromausfall zwischen Loeschen und Umbenennen
        f = fopen((datei + ".neu").c_str(), "rb");
    if (!f)
        return false;
    std::string alles;
    char puffer[2048];
    size_t n;
    while ((n = fread(puffer, 1, sizeof(puffer), f)) > 0)
        alles.append(puffer, n);
    fclose(f);
    size_t p = alles.compare(0, 3, "\xEF\xBB\xBF") ? 0 : 3;
    while (p < alles.size()) {
        size_t e = alles.find('\n', p);
        if (e == std::string::npos) e = alles.size();
        std::string z = kurz(alles.substr(p, e - p));
        p = e + 1;
        if (z.empty() || z[0] == ';' || z[0] == '#')
            continue;
        if (z[0] == '[') {
            size_t k = z.rfind(']'); // Dateinamen duerfen selbst ] enthalten
            a.push_back({z.substr(1, (k == std::string::npos ? z.size() : k) - 1), {}});
            continue;
        }
        size_t g = z.find('=');
        if (g == std::string::npos)
            continue;
        if (a.empty())
            a.push_back({"", {}});
        a.back().e.push_back({kurz(z.substr(0, g)), kurz(z.substr(g + 1))});
    }
    return true;
}

bool Ini::speichern(const std::string &datei) const
{
    std::string neu = datei + ".neu";
    FILE *f = fopen(neu.c_str(), "wb");
    if (!f)
        return false;
    std::string s;
    for (auto &x : a) {
        if (!x.name.empty())
            s += "[" + x.name + "]\n";
        for (auto &e : x.e)
            s += e.name + " = " + e.wert + "\n";
        s += "\n";
    }
    bool ok = fwrite(s.data(), 1, s.size(), f) == s.size();
    ok = fclose(f) == 0 && ok;
    if (!ok) {
        remove(neu.c_str());
        return false;
    }
    remove(datei.c_str());
    return rename(neu.c_str(), datei.c_str()) == 0;
}

const Ini::Abschnitt *Ini::finde(const std::string &n) const
{
    for (auto &x : a)
        if (x.name == n)
            return &x;
    return nullptr;
}
bool Ini::hat(const std::string &n) const { return finde(n); }

std::string Ini::lies(const std::string &ab, const std::string &n, const std::string &sonst) const
{
    if (auto *x = finde(ab))
        for (auto &e : x->e)
            if (e.name == n)
                return e.wert;
    return sonst;
}
int Ini::zahl(const std::string &ab, const std::string &n, int sonst) const
{
    std::string s = lies(ab, n);
    return s.empty() ? sonst : (int)strtol(s.c_str(), nullptr, 10);
}
void Ini::setze(const std::string &ab, const std::string &n, const std::string &w)
{
    auto *x = const_cast<Abschnitt *>(finde(ab));
    if (!x) {
        a.push_back({ab, {}});
        x = &a.back();
    }
    for (auto &e : x->e)
        if (e.name == n) {
            e.wert = w;
            return;
        }
    x->e.push_back({n, w});
}
void Ini::entferne(const std::string &ab, const std::string &n)
{
    if (auto *x = const_cast<Abschnitt *>(finde(ab)))
        x->e.erase(std::remove_if(x->e.begin(), x->e.end(), [&](const Eintrag &e) { return e.name == n; }), x->e.end());
}
void Ini::entferneAbschnitt(const std::string &n)
{
    a.erase(std::remove_if(a.begin(), a.end(), [&](const Abschnitt &x) { return x.name == n; }), a.end());
}
void Ini::umbenennen(const std::string &alt, const std::string &neu)
{
    if (alt == neu || !finde(alt))
        return;
    entferneAbschnitt(neu);
    const_cast<Abschnitt *>(finde(alt))->name = neu;
}
