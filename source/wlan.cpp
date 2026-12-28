// SPDX-License-Identifier: GPL-3.0-or-later
// Netz waehlen, verbinden und die Uebertragung anzeigen.
#include <nds.h>
#include <dswifi9.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include "app.h"
#include "qr.h"
#include "server.h"

static const char *NETZE = "fat:/_klappora/wlan.ini";
struct Netz {
    Wifi_AccessPoint ap;
    std::string name;
    int art; // 0 offen, 1 WEP, 2 WPA
    bool wfc;
};

static void netzeLesen(std::vector<Netz> &l, const Ini &ini)
{
    // Bekannte Eintraege behalten ihren Platz, damit die Liste unter dem Stift nicht springt
    for (int i = 0, n = Wifi_GetNumAP(); i < n; i++) {
        Netz x;
        if (Wifi_GetAPData(i, &x.ap) != WIFI_RETURN_OK || !x.ap.ssid[0]) continue;
        x.name.assign(x.ap.ssid, strnlen(x.ap.ssid, 32));
        x.art = x.ap.security_type == AP_SECURITY_OPEN ? 0 : x.ap.security_type == AP_SECURITY_WEP ? 1 : 2;
        x.wfc = x.ap.flags & WFLAG_APDATA_CONFIG_IN_WFC;
        auto da = std::find_if(l.begin(), l.end(), [&](const Netz &y) { return y.name == x.name && y.art == x.art; });
        if (da == l.end()) {
            // Nutzbare Netze stehen vor den gesperrten
            auto vor = x.art < 2 ? std::find_if(l.begin(), l.end(), [](const Netz &y) { return y.art == 2; }) : l.end();
            l.insert(vor, x);
        } else if (x.ap.rssi >= da->ap.rssi || !memcmp(x.ap.bssid, da->ap.bssid, 6))
            *da = x;
    }
}

static bool wepWandeln(const std::string &t, std::string &aus)
{
    aus = t;
    if (t.size() == 5 || t.size() == 13) return true;
    if ((t.size() != 10 && t.size() != 26) || t.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) return false;
    aus.clear();
    for (size_t i = 0; i < t.size(); i += 2) aus += (char)strtol(t.substr(i, 2).c_str(), nullptr, 16);
    return true;
}

static void grund(const char *titel)
{
    hintergrund(unten);
    symbol(unten, 10, 8, SYM_WELT, th.akzent);
    text(unten, 34, 6, TITEL, titel, th.text, 212);
}

static bool verbinden(const Netz &n, Ini &ini)
{
    std::string roh, schl;
    bool gefragt = false;
    if (n.art == 1 && !n.wfc) {
        roh = ini.lies(n.name, "schluessel");
        if (roh.empty()) {
            gefragt = true;
            if (!tastatur(f(T_W_SCHLUESSEL, n.name), roh, 26)) return false;
        }
        if (!wepWandeln(roh, schl)) {
            meldung(tx(T_W_NETZ), tx(T_W_SCHL_FALSCH));
            return false;
        }
    }
    Wifi_AccessPoint ap = n.ap;
    Wifi_SetIP(0, 0, 0, 0, 0); // Adresse vom Router beziehen
    int r = n.wfc ? Wifi_ConnectWfcAP(&ap) : n.art ? Wifi_ConnectSecureAP(&ap, schl.data(), schl.size()) : Wifi_ConnectOpenAP(&ap);
    bool ok = false;
    for (u32 start = bildZaehler; r == 0 && bildZaehler - start < 30 * 60;) {
        if ((bildZaehler - start) % 6 == 0) {
            grund(tx(T_E_WLAN));
            absatz(unten, 20, 62, NORMAL, f(T_W_VERBINDET, n.name).c_str(), th.text, 216, 3, MITTE);
            for (int i = 0; i < 3; i++) rundeck(unten, 110 + i * 14, 112, 8, 8, 4, (int)(bildZaehler / 20 % 3) == i ? th.akzent : th.linie);
            fusszeile(unten, {{"B", T_ABBRECHEN}});
            takt(true, false);
        } else
            takt(false, false);
        int s = Wifi_AssocStatus();
        if (s == ASSOCSTATUS_ASSOCIATED) {
            ok = true;
            break;
        }
        if (s == ASSOCSTATUS_CANNOTCONNECT) break;
        if (ein_.neu & KEY_B || ein_.tipp) {
            Wifi_DisconnectAP();
            return false;
        }
    }
    if (ok) {
        if (gefragt) {
            ini.setze(n.name, "schluessel", roh);
            ini.speichern(NETZE);
        }
        return true;
    }
    Wifi_DisconnectAP();
    if (!roh.empty() && !gefragt) { // gespeicherter Schluessel passt wohl nicht mehr
        ini.entferneAbschnitt(n.name);
        ini.speichern(NETZE);
    }
    klang(K_FEHLER);
    grund(tx(T_E_WLAN));
    meldung(tx(T_FEHLER), tx(T_W_KLAPPT_NICHT));
    return false;
}

