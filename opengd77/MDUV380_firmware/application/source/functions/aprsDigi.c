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
#include <stdio.h>
#include <string.h>
#include "functions/aprsDigi.h"
#include "functions/aprsCall.h"
#include "functions/aprsAuto.h"
#include "functions/batteryTime.h"
#include "functions/codeplug.h"
#include "functions/rfM17.h"      // m17_crc()
#include "functions/ticks.h"
#include "hardware/EEPROM.h"
#include "interfaces/adc.h"
#include "main.h"

#define DIGI_ADDRESS       0x6248      // after spRecord_t (scanPriority.c); the next one in use is the Morse log, 0x6400
#define DIGI_MAGIC         0x31474441u // "ADG1"
#define DIGI_QUEUE         3u
#define DIGI_SEEN          24u         // packets remembered
#define DIGI_TWICE_MS      30000u
#define DIGI_LATE_MS       20000u      // a packet that old says nothing new
#define DIGI_HOUR_MS       3600000u
#define DIGI_FIRST_MS      30000u      // the first beacon
#define DIGI_BUSY_MS       30u
#define DIGI_CLEAR_READS   3u          // the frequency free that many times running
#define DIGI_LOOK_MS       1000u
#define DIGI_HOT           600         // tenths of a degree: no more of them until it is
#define DIGI_COOL          500
#define ADDR               7           // bytes of an address
#define HEARD_BIT          0x80u       // in a digipeater's: it has been through that one
#define LAST_BIT           0x01u

typedef struct
{
	uint32_t magic;
	aprsDigiSettings_t s;
	uint16_t spare;
	uint16_t crc;
} digiRecord_t;

_Static_assert((sizeof(aprsDigiSettings_t) == 132u) && (sizeof(digiRecord_t) == 140u) && ((DIGI_ADDRESS + sizeof(digiRecord_t)) <= 0x6400u),
		"digiRecord_t: not the size or the place the flash has; the Web CPS knows it too");

static const uint16_t DISTANCE_KM[APRS_DIGI_DISTANCES] = { 0, 5, 10, 25, 50, 100 };
static const uint16_t BEACON_MINUTES[APRS_DIGI_BEACONS] = { 0, 10, 15, 30, 60 };
static const uint16_t PER_HOUR[APRS_DIGI_LIMITS] = { 60, 120, 240, 0 };
static const char SYMBOLS[APRS_DIGI_SYMBOLS][3] = { "/#", "/r", "/-", "/;", "/&", "/>", "/[", "/Y" }; // digipeater, mast, house, tent, gateway, car, person, boat

static digiRecord_t rec;
static bool dirty;

static struct
{
	uint8_t frame[APRS_DIGI_FRAME_MAX];
	uint16_t len;                     // 0: free
	uint32_t at;
} queue[DIGI_QUEUE];

static struct
{
	uint32_t key;
	uint32_t at;
	bool used;
} seen[DIGI_SEEN];

static struct
{
	bool on;
	bool low;
	bool hot;
	bool cable;
	bool sending;
	bool beaconDue;
	bool noPosition;
	bool waiting;
	uint8_t clear;
	uint32_t lookAt;
	uint32_t checkAt;
	uint32_t beaconAt;
	uint32_t hourAt;
	uint32_t inHour;
	char call[APRS_DIGI_CALL_LEN];
} run;

static aprsDigiStats_t stats;

extern bool spiFlashInitHasFailed;

static uint16_t recordCrc(const digiRecord_t *r)
{
	return m17_crc((const uint8_t *) r, (uint16_t) offsetof(digiRecord_t, crc));
}

static bool textValid(const char *t, size_t size, bool call)
{
	for (size_t i = 0; i < size; i++)
	{
		if (t[i] == 0)
		{
			return true;
		}
		if ((t[i] < ' ') || (t[i] > '~') || (call && ((t[i] == ' ') || ((t[i] >= 'a') && (t[i] <= 'z')))))
		{
			return false;
		}
	}
	return false;                       // no end
}

