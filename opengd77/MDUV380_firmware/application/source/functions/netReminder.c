/*
 * Copyright (C) 2026 TA8BMO
 *
 * Net reminder (TA8BMO, v2.1): at a day and a time it tells, and may take the radio to a channel.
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
#include "functions/netReminder.h"
#include "functions/rfM17.h"      // m17_crc()
#include "hardware/EEPROM.h"

#define NET_ADDRESS     0x61C0      // after btRecord_t (batteryTime.c)
#define NET_MAGIC       0x3154454Eu // "NET1"
#define NET_DAY_MIN     1440u
#define NET_WEEK_MIN    10080u
#define NET_CLOCK_SET   1735689600u // 1 January 2025: before it the clock was never set

typedef struct
{
	uint32_t magic;
	netReminder_t r[NET_REMINDERS];
	uint16_t spare;
	uint16_t crc;
} netRecord_t;

_Static_assert((sizeof(netReminder_t) == 8u) && (sizeof(netRecord_t) == 40u) && ((NET_ADDRESS + sizeof(netRecord_t)) <= 0x6400u),
		"netRecord_t: not the size or the place the flash has");

static const uint8_t BEFORE_MINUTES[NET_BEFORES] = { 0, 5, 10, 15 };

static netRecord_t rec;
static bool dirty = false;
static uint32_t done[NET_REMINDERS];     // the minute of the last one that was told

extern bool spiFlashInitHasFailed;

static uint16_t recordCrc(void)
{
	return m17_crc((const uint8_t *) &rec, (uint16_t) offsetof(netRecord_t, crc));
}

static bool valid(const netReminder_t *r)
{
	return ((r->on <= 1u) && (r->day <= 7u) && (r->hour < 24u) && (r->minute < 60u) && (r->channel <= 1024u) && (r->before < NET_BEFORES) && (r->go <= 1u));
}

static void recordDefaults(void)
{
	memset(&rec, 0, sizeof(rec));
	rec.magic = NET_MAGIC;
	for (int i = 0; i < NET_REMINDERS; i++)
	{
		rec.r[i].hour = 21u;
		rec.r[i].go = 1u;
	}
}

void netReminderDefaults(void)
{
	recordDefaults();
	dirty = true;
}

void netReminderLoad(void)
{
	bool ok = (EEPROM_Read(NET_ADDRESS, (uint8_t *) &rec, (int) sizeof(rec)) && (rec.magic == NET_MAGIC) && (rec.crc == recordCrc()));

	for (int i = 0; ok && (i < NET_REMINDERS); i++)
	{
		ok = valid(&rec.r[i]);
	}
	if (ok == false)
	{
		recordDefaults();
	}
	dirty = false;
	memset(done, 0, sizeof(done));
}

bool netReminderSave(void)
{
	if (dirty && (spiFlashInitHasFailed == false))
	{
		rec.crc = recordCrc();
		if (EEPROM_Write(NET_ADDRESS, (uint8_t *) &rec, (int) sizeof(rec)) == false)
		{
			return false;
		}
		dirty = false;
	}
	return true;
}

const netReminder_t *netReminderGet(int i)
{
	return &rec.r[i];
}

uint8_t netReminderBefore(uint8_t i)
{
	return BEFORE_MINUTES[(i < NET_BEFORES) ? i : 0u];
}

bool netReminderClockIsSet(uint32_t localSecs)
{
	return (localSecs >= NET_CLOCK_SET);
}

// How many minutes ago its last time was
static uint32_t minutesAgo(const netReminder_t *r, uint32_t nowMin)
{
	uint32_t period = ((r->day == 0u) ? NET_DAY_MIN : NET_WEEK_MIN);
	uint32_t now = ((nowMin + (3u * NET_DAY_MIN)) % period);           // 1 January 1970 was a Thursday; the week from Monday
	uint32_t at = ((((r->day == 0u) ? 0u : (r->day - 1u)) * NET_DAY_MIN) + (r->hour * 60u) + r->minute);

	return ((now + (2u * period) - at + netReminderBefore(r->before)) % period);
}

bool netReminderSet(int i, const netReminder_t *r, uint32_t localSecs)
{
	if (valid(r) == false)
	{
		return false;
	}
	if (memcmp(r, &rec.r[i], sizeof(*r)) != 0)
	{
		uint32_t ago = minutesAgo(r, (localSecs / 60u));

		rec.r[i] = *r;
		dirty = true;
		done[i] = ((ago != 0u) ? ((localSecs / 60u) - ago) : 0u);
	}
	return true;
}

int netReminderDue(uint32_t localSecs, uint32_t *late)
{
	uint32_t nowMin = (localSecs / 60u);

	if (netReminderClockIsSet(localSecs) == false)
	{
		return -1;
	}
	for (int i = 0; i < NET_REMINDERS; i++)
	{
		if (rec.r[i].on != 0u)
		{
			uint32_t ago = minutesAgo(&rec.r[i], nowMin);

			if ((ago < NET_GRACE_MIN) && (done[i] != (nowMin - ago)))
			{
				*late = ago;
				return i;
			}
		}
	}
	return -1;
}

void netReminderDone(int i, uint32_t localSecs)
{
	done[i] = ((localSecs / 60u) - minutesAgo(&rec.r[i], (localSecs / 60u)));
}
