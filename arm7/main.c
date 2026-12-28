// SPDX-License-Identifier: GPL-3.0-or-later
// ARM7-Teil des Menues: wie der Standardkern von BlocksDS, dazu der Wechsel
// in den GBA-Modus, den nur diese CPU ausloesen kann.
#include <nds.h>
#include <dswifi7.h>

static volatile u32 befehl;

static void empfang(u32 wert, void *daten)
{
    befehl = wert;
}

// DSWiFi kann den Funkchip nach Internetbetrieb nicht mehr freigeben und findet
// nach dem blossen Abschalten keine Netze mehr. Diese beiden Funktionen der
// Bibliothek schalten ihn ganz aus und richten ihn wie beim ersten Mal ein.
void Wifi_NTR_Init(void);
void Wifi_NTR_Deinit(void);
static void funk(bool an)
{
    int ime = enterCriticalSection();
    if (an) Wifi_NTR_Init();
    else Wifi_NTR_Deinit();
    leaveCriticalSection(ime);
    fifoSendValue32(FIFO_USER_01, an);
}

static void vblank(void)
{
    inputGetAndSend();
}

static void gbaModus(bool untererBildschirm)
{
    irqDisable(IRQ_ALL);
    REG_IME = 0;
    // Verstaerker an, nur den benutzten Bildschirm beleuchten
    u32 wert = PM_SOUND_AMP | (untererBildschirm ? PM_BACKLIGHT_BOTTOM : PM_BACKLIGHT_TOP);
    writePowerManagement(PM_CONTROL_REG, wert);
    while (REG_VCOUNT != 200);
    swiSwitchToGBAMode();
}

int main(void)
{
    enableSound();
    readUserSettings();
    ledBlink(0);
    touchInit();
    irqInit();
    fifoInit();
    systemCounterSetup();
    installWifiFIFO();
    installSoundFIFO();
    installSystemFIFO();
    initClockIRQSystemTask();
    fifoSetValue32Handler(FIFO_USER_01, empfang, 0);
    irqSet(IRQ_VBLANK, vblank);
    irqEnable(IRQ_VBLANK);
    while (1) {
        if ((befehl & 0xFFFFFF00) == 0x47424100)
            gbaModus(befehl & 1);
        if ((befehl & 0xFFFFFF00) == 0x46554E00) { // "FUN", siehe source/wlan.cpp
            bool an = befehl & 1;
            befehl = 0;
            funk(an);
        }
        cothread_yield_irq(IRQ_VBLANK);
    }
}