static bool settingsValid(const aprsDigiSettings_t *s)
{
	for (unsigned i = 0; i < APRS_DIGI_CALLS; i++)
	{
		if (textValid(s->calls[i], sizeof(s->calls[i]), true) == false)
		{
			return false;
		}
	}
	return ((s->freq >= 10000000u) && (s->freq <= 60000000u) && (s->power <= APRS_DIGI_POWERS) && (s->ssid <= 15u) && (s->path <= APRS_DIGI_PATH_WIDE) &&
			(s->distance < APRS_DIGI_DISTANCES) && (s->noPosition <= 1u) && (s->listMode < APRS_DIGI_LISTS) && (s->beacon < APRS_DIGI_BEACONS) &&
			(s->position < APRS_AUTO_POSITIONS) && (s->symbol < APRS_DIGI_SYMBOLS) && (s->beaconWide <= 1u) && (s->perHour < APRS_DIGI_LIMITS) &&
			textValid(s->comment, sizeof(s->comment), false));
}

static void recordDefaults(void)
{
	memset(&rec, 0, sizeof(rec));       // WIDE1-1 only, any distance, no list
	rec.magic = DIGI_MAGIC;
	rec.s.freq = APRS_AUTO_FREQ_DEFAULT;
	rec.s.power = 4u;                   // 750 mW, or what the third level is on this radio
	rec.s.ssid = 1u;
	rec.s.noPosition = 1u;
	rec.s.beacon = 3u;                  // 30 min
	rec.s.position = APRS_AUTO_POS_GPS_OR_FIXED;
	rec.s.perHour = 1u;                 // 120
	strcpy(rec.s.comment, "OpenGD77 digi");
}

void aprsDigiDefaults(void)
{
	recordDefaults();
	dirty = true;
}

void aprsDigiLoad(void)
{
	if ((EEPROM_Read(DIGI_ADDRESS, (uint8_t *) &rec, (int) sizeof(rec)) == false) || (rec.magic != DIGI_MAGIC) ||
			(rec.crc != recordCrc(&rec)) || (settingsValid(&rec.s) == false))
	{
		recordDefaults();           // not written until something is set
	}
	dirty = false;
}

bool aprsDigiSave(void)
{
	if (dirty && (spiFlashInitHasFailed == false))
	{
		rec.crc = recordCrc(&rec);
		if (EEPROM_Write(DIGI_ADDRESS, (uint8_t *) &rec, (int) sizeof(rec)) == false)
		{
			return false;
		}
		dirty = false;
	}
	return true;
}

const aprsDigiSettings_t *aprsDigiGet(void)
{
	return &rec.s;
}

bool aprsDigiSet(const aprsDigiSettings_t *s)
{
	if (settingsValid(s) == false)
	{
		return false;
	}
	if (memcmp(s, &rec.s, sizeof(rec.s)) != 0)
	{
		rec.s = *s;
		dirty = true;
	}
	return true;
}

uint16_t aprsDigiDistanceKm(uint8_t i)
{
	return DISTANCE_KM[(i < APRS_DIGI_DISTANCES) ? i : 0u];
}

uint16_t aprsDigiBeaconMinutes(uint8_t i)
{
	return BEACON_MINUTES[(i < APRS_DIGI_BEACONS) ? i : 0u];
}

uint16_t aprsDigiPerHour(uint8_t i)
{
	return PER_HOUR[(i < APRS_DIGI_LIMITS) ? i : 0u];
}

const char *aprsDigiSymbol(uint8_t i)
{
	return SYMBOLS[(i < APRS_DIGI_SYMBOLS) ? i : 0u];
}

// ---------------------------------------------------------------------------
// Addresses and paths
// ---------------------------------------------------------------------------
static void addressText(const uint8_t *a, char *out) // "TA1ABC-1"
{
	int n = 0;
	unsigned ssid = ((a[6] >> 1) & 0x0Fu);

	for (int i = 0; (i < 6) && ((a[i] >> 1) != ' '); i++)
	{
		out[n++] = (char) (a[i] >> 1);
	}
	out[n] = 0;
	if (ssid != 0u)
	{
		snprintf(&out[n], (APRS_DIGI_CALL_LEN - (size_t) n), "-%u", ssid);
	}
}