static std::string dauer(int s)
{
    char b[24];
    if (s < 60) snprintf(b, sizeof(b), "%d s", s);
    else snprintf(b, sizeof(b), "%d:%02d min", s / 60, s % 60);
    return b;
}

static void obenVerbunden(const std::string &ip, const std::string &code)
{
    obenGrund();
    u8 q[QR_N][QR_N];
    constexpr int G = 4, X = 12, Y = 40;
    rundeck(oben, X, Y, QR_N * G + 24, QR_N * G + 24, 8, rgb5(255, 255, 255));
    if (qrErzeugen("http://" + ip + "/#" + code, q))
        for (int y = 0; y < QR_N; y++)
            for (int x = 0; x < QR_N; x++)
                if (q[y][x]) rechteck(oben, X + 12 + x * G, Y + 12 + y * G, G, G, 0x8000);
    int y = 40;
    y += absatz(oben, 146, y, NORMAL, tx(T_W_SCANNEN), th.text, 104, 4) + 6;
    y += absatz(oben, 146, y, KLEIN, tx(T_W_ODER), th.matt, 104, 2) + 2;
    text(oben, 146, y, KLEIN, "http://", th.matt, 104);
    text(oben, 146, y + 13, NORMAL, ip.c_str(), th.akzent, 106);
    text(oben, 146, y + 34, KLEIN, tx(T_W_CODE), th.matt, 104);
    text(oben, 146, y + 46, TITEL, (code.substr(0, 3) + " " + code.substr(3)).c_str(), th.text, 104);
}

static bool uebertragung() // ob sich auf der Karte etwas geaendert hat
{
    in_addr adresse, rest; // die Bibliothek verlangt gueltige Zeiger
    adresse = Wifi_GetIPInfo(&rest, &rest, &rest, &rest);
    std::string ip = inet_ntoa(adresse), code;
    if (!serverStart()) {
        meldung(tx(T_FEHLER), tx(T_W_KEIN_WLAN));
        return false;
    }
    u32 letztes = 0;
    int fertig = -1, gesendet = -1;
    bool lief = false, weg = false;
    while (true) {
        ServerStand s = serverStandLesen();
        bool obenDran = code != s.code || minuteNeu;
        if (obenDran) {
            code = s.code;
            obenVerbunden(ip, code);
        }
        // Waehrend einer Uebertragung nur viermal je Sekunde zeichnen
        bool neu = obenDran || fertig != s.empfangen || gesendet != s.gesendet || lief != s.laeuft || (s.laeuft && bildZaehler - letztes >= 15);
        if (neu) {
            letztes = bildZaehler;
            fertig = s.empfangen;
            gesendet = s.gesendet;
            lief = s.laeuft;
            grund(tx(T_E_WLAN));
            karteZeichnen(unten, 10, 34, 236, 92, false);
            if (s.laeuft) {
                text(unten, 22, 42, KLEIN, tx(s.hoch ? T_W_EMPFAENGT : T_W_SENDET), th.matt, 210);
                text(unten, 22, 56, NORMAL, s.name.c_str(), th.text, 212);
                rundeck(unten, 22, 80, 212, 8, 4, th.linie);
                if (s.gesamt > 0) rundeck(unten, 22, 80, std::max<int>(8, 212 * s.fertig / s.gesamt), 8, 4, th.akzent);
                int64_t je = (s.fertig - s.beginnBei) * 60 / std::max<u32>(1, bildZaehler - s.beginn); // Byte je Sekunde
                text(unten, 22, 94, KLEIN, (groesseText(s.fertig) + " / " + groesseText(s.gesamt)).c_str(), th.matt, 130);
                if (bildZaehler - s.beginn > 60 && je > 0) {
                    text(unten, 234, 94, KLEIN, (groesseText(je) + "/s").c_str(), th.matt, 90, RECHTS);
                    text(unten, 234, 108, KLEIN, f(T_W_NOCH, dauer((s.gesamt - s.fertig) / je)).c_str(), th.matt, 120, RECHTS);
                }
            } else {
                symbol(unten, 120, 48, s.empfangen ? SYM_HAKEN : SYM_WELT, s.empfangen ? th.gut : th.akzent);
                text(unten, 128, 70, NORMAL, tx(T_W_BEREIT), th.text, 220, MITTE);
                if (s.empfangen) text(unten, 128, 92, KLEIN, f(T_W_FERTIG, s.empfangen).c_str(), th.matt, 220, MITTE);
                if (!s.name.empty()) text(unten, 128, 107, KLEIN, s.name.c_str(), th.matt, 220, MITTE);
            }
            knopf(unten, 68, 138, 120, 28, tx(T_W_ENDE), true);
        }
        takt(neu, obenDran);
        if (Wifi_AssocStatus() != ASSOCSTATUS_ASSOCIATED) {
            weg = true;
            break;
        }
        if (ein_.neu & (KEY_B | KEY_A) || getippt(68, 138, 120, 28)) {
            if (!serverStandLesen().laeuft || frage(tx(T_E_WLAN), tx(T_W_ENDE_FRAGE), T_W_ENDE, T_ABBRECHEN, true)) break;
            fertig = -1;
        }
    }
    klang(K_ZURUECK);
    serverStopp();
    if (weg) meldung(tx(T_E_WLAN), tx(T_W_GETRENNT));
    return serverStandLesen().geaendert;
}

