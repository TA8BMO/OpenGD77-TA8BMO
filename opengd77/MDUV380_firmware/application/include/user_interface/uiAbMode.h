/*
 * Copyright (C) 2026 TA8BMO
 *
 * A/B listening on the channel screen (TA8BMO). See uiAbMode.c.
 *
 * Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions
 * are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer
 *    in the documentation and/or other materials provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used to endorse or promote products derived
 *    from this software without specific prior written permission.
 *
 * 4. Use of this source code or binary releases for commercial purposes is strictly forbidden. This includes, without limitation,
 *    incorporation in a commercial product or incorporation into a product or project which allows commercial use.
 *
 * 5. The conditions of LICENSE-TA8BMO.txt also apply (SPDX-License-Identifier: LicenseRef-TA8BMO-1.0). Among them: every firmware with
 *    this code, or a part of it, shows "Based on TA8BMO All Mode - github.com/TA8BMO/OpenGD77-TA8BMO" on its Credits screen, and
 *    the source code of changed versions is published under the same license.
 *
 */
#ifndef _OPENGD77_UIABMODE_H_
#define _OPENGD77_UIABMODE_H_

#include <stdint.h>
#include <stdbool.h>
#include "user_interface/menuSystem.h"

typedef struct
{
	uint8_t enabled;
	uint8_t layout;       // 0: two equal boxes, 1: a big one and a small one
	uint8_t bIsVfo;       // 0: B is a channel, 1: the VFO
	uint8_t pttLastHeard; // 0: PTT on the selected side, 1: on the one heard last
	uint8_t hang;         // 0..2: 2, 5 or 10 seconds
} uiAbSettings_t;

// The screen buffer's pixels: palette indices in the All Mode firmware.
#if __has_include("functions/p25RxTest.h")
#define AB_PALETTE_SCREEN
typedef displayPixel_t abPixel_t;
#else
typedef uint16_t abPixel_t;
#endif

bool uiAbEnabled(void);
bool uiAbSelectedIsB(void);
bool uiAbIsRunning(void);       // taking turns, or stopped on one side
bool uiAbIsSearching(void);     // nothing to hear yet
bool uiAbIsOnSelected(void);    // the receiver is on the side the keys and PTT work on
bool uiAbSelectedIsVfo(void);

void uiAbTick(bool hasSignal);
void uiAbKeyEvent(const keyboardCode_t *keys, uint32_t buttons, bool pttPressed);
void uiAbToggle(void);
bool uiAbSelectedIsDigital(void); // P25 ... D-STAR on the selected side, whether its decoder is on at the moment or not
void uiAbSelectCurrent(void);
void uiAbGoSelected(void);
uint32_t uiAbWatchedRxFreq(void);
void uiAbSave(void);

bool uiAbBeforeScreenStart(void);
void uiAbBeforeVfoScreenStart(void);
void uiAbAfterScreenStart(void);
void uiAbBeforeLoad(void);

void uiAbVfoLoad(void);
void uiAbVfoStore(void);
void uiAbContactChanged(void);
bool uiAbVfoStep(int direction);
bool uiAbVfoSetFrequency(uint32_t freq);

bool uiAbScreenActive(void);
bool uiAbKeysActive(void);      // the same, and Red may swap the sides
const struct_codeplugChannel_t *uiAbSelectedChannel(void); // only while A/B is on
void uiAbDrawHeader(void);
void uiAbDraw(int txTimeSecs);
void uiAbLiveUpdate(uint32_t now);
bool uiAbPopupActive(void);
void uiAbDrawPopup(uiNotificationType_t type, const char *message, abPixel_t *save);

void uiAbGetSettings(uiAbSettings_t *set);
void uiAbSetSettings(const uiAbSettings_t *set);
menuStatus_t menuAbOptions(uiEvent_t *ev, bool isFirstRun);

#endif