static void addressPut(uint8_t *a, const char *text, uint8_t bits)
{
	int i = 0;
	unsigned ssid = 0;

	for (; (i < 6) && (*text != 0) && (*text != '-'); i++)
	{
		a[i] = (uint8_t) (*text++ << 1);
	}
	for (; i < 6; i++)
	{
		a[i] = (uint8_t) (' ' << 1);
	}
	if (*text == '-')
	{
		while ((*++text >= '0') && (*text <= '9'))
		{
			ssid = (ssid * 10u) + (unsigned) (*text - '0');
		}
	}
	a[6] = (uint8_t) (0x60u | ((ssid & 0x0Fu) << 1) | bits);
}

// The bytes the addresses take, 0: this is not a packet
static int addressBytes(const uint8_t *frame, int len)
{
	for (int n = ADDR; n <= len; n += ADDR)
	{
		if ((frame[n - 1] & LAST_BIT) != 0u)
		{
			return (((n >= (2 * ADDR)) && (n <= (10 * ADDR)) && ((n + 2) < len)) ? n : 0);
		}
	}
	return 0;
}

aprsDigiFate_t aprsDigiRoute(const uint8_t *frame, int len, const char *call, uint8_t path, uint8_t *out, int *outLen)
{
	char text[APRS_DIGI_CALL_LEN] = { 0 };
	int end = addressBytes(frame, len);
	int next = 0;
	unsigned total, left;

	*outLen = 0;
	if ((end == 0) || (len > (int) (APRS_DIGI_FRAME_MAX - ADDR)))
	{
		return APRS_DIGI_NOT_ASKED;
	}
	addressText(&frame[ADDR], text);
	if (strcmp(text, call) == 0)
	{
		return APRS_DIGI_OWN;
	}
	for (int a = (2 * ADDR); a < end; a += ADDR)
	{
		if ((frame[a + 6] & HEARD_BIT) == 0u)
		{
			if (next == 0)
			{
				next = a;
			}
			continue;
		}
		addressText(&frame[a], text);
		if (strcmp(text, call) == 0)
		{
			return APRS_DIGI_OWN;
		}
	}
	if (next == 0)
	{
		return APRS_DIGI_NOT_ASKED;
	}

	memcpy(out, frame, (size_t) len);
	*outLen = len;
	addressText(&frame[next], text);
	if (strcmp(text, call) == 0)               // by name
	{
		out[next + 6] |= HEARD_BIT;
		return APRS_DIGI_WAITS;
	}

	// "WIDE2-1": the 2 is what was asked for, the 1 what is left of it
	left = ((frame[next + 6] >> 1) & 0x0Fu);
	total = (unsigned) (text[4] - '0');
	if ((strncmp(text, "WIDE", 4) != 0) || (total < 1u) || (total > 7u) || ((text[5] != '-') && (text[5] != 0)) || (left == 0u))
	{
		*outLen = 0;
		return APRS_DIGI_NOT_MINE;
	}
	if ((total > 2u) || (left > total))
	{
		*outLen = 0;
		return APRS_DIGI_TOO_LONG;
	}
	if ((total == 2u) && (path != APRS_DIGI_PATH_WIDE))
	{
		*outLen = 0;
		return APRS_DIGI_NOT_MINE;
	}
	if ((left == 1u) || (end >= (10 * ADDR)))  // the last one of them, or no room for one more name
	{
		if (left == 1u)
		{
			addressPut(&out[next], call, (uint8_t) (HEARD_BIT | (frame[next + 6] & LAST_BIT)));
		}
		else
		{
			out[next + 6] = (uint8_t) ((frame[next + 6] & ~0x1Eu) | ((left - 1u) << 1));
		}
		return APRS_DIGI_WAITS;
	}
	memmove(&out[next + ADDR], &out[next], (size_t) (len - next));
	addressPut(&out[next], call, HEARD_BIT);
	out[next + ADDR + 6] = (uint8_t) ((frame[next + 6] & ~0x1Eu) | ((left - 1u) << 1));
	*outLen = len + ADDR;
	return APRS_DIGI_WAITS;
}

