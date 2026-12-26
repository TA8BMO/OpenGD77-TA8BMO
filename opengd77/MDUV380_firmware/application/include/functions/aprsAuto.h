/*
 * Copyright (C) 2026 TA8BMO
 *
 * Automatic APRS (TA8BMO, v2.1): the radio's position on a frequency of its own, every so often, whatever channel, mode
 * or scan the radio is on. Apart from the channel's own beacon (aprs.c), whose settings it leaves alone.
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
#ifndef _OPENGD77_APRSAUTO_H_
#define _OPENGD77_APRSAUTO_H_

#include <stdint.h>
#include <stdbool.h>

#define APRS_AUTO_INTERVALS       8u   // 10 min .. 24 h
#define APRS_AUTO_WAITS           4u   // 30 s .. 5 min
#define APRS_AUTO_PROFILES        8u   // the codeplug's APRS configurations; 0: the built-in one
#define APRS_AUTO_POWERS          9u   // power levels, 50 mW up; 0: what the radio is set to
#define APRS_AUTO_FREQ_DEFAULT    14480000u

enum { APRS_AUTO_WAIT = 0, APRS_AUTO_SKIP, APRS_AUTO_SEND };             // when busy (SEND: the APRS frequency only)
enum { APRS_AUTO_POS_GPS = 0, APRS_AUTO_POS_GPS_OR_FIXED, APRS_AUTO_POS_FIXED, APRS_AUTO_POSITIONS };

typedef struct
{
	uint32_t freq;       // 10 Hz units
	uint8_t  on;
	uint8_t  interval;   // aprsAutoIntervalMinutes()
	uint8_t  freqBusy;   // APRS_AUTO_WAIT, _SKIP or _SEND
	uint8_t  chanBusy;   // APRS_AUTO_WAIT or _SKIP: never over a call that is being heard
	uint8_t  maxWait;    // aprsAutoWaitSeconds()
	uint8_t  position;
	uint8_t  profile;    // 1 .. APRS_AUTO_PROFILES, 0: the built-in one
	uint8_t  power;      // 1 .. APRS_AUTO_POWERS: that level less one, 0: the radio's
} aprsAutoSettings_t;

typedef enum
{
	APRS_AUTO_LAST_NONE = 0,
	APRS_AUTO_LAST_SENT,
	APRS_AUTO_LAST_BUSY,       // waited as long as it may
	APRS_AUTO_LAST_CABLE,      // the USB cable is in and no Link session is open
	APRS_AUTO_LAST_HOTSPOT,
	APRS_AUTO_LAST_REFUSED     // no callsign, or not a frequency the radio may send on
} aprsAutoLast_t;

void aprsAutoLoad(void);                  // with the settings
void aprsAutoDefaults(void);              // with their reset
bool aprsAutoSave(void);                  // written only when something changed
const aprsAutoSettings_t *aprsAutoGet(void);
bool aprsAutoSet(const aprsAutoSettings_t *s);   // false: a value out of range, nothing taken
uint16_t aprsAutoIntervalMinutes(uint8_t i);
uint16_t aprsAutoWaitSeconds(uint8_t i);

// A position now, by hand (SK1+2, a shortcut), with these settings whether the automatic ones are on or not. It goes out as
// soon as the radio is free, and aprsAutoHandResult() is told when it does not.
typedef enum { APRS_HAND_SENT = 0, APRS_HAND_BUSY, APRS_HAND_CABLE, APRS_HAND_HOTSPOT, APRS_HAND_NO_POSITION, APRS_HAND_REFUSED } aprsAutoHand_t;
void aprsAutoSendNow(void);
void aprsAutoHandResult(aprsAutoHand_t how);   // uiKeyShortcuts.c

// For the sign in the header
typedef enum { APRS_AUTO_IS_OFF = 0, APRS_AUTO_IS_ON, APRS_AUTO_IS_WAITING /* due, or no position */, APRS_AUTO_IS_SENDING } aprsAutoState_t;
aprsAutoState_t aprsAutoState(void);

void aprsAutoTick(void);                  // the main loop
uint32_t aprsAutoSecondsLeft(void);       // to the next one; 0: due, waiting for its moment
bool aprsAutoWaitsForPosition(void);
aprsAutoLast_t aprsAutoLast(void);
uint32_t aprsAutoSentSecondsAgo(void); // when aprsAutoLast() is APRS_AUTO_LAST_SENT

// What the radio is doing, and the transmission itself: aprs.c
typedef enum { APRS_AUTO_BLOCK_NONE = 0, APRS_AUTO_BLOCK_CABLE, APRS_AUTO_BLOCK_HOTSPOT } aprsAutoBlock_t;
typedef enum { APRS_AUTO_RADIO_FREE = 0, APRS_AUTO_RADIO_CHANNEL_BUSY, APRS_AUTO_RADIO_NOT_NOW } aprsAutoRadio_t;
typedef enum { APRS_AUTO_SENT = 0, APRS_AUTO_FREQ_BUSY, APRS_AUTO_REFUSED, APRS_AUTO_LATER /* the PTT was pressed */ } aprsAutoResult_t;
aprsAutoBlock_t aprsAutoBlocked(void);
aprsAutoRadio_t aprsAutoRadioState(void);
bool aprsAutoHasPosition(const aprsAutoSettings_t *s);
aprsAutoResult_t aprsAutoTransmit(const aprsAutoSettings_t *s);
bool aprsAutoIsTransmitting(void);        // off its channel for one: no scan step, no key meanwhile

#endif
