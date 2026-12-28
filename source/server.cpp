// SPDX-License-Identifier: GPL-3.0-or-later
#include "server.h"
#include <errno.h>
#include <nds.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>
#include <dswifi9.h>
#include <algorithm>
#include <memory>
#include <set>
#include "app.h"
#include "web_bin.h"

static ServerStand st;
static int lauscher = -1;
static volatile int arbeitende;
static volatile bool ende;
// libnds wechselt Threads auch mitten im Ablauf, bei jedem Interrupt. Darum haelt
// ein Arbeiter dieses Tor immer, ausser waehrend er wartet: Karte, Status und
// Sockets benutzt so stets nur einer. Die Arbeiter leben bis zum Ende, statt je
// Verbindung neu zu entstehen; das schont Speicher und Aufraeumer.
static comutex_t tor;
static void warte(bool bild = false)
{
    comutex_release(&tor);
    if (bild) cothread_yield_irq(IRQ_VBLANK);
    else cothread_yield();
    comutex_acquire(&tor);
}
static std::string laufend;              // Ziel des laufenden Hochladens
static volatile bool abloesen;                    // es soll einem neuen Versuch weichen
static int falsch;                       // falsche Codes seit dem letzten Wechsel
static std::set<std::string> teile;      // angefangene Dateien dieser Sitzung
static constexpr int BLOCK = 32 * 1024;
static constexpr int GLEICHZEITIG = 5;

static void neuerCode()
{
    u8 mac[6] = {};
    Wifi_GetData(WIFIGETDATA_MACADDRESS, 6, mac);
    static u32 h = 2166136261u;
    auto misch = [](u32 v) { h = (h ^ v) * 16777619u, h ^= h >> 15; };
    for (u8 m : mac) misch(m);
    misch(time(nullptr));
    misch(bildZaehler);
    misch(REG_VCOUNT);
    for (int i = 0; i < 4; i++) misch(Wifi_GetStats(WSTAT_RXBYTES + i));
    misch(cpuGetTiming());
    char c[8];
    snprintf(c, sizeof(c), "%06u", (unsigned)(h % 1000000));
    st.code = c;
    falsch = 0;
}

// ------------------------------------------------------------- Verbindung
struct Verbindung {
    int s;
    std::string rest; // bereits gelesen, noch nicht verarbeitet

    // Anzahl Bytes, 0 = geschlossen, -1 = Fehler oder zu lange still
    int empfange(void *p, int n, int sekunden, const volatile bool *abbruch = nullptr)
    {
        if (!rest.empty()) {
            n = std::min<int>(n, rest.size());
            memcpy(p, rest.data(), n);
            rest.erase(0, n);
            return n;
        }
        u32 start = bildZaehler;
        while (!ende) {
            int r = recv(s, p, n, 0);
            if (r >= 0) return r;
            if (errno != EWOULDBLOCK && errno != EAGAIN) return -1;
            if (bildZaehler - start > (u32)sekunden * 60 || (abbruch && *abbruch)) return -1;
            warte();
        }
        return -1;
    }
    bool sende(const void *q, int n)
    {
        const char *p = (const char *)q;
        u32 start = bildZaehler;
        while (n > 0 && !ende) {
            int r = send(s, p, n, 0);
            if (r > 0) {
                p += r;
                n -= r;
                start = bildZaehler;
                continue;
            }
            if (r < 0 && errno != EWOULDBLOCK && errno != EAGAIN && errno != ENOMEM) return false;
            if (bildZaehler - start > 20 * 60) return false;
            warte();
        }
        return n == 0;
    }
    bool sende(const std::string &t) { return sende(t.data(), t.size()); }

    void antwort(int status, const std::string &inhalt, const char *art = "application/json; charset=utf-8")
    {
        sende(kopf(status, art, inhalt.size()) + inhalt);
    }
    static std::string kopf(int status, const char *art, int64_t laenge, const std::string &mehr = "")
    {
        const char *wort = status == 200 ? "OK" : status == 400 ? "Bad Request" : status == 401 ? "Unauthorized" : status == 403 ? "Forbidden" :
                           status == 404 ? "Not Found" : status == 409 ? "Conflict" : status == 507 ? "Insufficient Storage" : "Error";
        std::string k = "HTTP/1.1 " + std::to_string(status) + " " + wort + "\r\nContent-Type: " + art + "\r\n";
        if (laenge >= 0) k += "Content-Length: " + std::to_string(laenge) + "\r\n";
        return k + mehr + "Cache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer\r\nConnection: close\r\n\r\n";
    }
    void fehler(int status, const char *grund) { antwort(status, std::string("{\"fehler\":\"") + grund + "\"}"); }
};

