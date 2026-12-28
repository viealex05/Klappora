// SPDX-License-Identifier: GPL-3.0-or-later
#include "start.h"
#include <nds.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <algorithm>
#include <memory>
#include "cheats.h"
#include "dateien.h"
#include "einstellungen.h"
#include "gfx.h"
#include "programmstart.h"
#include "spiele.h"

static std::string erster(std::initializer_list<const char *> l)
{
    for (const char *p : l)
        if (gibtEs(p)) return p;
    return "";
}
std::string bootstrapPfad()
{
    return erster({"fat:/_nds/nds-bootstrap-release.nds", "fat:/_nds/nds-bootstrap-nightly.nds", "fat:/_nds/nds-bootstrap.nds"});
}
std::string eosPfad() { return erster({"fat:/_klappora/eos/SCFW.SC"}); }
std::string gbaPfad()
{
    return erster({"fat:/_nds/GBARunner2_arm7dldi_ds.nds", "fat:/_nds/GBARunner2_arm9dldi_ds.nds",
                   "fat:/_nds/GBARunner2.nds", "fat:/_nds/GBARunner3.nds"});
}

Motor motorFuer(const std::string &rom)
{
    int m = spielDaten.zahl(spielSchluessel(rom), "motor", 0);
    if (m == MOTOR_AUTO) m = ein.motor;
    bool b = !bootstrapPfad().empty(), e = !eosPfad().empty();
    if (m == MOTOR_BOOTSTRAP && b) return MOTOR_BOOTSTRAP;
    if (m == MOTOR_EOS && e) return MOTOR_EOS;
    return b ? MOTOR_BOOTSTRAP : e ? MOTOR_EOS : MOTOR_AUTO;
}

int platzVon(const std::string &rom) { return std::clamp(spielDaten.zahl(spielSchluessel(rom), "platz", 0), 0, 3); }
std::string standPfad(const std::string &rom, int platz)
{
    return ohneEndung(rom) + ".sav" + (platz ? std::to_string(platz) : "");
}

// ----------------------------------------------------------- Sicherungen
static std::string sicherungsOrdner(const std::string &rom)
{
    return "fat:/_klappora/sicherungen/" + ohneEndung(dateiname(rom)) + (platzVon(rom) ? " (" + std::to_string(platzVon(rom)) + ")" : "");
}
std::vector<Sicherung> sicherungen(const std::string &rom)
{
    std::vector<Sicherung> r;
    std::vector<Eintrag> l;
    std::string o = sicherungsOrdner(rom);
    if (gibtEs(o)) auflisten(o, l, false);
    for (auto i = l.rbegin(); i != l.rend(); ++i)
        if (!i->ordner && endung(i->name) == "sav") r.push_back({verbinde(o, i->name), ohneEndung(i->name)});
    return r;
}
bool sichern(const std::string &rom, bool nurWennNeu)
{
    std::string q = standPfad(rom, platzVon(rom));
    if (!gibtEs(q)) return false;
    auto alt = sicherungen(rom);
    if (nurWennNeu && !alt.empty() && gleicherInhalt(q, alt[0].pfad)) return true;
    std::string o = sicherungsOrdner(rom);
    if (!ordnerAnlegen(o)) return false;
    char t[32];
    time_t z = time(nullptr);
    strftime(t, sizeof(t), "%Y-%m-%d %H.%M.%S", localtime(&z));
    if (kopiere(q, o + "/" + t + ".sav", nullptr) != OK) return false;
    for (size_t i = 9; i < alt.size(); i++) loesche(alt[i].pfad); // die letzten 10 behalten
    return true;
}
bool wiederherstellen(const std::string &rom, const Sicherung &s)
{
    std::string ziel = standPfad(rom, platzVon(rom)), neu = ziel + ".neu";
    sichern(rom, true); // der jetzige Stand soll nicht verloren gehen
    if (kopiere(s.pfad, neu, nullptr) != OK) return false;
    loesche(ziel);
    return verschiebe(neu, ziel) == OK;
}

// ----------------------------------------------------------------- Start
static Txt lade(const std::string &programm, const std::string &argument = "")
{
    const char *a[2] = {programm.c_str(), argument.c_str()};
    // Homebrew erwartet oft, im eigenen Ordner zu starten
    chdir(ordnerVon(programm).c_str());
    int r = programmStarten(programm.c_str(), argument.empty() ? 1 : 2, a);
    return r == START_NICHT_GEFUNDEN ? T_F_NICHT_DA : r == START_KEIN_DLDI ? T_F_DLDI : T_F_START;
}

static bool leererStand(const std::string &p, int n)
{
    FILE *f = fopen(p.c_str(), "wb");
    if (!f) return false;
    std::unique_ptr<u32[]> b(new u32[4096]);
    memset(b.get(), 0xFF, 16384); // so sieht ein fabrikneuer Speicherbaustein aus
    bool ok = true;
    for (int r = n; r > 0 && ok; r -= 16384) {
        size_t w = std::min(r, 16384);
        ok = fwrite(b.get(), 1, w, f) == w;
    }
    ok = fclose(f) == 0 && ok;
    if (!ok) remove(p.c_str());
    return ok;
}

