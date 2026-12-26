/*
 * Copyright (C) 2026 TA8BMO
 *
 * Priority channel of the channel scan (TA8BMO, v2.1). The scan itself: user_interface/uiChannelMode.c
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
#include <string.h>
#include <stddef.h>
#include "functions/scanPriority.h"
#include "functions/rfM17.h"      // m17_crc()
#include "hardware/EEPROM.h"

#define SP_ADDRESS   0x6238      // after the SSTV sending settings (uiSstv.c)
#define SP_MAGIC     0x31525053u // "SPR1"

typedef struct
{
	uint32_t magic;
	scanPrioritySettings_t s; // its last two bytes were spare, 0, in the first builds
	uint16_t crc;
} spRecord_t;

_Static_assert((sizeof(scanPrioritySettings_t) == 6u) && (sizeof(spRecord_t) == 12u) && ((SP_ADDRESS + sizeof(spRecord_t)) <= 0x6400u),
		"spRecord_t: not the size or the place the flash has");

static const uint8_t EVERY_SECONDS[SCAN_PRIORITY_EVERY] = { 1, 2, 3, 5, 10 };

static spRecord_t rec;
static bool dirty = false;

extern bool spiFlashInitHasFailed;

static uint16_t recordCrc(void)
{
	return m17_crc((const uint8_t *) &rec, (uint16_t) offsetof(spRecord_t, crc));
}

static bool valid(const scanPrioritySettings_t *s)
{
	return ((s->channel <= 1024u) && (s->every < SCAN_PRIORITY_EVERY) && (s->inTalk <= 1u) && (s->nearest <= 1u) && (s->roam <= 1u));
}

static void recordDefaults(void)
{
	memset(&rec, 0, sizeof(rec));
	rec.magic = SP_MAGIC;
	rec.s.every = 1u;
}

void scanPriorityDefaults(void)
{
	recordDefaults();
	dirty = true;
}

void scanPriorityLoad(void)
{
	if ((EEPROM_Read(SP_ADDRESS, (uint8_t *) &rec, (int) sizeof(rec)) == false) || (rec.magic != SP_MAGIC) || (rec.crc != recordCrc()) || (valid(&rec.s) == false))
	{
		recordDefaults();
	}
	dirty = false;
}

bool scanPrioritySave(void)
{
	if (dirty && (spiFlashInitHasFailed == false))
	{
		rec.crc = recordCrc();
		if (EEPROM_Write(SP_ADDRESS, (uint8_t *) &rec, (int) sizeof(rec)) == false)
		{
			return false;
		}
		dirty = false;
	}
	return true;
}

const scanPrioritySettings_t *scanPriorityGet(void)
{
	return &rec.s;
}

bool scanPrioritySet(const scanPrioritySettings_t *s)
{
	if (valid(s) == false)
	{
		return false;
	}
	if (memcmp(s, &rec.s, sizeof(*s)) != 0)
	{
		rec.s = *s;
		dirty = true;
	}
	return true;
}

uint8_t scanPrioritySeconds(uint8_t i)
{
	return EVERY_SECONDS[(i < SCAN_PRIORITY_EVERY) ? i : 0u];
}
