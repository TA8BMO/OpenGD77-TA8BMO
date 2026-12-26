/*
 * Copyright (C) 2026 TA8BMO
 *
 * Repeater list in the external flash (TA8BMO, v2.1): written by the Web CPS, read by the radio.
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
#ifndef _OPENGD77_RPTLIST_H_
#define _OPENGD77_RPTLIST_H_

#include <stdint.h>
#include <stdbool.h>

// The repeater list the Web CPS writes into the external flash, below the APRS messages. The radio only reads it.
#define RPT_LIST_START    0xD56000u
#define RPT_LIST_SIZE     0x10000u
#define RPT_LIST_FIRST    64u            // the first record is there, after the header
#define RPT_LIST_MAX      1636

#define RPT_WIDE_KNOWN    0x01u          // flags: the list gives the bandwidth of an FM one
#define RPT_WIDE          0x02u          //        and it is 25 kHz
#define RPT_MODULE_SHIFT  4u             //        D-STAR module: 1 A .. 4 D, 0 not given
#define RPT_MODULE_MASK   7u
#define RPT_NO_CODE       0xFFFFu

typedef struct
{
	uint32_t magic;
	uint16_t count;
	uint16_t recordSize;
	char     name[16];                   // of the list
	uint32_t sum;                        // of all the records
	uint32_t headSum;                    // of everything before it
	uint8_t  spare[32];
} rptListHeader_t;

typedef struct
{
	int32_t  lat, lon;                   // 0.00001 degrees
	uint32_t rx, tx;                     // 10 Hz, what the radio receives and transmits on
	uint16_t txTone, rxTone;             // as a channel in memory has them, 0xFFFF none
	uint16_t code;                       // DMR colour code, P25 NAC, NXDN RAN; RPT_NO_CODE: not given
	uint8_t  mode;                       // 0 FM, 1 DMR, 2 P25, 3 YSF, 4 NXDN, 5 M17, 6 D-STAR (the channels' numbers)
	uint8_t  flags;
	char     name[16];                   // zeros after it
} rptRecord_t;

typedef struct
{
	uint16_t index;
	float    order;                      // grows with the distance
} rptNear_t;

typedef enum { RPT_ALL, RPT_FM, RPT_DMR, RPT_DIGITAL, RPT_FILTERS } rptFilter_t;

int  rptListOpen(void);                  // looked at again: how many there are, 0: no list
bool rptListRead(int index, rptRecord_t *r);
int  rptListNearest(double lat, double lon, rptFilter_t filter, rptNear_t *out, int max); // the nearest first
// The callsign and module of the listed D-STAR repeater on these two frequencies, for the VFO (it has no name to read one
// from). The one chosen last, else the nearest. Module 0: not in the list
void rptListDstarChosen(const rptRecord_t *r);
bool rptListDstarCall(uint32_t rx, uint32_t tx, char call[8], char *module);

#endif