static Txt mitBootstrap(const std::string &rom, const RomKopf &k)
{
    std::string schl = spielSchluessel(rom);
    ordnerAnlegen("fat:/_nds/nds-bootstrap");
    std::string sav = standPfad(rom, platzVon(rom));
    int gewaehlt = spielDaten.zahl(schl, "speicher", 0); // 0 = automatisch, -1 = ohne
    if (gewaehlt >= 0 && groesse(sav) <= 0) {
        int n = gewaehlt ? gewaehlt : speicherGroesse(k.code);
        if (n < 0) n = 512 * 1024; // unbekannt: groesste uebliche Groesse
        if (n > 0 && !leererStand(sav, n)) return T_F_PLATZ;
    }

    CheatListe c;
    if (spielDaten.zahl(schl, "cheats", 1)) c.laden(cheatDatei(), k.code, k.kopfCrc);
    if (!c.schreibeFuerStart("fat:/_nds/nds-bootstrap/cheatData.bin")) return T_F_PLATZ;

    // Bestehende Datei ergaenzen, eigene Einstellungen des Nutzers bleiben
    static const char *INI = "fat:/_nds/nds-bootstrap.ini", *N = "NDS-BOOTSTRAP";
    static const char *GUI[SPRACHEN] = {"de", "en", "fr", "es", "it"};
    char h[8];
    snprintf(h, sizeof(h), "%X", ein.hotkey);
    Ini i;
    i.laden(INI);
    i.setze(N, "NDS_PATH", rom);
    i.setze(N, "SAV_PATH", gewaehlt >= 0 && gibtEs(sav) ? sav : "");
    i.setze(N, "QUIT_PATH", "fat:/BOOT.NDS");
    i.setze(N, "LANGUAGE", spielDaten.zahl(schl, "sprache", -1));
    i.setze(N, "GUI_LANGUAGE", GUI[ein.sprache]);
    i.setze(N, "HOTKEY", h);
    std::string buch = ohneEndung(rom) + ".txt";
    i.setze(N, "MANUAL_PATH", gibtEs(buch) ? buch : "");
    if (!i.speichern(INI)) return T_F_PLATZ;
    return lade(bootstrapPfad());
}

Txt eosStarten(const std::string &rom)
{
    std::string p = eosPfad();
    if (p.empty()) return T_F_KEIN_EOS;
    // Das Original merkt sich den letzten Ordner; dort den des Spiels eintragen
    static const char *L = "fat:/_dsone/LASTSAVE.INI";
    if (!rom.empty() && gibtEs(L)) {
        std::string o = "fat1:" + ordnerVon(rom).substr(4);
        if (FILE *f = fopen(L, "wb")) {
            fprintf(f, "[Dir Info]\r\nlast dir=%s\r\n", o.c_str());
            fclose(f);
        }
    }
    return lade(p);
}

Txt spielStarten(const std::string &rom)
{
    RomKopf k;
    if (!gibtEs(rom)) return T_F_NICHT_DA;
    if (!romKopf(rom, k)) return T_F_KAPUTT;
    if (k.dsi) return T_F_NUR_DSI;
    std::string gba;
    Motor m = MOTOR_AUTO;
    if (k.art == ROM_GBA && (gba = gbaPfad()).empty()) return T_F_KEIN_GBA;
    if (k.art == ROM_NDS && (m = motorFuer(rom)) == MOTOR_AUTO) return T_F_KEIN_MOTOR;

    startVermerken(rom);
    if (ein.sichern && k.art != ROM_HOMEBREW) sichern(rom, true);
    if (k.art == ROM_GBA) return lade(gba, rom);
    if (k.art == ROM_HOMEBREW) return lade(rom);
    return m == MOTOR_EOS ? eosStarten(rom) : mitBootstrap(rom, k);
}

Txt programmOeffnen(const std::string &programm, const std::string &datei) { return lade(programm, datei); }

std::string programmFuer(const std::string &datei)
{
    Ini i;
    i.laden("fat:/_klappora/programme.ini");
    std::string p = i.lies("programme", endung(datei));
    if (p.empty()) return "";
    if (p[0] == '/') p = "fat:" + p;
    return gibtEs(p) ? p : "";
}

// ---------------------------------------------------------------- Slot-2
bool slot2Vorhanden(std::string &titel)
{
    sysSetCartOwner(BUS_OWNER_ARM9);
    const vu8 *kopf = (const vu8 *)0x08000000;
    bool da = kopf[0xB2] == 0x96 && kopf[4] == 0x24 && kopf[5] == 0xFF; // fester Wert und Logoanfang
    titel.clear();
    if (da)
        for (int i = 0; i < 12; i++) {
            char c = kopf[0xA0 + i];
            if (!c) break;
            titel += c >= 0x20 && c < 0x7F ? c : ' ';
        }
    return da;
}

Txt slot2Starten()
{
    std::string t;
    if (!slot2Vorhanden(t)) return T_F_SLOT2_LEER;
    // Im GBA-Modus zeigt der DS den Inhalt von VRAM A und B als Rahmen: schwarz
    irqDisable(IRQ_ALL);
    REG_DISPCNT = 0;
    REG_DISPCNT_SUB = 0;
    vramSetBankA(VRAM_A_LCD);
    vramSetBankB(VRAM_B_LCD);
    dmaFillWords(0x80008000, VRAM_A, 128 * 1024);
    dmaFillWords(0x80008000, VRAM_B, 128 * 1024);
    bool untenZeigen = PersonalData->gbaScreen;
    REG_POWERCNT = POWER_LCD | POWER_2D_A | (untenZeigen ? 0 : POWER_SWAP_LCDS);
    sysSetCartOwner(BUS_OWNER_ARM7);
    fifoSendValue32(FIFO_USER_01, 0x47424100 | untenZeigen); // "GBA", siehe arm7/main.c
    while (true)
        CP15_WaitForInterrupt();
}