static std::string json(const std::string &t)
{
    std::string r = "\"";
    for (char c : t) {
        if (c == '"' || c == '\\') r += '\\', r += c;
        else if ((u8)c < 0x20) r += ' ';
        else r += c;
    }
    return r + "\"";
}
static std::string entschluesseln(const std::string &t) // %C3%A4 -> ä
{
    std::string r;
    auto hex = [](char c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; };
    for (size_t i = 0; i < t.size(); i++) {
        if (t[i] == '%' && i + 2 < t.size() && hex(t[i + 1]) >= 0 && hex(t[i + 2]) >= 0) {
            r += (char)(hex(t[i + 1]) << 4 | hex(t[i + 2]));
            i += 2;
        } else
            r += t[i];
    }
    return r;
}

struct Anfrage {
    std::string art, pfad, frage, kopf;
    std::string wert(const char *name) const
    {
        std::string n = std::string(name) + "=";
        for (size_t p = 0; p < frage.size();) {
            size_t e = std::min(frage.find('&', p), frage.size());
            if (frage.compare(p, n.size(), n) == 0) return entschluesseln(frage.substr(p + n.size(), e - p - n.size()));
            p = e + 1;
        }
        return "";
    }
    std::string zeile(const char *name) const
    {
        std::string n = std::string("\r\n") + name + ":";
        for (size_t p = 0; (p = kopf.find("\r\n", p)) != std::string::npos; p += 2)
            if (strncasecmp(kopf.c_str() + p, n.c_str(), n.size()) == 0) {
                size_t a = p + n.size(), e = kopf.find("\r\n", a);
                while (a < e && kopf[a] == ' ') a++;
                return kopf.substr(a, e - a);
            }
        return "";
    }
};

// Pfad von aussen: muss mit / beginnen und darf die Karte nicht verlassen
static bool pfadPruefen(const std::string &p, std::string &aus)
{
    if (p.empty() || p[0] != '/' || p.size() > 400) return false;
    std::string sauber;
    for (size_t i = 1; i <= p.size();) {
        size_t e = std::min(p.find('/', i), p.size());
        std::string t = p.substr(i, e - i);
        i = e + 1;
        if (t.empty()) continue;
        if (t == "." || t == ".." || t.back() == '.' || t.back() == ' ' || t.size() > 200) return false;
        for (char c : t)
            if ((u8)c < 0x20 || strchr("\\:*?\"<>|", c)) return false;
        sauber += "/" + t;
    }
    aus = "fat:" + (sauber.empty() ? "/" : sauber);
    return true;
}
static std::string teilName(const std::string &ziel) { return ziel + ".teil"; }

static void liste(Verbindung &v, const std::string &ordner)
{
    std::vector<Eintrag> l;
    if (!istOrdner(ordner) || !auflisten(ordner, l, ein.versteckte)) return v.fehler(404, "weg");
    // Stueckweise senden, grosse Ordner brauchen sonst viel Speicher
    if (!v.sende(Verbindung::kopf(200, "application/json; charset=utf-8", -1))) return;
    std::string t = "{\"eintraege\":[";
    bool erster = true;
    for (auto &e : l) {
        std::string p = verbinde(ordner, e.name);
        if (!erster) t += ",";
        erster = false;
        t += "{\"n\":" + json(e.name) + (e.ordner ? ",\"o\":1" : ",\"g\":" + std::to_string(groesse(p))) + (systemDatei(p) ? ",\"s\":1}" : "}");
        if (t.size() > 2048) {
            if (!v.sende(t)) return;
            t.clear();
            warte();
        }
    }
    v.sende(t + "]}");
}

