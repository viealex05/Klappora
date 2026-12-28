// SPDX-License-Identifier: GPL-2.0-or-later
// Beruht auf nds_loader_arm9.c aus nds-hb-menu,
// Copyright (C) 2005-2010 Michael "Chishm" Chisholm, Dave "WinterMute" Murphy.
// Angepasst an BlocksDS und auf Flashkarten im DS-Modus reduziert.
#include <string.h>
#include <sys/stat.h>
#include <nds.h>
#include <nds/arm9/dldi.h>
#include "programmstart.h"
#include "load_bin.h"
#include "bootstub_bin.h"

// Kopf von load.bin, siehe loader/source/load_crt0.s
typedef struct {
    u32 sprung, cluster, kartenStart, dldiPatchen, argStart, argGroesse, dldiOffset, dsiSD, dsiModus;
} LaderKopf;


// VRAM vertraegt keine 8-Bit-Zugriffe
static void kopiere32(volatile void *ziel, const void *quelle, u32 groesse)
{
    volatile u32 *z = (volatile u32 *)ziel;
    const u32 *q = (const u32 *)quelle;
    for (u32 i = 0; i < (groesse + 3) / 4; i++)
        z[i] = q[i];
}

// Setzt den laufenden SD-Treiber in den Lader ein. Dessen DLDI-Bereich wird mit
// Adressen ab `basis` angesprochen, geschrieben wird er nach `lader`.
static bool treiberEinsetzen(volatile u8 *lader)
{
    const u8 *q = (const u8 *)io_dldi_data;
    const u32 *qk = (const u32 *)q;
    volatile u32 *z = (volatile u32 *)(lader + ((volatile LaderKopf *)lader)->dldiOffset);

    if (qk[0x60 / 4] == 0x49444C44) // "DLDI" = Platzhalter ohne Treiber
        return false;
    u8 groesseLog = q[0x0D];
    u8 platzLog = z[0x0C / 4] >> 24;
    if (groesseLog > platzLog)
        return false;

    u32 groesse = 1u << groesseLog;
    u32 alt = qk[0x40 / 4], altEnde = alt + groesse;
    u32 neu = z[0x40 / 4];
    u32 versatz = neu - alt;
    u8 fix = q[0x0E];

    // Der Treiberbereich im eigenen Programm kann kleiner als 2^n genutzt sein,
    // reserviert sind dort aber immer mindestens 2^n Byte.
    kopiere32(z, q, groesse);
    z[0x0C / 4] = (z[0x0C / 4] & 0x00FFFFFF) | ((u32)platzLog << 24);

    for (int i = 0x40 / 4; i < 0x60 / 4; i++)
        z[i] = qk[i] + versatz;
    for (int i = 0x68 / 4; i < 0x80 / 4; i++)
        z[i] = qk[i] + versatz;

#define BEREICH(von, bis)                                                       \
    for (u32 a = (von) - alt; a + 4 <= (bis) - alt && a < groesse; a += 4)      \
        if (a >= 0x80 && qk[a / 4] >= alt && qk[a / 4] < altEnde)               \
            z[a / 4] = qk[a / 4] + versatz;
    if (fix & FIX_ALL)
        BEREICH(qk[0x40 / 4], qk[0x44 / 4])
    if (fix & FIX_GLUE)
        BEREICH(qk[0x48 / 4], qk[0x4C / 4])
    if (fix & FIX_GOT)
        BEREICH(qk[0x50 / 4], qk[0x54 / 4])
#undef BEREICH
    if (fix & FIX_BSS)
        for (u32 a = qk[0x58 / 4] - alt; a + 4 <= qk[0x5C / 4] - alt && a < groesse; a += 4)
            z[a / 4] = 0;
    return true;
}

// Legt den Rueckweg an: Beendet sich ein Programm, wird /BOOT.NDS geladen.
static void rueckwegEinrichten(void)
{
    u8 *ziel = (u8 *)0x027F4000;
    kopiere32(ziel, bootstub_bin, bootstub_bin_size);
    u8 *lader = ziel + bootstub_bin_size;
    kopiere32(lader, load_bin, load_bin_size);
    treiberEinsetzen(lader);

    // Laufzeitadressen aus Sicht beider CPUs (Hauptspeicher ohne DTCM-Ueberlagerung)
    struct __bootstub *stub = (struct __bootstub *)ziel;
    stub->arm9reboot = (VoidFn)((u32)stub->arm9reboot + (u32)ziel);
    stub->arm7reboot = (VoidFn)((u32)stub->arm7reboot + (u32)ziel);
    stub->bootsize = load_bin_size;
}

int programmStarten(const char *datei, int argc, const char **argv)
{
    struct stat st;
    if (stat(datei, &st) < 0 || st.st_ino == 0)
        return START_NICHT_GEFUNDEN;
    if (((const u32 *)io_dldi_data)[0x60 / 4] == 0x49444C44)
        return START_KEIN_DLDI;

    // Argumente nullterminiert hintereinander ablegen
    static u32 argPuffer[1024 / 4];
    char *p = (char *)argPuffer;
    u32 argGroesse = 0;
    for (int i = 0; i < argc; i++) {
        u32 n = strlen(argv[i]) + 1;
        if (argGroesse + n > sizeof(argPuffer))
            return START_ARGUMENTE;
        memcpy(p + argGroesse, argv[i], n);
        argGroesse += n;
    }

    irqDisable(IRQ_ALL);
    vramSetBankC(VRAM_C_LCD);
    volatile u8 *lader = (volatile u8 *)VRAM_C;
    kopiere32(lader, load_bin, load_bin_size);
    treiberEinsetzen(lader);

    volatile LaderKopf *k = (volatile LaderKopf *)lader;
    k->cluster = st.st_ino;
    k->kartenStart = 1;
    k->dldiPatchen = 1;
    k->dsiSD = 0;
    k->dsiModus = 0;
    u32 argZiel = (k->argStart + 3) & ~3;
    kopiere32(lader + argZiel, argPuffer, argGroesse);
    k->argStart = argZiel;
    k->argGroesse = argGroesse;

    rueckwegEinrichten();
    DC_FlushAll();

    // VRAM C an den ARM7 geben und ihn dort weiterlaufen lassen
    VRAM_C_CR = VRAM_ENABLE | VRAM_C_ARM7_0x06000000;
    REG_EXMEMCNT |= ARM7_OWNS_ROM | ARM7_OWNS_CARD;
    *((vu32 *)0x02FFFFFC) = 0;
    *((vu32 *)0x02FFFE04) = 0xE59FF018; // ldr pc, 0x02FFFE24
    *((vu32 *)0x02FFFE24) = 0x02FFFE04;
    resetARM7(0x06000000);
    swiSoftReset();
    return START_OK;
}