// The same packet by another way has the same sender, destination and text
static uint32_t packetKey(const uint8_t *frame, int len, int end)
{
	uint32_t h = 2166136261u;

	for (int i = 0; i < len; i++)
	{
		uint8_t c = frame[i];

		if ((i == 6) || ((i >= (2 * ADDR)) && (i < end)))
		{
			continue;
		}
		if (i == (ADDR + 6))
		{
			c &= 0x1Eu;                        // its SSID, not the bits around it
		}
		h = (h ^ c) * 16777619u;
	}
	return h;
}

static bool seenBefore(uint32_t key, uint32_t now, bool remember)
{
	int place = 0;

	for (unsigned i = 0; i < DIGI_SEEN; i++)
	{
		if (seen[i].used && ((now - seen[i].at) >= DIGI_TWICE_MS))
		{
			seen[i].used = false;
		}
		if (seen[i].used && (seen[i].key == key))
		{
			return true;
		}
		if ((seen[i].used == false) || (seen[place].used && ((now - seen[i].at) > (now - seen[place].at))))
		{
			place = (int) i;
		}
	}
	if (remember)
	{
		seen[place].key = key;
		seen[place].at = now;
		seen[place].used = true;
	}
	return false;
}

// "TA1ABC" in the list is that station with any SSID, "TA1ABC-9" only that one
static bool isListed(const char *from)
{
	for (unsigned i = 0; i < APRS_DIGI_CALLS; i++)
	{
		const char *c = rec.s.calls[i];
		size_t n = strlen(c);

		if ((n != 0u) && ((strcmp(c, from) == 0) || ((strchr(c, '-') == NULL) && (strncmp(c, from, n) == 0) && (from[n] == '-'))))
		{
			return true;
		}
	}
	return false;
}

static aprsDigiFate_t judge(const uint8_t *frame, int len, const char *info)
{
	static uint8_t out[APRS_DIGI_FRAME_MAX];
	uint32_t now = ticksGetMillis();
	uint32_t key;
	double km = 0.0;
	int outLen;
	int where = uiAprsPacketDistance(info, &km);
	aprsDigiFate_t fate = aprsDigiRoute(frame, len, run.call, rec.s.path, out, &outLen);

	stats.km = (int16_t) ((where == 2) ? ((km > 30000.0) ? 30000 : (int) (km + 0.5)) : -1);
	if (fate != APRS_DIGI_WAITS)
	{
		return fate;
	}
	if ((rec.s.listMode != APRS_DIGI_LIST_OFF) && (isListed(stats.from) != (rec.s.listMode == APRS_DIGI_LIST_ONLY)))
	{
		return APRS_DIGI_LISTED;
	}
	if ((where == 0) && (rec.s.noPosition == 0u))
	{
		return APRS_DIGI_NO_PLACE;
	}
	if ((where != 0) && (aprsDigiDistanceKm(rec.s.distance) != 0u))
	{
		if (where == 1)
		{
			return APRS_DIGI_NO_PLACE;
		}
		if (km > (double) aprsDigiDistanceKm(rec.s.distance))
		{
			return APRS_DIGI_FAR;
		}
	}
	key = packetKey(frame, len, addressBytes(frame, len));
	if (seenBefore(key, now, false))
	{
		return APRS_DIGI_TWICE;
	}
	for (unsigned i = 0; i < DIGI_QUEUE; i++)
	{
		if (queue[i].len == 0u)
		{
			memcpy(queue[i].frame, out, (size_t) outLen);
			queue[i].len = (uint16_t) outLen;
			queue[i].at = now;
			(void) seenBefore(key, now, true);
			return APRS_DIGI_WAITS;
		}
	}
	return APRS_DIGI_FULL;
}

void aprsDigiHeard(const uint8_t *frame, int len, const char *info)
{
	if ((run.on == false) || (addressBytes(frame, len) == 0))
	{
		return;
	}
	stats.heard++;
	addressText(&frame[ADDR], stats.from);
	stats.fate = judge(frame, len, info);
}

