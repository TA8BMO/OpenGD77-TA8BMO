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
#include <string.h>
#include <stddef.h>
#include "functions/batteryTime.h"
#include "functions/rfM17.h"      // m17_crc()
#include "hardware/EEPROM.h"

#define BT_ADDRESS        0x61B0      // after sstvRecord_t (uiSstv.c)
#define BT_MAGIC          0x31544142u // "BAT1"
#define BT_QUIET_MS       20000u      // after a transmission the voltage recovers for this long
#define BT_SETTLE         90u         // samples after switching on, before one is trusted: 3 min
#define BT_LOW_SAMPLES    15u         // 30 s in a row
#define BT_LEARN_DROP     100         // 10 % of the charge: less is lost in the steps of the voltage
#define BT_LEARN_MS       1200000u    // and 20 min
#define BT_REPLACED       15          // 0.15 V up: charged, or another battery
#define BT_RATE_MIN       10u         // in 1/1000 of the charge an hour: 100 h
#define BT_RATE_MAX       2000u       // half an hour
#define BT_LOW_DEFAULT    30u

typedef struct
{
	uint32_t magic;
	batteryTimeSettings_t s;
	uint16_t rate;                   // 1/1000 of the charge an hour, 0: not learned yet
	uint16_t crc;
} btRecord_t;

_Static_assert((sizeof(btRecord_t) == 12u) && ((BT_ADDRESS + sizeof(btRecord_t)) <= 0x61C0u), "btRecord_t: not the size or the place the flash has");

// Two lithium cells in series: the charge left at a voltage, 1/1000 each 50. The usual curve; a cell of one's own differs
static const uint16_t CURVE[21] = { 654, 722, 738, 742, 746, 750, 754, 758, 760, 764, 768, 770, 774, 782, 790, 796, 804, 816, 822, 830, 840 };

static btRecord_t rec;
static bool dirty = false;

static struct
{
	uint32_t txAt;
	bool txSeen;
	uint16_t settled;
	int32_t v256;       // the voltage, smoothed over two minutes, times 256
	bool ref;
	int refV;
	int refCharge;
	uint32_t refAt;
	uint8_t lowCount;
	bool low;
	bool warn;
} bt;

extern bool spiFlashInitHasFailed;

static uint16_t recordCrc(void)
{
	return m17_crc((const uint8_t *) &rec, (uint16_t) offsetof(btRecord_t, crc));
}

static bool settingsValid(const batteryTimeSettings_t *s)
{
	return (((s->warnAt == 0u) || ((s->warnAt >= BATTERY_WARN_MIN) && (s->warnAt <= BATTERY_WARN_MAX) && ((s->warnAt % BATTERY_WARN_STEP) == 0u))) &&
			(s->stretch <= 1u) && (s->screenUp <= SCREEN_UP_MAX));
}

static void recordDefaults(void)
{
	memset(&rec, 0, sizeof(rec));
	rec.magic = BT_MAGIC;
	rec.s.warnAt = BT_LOW_DEFAULT;
	rec.s.stretch = 1u;
#if defined(PLATFORM_VARIANT_DM1701)
	rec.s.screenUp = SCREEN_UP_DM1701; // its glass shows the picture a little low (GitHub #37)
#endif
}

void batteryTimeDefaults(void)
{
	recordDefaults();
	dirty = true;
}

void batteryTimeLoad(void)
{
	if ((EEPROM_Read(BT_ADDRESS, (uint8_t *) &rec, (int) sizeof(rec)) == false) || (rec.magic != BT_MAGIC) || (rec.crc != recordCrc()) ||
			(settingsValid(&rec.s) == false) || ((rec.rate != 0u) && ((rec.rate < BT_RATE_MIN) || (rec.rate > BT_RATE_MAX))))
	{
		recordDefaults();
	}
	dirty = false;
	memset(&bt, 0, sizeof(bt));
}

bool batteryTimeSave(void)
{
	if (dirty && (spiFlashInitHasFailed == false))
	{
		rec.crc = recordCrc();
		if (EEPROM_Write(BT_ADDRESS, (uint8_t *) &rec, (int) sizeof(rec)) == false)
		{
			return false;
		}
		dirty = false;
	}
	return true;
}

