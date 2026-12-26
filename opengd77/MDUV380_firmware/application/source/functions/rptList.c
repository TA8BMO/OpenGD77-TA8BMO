/*
 * Copyright (C) 2026 TA8BMO
 *
 * Repeater list in the external flash (TA8BMO, v2.1): the nearest ones, and the callsign of a D-STAR one.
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
#include <math.h>
#include <stddef.h>
#include <string.h>
#include "functions/rptList.h"
#include "functions/rfDstar.h"
#include "hardware/SPI_Flash.h"
#include "user_interface/menuSystem.h"
#include "user_interface/uiUtilities.h"

#define RPT_MAGIC      0x314C5052u // "RPL1"
#define AT_ONCE        6           // records read together
#define DEG            1.7453292519943296E-7f // 0.00001 degrees in radians

_Static_assert(sizeof(rptListHeader_t) == RPT_LIST_FIRST, "rptListHeader_t: not the size the Web CPS writes");
_Static_assert((sizeof(rptRecord_t) == 40u) && ((RPT_LIST_FIRST + (RPT_LIST_MAX * sizeof(rptRecord_t))) <= RPT_LIST_SIZE), "rptRecord_t: not the size the Web CPS writes");

static int count = -1;             // not looked at yet
static struct { uint32_t rx, tx; char call[8]; char module; bool found; } dstar; // for one pair of frequencies

// Adler-32
static uint32_t sumOf(uint32_t sum, const uint8_t *d, unsigned n)
{
	uint32_t a = (sum & 0xFFFFu), b = (sum >> 16);

	for (unsigned i = 0; i < n; i++)
	{
		a += d[i];
		b += a;                    // n is small: neither can pass 32 bits
	}
	return (((b % 65521u) << 16) | (a % 65521u));
}

static bool flashIsOurs(void)
{
	return (((flashChipPartNumber == 0x4018u) || (flashChipPartNumber == 0x7018u)) && (dmrIDDatabaseEndAddress() <= RPT_LIST_START));
}

static bool readAt(int index, rptRecord_t *r, int n)
{
	return SPI_Flash_read((RPT_LIST_START + RPT_LIST_FIRST + ((uint32_t) index * sizeof(rptRecord_t))), (uint8_t *) r, (n * (int) sizeof(rptRecord_t)));
}

int rptListOpen(void)
{
	rptListHeader_t h;
	rptRecord_t r[AT_ONCE];
	uint32_t sum = 1u;

	count = 0;
	memset(&dstar, 0, sizeof(dstar));
	if ((flashIsOurs() == false) || (SPI_Flash_read(RPT_LIST_START, (uint8_t *) &h, (int) sizeof(h)) == false) ||
			(h.magic != RPT_MAGIC) || (h.recordSize != sizeof(rptRecord_t)) || (h.count > RPT_LIST_MAX) ||
			(h.headSum != sumOf(1u, (const uint8_t *) &h, (unsigned) offsetof(rptListHeader_t, headSum))))
	{
		return 0;
	}
	for (int i = 0; i < h.count; i += AT_ONCE)
	{
		int n = ((h.count - i) < AT_ONCE) ? (h.count - i) : AT_ONCE;

		if (readAt(i, r, n) == false)
		{
			return 0;
		}
		sum = sumOf(sum, (const uint8_t *) r, ((unsigned) n * sizeof(rptRecord_t)));
	}
	count = ((sum == h.sum) ? h.count : 0);
	return count;
}

static int listCount(void)
{
	return ((count < 0) ? rptListOpen() : count);
}

bool rptListRead(int index, rptRecord_t *r)
{
	return ((index >= 0) && (index < listCount()) && readAt(index, r, 1));
}

static bool wanted(const rptRecord_t *r, rptFilter_t filter)
{
	return ((r->mode <= 6u) && ((filter == RPT_ALL) || ((filter == RPT_FM) && (r->mode == 0u)) || ((filter == RPT_DMR) && (r->mode == 1u)) ||
			((filter == RPT_DIGITAL) && (r->mode >= 2u))));
}

int rptListNearest(double lat, double lon, rptFilter_t filter, rptNear_t *out, int max)
{
	rptRecord_t r[AT_ONCE];
	const int32_t ownLat = (int32_t) lrint(lat * 100000.0), ownLon = (int32_t) lrint(lon * 100000.0);
	const float ownCos = cosf((float) ownLat * DEG);
	const int all = listCount();
	int kept = 0;

	for (int i = 0; i < all; i += AT_ONCE)
	{
		int n = ((all - i) < AT_ONCE) ? (all - i) : AT_ONCE;

		if (readAt(i, r, n) == false)
		{
			break;
		}
		for (int k = 0; k < n; k++)
		{
			float s, a;
			int at;

			if (wanted(&r[k], filter) == false)
			{
				continue;
			}
			// Haversine, from the differences in whole numbers: right next door as well as far away
			s = sinf((float) (r[k].lat - ownLat) * (DEG / 2.0f));
			a = (s * s);
			if ((kept == max) && (a >= out[max - 1].order))
			{
				continue;
			}
			s = sinf((float) (r[k].lon - ownLon) * (DEG / 2.0f));
			a += (ownCos * cosf((float) r[k].lat * DEG) * s * s);
			if ((kept == max) && (a >= out[max - 1].order))
			{
				continue;
			}
			at = ((kept < max) ? kept++ : (max - 1));
			while ((at > 0) && (out[at - 1].order > a))
			{
				out[at] = out[at - 1];
				at--;
			}
			out[at].order = a;
			out[at].index = (uint16_t) (i + k);
		}
	}
	return kept;
}

static bool callOf(const rptRecord_t *r)
{
	char name[17];

	memcpy(name, r->name, 16);
	name[16] = 0;
	dstar.found = dstar_rpt_call(name, true, dstar.call);
	dstar.module = (char) ((r->flags >> RPT_MODULE_SHIFT) & RPT_MODULE_MASK);
	dstar.module = (char) (((dstar.module >= 1) && (dstar.module <= 4)) ? ('A' + dstar.module - 1) : 0);
	return dstar.found;
}

void rptListDstarChosen(const rptRecord_t *r)
{
	if (r->mode == 6u)
	{
		dstar.rx = r->rx;
		dstar.tx = r->tx;
		(void) callOf(r);
	}
}

bool rptListDstarCall(uint32_t rx, uint32_t tx, char call[8], char *module)
{
	if ((rx != dstar.rx) || (tx != dstar.tx))
	{
		rptRecord_t r, best;
		double ownLat, ownLon;
		float least = 0.0f;
		bool have = false, placed = uiAprsOwnPosition(&ownLat, &ownLon);
		const int all = listCount();

		for (int i = 0; i < all; i++)
		{
			float d, e;

			if ((readAt(i, &r, 1) == false) || (r.mode != 6u) || (r.rx != rx) || (r.tx != tx))
			{
				continue;
			}
			d = (placed ? ((float) r.lat - (float) (ownLat * 100000.0)) : 0.0f);
			e = (placed ? (((float) r.lon - (float) (ownLon * 100000.0)) * cosf((float) r.lat * DEG)) : 0.0f);
			if ((have == false) || (((d * d) + (e * e)) < least))
			{
				least = ((d * d) + (e * e));
				best = r;
				have = true;
			}
		}
		dstar.rx = rx;                 // looked for once, found or not
		dstar.tx = tx;
		dstar.found = false;
		if (have)
		{
			(void) callOf(&best);
		}
	}
	if (dstar.found)
	{
		memcpy(call, dstar.call, sizeof(dstar.call));
		*module = dstar.module;
	}
	return dstar.found;
}
