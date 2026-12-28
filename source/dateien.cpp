// SPDX-License-Identifier: GPL-3.0-or-later
#include "dateien.h"
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#include <algorithm>
#include <memory>

string dateiname(const string &p)
{
    size_t s = p.rfind('/');
    return s == string::npos ? p : p.substr(s + 1);
}
string ordnerVon(const string &p)
{
    size_t s = p.rfind('/');
    if (s == string::npos) return p;
    return s > 0 && p[s - 1] == ':' ? p.substr(0, s + 1) : p.substr(0, s);
}
string verbinde(const string &o, const string &n) { return !o.empty() && o.back() == '/' ? o + n : o + "/" + n; }
string endung(const string &p)
{
    string n = dateiname(p);
    size_t s = n.rfind('.');
    if (s == string::npos) return "";
    n = n.substr(s + 1);
    for (char &c : n) if (c >= 'A' && c <= 'Z') c += 32;
    return n;
}
string ohneEndung(const string &p)
{
    size_t s = p.rfind('.'), t = p.rfind('/');
    return s == string::npos || (t != string::npos && s < t) ? p : p.substr(0, s);
}

int vergleicheNamen(const string &a, const string &b)
{
    size_t i = 0, j = 0;
    auto ziffer = [](char c) { return c >= '0' && c <= '9'; };
    auto klein = [](unsigned char c) -> int { return c >= 'A' && c <= 'Z' ? c + 32 : c; };
    while (i < a.size() && j < b.size()) {
        if (ziffer(a[i]) && ziffer(b[j])) {
            while (i < a.size() && a[i] == '0') i++;
            while (j < b.size() && b[j] == '0') j++;
            size_t x = i, y = j;
            while (x < a.size() && ziffer(a[x])) x++;
            while (y < b.size() && ziffer(b[y])) y++;
            if (x - i != y - j) return x - i < y - j ? -1 : 1;
            int d = a.compare(i, x - i, b, j, y - j);
            if (d) return d;
            i = x;
            j = y;
            continue;
        }
        int d = klein(a[i]) - klein(b[j]);
        if (d) return d;
        i++;
        j++;
    }
    return (int)(a.size() - i) - (int)(b.size() - j);
}

bool istUnterhalb(const string &p, const string &o)
{
    if (strcasecmp(p.c_str(), o.c_str()) == 0) return true;
    string v = o.back() == '/' ? o : o + "/";
    return p.size() > v.size() && strncasecmp(p.c_str(), v.c_str(), v.size()) == 0;
}

bool gibtEs(const string &p) { return access(p.c_str(), F_OK) == 0; }
bool istOrdner(const string &p)
{
    if (!p.empty() && p.back() == '/') return true;
    struct stat s;
    return stat(p.c_str(), &s) == 0 && S_ISDIR(s.st_mode);
}
int64_t groesse(const string &p)
{
    struct stat s;
    return stat(p.c_str(), &s) == 0 ? (int64_t)s.st_size : -1;
}
char dezimalzeichen = ',';
string groesseText(int64_t n)
{
    char t[24];
    if (n < 1024) snprintf(t, sizeof(t), "%d B", (int)n);
    else if (n < 1024 * 1024) snprintf(t, sizeof(t), "%d KB", (int)((n + 512) / 1024));
    else if (n < 1024LL * 1024 * 1024) { int z = n * 10 / (1024 * 1024); snprintf(t, sizeof(t), "%d%c%d MB", z / 10, dezimalzeichen, z % 10); }
    else { int z = n * 10 / (1024LL * 1024 * 1024); snprintf(t, sizeof(t), "%d%c%d GB", z / 10, dezimalzeichen, z % 10); }
    return t;
}
bool ordnerAnlegen(const string &p)
{
    if (istOrdner(p)) return true;
    string o = ordnerVon(p);
    if (o != p && o.size() < p.size() && !istOrdner(o) && !ordnerAnlegen(o)) return false;
    return mkdir(p.c_str(), 0777) == 0;
}

bool auflisten(const string &o, vector<Eintrag> &aus, bool versteckte)
{
    aus.clear();
    DIR *d = opendir(o.c_str());
    if (!d) return false;
    while (dirent *e = readdir(d)) {
        string n = e->d_name;
        if (n == "." || n == "..") continue;
        if (!versteckte && (n[0] == '.' || n == "System Volume Information")) continue;
        aus.push_back({n, e->d_type == DT_DIR});
    }
    closedir(d);
    std::sort(aus.begin(), aus.end(), [](const Eintrag &a, const Eintrag &b) {
        return a.ordner != b.ordner ? a.ordner : vergleicheNamen(a.name, b.name) < 0;
    });
    return true;
}

int64_t gesamtGroesse(const string &p)
{
    if (!istOrdner(p)) return std::max<int64_t>(groesse(p), 0);
    int64_t n = 0;
    vector<Eintrag> l;
    auflisten(p, l, true);
    for (auto &e : l) n += gesamtGroesse(verbinde(p, e.name));
    return n;
}

