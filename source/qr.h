// SPDX-License-Identifier: GPL-3.0-or-later
// QR-Code fester Groesse (Version 2, Fehlerstufe L): bis 32 Zeichen, genug fuer die Adresse.
#pragma once
#include <string>
#include <nds/ndstypes.h>

constexpr int QR_N = 25;
bool qrErzeugen(const std::string &t, u8 aus[QR_N][QR_N]); // 1 = dunkel