// ---------------------------------------------------------------------------
// Running
// ---------------------------------------------------------------------------
void aprsDigiCall(char *out, size_t len)
{
	char name[16];

	codeplugGetRadioName(name);
	aprsCallCut(name);
	if (rec.s.ssid != 0u)
	{
		snprintf(out, len, "%s-%u", name, (unsigned) rec.s.ssid);
	}
	else
	{
		snprintf(out, len, "%s", name);
	}
}

aprsDigiStart_t aprsDigiStart(void)
{
	uint32_t now = ticksGetMillis();
	char call[APRS_DIGI_CALL_LEN];

	aprsDigiCall(call, sizeof(call));
	if (aprsCallIsOne(call) == false)
	{
		return APRS_DIGI_NO_CALL;
	}
	if (aprsDigiFreqOk(rec.s.freq) == false)
	{
		return APRS_DIGI_NO_FREQ;
	}
	if (aprsAutoBlocked() == APRS_AUTO_BLOCK_HOTSPOT)
	{
		return APRS_DIGI_HOTSPOT;
	}
	if (batteryIsLowWarning())
	{
		return APRS_DIGI_LOW;
	}
	memset(&run, 0, sizeof(run));
	memset(&stats, 0, sizeof(stats));
	memset(queue, 0, sizeof(queue));
	memset(seen, 0, sizeof(seen));
	stats.km = -1;
	memcpy(run.call, call, sizeof(run.call));
	run.on = true;
	run.hourAt = now;
	run.lookAt = run.checkAt = now;
	run.beaconAt = now + DIGI_FIRST_MS;
	aprsDigiListen(rec.s.freq);
	return APRS_DIGI_STARTED;
}

void aprsDigiStop(void)
{
	run.on = false;
	run.low = false;
}

bool aprsDigiIsOn(void)
{
	return run.on;
}

bool aprsDigiStoppedLow(void)
{
	return run.low;
}

const aprsDigiStats_t *aprsDigiStats(void)
{
	return &stats;
}

static bool isLimited(void)
{
	unsigned limit = aprsDigiPerHour(rec.s.perHour);

	return ((limit != 0u) && (run.inHour >= limit));
}

aprsDigiState_t aprsDigiState(void)
{
	if (run.on == false)
	{
		return APRS_DIGI_OFF;
	}
	if (run.sending)
	{
		return APRS_DIGI_SENDS;
	}
	if (run.cable)
	{
		return APRS_DIGI_CABLE;
	}
	if (run.hot)
	{
		return APRS_DIGI_HOT;
	}
	if (isLimited())
	{
		return APRS_DIGI_LIMIT;
	}
	return (run.waiting ? APRS_DIGI_BUSY : APRS_DIGI_LISTENS);
}

int32_t aprsDigiBeaconSeconds(void)
{
	int32_t left = (int32_t) (run.beaconAt - ticksGetMillis());

	if ((rec.s.beacon == 0u) || (run.on == false))
	{
		return -1;
	}
	return (run.noPosition ? -2 : ((left <= 0) ? 0 : ((left + 999) / 1000)));
}

// "!4100.50N/02900.25E#comment". 0: no position to give
static int beaconFrame(uint8_t *out)
{
	double lat, lon;
	int n = 0;
	int la, lo;
	const char *symbol = aprsDigiSymbol(rec.s.symbol);

	if (aprsDigiPosition(rec.s.position, &lat, &lon) == false)
	{
		return 0;
	}
	addressPut(&out[0], "APOG77", 0x80u);          // a command: the destination has that bit, the sender not
	addressPut(&out[ADDR], run.call, ((rec.s.beaconWide != 0u) ? 0u : LAST_BIT));
	n = (2 * ADDR);
	if (rec.s.beaconWide != 0u)
	{
		addressPut(&out[n], "WIDE2-1", LAST_BIT);
		n += ADDR;
	}
	out[n++] = 0x03u;
	out[n++] = 0xF0u;
	la = (int) (((lat < 0.0) ? -lat : lat) * 6000.0 + 0.5);
	lo = (int) (((lon < 0.0) ? -lon : lon) * 6000.0 + 0.5);
	return n + snprintf((char *) &out[n], (APRS_DIGI_FRAME_MAX - (size_t) n), "!%02d%02d.%02d%c%c%03d%02d.%02d%c%c%s",
			(la / 6000), ((la / 100) % 60), (la % 100), ((lat < 0.0) ? 'S' : 'N'), symbol[0],
			(lo / 6000), ((lo / 100) % 60), (lo % 100), ((lon < 0.0) ? 'W' : 'E'), symbol[1], rec.s.comment);
}

