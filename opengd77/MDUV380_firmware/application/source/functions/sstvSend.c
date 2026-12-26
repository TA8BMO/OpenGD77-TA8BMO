/*
 * Copyright (C) 2026 TA8BMO
 *
 * SSTV sender (TA8BMO, v2.1): the sound of a picture. The screen is in user_interface/uiSstv.c.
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
#include <string.h>
#include <math.h>
#include "functions/sstv.h"
#include "functions/sstvSend.h"

// Every sample's frequency is the mean over its 125 us of what the mode's timing asks for, so that an edge between two samples
// still turns the phase by the right amount and nothing adds up over a picture. The interrupt only has to add and look up.

#define RING          8192u           // a power of two: a second
#define PART_MAX      2500u           // samples in the longest part: the second tone of the header
#define MAX_SECONDS   130
#define HZ            8.192f          // of the ring's values: 65536 is a whole turn a sample
#define SAMPLES(ms)   ((ms) * 8.0f)
#define TAIL_MS       200.0f          // after the picture: a receiver needs a little more than its last line

typedef struct
{
	uint16_t ring[RING];
	int16_t sine[65];                 // a quarter of a turn
	uint8_t rgb[SSTV_SEND_WIDTH * 3];
	uint8_t a[SSTV_SEND_WIDTH];       // Y, or green
	uint8_t b[SSTV_SEND_WIDTH];       // R-Y, or blue
	uint8_t c[SSTV_SEND_WIDTH];       // B-Y, or red
	uint8_t d[SSTV_SEND_WIDTH];       // the second line's Y (PD)
} sendMem_t;

typedef enum { STAGE_LEAD, STAGE_TONE, STAGE_TONE_2, STAGE_BITS, STAGE_LINES, STAGE_TAIL, STAGE_END } stage_t;

static sendMem_t *mem = NULL;
static volatile uint32_t wr;          // samples made
static volatile uint32_t rd;          // and played
static volatile bool allMade;
static volatile bool broken;

static uint16_t turn;                 // the interrupt's

// The main loop's
static const sstvMode_t *m;
static sstvSendRowFn rowOf;
static stage_t stage;
static uint32_t leadLeft;             // samples
static uint32_t total;                // about
static int line, part;
static float sum, filled;             // the sample being made

size_t sstvSendMemSize(void)
{
	return sizeof(sendMem_t);
}

static float modeMs(const sstvMode_t *of)
{
	return (of->period * (float) ((of->family == FAMILY_PD) ? (of->lines / 2) : of->lines));
}

int sstvSendSeconds(int mode)
{
	return (((mode < 0) || (mode >= SSTV_NUM_MODES)) ? 0 : (int) (((modeMs(&sstvModes[mode]) + 910.0f) / 1000.0f) + 0.5f));
}

bool sstvSendModeOk(int mode)
{
	return ((mode >= 0) && (mode < SSTV_NUM_MODES) && (sstvSendSeconds(mode) <= MAX_SECONDS));
}

void sstvSendBegin(void *memory, int mode, uint32_t leadMs, sstvSendRowFn fn)
{
	mem = memory;
	m = &sstvModes[mode];
	rowOf = fn;
	for (int i = 0; i <= 64; i++)
	{
		mem->sine[i] = (int16_t) (32767.0f * sinf(((float) i * 3.14159265f) / 128.0f));
	}
	wr = rd = 0;
	turn = 0;
	allMade = broken = false;
	stage = STAGE_LEAD;
	leadLeft = (leadMs * 8u);
	total = (leadLeft + (uint32_t) SAMPLES(modeMs(m) + 910.0f + TAIL_MS));
	line = part = 0;
	sum = filled = 0.0f;
}

int16_t sstvSendSample(void)
{
	uint32_t at, quarter;
	int v;

	if (rd == wr)
	{
		broken = (broken || (allMade == false));
		return 0;
	}
	turn = (uint16_t) (turn + mem->ring[rd & (RING - 1u)]);
	rd++;
	at = (((uint32_t) turn + 128u) >> 8);
	quarter = (at & 63u);
	v = mem->sine[((at & 64u) != 0u) ? (64u - quarter) : quarter];
	return (int16_t) (((at & 128u) != 0u) ? -v : v);
}

static void put(float value)
{
	mem->ring[wr & (RING - 1u)] = (uint16_t) (value + 0.5f);
	wr++;
}

// This frequency for so many samples, whole or not
static void tone(float samples, float freq)
{
	freq *= HZ;
	while (samples > 0.0f)
	{
		float room = (1.0f - filled);

		if (samples < room)
		{
			sum += (freq * samples);
			filled += samples;
			return;
		}
		put(sum + (freq * room));
		sum = filled = 0.0f;
		samples -= room;
	}
}

static void ms(float length, float freq)
{
	tone(SAMPLES(length), freq);
}

static void scan(const uint8_t *from, float length)
{
	float each = (SAMPLES(length) / (float) SSTV_SEND_WIDTH);

	for (int x = 0; x < SSTV_SEND_WIDTH; x++)
	{
		tone(each, (1500.0f + ((float) from[x] * (800.0f / 255.0f))));
	}
}

static void rowAsRgb(int row)
{
	rowOf(row, m->lines, mem->rgb);
	for (int x = 0; x < SSTV_SEND_WIDTH; x++)
	{
		mem->c[x] = mem->rgb[x * 3];
		mem->a[x] = mem->rgb[(x * 3) + 1];
		mem->b[x] = mem->rgb[(x * 3) + 2];
	}
}

// Its brightness, and its colour differences: alone, or the mean with the ones that are there
static void rowAsYuv(int row, uint8_t *y, bool second)
{
	rowOf(row, m->lines, mem->rgb);
	for (int x = 0; x < SSTV_SEND_WIDTH; x++)
	{
		float r = (float) mem->rgb[x * 3], g = (float) mem->rgb[(x * 3) + 1], b = (float) mem->rgb[(x * 3) + 2];
		float ry = (128.5f + (0.4392f * r) - (0.3678f * g) - (0.0714f * b));
		float by = (128.5f - (0.1482f * r) - (0.2910f * g) + (0.4392f * b));

		if (y != NULL)
		{
			y[x] = (uint8_t) (16.5f + (0.2568f * r) + (0.5041f * g) + (0.0979f * b));
		}
		mem->b[x] = (uint8_t) (second ? (((float) mem->b[x] + ry) * 0.5f) : ry);
		mem->c[x] = (uint8_t) (second ? (((float) mem->c[x] + by) * 0.5f) : by);
	}
}

// The next part of the line; true when the line is over
static bool linePart(void)
{
	float t = m->scan;

	switch (m->family)
	{
		case FAMILY_PD:                // two lines at once, with the mean of their colours
			switch (part)
			{
				case 0:
					rowAsYuv((line * 2), mem->a, false);
					rowAsYuv(((line * 2) + 1), mem->d, true);
					ms(m->sync, 1200.0f);
					ms(2.08f, 1500.0f);
					scan(mem->a, t);
					return false;
				case 1:
					scan(mem->b, t);
					return false;
				case 2:
					scan(mem->c, t);
					return false;
				default:
					scan(mem->d, t);
					return true;
			}

		case FAMILY_MARTIN:
			switch (part)
			{
				case 0:
					rowAsRgb(line);
					ms(m->sync, 1200.0f);
					ms(0.572f, 1500.0f);
					scan(mem->a, t);
					return false;
				case 1:
					ms(0.572f, 1500.0f);
					scan(mem->b, t);
					return false;
				default:
					ms(0.572f, 1500.0f);
					scan(mem->c, t);
					ms(0.572f, 1500.0f);
					return true;
			}

		case FAMILY_SCOTTIE:           // the sync is before red
			switch (part)
			{
				case 0:
					rowAsRgb(line);
					if (line == 0)
					{
						ms(m->sync, 1200.0f);
					}
					ms(1.5f, 1500.0f);
					scan(mem->a, t);
					return false;
				case 1:
					ms(1.5f, 1500.0f);
					scan(mem->b, t);
					return false;
				default:
					ms(m->sync, 1200.0f);
					ms(1.5f, 1500.0f);
					scan(mem->c, t);
					return true;
			}

		case FAMILY_ROBOT36:           // R-Y with the even lines, B-Y with the odd ones, each for both
			if (part == 0)
			{
				bool odd = ((line & 1) != 0);

				rowAsYuv((line & ~1), (odd ? NULL : mem->a), false);
				rowAsYuv((line | 1), (odd ? mem->a : NULL), true);
				ms(m->sync, 1200.0f);
				ms(3.0f, 1500.0f);
				scan(mem->a, t);
				return false;
			}
			ms(4.5f, (((line & 1) != 0) ? 2300.0f : 1500.0f));
			ms(1.5f, 1900.0f);
			scan((((line & 1) != 0) ? mem->c : mem->b), 44.0f);
			return true;

		default:                       // Robot 72
			switch (part)
			{
				case 0:
					rowAsYuv(line, mem->a, false);
					ms(m->sync, 1200.0f);
					ms(3.0f, 1500.0f);
					scan(mem->a, t);
					return false;
				case 1:
					ms(4.5f, 1500.0f);
					ms(1.5f, 1900.0f);
					scan(mem->b, 69.0f);
					return false;
				default:
					ms(4.5f, 2300.0f);
					ms(1.5f, 1500.0f);
					scan(mem->c, 69.0f);
					return true;
			}
	}
}

// The header (VIS): ten bits of 30 ms, the mode's number with its lowest bit first, 1100 Hz for a one, then even parity
static void headerBits(void)
{
	int ones = 0;

	ms(30.0f, 1200.0f);
	for (int i = 0; i < 7; i++)
	{
		int one = ((m->vis >> i) & 1);

		ones += one;
		ms(30.0f, ((one != 0) ? 1100.0f : 1300.0f));
	}
	ms(30.0f, (((ones & 1) != 0) ? 1100.0f : 1300.0f));
	ms(30.0f, 1200.0f);
}

void sstvSendTick(void)
{
	for (int n = 0; (n < 4) && (mem != NULL) && (stage != STAGE_END) && ((RING - (wr - rd)) > PART_MAX); n++)
	{
		switch (stage)
		{
			case STAGE_LEAD:
			{
				uint32_t now = ((leadLeft > PART_MAX) ? PART_MAX : leadLeft);

				for (uint32_t i = 0; i < now; i++)
				{
					put(0.0f);        // no turn: silence
				}
				leadLeft -= now;
				stage = ((leadLeft == 0u) ? STAGE_TONE : STAGE_LEAD);
				break;
			}

			case STAGE_TONE:
				ms(300.0f, 1900.0f);
				stage = STAGE_TONE_2;
				break;

			case STAGE_TONE_2:
				ms(10.0f, 1200.0f);
				ms(300.0f, 1900.0f);
				stage = STAGE_BITS;
				break;

			case STAGE_BITS:
				headerBits();
				stage = STAGE_LINES;
				break;

			case STAGE_LINES:
				if (linePart())
				{
					part = 0;
					line++;
					if (line >= ((m->family == FAMILY_PD) ? (m->lines / 2) : m->lines))
					{
						stage = STAGE_TAIL;
					}
				}
				else
				{
					part++;
				}
				break;

			default:
				ms(TAIL_MS, 1500.0f);
				stage = STAGE_END;
				allMade = true;
				break;
		}
	}
}

int sstvSendPercent(void)
{
	return ((sstvSendFinished() || (rd >= total)) ? 100 : (int) (rd / ((total / 100u) + 1u)));
}

int sstvSendSecondsLeft(void)
{
	return (int) (((rd < total) ? (total - rd) : 0u) + 7999u) / 8000;
}

bool sstvSendFinished(void)
{
	return (allMade && (rd == wr));
}

bool sstvSendBroken(void)
{
	return broken;
}