static void herunterladen(Verbindung &v, const std::string &pfad)
{
    int64_t n = groesse(pfad);
    FILE *f = istOrdner(pfad) || n < 0 ? nullptr : fopen(pfad.c_str(), "rb");
    if (!f) return v.fehler(404, "weg");
    setvbuf(f, nullptr, _IONBF, 0);
    std::string name;
    for (char c : dateiname(pfad)) {
        char b[4];
        if (isalnum((u8)c) || c == '.' || c == '-' || c == '_') name += c;
        else snprintf(b, sizeof(b), "%%%02X", (u8)c), name += b;
    }
    bool frei = !st.laeuft; // die Anzeige gehoert der ersten Uebertragung
    if (frei) {
        st.name = dateiname(pfad);
        st.fertig = st.beginnBei = 0;
        st.gesamt = n;
        st.beginn = bildZaehler;
        st.laeuft = true;
        st.hoch = false;
    }
    std::unique_ptr<u32[]> b(new u32[BLOCK / 4]);
    bool ok = v.sende(Verbindung::kopf(200, "application/octet-stream", n, "Content-Disposition: attachment; filename*=UTF-8''" + name + "\r\n"));
    for (int64_t r = n; ok && r > 0;) {
        size_t w = std::min<int64_t>(r, BLOCK);
        ok = fread(b.get(), 1, w, f) == w && v.sende(b.get(), w);
        r -= w;
        if (frei) st.fertig = n - r;
    }
    fclose(f);
    if (frei) st.laeuft = false;
    if (ok) st.gesendet++;
}

// Prueft, ob die Datei angenommen wird, und nennt die Stelle zum Fortsetzen
static void vorbereiten(Verbindung &v, const Anfrage &a, const std::string &ziel)
{
    int64_t n = strtoll(a.wert("groesse").c_str(), nullptr, 10);
    if (systemDatei(ziel)) return v.fehler(403, "system");
    if (istOrdner(ziel) || !istOrdner(ordnerVon(ziel))) return v.fehler(409, "ordner");
    if (n < 0 || n > 0xFFFFFFFFll) return v.fehler(507, "zugross");
    if (gibtEs(ziel) && a.wert("ersetzen") != "1") return v.fehler(409, "da");
    // Verschwindet ein Handy aus dem WLAN, merkt es der DS erst spaet. Versucht es
    // dieselbe Datei erneut, macht die haengende Uebertragung sofort Platz.
    if (st.laeuft && strcasecmp(laufend.c_str(), ziel.c_str()) == 0) {
        abloesen = true;
        for (u32 z = bildZaehler; st.laeuft && bildZaehler - z < 5 * 60 && !ende;) warte();
    }
    if (st.laeuft) return v.fehler(409, "besetzt");
    std::string t = teilName(ziel);
    int64_t ab = teile.count(t) ? std::max<int64_t>(groesse(t), 0) : 0;
    if (ab > n) ab = 0;
    int64_t g, fr;
    if (platz(g, fr) && fr < n - ab + 1024 * 1024) return v.fehler(507, "voll");
    v.antwort(200, "{\"ab\":" + std::to_string(ab) + "}");
}