static constexpr size_t BLOCK = 32 * 1024;

static Ergebnis kopiereDatei(const string &von, const string &nach, int64_t &fertig, int64_t gesamt, const Fortschritt &f)
{
    FILE *q = fopen(von.c_str(), "rb");
    if (!q) return FEHLER;
    FILE *z = fopen(nach.c_str(), "wb");
    if (!z) {
        fclose(q);
        return FEHLER;
    }
    setvbuf(q, nullptr, _IONBF, 0);
    setvbuf(z, nullptr, _IONBF, 0);
    std::unique_ptr<uint32_t[]> puffer(new uint32_t[BLOCK / 4]);
    Ergebnis r = OK;
    while (true) {
        size_t n = fread(puffer.get(), 1, BLOCK, q);
        if (n == 0) {
            if (ferror(q)) r = FEHLER;
            break;
        }
        if (fwrite(puffer.get(), 1, n, z) != n) {
            r = KEIN_PLATZ;
            break;
        }
        fertig += n;
        if (f && !f(fertig, gesamt)) {
            r = ABGEBROCHEN;
            break;
        }
    }
    fclose(q);
    if (fclose(z) != 0 && r == OK) r = KEIN_PLATZ;
    if (r == OK && groesse(nach) != groesse(von)) r = FEHLER;
    if (r != OK) remove(nach.c_str()); // nichts Halbfertiges liegen lassen
    return r;
}

static Ergebnis kopiereBaum(const string &von, const string &nach, int64_t &fertig, int64_t gesamt, const Fortschritt &f)
{
    if (!istOrdner(von)) return kopiereDatei(von, nach, fertig, gesamt, f);
    if (!ordnerAnlegen(nach)) return FEHLER;
    vector<Eintrag> l;
    if (!auflisten(von, l, true)) return FEHLER;
    for (auto &e : l) {
        Ergebnis r = kopiereBaum(verbinde(von, e.name), verbinde(nach, e.name), fertig, gesamt, f);
        if (r != OK) return r;
    }
    return OK;
}

Ergebnis kopiere(const string &von, const string &nach, const Fortschritt &f)
{
    if (istUnterhalb(nach, von)) return IN_SICH_SELBST; // auch: Datei auf sich selbst
    int64_t fertig = 0;
    return kopiereBaum(von, nach, fertig, gesamtGroesse(von), f);
}

bool loesche(const string &p)
{
    if (istOrdner(p)) {
        vector<Eintrag> l;
        if (!auflisten(p, l, true)) return false;
        for (auto &e : l)
            if (!loesche(verbinde(p, e.name))) return false;
        return rmdir(p.c_str()) == 0;
    }
    return remove(p.c_str()) == 0;
}

Ergebnis verschiebe(const string &von, const string &nach)
{
    if (istUnterhalb(nach, von) && nach.size() != von.size()) return IN_SICH_SELBST;
    return rename(von.c_str(), nach.c_str()) == 0 ? OK : FEHLER;
}

bool gleicherInhalt(const string &a, const string &b)
{
    if (groesse(a) != groesse(b)) return false;
    FILE *x = fopen(a.c_str(), "rb"), *y = fopen(b.c_str(), "rb");
    bool gleich = x && y;
    std::unique_ptr<uint32_t[]> p(new uint32_t[BLOCK / 4]);
    char *u = (char *)p.get(), *v = u + BLOCK / 2;
    while (gleich) {
        size_t n = fread(u, 1, BLOCK / 2, x), m = fread(v, 1, BLOCK / 2, y);
        gleich = n == m && memcmp(u, v, n) == 0;
        if (n == 0) break;
    }
    if (x) fclose(x);
    if (y) fclose(y);
    return gleich;
}

string freierName(const string &p)
{
    if (!gibtEs(p)) return p;
    string e = istOrdner(p) ? "" : endung(p), s = e.empty() ? p : ohneEndung(p);
    if (!e.empty()) e = p.substr(s.size());
    for (int i = 2;; i++) {
        string n = s + " (" + std::to_string(i) + ")" + e;
        if (!gibtEs(n)) return n;
    }
}

bool platz(int64_t &gesamt, int64_t &frei)
{
    struct statvfs s;
    if (statvfs("fat:/", &s) != 0) return false;
    gesamt = (int64_t)s.f_blocks * s.f_frsize;
    frei = (int64_t)s.f_bfree * s.f_frsize;
    return true;
}

bool lies(const string &p, string &aus, size_t max)
{
    FILE *f = fopen(p.c_str(), "rb");
    if (!f) return false;
    int64_t n = std::min<int64_t>(groesse(p), max);
    aus.resize(n);
    aus.resize(fread(aus.data(), 1, n, f));
    fclose(f);
    return true;
}
