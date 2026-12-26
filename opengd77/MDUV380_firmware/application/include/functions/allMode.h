/*
 * Copyright (C) 2026 TA8BMO
 * License: LICENSE-TA8BMO.txt (SPDX-License-Identifier: LicenseRef-TA8BMO-1.0). Every firmware with this code, or a part of it,
 * shows "Based on TA8BMO All Mode - github.com/TA8BMO/OpenGD77-TA8BMO" on its Credits screen
 *
 * The "ALL" mode, after D-STAR in the mode cycle: the radio finds out by itself what is on the frequency - FM, DMR, P25,
 * C4FM, NXDN, M17 or D-STAR - and plays it. PTT answers in the mode heard last.
 *
 * The channel or VFO is a DMR one with a mark (digModeIsAll, p25RxTest.h). With nothing on the air the HR-C6000's FM copy
 * is searched for the modes' sync patterns (rfModeHunt.c). What is found decides the receiver:
 *
 *   P25 ... D-STAR   that mode of p25RxTest.c, from the pattern on, without touching the chip
 *   DMR              the DMR receiver, with the channel's own talk group, time slot and colour code
 *   FM               a carrier that is quiet for a moment, or has no pattern for a second: FM receive
 *
 * It stays there for ALL_HANG_MS after the last thing heard, then the search goes on.
 */
#ifndef _OPENGD77_ALLMODE_H_
#define _OPENGD77_ALLMODE_H_

#include <stdint.h>

#include <stdbool.h>

void allModeTick(void);           // the main loop, every time around
void allModePtt(void);            // before the PTT is acted on: out of the search, into the mode the answer goes out in
void allModeSent(void);           // after it
const char *allModeTxName(void);
bool allModeIsLooking(void);          // no mode is known to be on the frequency: the screens say ALL
uint8_t allModeTxKind(void);          // digModeKind_t of the mode the PTT starts, 0: DMR or FM  // that mode's name

#endif