static int oldestWaiting(void)
{
	int first = -1;

	for (int i = 0; i < (int) DIGI_QUEUE; i++)
	{
		if ((queue[i].len != 0u) && ((first < 0) || ((int32_t) (queue[i].at - queue[first].at) < 0)))
		{
			first = i;
		}
	}
	return first;
}

void aprsDigiTick(void)
{
	uint32_t now = ticksGetMillis();
	int next;

	if (run.on == false)
	{
		return;
	}
	if (run.sending)
	{
		if (aprsDigiSending())
		{
			return;
		}
		run.sending = false;
		run.lookAt = now + (4u * DIGI_BUSY_MS);     // the others hear its end too
		aprsDigiListen(rec.s.freq);
	}
	if ((now - run.hourAt) >= DIGI_HOUR_MS)
	{
		run.hourAt = now;
		run.inHour = 0u;
	}
	for (unsigned i = 0; i < DIGI_QUEUE; i++)
	{
		if ((queue[i].len != 0u) && ((now - queue[i].at) >= DIGI_LATE_MS))
		{
			queue[i].len = 0u;
			stats.fate = APRS_DIGI_LATE;
		}
	}
	if ((int32_t) (now - run.checkAt) >= 0)
	{
		int t = getTemperature();

		run.checkAt = now + DIGI_LOOK_MS;
		if (batteryIsLowWarning())
		{
			run.low = true;
			run.on = false;                        // its page says why
			return;
		}
		run.hot = (t >= (run.hot ? DIGI_COOL : DIGI_HOT));
		run.cable = (aprsAutoBlocked() != APRS_AUTO_BLOCK_NONE);
		if (rec.s.beacon != 0u)
		{
			double lat, lon;

			run.noPosition = (aprsDigiPosition(rec.s.position, &lat, &lon) == false);
			if ((int32_t) (now - run.beaconAt) >= 0)
			{
				run.beaconDue = (run.noPosition == false);
			}
		}
	}

	next = oldestWaiting();
	run.waiting = ((next >= 0) || run.beaconDue);
	if ((run.waiting == false) || run.hot || run.cable || isLimited())
	{
		run.clear = 0u;
		return;
	}
	if ((int32_t) (now - run.lookAt) < 0)
	{
		return;
	}
	run.lookAt = now + DIGI_BUSY_MS;
	if (aprsDigiRadioFree() == false)
	{
		run.clear = 0u;
		run.lookAt = now + DIGI_BUSY_MS + (now % 97u);
		return;
	}
	if (++run.clear < DIGI_CLEAR_READS)
	{
		return;
	}
	run.clear = 0u;

	if (next >= 0)
	{
		if (aprsDigiSend(queue[next].frame, queue[next].len, rec.s.power))
		{
			run.sending = true;
			run.inHour++;
			stats.repeated++;
			stats.fate = APRS_DIGI_REPEATED;
			queue[next].len = 0u;
		}
	}
	else
	{
		static uint8_t frame[APRS_DIGI_FRAME_MAX];
		int len = beaconFrame(frame);

		if ((len == 0) || aprsDigiSend(frame, len, rec.s.power))
		{
			run.sending = (len != 0);
			run.inHour += (len != 0);
			stats.beacons += (len != 0);
			run.beaconDue = false;
			run.beaconAt = now + ((uint32_t) aprsDigiBeaconMinutes(rec.s.beacon) * 60000u * batteryTimeAprsFactor());
		}
	}
}
