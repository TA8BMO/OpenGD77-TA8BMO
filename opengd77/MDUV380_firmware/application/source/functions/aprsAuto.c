/*
 * Copyright (C) 2026 TA8BMO
 *
 * Automatic APRS (TA8BMO, v2.1): the settings, their record and when to send. See aprsAuto.h.
 *
 * Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.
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
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING,
 * BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT
 * SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE
 * OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 */
#include <string.h>
#include <stddef.h>
#include "functions/aprsAuto.h"
#include "functions/batteryTime.h"
#include "functions/settings.h"
#include "functions/ticks.h"
#include "functions/rfM17.h"      // m17_crc()
#include "hardware/EEPROM.h"

#define AUTO_ADDRESS          0x6160      // after digKeys_t (digModes.c); the next one in use is the Morse log, 0x6400
#define AUTO_MAGIC            0x31504141u // "AAP1"
#define AUTO_FIRST_MS         60000u      // after switching on, or a change: the first one
#define AUTO_LOOK_MS          500u        // the radio in use: look again
#define AUTO_RETRY_MS         5000u       // the APRS frequency busy: again after this, then twice, three and four times it
#define AUTO_RETRY_MULT_MAX   4u
#define AUTO_HAND_MS          10000u      // one asked for by hand: given up after this
#define AUTO_HAND_RETRY_MS    1500u

typedef struct
{
	uint32_t magic;
	aprsAutoSettings_t s;
	uint16_t spare;
	uint16_t crc;
} autoRecord_t;

_Static_assert((sizeof(aprsAutoSettings_t) == 12u) && (sizeof(autoRecord_t) == 20u) && ((AUTO_ADDRESS + sizeof(autoRecord_t)) <= 0x6400u),
		"autoRecord_t: not the size or the place the flash has");

static const uint16_t INTERVAL_MINUTES[APRS_AUTO_INTERVALS] = { 10, 30, 60, 120, 180, 360, 720, 1440 };
static const uint16_t WAIT_SECONDS[APRS_AUTO_WAITS] = { 30, 60, 120, 300 };

static autoRecord_t rec;
static bool dirty = false;

static struct
{
	bool armed;           // next is set
	bool waiting;         // busySince is set
	bool noPosition;
	uint8_t tries;        // that found the APRS frequency busy
	uint32_t next;        // when the next one is due
	uint32_t lookAt;      // when to look again, once it is
	uint32_t busySince;   // something has been in its way since
	aprsAutoLast_t last;
} run;

static struct
{
	bool wanted;
	uint32_t since;
	uint32_t lookAt;
} hand;

static uint32_t sentAt;               // the last one that went (run.last)

extern bool spiFlashInitHasFailed;

static uint16_t recordCrc(const autoRecord_t *r)
{
	return m17_crc((const uint8_t *) r, (uint16_t) offsetof(autoRecord_t, crc));
}

static bool settingsValid(const aprsAutoSettings_t *s)
{
	return ((s->freq >= 10000000u) && (s->freq <= 60000000u) && (s->on <= 1u) && (s->interval < APRS_AUTO_INTERVALS) &&
			(s->freqBusy <= APRS_AUTO_SEND) && (s->chanBusy <= APRS_AUTO_SKIP) && (s->maxWait < APRS_AUTO_WAITS) &&
			(s->position < APRS_AUTO_POSITIONS) && (s->profile <= APRS_AUTO_PROFILES) && (s->power <= APRS_AUTO_POWERS));
}

static void recordDefaults(void)
{
	memset(&rec, 0, sizeof(rec));       // off; waits when busy; the built-in profile; the radio's power
	rec.magic = AUTO_MAGIC;
	rec.s.freq = APRS_AUTO_FREQ_DEFAULT;
	rec.s.interval = 1u;                // 30 min
	rec.s.maxWait = 2u;                 // 2 min
	rec.s.position = APRS_AUTO_POS_GPS_OR_FIXED;
}

static void runReset(void)
{
	aprsAutoLast_t last = run.last;

	memset(&run, 0, sizeof(run));
	run.last = last;
}

void aprsAutoDefaults(void)
{
	recordDefaults();
	runReset();
	dirty = true;
}