static void hochladen(Verbindung &v, const Anfrage &a, const std::string &ziel)
{
    int64_t ab = strtoll(a.wert("ab").c_str(), nullptr, 10), n = strtoll(a.zeile("Content-Length").c_str(), nullptr, 10);
    std::string t = teilName(ziel);
    if (a.zeile("Content-Length").empty() || n < 0 || ab < 0) return v.fehler(400, "laenge");
    if (systemDatei(ziel) || istOrdner(ziel) || !istOrdner(ordnerVon(ziel))) return v.fehler(403, "system");
    if (gibtEs(ziel) && a.wert("ersetzen") != "1") return v.fehler(409, "da");
    if (st.laeuft) return v.fehler(409, "besetzt");
    if (ab && (!teile.count(t) || groesse(t) != ab)) return v.fehler(409, "stelle");
    if (!ab && gibtEs(t) && !teile.count(t)) return v.fehler(409, "da"); // fremde Datei gleichen Namens
    FILE *f = fopen(t.c_str(), ab ? "ab" : "wb");
    if (!f) return v.fehler(507, "voll");
    setvbuf(f, nullptr, _IONBF, 0);
    teile.insert(t);
    st.name = dateiname(ziel);
    st.fertig = st.beginnBei = ab;
    st.gesamt = ab + n;
    st.beginn = bildZaehler;
    st.laeuft = st.hoch = true;
    laufend = ziel;
    abloesen = false;

    std::unique_ptr<u32[]> b(new u32[BLOCK / 4]);
    char *p = (char *)b.get();
    int im = 0;
    int64_t rest = n;
    bool netz = true, karte = true;
    while (rest > 0) {
        int r = v.empfange(p + im, std::min<int64_t>(rest, BLOCK - im), 20, &abloesen);
        if (r <= 0) {
            netz = false;
            break;
        }
        im += r;
        rest -= r;
        st.fertig += r;
        if (im == BLOCK) {
            karte = fwrite(p, 1, im, f) == (size_t)im;
            im = 0;
            if (!karte) break;
        }
    }
    if (karte && im) karte = fwrite(p, 1, im, f) == (size_t)im; // auch bei Abbruch, zum Fortsetzen
    karte = fclose(f) == 0 && karte;
    st.laeuft = false;
    laufend.clear();
    if (!karte) {
        loesche(t);
        teile.erase(t);
        return v.fehler(507, "voll");
    }
    if (!netz) return; // der Browser setzt spaeter fort
    if (groesse(t) != ab + n) return v.fehler(500, "karte");
    if (gibtEs(ziel) && !inPapierkorb(ziel)) return v.fehler(500, "karte"); // ersetzt wird umkehrbar
    if (verschiebe(t, ziel) != OK) return v.fehler(500, "karte");
    teile.erase(t);
    st.empfangen++;
    st.geaendert = true;
    v.antwort(200, "{}");
}

static void bearbeite(Verbindung &v)
{
    // Kopf bis zur Leerzeile lesen
    std::string roh;
    size_t kopfEnde;
    char b[512];
    while ((kopfEnde = roh.find("\r\n\r\n")) == std::string::npos) {
        int r = v.empfange(b, sizeof(b), 15);
        if (r <= 0 || roh.size() > 8192) return;
        roh.append(b, r);
    }
    v.rest = roh.substr(kopfEnde + 4);
    Anfrage a;
    a.kopf = roh.substr(0, kopfEnde + 2);
    size_t l1 = roh.find(' '), l2 = l1 == std::string::npos ? l1 : roh.find(' ', l1 + 1);
    if (l2 == std::string::npos) return v.fehler(400, "anfrage");
    a.art = roh.substr(0, l1);
    a.pfad = roh.substr(l1 + 1, l2 - l1 - 1);
    size_t fz = a.pfad.find('?');
    if (fz != std::string::npos) a.frage = a.pfad.substr(fz + 1), a.pfad.resize(fz);

    if (a.pfad == "/" && a.art == "GET") {
        static const char *KUERZEL[SPRACHEN] = {"de", "en", "fr", "es", "it"};
        std::string mehr = std::string("Content-Language: ") + KUERZEL[ein.sprache] +
                           "\r\nX-Frame-Options: DENY\r\nContent-Security-Policy: default-src 'self' 'unsafe-inline'; img-src data:; frame-ancestors 'none'\r\n";
        if (v.sende(Verbindung::kopf(200, "text/html; charset=utf-8", web_bin_size, mehr))) v.sende(web_bin, web_bin_size);
        return;
    }
    if (a.pfad.compare(0, 5, "/api/") != 0) return v.fehler(404, "weg");

    // Der Code steht in einem eigenen Kopffeld, das fremde Webseiten nicht setzen
    // koennen; nur beim Herunterladen in der Adresse.
    std::string was = a.pfad.substr(5), code = a.zeile("X-Code");
    if (code.empty() && was == "datei" && a.art == "GET") code = a.wert("code");
    if (code != st.code) {
        if (!code.empty() && ++falsch >= 10) neuerCode(); // Durchprobieren lohnt nicht
        for (u32 z = bildZaehler; bildZaehler - z < 30 && !ende;) warte(true);
        return v.fehler(401, "code");
    }

    if (was == "info") {
        int64_t g = 0, fr = 0;
        if (!st.laeuft) platz(g, fr); // waehrend des Schreibens nur den Stand melden
        return v.antwort(200, "{\"frei\":" + std::to_string(fr) + ",\"gesamt\":" + std::to_string(g) + ",\"fertig\":" + std::to_string(st.laeuft && st.hoch ? st.fertig : -1) + ",\"version\":\"" VERSION "\"}");
    }
    std::string p;
    if (!pfadPruefen(a.wert("pfad"), p)) return v.fehler(400, "name");
    if (a.art == "GET" && was == "liste") return liste(v, p);
    if (a.art == "GET" && was == "datei") return herunterladen(v, p);
    if (a.art == "PUT" && was == "datei") return p == "fat:/" ? v.fehler(400, "name") : hochladen(v, a, p);
    if (a.art != "POST" || p == "fat:/") return v.fehler(404, "weg");
    if (was == "beginn") return vorbereiten(v, a, p);
    if (was == "ordner") {
        if (gibtEs(p)) return v.fehler(409, "da");
        return ordnerAnlegen(p) ? v.antwort(200, "{}") : v.fehler(500, "karte");
    }
    if (was == "weg" || was == "name") {
        if (!gibtEs(p)) return v.fehler(404, "weg");
        if (systemDatei(p)) return v.fehler(403, "system");
        if (st.laeuft) return v.fehler(409, "besetzt");
        if (was == "weg") {
            if (!inPapierkorb(p)) return v.fehler(500, "karte");
        } else {
            std::string n;
            if (!pfadPruefen(a.wert("neu"), n) || ordnerVon(n) != ordnerVon(p)) return v.fehler(400, "name");
            if (gibtEs(n) && strcasecmp(n.c_str(), p.c_str()) != 0) return v.fehler(409, "da");
            if (!spielUmbenennen(p, n)) return v.fehler(500, "karte");
        }
        st.geaendert = true;
        return v.antwort(200, "{}");
    }
    v.fehler(404, "weg");
}