const batteryTimeSettings_t *batteryTimeGet(void)
{
	return &rec.s;
}

bool batteryTimeSet(const batteryTimeSettings_t *s)
{
	if (settingsValid(s) == false)
	{
		return false;
	}
	if (memcmp(s, &rec.s, sizeof(rec.s)) != 0)
	{
		rec.s = *s;
		dirty = true;
		bt.low = false;              // looked at again with the new percentage
		bt.warn = false;
		bt.lowCount = 0;
	}
	return true;
}

static int chargeAt(int v)
{
	if (v <= (int) CURVE[0])
	{
		return 0;
	}
	for (int i = 1; i < 21; i++)
	{
		if (v < (int) CURVE[i])
		{
			return (((i - 1) * 50) + (((v - (int) CURVE[i - 1]) * 50) / ((int) CURVE[i] - (int) CURVE[i - 1])));
		}
	}
	return 1000;
}

static void setReference(int v, uint32_t now)
{
	bt.ref = true;
	bt.refV = v;
	bt.refCharge = chargeAt(v);
	bt.refAt = now;
}

static void learn(int v, uint32_t now)
{
	int drop = (bt.refCharge - chargeAt(v));
	uint32_t took = (now - bt.refAt);
	uint32_t rate;

	if ((bt.ref == false) || ((v - bt.refV) >= BT_REPLACED))
	{
		setReference(v, now);
		return;
	}
	if ((drop < BT_LEARN_DROP) || (took < BT_LEARN_MS))
	{
		return;
	}
	rate = (uint32_t) (((uint64_t) (uint32_t) drop * 3600000u) / took);
	if (rec.rate != 0u)
	{
		rate = (((rec.rate * 2u) + rate) / 3u);      // one busy evening does not change it all at once
	}
	rec.rate = (uint16_t) ((rate < BT_RATE_MIN) ? BT_RATE_MIN : ((rate > BT_RATE_MAX) ? BT_RATE_MAX : rate));
	dirty = true;                                    // written with the settings, when the radio is switched off
	setReference(v, now);
}

void batteryTimeSample(int centiVolts, int percent, bool transmitting, uint32_t now)
{
	uint8_t limit = ((rec.s.warnAt != 0u) ? rec.s.warnAt : BT_LOW_DEFAULT);

	if (transmitting)
	{
		bt.txAt = now;
		bt.txSeen = true;
		return;
	}
	if (bt.txSeen && ((now - bt.txAt) < BT_QUIET_MS))
	{
		return;
	}
	bt.txSeen = false;

	if (percent <= (int) limit)
	{
		if ((bt.low == false) && (++bt.lowCount >= BT_LOW_SAMPLES))
		{
			bt.low = true;
			bt.warn = (rec.s.warnAt != 0u);
		}
	}
	else
	{
		bt.lowCount = 0;
		if (percent >= ((int) limit + 10))
		{
			bt.low = false;
			bt.warn = false;
		}
	}

	if (bt.settled == 0u)
	{
		bt.v256 = (centiVolts * 256);
	}
	bt.v256 += (((centiVolts * 256) - bt.v256) / 60);
	if (((centiVolts * 256) - bt.v256) >= (BT_REPLACED * 256))
	{
		bt.v256 = (centiVolts * 256);                // not a drift: charged, or changed
	}
	if (bt.settled < BT_SETTLE)
	{
		bt.settled++;
		return;
	}
	learn((int) (bt.v256 / 256), now);
}

int batteryTimeMinutesLeft(void)
{
	if ((rec.rate == 0u) || (bt.settled < BT_SETTLE))
	{
		return -1;
	}
	return ((chargeAt((int) (bt.v256 / 256)) * 60) / (int) rec.rate);
}

bool batteryTimeIsLow(void)
{
	return bt.low;
}

bool batteryTimeTakeWarning(void)
{
	bool w = bt.warn;

	bt.warn = false;
	return w;
}

uint8_t batteryTimeAprsFactor(void)
{
	if (rec.s.stretch == 0u)
	{
		return 1u;
	}
	return (batteryIsLowWarning() ? 4u : (bt.low ? 2u : 1u));
}