void aprsAutoLoad(void)
{
	if ((EEPROM_Read(AUTO_ADDRESS, (uint8_t *) &rec, (int) sizeof(rec)) == false) || (rec.magic != AUTO_MAGIC) ||
			(rec.crc != recordCrc(&rec)) || (settingsValid(&rec.s) == false))
	{
		recordDefaults();           // not written until something is set
	}
	dirty = false;
	runReset();
}

bool aprsAutoSave(void)
{
	if (dirty && (spiFlashInitHasFailed == false))
	{
		rec.crc = recordCrc(&rec);
		if (EEPROM_Write(AUTO_ADDRESS, (uint8_t *) &rec, (int) sizeof(rec)) == false)
		{
			return false;
		}
		dirty = false;
	}
	return true;
}

const aprsAutoSettings_t *aprsAutoGet(void)
{
	return &rec.s;
}

bool aprsAutoSet(const aprsAutoSettings_t *s)
{
	if (settingsValid(s) == false)
	{
		return false;
	}
	if (memcmp(s, &rec.s, sizeof(rec.s)) != 0)
	{
		rec.s = *s;
		dirty = true;
		runReset();
	}
	return true;
}

uint16_t aprsAutoIntervalMinutes(uint8_t i)
{
	return INTERVAL_MINUTES[(i < APRS_AUTO_INTERVALS) ? i : 0u];
}

uint16_t aprsAutoWaitSeconds(uint8_t i)
{
	return WAIT_SECONDS[(i < APRS_AUTO_WAITS) ? i : 0u];
}

uint32_t aprsAutoSecondsLeft(void)
{
	int32_t left = (int32_t) (run.next - ticksGetMillis());

	return (((rec.s.on == 0u) || (run.armed == false) || (left <= 0)) ? 0u : (((uint32_t) left + 999u) / 1000u));
}

bool aprsAutoWaitsForPosition(void)
{
	return run.noPosition;
}

uint32_t aprsAutoSentSecondsAgo(void)
{
	return ((ticksGetMillis() - sentAt) / 1000u);
}

aprsAutoLast_t aprsAutoLast(void)
{
	return run.last;
}

// This one is over, sent or not: the next at its own time, two or four times that with a low battery (at most 4 days away,
// under the 24.8 days int32_t holds)
static void turnOver(uint32_t now, aprsAutoLast_t how)
{
	run.last = how;
	if (how == APRS_AUTO_LAST_SENT)
	{
		sentAt = now;
	}
	run.next = now + ((uint32_t) aprsAutoIntervalMinutes(rec.s.interval) * 60000u * batteryTimeAprsFactor());
	run.waiting = false;
	run.noPosition = false;
	run.tries = 0;
}

// The channel or the APRS frequency is in use. True: this one is given up
static bool busyTooLong(uint32_t now, bool skip)
{
	if (run.waiting == false)
	{
		run.waiting = true;
		run.busySince = now;
	}
	return (skip || ((now - run.busySince) >= ((uint32_t) aprsAutoWaitSeconds(rec.s.maxWait) * 1000u)));
}

void aprsAutoSendNow(void)
{
	hand.wanted = true;
	hand.since = hand.lookAt = ticksGetMillis();
}

aprsAutoState_t aprsAutoState(void)
{
	if (aprsAutoIsTransmitting())
	{
		return APRS_AUTO_IS_SENDING;
	}
	if (rec.s.on == 0u)
	{
		return APRS_AUTO_IS_OFF;
	}
	return ((run.armed && (aprsAutoSecondsLeft() == 0u)) ? APRS_AUTO_IS_WAITING : APRS_AUTO_IS_ON);
}

static void handOver(aprsAutoHand_t how)
{
	hand.wanted = false;
	aprsAutoHandResult(how);
}

