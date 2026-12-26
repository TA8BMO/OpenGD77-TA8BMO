/*
 * Copyright (C) 2026 TA8BMO
 *
 * How long the battery lasts (TA8BMO, v2.1): learned from the voltage, and what follows from a low one.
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
#ifndef _OPENGD77_BATTERYTIME_H_
#define _OPENGD77_BATTERYTIME_H_

#include <stdint.h>
#include <stdbool.h>

#define BATTERY_WARN_STEP   10u
#define BATTERY_WARN_MIN    20u
#define BATTERY_WARN_MAX    50u
#define SCREEN_UP_DM1701    3u        // where a DM-1701 starts
#define SCREEN_UP_MAX       8u

typedef struct
{
	uint8_t warnAt;      // the percentage the header shows; 0: no message
	uint8_t stretch;     // automatic APRS less often with a low battery
	uint8_t screenUp;    // DM-1701: the picture that many rows higher (#37)
	uint8_t spare;
} batteryTimeSettings_t;

void batteryTimeLoad(void);
void batteryTimeDefaults(void);
bool batteryTimeSave(void);                       // written only when something changed
const batteryTimeSettings_t *batteryTimeGet(void);
bool batteryTimeSet(const batteryTimeSettings_t *s);

// Every two seconds. The voltage in 10 mV; one measured while transmitting, or soon after, is left out: it sags
void batteryTimeSample(int centiVolts, int percent, bool transmitting, uint32_t now);
int batteryTimeMinutesLeft(void);                 // about; -1: not known yet
bool batteryTimeIsLow(void);
bool batteryTimeTakeWarning(void);                // true once each time it gets low
uint8_t batteryTimeAprsFactor(void);              // automatic APRS: its interval times this
bool batteryIsLowWarning(void);                   // batteryAndPowerManagement.c: nearly empty

#endif
