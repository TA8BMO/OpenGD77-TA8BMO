/*
 * Copyright (C) 2026 TA8BMO
 *
 * SSTV receiver (TA8BMO, v2.1): PD, Martin, Scottie and Robot pictures out of the FM audio.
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
#include <math.h>
#include <string.h>
#include "functions/sstv.h"

// The interrupt turns the audio into its frequency, one byte a sample, in a ring of two seconds. The main loop looks in
// there for the header (VIS) and the sync pulses, and makes the rows. A whole picture would not fit in the RAM, so each
// row is handed over as soon as it is complete.

#define RATE         8000.0f
#define MS(x)        ((x) * (RATE / 1000.0f))
#define RING         16384u           // a power of two; Scottie DX needs 1.05 s and the header 0.3 s on top
#define F_BASE       1050.0f
#define F_STEP       5.3f             // Hz in one step of a ring byte
#define F_BYTE(f)    ((int) ((((f) - F_BASE) / F_STEP) + 0.5f))
#define MIX_PERIOD   80               // 1700 Hz at 8 kHz: 17 turns in 80 samples
#define TAPS         15
#define PULSES       10
#define NO_SYNC_END  12               // lines: a picture without a header is over

#define MODES        sstvModes

const sstvMode_t sstvModes[SSTV_NUM_MODES] =
{
	{ "PD50",   93, FAMILY_PD,      256, 20.0f,  91.520f,  388.160f },
	{ "PD90",   99, FAMILY_PD,      256, 20.0f,  170.240f, 703.040f },
	{ "PD120",  95, FAMILY_PD,      496, 20.0f,  121.600f, 508.480f },
	{ "PD160",  98, FAMILY_PD,      400, 20.0f,  195.584f, 804.416f },
	{ "PD180",  96, FAMILY_PD,      496, 20.0f,  183.040f, 754.240f },
	{ "PD240",  97, FAMILY_PD,      496, 20.0f,  244.480f, 1000.000f },
	{ "Robot36", 8, FAMILY_ROBOT36, 240, 9.0f,   88.000f,  150.000f },
	{ "Robot72", 12, FAMILY_ROBOT72, 240, 9.0f,  138.000f, 300.000f },
	{ "Martin1", 44, FAMILY_MARTIN, 256, 4.862f, 146.432f, 446.446f },
	{ "Martin2", 40, FAMILY_MARTIN, 256, 4.862f, 73.216f,  226.798f },
	{ "Scottie1", 60, FAMILY_SCOTTIE, 256, 9.0f, 138.240f, 428.220f },
	{ "Scottie2", 56, FAMILY_SCOTTIE, 256, 9.0f, 88.064f,  277.692f },
	{ "ScottieDX", 76, FAMILY_SCOTTIE, 256, 9.0f, 345.600f, 1050.300f }
};

typedef struct
{
	uint8_t ring[RING];
	uint16_t sum[SSTV_WIDTH][3];      // the source lines that fall on the row being made
	uint8_t y[SSTV_WIDTH];
	uint8_t ry[SSTV_WIDTH];
	uint8_t by[SSTV_WIDTH];
	uint8_t rgb[SSTV_WIDTH * 3];
} sstvMem_t;

static sstvMem_t *mem = NULL;
static volatile bool opened = false;
static volatile uint32_t wr;          // samples put in the ring since it was opened

// The interrupt's
static float mixCos[MIX_PERIOD], mixSin[MIX_PERIOD];
static float fir[TAPS];
static float histI[TAPS], histQ[TAPS];
static int mixAt, histAt;
static float lastI, lastQ;

// The main loop's
static int rowsHigh;
static sstvRowFn rowDone;
static int wanted;                    // SSTV_AUTO or a mode
static int mode = -1;
static bool fromHeader, inStep, finished;
static uint32_t pictures;
static uint32_t visAt;                // the header is looked for from here on
static uint32_t pulseAt;              // and the sync pulses
static uint32_t pulseStart[PULSES];
static uint8_t pulseLong[PULSES];
static int pulseNext;
static uint32_t lowFrom;
static bool low;
static uint32_t picBase;              // the first line's sync, whole samples
static float linePos;                 // the current line's, from picBase
static float period;
static int line;                      // syncs since the start
static int syncLines;                 // how many make the picture
static int missed;
static int row, rowCount;             // the row being made, and the source lines in it

size_t sstvMemSize(void)
{
	return sizeof(sstvMem_t);
}

const char *sstvModeName(int m)
{
	return (((m >= 0) && (m < SSTV_NUM_MODES)) ? MODES[m].name : "");
}

int sstvMode(void)       { return mode; }
bool sstvIsOpen(void)    { return opened; }
bool sstvInStep(void)    { return inStep; }
bool sstvFinished(void)  { return finished; }
uint32_t sstvPictures(void) { return pictures; }

int sstvPercent(void)
{
	return ((mode < 0) ? (finished ? 100 : 0) : ((line * 100) / syncLines));
}

static void lookFromNow(void)
{
	visAt = pulseAt = wr;
	low = false;
	memset(pulseStart, 0, sizeof(pulseStart));
	memset(pulseLong, 0xFF, sizeof(pulseLong));
	pulseNext = 0;
}

void sstvRestart(int m)
{
	wanted = m;
	mode = -1;
	inStep = false;
	finished = false;
	lookFromNow();
}

void sstvOpen(void *memory, int rows, sstvRowFn fn)
{
	float total = 0.0f;

	opened = false;
	mem = memory;
	rowsHigh = rows;
	rowDone = fn;
	for (int i = 0; i < MIX_PERIOD; i++)
	{
		float a = ((2.0f * 3.14159265f * 17.0f * (float) i) / (float) MIX_PERIOD);

		mixCos[i] = cosf(a);
		mixSin[i] = -sinf(a);
	}
	for (int i = 0; i < TAPS; i++)    // a low pass at 1100 Hz: what mixing leaves of the other side is above 2800
	{
		float n = (float) (i - (TAPS / 2));
		float x = ((n == 0.0f) ? 0.275f : (sinf(3.14159265f * 0.275f * n) / (3.14159265f * n)));

		fir[i] = (x * (0.54f + (0.46f * cosf((2.0f * 3.14159265f * n) / (float) (TAPS + 1)))));
		total += fir[i];
	}
	for (int i = 0; i < TAPS; i++)
	{
		fir[i] /= total;
		histI[i] = histQ[i] = 0.0f;
	}
	mixAt = histAt = 0;
	lastI = lastQ = 0.0f;
	memset(mem->ring, F_BYTE(1900.0f), sizeof(mem->ring));
	wr = RING;                        // so that a little before now is always in the ring
	pictures = 0;
	sstvRestart(SSTV_AUTO);
	opened = true;
}

void sstvClose(void)
{
	opened = false;
	mode = -1;
}

void sstvAudio(const int16_t *samples, int count, int step)
{
	uint32_t at = wr;

	if (opened == false)
	{
		return;
	}
	for (int s = 0; s < count; s += step)
	{
		float x = (float) samples[s];
		float i = 0.0f, q = 0.0f, f;
		int h = histAt;

		histI[h] = (x * mixCos[mixAt]);
		histQ[h] = (x * mixSin[mixAt]);
		mixAt = ((mixAt + 1) % MIX_PERIOD);
		histAt = ((h + 1) % TAPS);
		for (int t = 0; t < TAPS; t++)
		{
			i += (fir[t] * histI[h]);
			q += (fir[t] * histQ[h]);
			h = ((h == 0) ? (TAPS - 1) : (h - 1));
		}
		f = (1700.0f + ((RATE / (2.0f * 3.14159265f)) * atan2f(((q * lastI) - (i * lastQ)), ((i * lastI) + (q * lastQ)))));
		lastI = i;
		lastQ = q;
		f = ((f - F_BASE) / F_STEP);
		mem->ring[at & (RING - 1u)] = (uint8_t) ((f < 0.0f) ? 0 : ((f > 255.0f) ? 255 : (int) (f + 0.5f)));
		at++;
	}
	wr = at;
}

// The mean frequency of some samples, as a ring value
static int mean(uint32_t from, int count)
{
	int sum = 0;

	for (int i = 0; i < count; i++)
	{
		sum += mem->ring[(from + (uint32_t) i) & (RING - 1u)];
	}
	return ((sum + (count / 2)) / count);
}

static int off(int a, int b)
{
	return ((a > b) ? (a - b) : (b - a));
}

static void begin(int m, uint32_t firstSync, bool header)
{
	mode = m;
	fromHeader = header;
	picBase = firstSync;
	linePos = 0.0f;
	period = MS(MODES[m].period);
	line = 0;
	syncLines = ((MODES[m].family == FAMILY_PD) ? (MODES[m].lines / 2) : MODES[m].lines);
	missed = 0;
	row = 0;
	rowCount = 0;
	inStep = false;
	finished = false;
	memset(mem->sum, 0, sizeof(mem->sum));
	memset(mem->ry, 128, sizeof(mem->ry));
	memset(mem->by, 128, sizeof(mem->by));
	pictures++;
}

// The header: 300 ms of 1900 Hz, then ten bits of 30 ms: 1200, seven of the mode and its parity (1100 is a one), 1200.
// How far it is from that when its start bit begins at p, or -1
static int headerFit(uint32_t p, int *vis)
{
	const int edge = 40, len = 160;   // the middle of a bit
	int fit, bits = 0, ones = 0;
	int v = off(mean((p + edge), len), F_BYTE(1200.0f));

	if (v > 10)
	{
		return -1;
	}
	fit = v;
	v = off(mean((p - 440u), 400), F_BYTE(1900.0f));
	if (v > 12)
	{
		return -1;
	}
	fit += v;
	for (int b = 0; b < 8; b++)
	{
		int m = mean((p + 240u + (uint32_t) (b * 240) + edge), len);
		bool one = (m < F_BYTE(1200.0f));

		v = off(m, F_BYTE(one ? 1100.0f : 1300.0f));
		if (v > 10)
		{
			return -1;
		}
		fit += v;
		bits |= (one ? (1 << b) : 0);
		ones += (one ? 1 : 0);
	}
	v = off(mean((p + 2160u + edge), len), F_BYTE(1200.0f));
	if ((v > 10) || ((ones & 1) != 0))
	{
		return -1;
	}
	*vis = (bits & 0x7F);
	return (fit + v);
}

static void lookForHeader(void)
{
	while ((int32_t) (wr - (visAt + 2480u)) > 0)
	{
		int vis = 0, best = headerFit(visAt, &vis);

		if (best >= 0)
		{
			uint32_t first = visAt, last = visAt, p;
			int m = 0;

			// It fits over some width: the middle of that is the place
			for (p = (visAt + 4u); p < (visAt + 80u); p += 4u)
			{
				int other;

				if (headerFit(p, &other) >= 0)
				{
					last = p;
				}
			}
			p = ((first + last) / 2u);
			while ((m < SSTV_NUM_MODES) && (MODES[m].vis != vis))
			{
				m++;
			}
			visAt += 2400u;
			if ((m < SSTV_NUM_MODES) && ((wanted == SSTV_AUTO) || (wanted == m)))
			{
				float lead = 300.0f;  // the header's bits, then the first line; Scottie's first sync comes after two colours

				if (MODES[m].family == FAMILY_SCOTTIE)
				{
					lead += (9.0f + 1.5f + 1.5f + (2.0f * MODES[m].scan));
				}
				begin(m, (p + (uint32_t) MS(lead)), true);
			}
			continue;
		}
		visAt += 16u;
	}
}

// A picture whose header was missed: three syncs as far apart as a mode's lines are
static void pulseEnded(uint32_t start, uint32_t length)
{
	bool isLong = (length >= 120u);

	if ((length < 28u) || (length > 200u))
	{
		return;
	}
	for (int order = 0; order < SSTV_NUM_MODES; order++)
	{
		int m = ((order + 6) % SSTV_NUM_MODES);     // Robot 36 before 72: its lines are half as long
		int found = 0;

		if (((wanted != SSTV_AUTO) && (wanted != m)) || (isLong != (MODES[m].family == FAMILY_PD)))
		{
			continue;
		}
		for (int k = 1; k <= 3; k++)
		{
			uint32_t at = (start - (uint32_t) (MS(MODES[m].period) * (float) k));

			for (int i = 0; i < PULSES; i++)
			{
				if ((pulseLong[i] == (uint8_t) isLong) && (off((int) (pulseStart[i] - at), 0) <= (5 + k)))
				{
					found++;
					break;
				}
			}
		}
		if (found == 3)
		{
			begin(m, start, false);
			return;
		}
	}
	pulseStart[pulseNext] = start;
	pulseLong[pulseNext] = (uint8_t) isLong;
	pulseNext = ((pulseNext + 1) % PULSES);
}

static void lookForPulses(void)
{
	while (((int32_t) (wr - (pulseAt + 12u)) > 0) && (mode < 0))
	{
		bool isLow = (mean(pulseAt, 8) < F_BYTE(1350.0f));

		if (isLow && (low == false))
		{
			lowFrom = pulseAt;
		}
		else if (low && (isLow == false))
		{
			pulseEnded(lowFrom, (pulseAt - lowFrom));
		}
		low = isLow;
		pulseAt++;
	}
}

// How far the line's sync is from where it was expected, in samples. False: it is not there
static bool findSync(uint32_t expected, int reach, float *error)
{
	int length = (int) MS(MODES[mode].sync);
	int count = 0, best = -1, first = 0, last = 0;
	uint32_t at = (expected - (uint32_t) reach);
	int limit = F_BYTE(1350.0f);

	for (int i = 0; i < length; i++)
	{
		count += (mem->ring[(at + (uint32_t) i) & (RING - 1u)] < limit);
	}
	for (int i = 0; i <= (2 * reach); i++)
	{
		if (count > best)
		{
			best = count;
			first = i;
		}
		if (count == best)
		{
			last = i;
		}
		count -= (mem->ring[(at + (uint32_t) i) & (RING - 1u)] < limit);
		count += (mem->ring[(at + (uint32_t) (i + length)) & (RING - 1u)] < limit);
	}
	*error = (((float) (first + last) * 0.5f) - (float) reach);
	return (((best * 10) >= (length * 7)) && ((last - first) < 24));
}

static uint8_t level(int ringValue)
{
	float v = ((((((float) ringValue * F_STEP) + F_BASE) - 1500.0f) * 255.0f) / 800.0f);

	return (uint8_t) ((v < 0.0f) ? 0 : ((v > 255.0f) ? 255 : (int) (v + 0.5f)));
}

// One colour of a line: from ms after the sync's start, ms long
static void scan(uint8_t *to, float from, float length)
{
	float start = (linePos + MS(from));
	float width = (MS(length) / (float) SSTV_WIDTH);
	int count = ((width < 3.0f) ? 3 : (int) (width + 0.5f));

	for (int x = 0; x < SSTV_WIDTH; x++)
	{
		float middle = (start + (((float) x + 0.5f) * width));

		to[x] = level(mean((picBase + (uint32_t) (int32_t) floorf(middle - ((float) count * 0.5f) + 0.5f)), count));
	}
}

static uint8_t limit255(float v)
{
	return (uint8_t) ((v < 0.0f) ? 0 : ((v > 255.0f) ? 255 : (int) v));
}

static void addPixel(int x, int r, int g, int b)
{
	mem->sum[x][0] += (uint16_t) r;
	mem->sum[x][1] += (uint16_t) g;
	mem->sum[x][2] += (uint16_t) b;
}

static void addYuvLine(void)
{
	for (int x = 0; x < SSTV_WIDTH; x++)
	{
		float y = (1.1644f * ((float) mem->y[x] - 16.0f));
		float ry = ((float) mem->ry[x] - 128.0f);
		float by = ((float) mem->by[x] - 128.0f);

		addPixel(x, limit255(y + (1.5960f * ry)), limit255(y - (0.8130f * ry) - (0.3918f * by)), limit255(y + (2.0172f * by)));
	}
}

// A source line is in: the row is done when the next line belongs to another one
static void lineAdded(int source)
{
	rowCount++;
	if ((((source + 1) * rowsHigh) / MODES[mode].lines) == row)
	{
		return;
	}
	for (int x = 0; x < SSTV_WIDTH; x++)
	{
		for (int c = 0; c < 3; c++)
		{
			mem->rgb[(x * 3) + c] = (uint8_t) (mem->sum[x][c] / rowCount);
		}
	}
	if (row < rowsHigh)
	{
		rowDone(row, mem->rgb);
	}
	memset(mem->sum, 0, sizeof(mem->sum));
	rowCount = 0;
	row = (((source + 1) * rowsHigh) / MODES[mode].lines);
}

static void readLine(void)
{
	const sstvMode_t *m = &MODES[mode];
	float t = m->scan;

	switch (m->family)
	{
		case FAMILY_PD:
			scan(mem->y, 22.08f, t);
			scan(mem->ry, (22.08f + t), t);
			scan(mem->by, (22.08f + (2.0f * t)), t);
			addYuvLine();
			lineAdded(line * 2);
			scan(mem->y, (22.08f + (3.0f * t)), t);
			addYuvLine();
			lineAdded((line * 2) + 1);
			break;

		case FAMILY_ROBOT36:
		{
			// Its separator says which colour difference it is: 1500 Hz R-Y, 2300 Hz B-Y
			uint32_t sep = (picBase + (uint32_t) (int32_t) (linePos + MS(101.0f)));

			scan(mem->y, 12.0f, t);
			scan(((mean(sep, 20) < F_BYTE(1900.0f)) ? mem->ry : mem->by), 106.0f, 44.0f);
			addYuvLine();
			lineAdded(line);
			break;
		}

		case FAMILY_ROBOT72:
			scan(mem->y, 12.0f, t);
			scan(mem->ry, 156.0f, 69.0f);
			scan(mem->by, 231.0f, 69.0f);
			addYuvLine();
			lineAdded(line);
			break;

		default: // green, blue, red in the three buffers
			if (m->family == FAMILY_MARTIN)
			{
				scan(mem->y, 5.434f, t);
				scan(mem->by, (5.434f + t + 0.572f), t);
				scan(mem->ry, (5.434f + (2.0f * (t + 0.572f))), t);
			}
			else
			{
				scan(mem->y, -((2.0f * t) + 1.5f), t);
				scan(mem->by, -t, t);
				scan(mem->ry, 10.5f, t);
			}
			for (int x = 0; x < SSTV_WIDTH; x++)
			{
				addPixel(x, mem->ry[x], mem->y[x], mem->by[x]);
			}
			lineAdded(line);
			break;
	}
}

// The next line, if all of it has arrived
static bool nextLine(void)
{
	const sstvMode_t *m = &MODES[mode];
	float needs = ((m->family == FAMILY_SCOTTIE) ? (12.0f + m->scan) : m->period);
	uint32_t expected = (picBase + (uint32_t) (int32_t) floorf(linePos + 0.5f));
	int reach = ((line < 8) ? 40 : 20);
	float error;

	if ((int32_t) (wr - (expected + (uint32_t) MS(needs) + 64u)) < 0)
	{
		return false;
	}
	inStep = findSync(expected, reach, &error);
	if (inStep)
	{
		// The sender's clock is not quite ours: follow it, or the picture leans over
		error += ((float) (int32_t) (expected - picBase) - linePos);
		linePos += ((line < 8) ? (error * 0.5f) : (error * 0.2f));
		period += ((line < 8) ? 0.0f : (error * 0.01f));
		missed = 0;
	}
	else
	{
		missed++;
	}
	readLine();
	linePos += period;
	line++;
	if ((line >= syncLines) || ((fromHeader == false) && (missed >= NO_SYNC_END)))
	{
		finished = (line >= syncLines);
		mode = -1;
		inStep = false;
		pulseAt = wr;
		low = false;
		memset(pulseLong, 0xFF, sizeof(pulseLong));
	}
	return true;
}

void sstvTick(void)
{
	if (opened == false)
	{
		return;
	}
	lookForHeader();
	if (mode < 0)
	{
		lookForPulses();
	}
	for (int n = 0; (n < 2) && (mode >= 0) && nextLine(); n++)
	{
	}
}
