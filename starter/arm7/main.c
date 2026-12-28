// SPDX-License-Identifier: GPL-3.0-or-later
// Kleinstmoeglicher ARM7-Teil: Tasten, Systemdienste, SD-Zugriff.
#include <nds.h>

static void vblank(void)
{
    inputGetAndSend();
}

int main(void)
{
    readUserSettings();
    touchInit();
    irqInit();
    fifoInit();
    installSystemFIFO();
    irqSet(IRQ_VBLANK, vblank);
    irqEnable(IRQ_VBLANK);
    while (1)
        cothread_yield_irq(IRQ_VBLANK);
}