static int arbeiter(void *)
{
    comutex_acquire(&tor);
    while (!ende) {
        int s = accept(lauscher, nullptr, nullptr);
        if (s < 0) {
            warte(true);
            continue;
        }
        int an = 1;
        ioctl(s, FIONBIO, &an);
        setsockopt(s, IPPROTO_TCP, TCP_NODELAY, &an, sizeof(an));
        Verbindung v{s, ""};
        bearbeite(v);
        // Erst die eigene Seite schliessen und kurz warten, sonst kann die Antwort verloren gehen
        shutdown(s, SHUT_WR);
        char b[256];
        for (u32 z = bildZaehler; bildZaehler - z < 60 && !ende;) {
            int r = recv(s, b, sizeof(b), 0);
            if (r == 0 || (r < 0 && errno != EWOULDBLOCK && errno != EAGAIN)) break;
            warte();
        }
        closesocket(s);
    }
    arbeitende = arbeitende - 1;
    comutex_release(&tor);
    return 0;
}

bool serverStart()
{
    st = ServerStand();
    ende = false;
    abloesen = false;
    neuerCode();
    comutex_init(&tor);
    lauscher = socket(AF_INET, SOCK_STREAM, 0);
    if (lauscher < 0) return false;
    int an = 1;
    ioctl(lauscher, FIONBIO, &an);
    setsockopt(lauscher, SOL_SOCKET, SO_REUSEADDR, &an, sizeof(an));
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons(80);
    arbeitende = 0;
    if (bind(lauscher, (sockaddr *)&a, sizeof(a)) == 0 && listen(lauscher, 5) == 0) {
        comutex_acquire(&tor);
        while (arbeitende < GLEICHZEITIG && cothread_create(arbeiter, nullptr, 16 * 1024, COTHREAD_DETACHED) != -1) arbeitende = arbeitende + 1;
        comutex_release(&tor);
    }
    if (arbeitende) return true;
    closesocket(lauscher);
    lauscher = -1;
    return false;
}

void serverStopp()
{
    ende = true;
    while (arbeitende > 0) cothread_yield_irq(IRQ_VBLANK);
    closesocket(lauscher);
    lauscher = -1;
    for (auto &t : teile) loesche(t); // Unvollstaendiges nicht liegen lassen
    teile.clear();
}

ServerStand serverStandLesen()
{
    comutex_acquire(&tor);
    ServerStand k = st;
    comutex_release(&tor);
    return k;
}
