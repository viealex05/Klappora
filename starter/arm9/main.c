// SPDX-License-Identifier: GPL-3.0-or-later
// SCFW.SC: wird vom Kernel der SuperCard DSONE(i) gestartet und laedt Klappora.
#include <stdio.h>
#include <unistd.h>
#include <fat.h>
#include <nds.h>
#include "programmstart.h"

static void lade(const char *datei)
{
    const char *arg[] = { datei };
    if (access(datei, F_OK) == 0)
        programmStarten(datei, 1, arg);
}

static void meldung(const char *text)
{
    videoSetMode(MODE_0_2D);
    videoSetModeSub(MODE_0_2D);
    vramSetBankA(VRAM_A_MAIN_BG);
    vramSetBankC(VRAM_C_SUB_BG);
    consoleDemoInit();
    printf("\n Klappora Starter\n ---------------\n\n%s", text);
    while (1)
        swiWaitForVBlank();
}

int main(void)
{
    // Dunkler Bildschirm statt weissem Blitz
    videoSetMode(MODE_0_2D);
    videoSetModeSub(MODE_0_2D);
    BG_PALETTE[0] = BG_PALETTE_SUB[0] = RGB15(1, 2, 4);

    if (!fatInitDefault())
        meldung(" Die Speicherkarte ist nicht\n lesbar.\n\n"
                " Bitte mit FAT32 formatieren\n und die Dateien neu kopieren.\n\n"
                " SD card could not be read.\n Format it as FAT32.");

    for (int i = 0; i < 4; i++)
        swiWaitForVBlank();
    scanKeys();
    // Rettungsweg: B beim Einschalten halten startet das Original-EOS
    if (keysHeld() & KEY_B)
    {
        lade("fat:/_klappora/eos/SCFW.SC");
        lade("fat:/_lumen/eos/SCFW.SC"); // vor dem Umzug beim ersten Start
    }

    lade("fat:/BOOT.NDS");
    lade("fat:/_klappora/klappora.nds");
    meldung(" BOOT.NDS fehlt oder konnte\n nicht gestartet werden.\n\n"
            " Bitte das Klappora-Paket neu\n auf die Karte kopieren.\n\n"
            " BOOT.NDS is missing. Copy the\n Klappora files again.");
    return 0;
}