// The one asked for by hand. The user waits for it: no long waits, and a reason when it does not go.
static void handTick(uint32_t now)
{
	aprsAutoSettings_t s = rec.s;

	if ((int32_t) (now - hand.lookAt) < 0)
	{
		return;
	}
	switch (aprsAutoBlocked())
	{
		case APRS_AUTO_BLOCK_CABLE:
			handOver(APRS_HAND_CABLE);
			return;
		case APRS_AUTO_BLOCK_HOTSPOT:
			handOver(APRS_HAND_HOTSPOT);
			return;
		default:
			break;
	}
	if (aprsAutoHasPosition(&s) == false)
	{
		handOver(APRS_HAND_NO_POSITION);
		return;
	}
	if ((now - hand.since) >= AUTO_HAND_MS)
	{
		handOver(APRS_HAND_BUSY);
		return;
	}
	if (aprsAutoRadioState() != APRS_AUTO_RADIO_FREE)
	{
		return;
	}

	s.freqBusy = APRS_AUTO_WAIT;
	switch (aprsAutoTransmit(&s))
	{
		case APRS_AUTO_SENT:
			if (rec.s.on != 0u)
			{
				run.armed = true;
				turnOver(ticksGetMillis(), APRS_AUTO_LAST_SENT); // the automatic one counts from here
				run.lookAt = run.next;
			}
			handOver(APRS_HAND_SENT);
			break;
		case APRS_AUTO_FREQ_BUSY:
			hand.lookAt = ticksGetMillis() + AUTO_HAND_RETRY_MS;
			break;
		case APRS_AUTO_LATER:
			hand.wanted = false;              // the PTT: the user has something else to do
			break;
		default:
			handOver(APRS_HAND_REFUSED);
			break;
	}
}

void aprsAutoTick(void)
{
	uint32_t now;

	if (hand.wanted)
	{
		handTick(ticksGetMillis());
		return;
	}
	if (rec.s.on == 0u)
	{
		return;
	}
	now = ticksGetMillis();
	if (run.armed == false)
	{
		run.armed = true;
		run.next = now + AUTO_FIRST_MS;
		run.lookAt = run.next;
		return;
	}
	if (((int32_t) (now - run.next) < 0) || ((int32_t) (now - run.lookAt) < 0))
	{
		return;
	}
	run.lookAt = now + AUTO_LOOK_MS;

	// Not with the cable in (unless it is the Link's), nor as a hotspot: this one is left out, the next has its own time
	switch (aprsAutoBlocked())
	{
		case APRS_AUTO_BLOCK_CABLE:
			turnOver(now, APRS_AUTO_LAST_CABLE);
			return;
		case APRS_AUTO_BLOCK_HOTSPOT:
			turnOver(now, APRS_AUTO_LAST_HOTSPOT);
			return;
		default:
			break;
	}

	// No position yet: there is nothing to say, however long it takes
	run.noPosition = (aprsAutoHasPosition(&rec.s) == false);
	if (run.noPosition)
	{
		return;
	}

	switch (aprsAutoRadioState())
	{
		case APRS_AUTO_RADIO_NOT_NOW:         // the user has the radio: a menu, the PTT
			return;
		case APRS_AUTO_RADIO_CHANNEL_BUSY:
			if (busyTooLong(now, (rec.s.chanBusy == APRS_AUTO_SKIP)))
			{
				turnOver(now, APRS_AUTO_LAST_BUSY);
			}
			return;
		default:
			break;
	}

	switch (aprsAutoTransmit(&rec.s))
	{
		case APRS_AUTO_SENT:
			turnOver(now, APRS_AUTO_LAST_SENT);
			break;
		case APRS_AUTO_FREQ_BUSY:
			now = ticksGetMillis();           // the look took up to two seconds
			if (busyTooLong(now, (rec.s.freqBusy == APRS_AUTO_SKIP)))
			{
				turnOver(now, APRS_AUTO_LAST_BUSY);
				break;
			}
			if (run.tries < AUTO_RETRY_MULT_MAX)
			{
				run.tries++;
			}
			// Every look takes the radio off its channel: they are spaced out
			run.lookAt = now + (AUTO_RETRY_MS * run.tries);
			break;
		case APRS_AUTO_LATER:
			run.lookAt = ticksGetMillis() + AUTO_RETRY_MS;
			break;
		default:
			turnOver(now, APRS_AUTO_LAST_REFUSED);
			break;
	}
}
