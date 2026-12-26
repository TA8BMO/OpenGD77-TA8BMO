/*
 * Copyright (C) 2026 TA8BMO
 *
 * Priority channel of the channel scan (TA8BMO, v2.1): which one it is and how often the scan looks at it.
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
#ifndef _OPENGD77_SCANPRIORITY_H_
#define _OPENGD77_SCANPRIORITY_H_

#include <stdint.h>
#include <stdbool.h>

#define SCAN_PRIORITY_EVERY   5         // scanPrioritySeconds()

typedef struct
{
	uint16_t channel;      // 1 .. 1024, 0: none, the scan is as it always was
	uint8_t  every;        // scanPrioritySeconds()
	uint8_t  inTalk;       // also while the scan rests on an FM channel somebody talks on
	uint8_t  nearest;      // the channel nearest to the radio's position is the priority one, "channel" when there is none
	uint8_t  roam;         // not scanning: over to a nearer channel by itself (uiChannelMode.c)
} scanPrioritySettings_t;

void scanPriorityLoad(void);
void scanPriorityDefaults(void);
bool scanPrioritySave(void);
const scanPrioritySettings_t *scanPriorityGet(void);
bool scanPrioritySet(const scanPrioritySettings_t *s);
uint8_t scanPrioritySeconds(uint8_t i);

#endif