static void funk(bool an) // siehe arm7/main.c
{
    fifoSendValue32(FIFO_USER_01, 0x46554E00 | an);
    for (int i = 0; i < 120 && !fifoCheckValue32(FIFO_USER_01); i++) cothread_yield_irq(IRQ_VBLANK);
    fifoGetValue32(FIFO_USER_01);
}

void wlanSeite()
{
    ausschnittVoll();
    grund(tx(T_E_WLAN));
    obenHilfe(SYM_WELT, tx(T_E_WLAN), tx(T_W_TIPP));
    takt(true, true);
    // DSWiFi laesst sich mit lwIP nicht wieder entladen (Wifi_Deinit bricht ab).
    // Darum bleibt es geladen, und nur der Funkchip geht aus und wieder an.
    static bool gestartet;
    if (gestartet) funk(true);
    else gestartet = Wifi_InitDefault(INIT_ONLY | WIFI_DS_MODE_ONLY | WIFI_ENABLE_LED);
    if (!gestartet) {
        meldung(tx(T_FEHLER), tx(T_W_KEIN_WLAN));
        return;
    }
    Wifi_ScanMode();
    Ini ini;
    ini.laden(NETZE);
    std::vector<Netz> l;
    Liste li;
    li.y0 = 32;
    li.hoehe = 136;
    li.zeile = 34;
    bool neu = true;
    bool geaendert = false;
    while (true) {
        if (neu) {
            grund(tx(T_W_NETZ));
            if (l.empty()) text(unten, 128, 88, NORMAL, tx(T_W_SUCHT), th.matt, 240, MITTE);
            ausschnittSetzen(0, li.y0, BB, li.hoehe);
            for (int i = li.erste(); i < li.n && li.yVon(i) < li.y0 + li.hoehe; i++) {
                const Netz &x = l[i];
                int y = li.yVon(i);
                karteZeichnen(unten, 8, y + 1, 238, 32, i == li.wahl);
                symbol(unten, 16, y + 8, x.art == 0 ? SYM_WELT : SYM_SCHLOSS, x.art == 2 ? th.matt : th.akzent);
                text(unten, 42, y + 2, NORMAL, x.name.c_str(), x.art == 2 ? th.matt : th.text, 166);
                std::string u = x.art == 0 ? tx(T_W_OFFEN) : x.art == 1 ? "WEP" : tx(T_W_GEHT_NICHT);
                if (x.art < 2 && (x.wfc || !ini.lies(x.name, "schluessel").empty())) u += std::string(" · ") + tx(T_W_BEKANNT);
                text(unten, 42, y + 18, KLEIN, u.c_str(), th.matt, 166);
                for (int b = 0; b < 4; b++) // Empfang; der DS meldet etwa 0 bis 255
                    rundeck(unten, 216 + b * 6, y + 20 - b * 3, 4, 5 + b * 3, 1, x.ap.rssi > b * 25 ? th.text : th.linie);
            }
            ausschnittVoll();
            li.leiste(unten);
            fusszeile(unten, {{"A", T_WAEHLEN}, {"B", T_ZURUECK}});
        }
        takt(neu, obenNeu);
        bool auf;
        neu = li.eingabe(auf);
        if (ein_.neu & KEY_B || getippt(130, 170, 126, 22)) break;
        if (auf) {
            const Netz n = l[li.wahl];
            if (n.art == 2) meldung(n.name, tx(T_W_WPA));
            else if (verbinden(n, ini)) {
                if (uebertragung()) geaendert = true;
                Wifi_DisconnectAP();
                obenHilfe(SYM_WELT, tx(T_E_WLAN), tx(T_W_TIPP));
                if (geaendert) break; // meist ist man dann fertig
                takt(false, true);
            }
            Wifi_ScanMode();
            neu = true;
        }
        if (bildZaehler % 30 == 0) {
            std::string merke = l.empty() ? "" : l[li.wahl].name;
            size_t alt = l.size();
            netzeLesen(l, ini);
            if (l.size() != alt) {
                for (size_t i = 0; i < l.size(); i++)
                    if (alt && l[i].name == merke) li.wahl = i;
                li.setze(l.size());
            }
            neu = true;
        }
    }
    klang(K_ZURUECK);
    Wifi_DisableWifi();
    for (int i = 0; i < 10; i++) cothread_yield_irq(IRQ_VBLANK); // bis der ARM7 so weit ist
    funk(false);
    ein_.neu = 0;
    ein_.tipp = false;
    obenNeu = true;
    if (geaendert) bibliothekLaden(false);
}
