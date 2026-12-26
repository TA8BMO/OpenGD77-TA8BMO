/*
 * Copyright (C) 2026 TA8BMO
 *
 * APRS digipeater (TA8BMO, v2.1): its settings, its rules and what it has done.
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
#ifndef _OPENGD77_APRSDIGI_H_
#define _OPENGD77_APRSDIGI_H_

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

// The APRS digipeater: on a frequency of its own, what is heard goes out again when the rules below let it.
// It works only while its page is open and switched on (uiAprsDigi.c); aprs.c has the radio's side.

#define APRS_DIGI_CALLS        8u
#define APRS_DIGI_CALL_LEN     10u    // "TA1ABC-15" and a zero
#define APRS_DIGI_COMMENT      33u
#define APRS_DIGI_POWERS       9u     // power levels, 50 mW up; 0: what the radio is set to
#define APRS_DIGI_DISTANCES    6u     // 0: no limit
#define APRS_DIGI_BEACONS      5u     // 0: none
#define APRS_DIGI_LIMITS       4u     // the last: no limit
#define APRS_DIGI_SYMBOLS      8u
#define APRS_DIGI_FRAME_MAX    264u   // the longest the decoder gives, one more address, less the two bytes of its check

enum { APRS_DIGI_PATH_FILL = 0 /* WIDE1-1 */, APRS_DIGI_PATH_WIDE /* and WIDE2 */ };
enum { APRS_DIGI_LIST_OFF = 0, APRS_DIGI_LIST_ONLY, APRS_DIGI_LIST_EXCEPT, APRS_DIGI_LISTS };

typedef struct
{
	uint32_t freq;        // 10 Hz units
	uint8_t  power;       // 1 .. APRS_DIGI_POWERS: that level less one, 0: the radio's
	uint8_t  ssid;        // 0 .. 15
	uint8_t  path;
	uint8_t  distance;    // aprsDigiDistanceKm()
	uint8_t  noPosition;  // packets that carry no position: 1 repeated too
	uint8_t  listMode;
	uint8_t  beacon;      // aprsDigiBeaconMinutes()
	uint8_t  position;    // of the beacon, as automatic APRS has it: APRS_AUTO_POS_GPS ..
	uint8_t  symbol;      // aprsDigiSymbol()
	uint8_t  beaconWide;  // the beacon by way of WIDE2-1
	uint8_t  perHour;     // aprsDigiPerHour()
	uint8_t  spare;
	char     calls[APRS_DIGI_CALLS][APRS_DIGI_CALL_LEN];
	char     comment[APRS_DIGI_COMMENT];
	uint8_t  spare2[3];
} aprsDigiSettings_t;

void aprsDigiLoad(void);
void aprsDigiDefaults(void);
bool aprsDigiSave(void);
const aprsDigiSettings_t *aprsDigiGet(void);
bool aprsDigiSet(const aprsDigiSettings_t *s);   // false: a value out of range, nothing taken
uint16_t aprsDigiDistanceKm(uint8_t i);
uint16_t aprsDigiBeaconMinutes(uint8_t i);
uint16_t aprsDigiPerHour(uint8_t i);             // 0: no limit
const char *aprsDigiSymbol(uint8_t i);           // the table and the code

// What became of a packet
typedef enum
{
	APRS_DIGI_NONE = 0,   // nothing heard yet
	APRS_DIGI_REPEATED,
	APRS_DIGI_WAITS,      // it goes out as soon as the frequency is free
	APRS_DIGI_OWN,        // from here, or it has been through here
	APRS_DIGI_NOT_ASKED,  // no digipeater is asked for (any more)
	APRS_DIGI_NOT_MINE,   // another one is, or one this one is not set to be
	APRS_DIGI_TOO_LONG,   // WIDE3 and more
	APRS_DIGI_TWICE,      // the same one, within half a minute
	APRS_DIGI_FAR,
	APRS_DIGI_NO_PLACE,   // no position in it, or this radio has none to measure from
	APRS_DIGI_LISTED,     // the list says no
	APRS_DIGI_FULL,       // too many are waiting
	APRS_DIGI_LATE        // the frequency stayed busy
} aprsDigiFate_t;

typedef enum
{
	APRS_DIGI_OFF = 0,
	APRS_DIGI_LISTENS,
	APRS_DIGI_BUSY,       // something to send, the frequency in use
	APRS_DIGI_SENDS,
	APRS_DIGI_CABLE,      // the USB cable is in and no Link session is open
	APRS_DIGI_HOT,
	APRS_DIGI_LIMIT       // as many as it may in an hour
} aprsDigiState_t;

typedef enum { APRS_DIGI_STARTED = 0, APRS_DIGI_NO_CALL, APRS_DIGI_NO_FREQ, APRS_DIGI_HOTSPOT, APRS_DIGI_LOW } aprsDigiStart_t;

typedef struct
{
	uint32_t heard;
	uint32_t repeated;
	uint32_t beacons;
	aprsDigiFate_t fate;          // of the last one
	char from[APRS_DIGI_CALL_LEN];
	int16_t km;                   // to it, -1 not known
} aprsDigiStats_t;

aprsDigiStart_t aprsDigiStart(void);
void aprsDigiStop(void);
bool aprsDigiIsOn(void);
bool aprsDigiStoppedLow(void);                   // it switched itself off: the battery
aprsDigiState_t aprsDigiState(void);
const aprsDigiStats_t *aprsDigiStats(void);
int32_t aprsDigiBeaconSeconds(void);             // to the next one; -1: none, -2: no position
void aprsDigiCall(char *out, size_t len);        // "TA1ABC-1"
void aprsDigiHeard(const uint8_t *frame, int len, const char *info); // a good one, without its check. info: a position in it readable
void aprsDigiTick(void);                         // the main loop

// How a frame goes on, by its path alone: APRS_DIGI_WAITS and the new frame in out, or why not
aprsDigiFate_t aprsDigiRoute(const uint8_t *frame, int len, const char *call, uint8_t path, uint8_t *out, int *outLen);

// The radio's side: aprs.c
bool aprsDigiRadioFree(void);                    // nothing on the frequency, and no PTT
bool aprsDigiSend(const uint8_t *frame, int len, uint8_t power);
bool aprsDigiSending(void);
void aprsDigiListen(uint32_t freq);              // on its frequency
bool aprsDigiFreqOk(uint32_t freq);
bool aprsDigiPosition(uint8_t mode, double *lat, double *lon);
int  uiAprsPacketDistance(const char *info, double *km); // uiTxScreen.c. 0: no position in it, 1: this radio has none, 2: km

#endif
