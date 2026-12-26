/*
 * Copyright (C) 2026 TA8BMO
 * License: LICENSE-TA8BMO.txt (SPDX-License-Identifier: LicenseRef-TA8BMO-1.0). Every firmware with this code, or a part of it,
 * shows "Based on TA8BMO All Mode - github.com/TA8BMO/OpenGD77-TA8BMO" on its Credits screen
 *
 * Which digital mode is on the frequency (rfModeHunt.h).
 */
#include <string.h>
#include "functions/rfModeHunt.h"
#if defined(__ARM_FEATURE_DSP)
#include <arm_acle.h>
#endif

// One symbol at the discriminator, x 100, every tenth of a symbol from its middle on: C4FM (P25, System Fusion, NXDN), the
// root raised cosines of DMR and M17, GMSK (D-STAR)
#define PULSE_LEN         31
static const int8_t PULSE_C4FM[PULSE_LEN] = { 100, 98, 93, 84, 72, 58, 44, 29, 14, 1, -10, -18, -23, -26, -26, -24, -20, -14, -8, -2, 3, 8, 11, 13, 14, 13, 11, 8, 5, 1, -2 };
static const int8_t PULSE_DMR[PULSE_LEN] = { 100, 98, 93, 84, 73, 59, 45, 31, 17, 5, -5, -13, -18, -20, -20, -18, -14, -9, -4, 0, 4, 7, 9, 10, 10, 8, 6, 3, 1, -2, -4 };
static const int8_t PULSE_M17[PULSE_LEN] = { 100, 98, 91, 80, 66, 51, 35, 20, 8, -2, -9, -13, -14, -13, -10, -7, -3, 0, 2, 4, 4, 3, 2, 1, 0, -1, -2, -2, -1, 0, 0 };
static const int8_t PULSE_GMSK[PULSE_LEN] = { 94, 92, 87, 77, 65, 50, 35, 23, 13, 7, 3, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

typedef struct
{
	uint8_t mode;             // modeHuntFound_t
	uint8_t nsyms;
	uint8_t tenths;           // of a symbol from one sample to the next: 6 at 4800 symbols/s, 3 at 2400
	uint8_t length;           // the index of its samples in LENGTHS
	const int8_t *pulse;
	uint8_t syms[6];          // two bits each: 01 +3, 00 +1, 10 -1, 11 -3
} pattern_t;

static const uint8_t LENGTHS[MODEHUNT_LENGTHS] = { 39, 32, 31, 12 };

static const pattern_t PATTERNS[MODEHUNT_PATTERNS] =
{
	{ MODEHUNT_P25, 24, 6, 0, PULSE_C4FM, { 0x55, 0x75, 0xF5, 0xFF, 0x77, 0xFF } },
	{ MODEHUNT_DMR, 24, 6, 0, PULSE_DMR, { 0x75, 0x5F, 0xD7, 0xDF, 0x75, 0xF7 } },   // a repeater's voice
	{ MODEHUNT_DMR, 24, 6, 0, PULSE_DMR, { 0xDF, 0xF5, 0x7D, 0x75, 0xDF, 0x5D } },   // ... and data
	{ MODEHUNT_DMR, 24, 6, 0, PULSE_DMR, { 0x7F, 0x7D, 0x5D, 0xD5, 0x7D, 0xFD } },   // a radio's voice
	{ MODEHUNT_DMR, 24, 6, 0, PULSE_DMR, { 0xD5, 0xD7, 0xF7, 0x7F, 0xD7, 0x57 } },   // ... and data
	{ MODEHUNT_YSF, 20, 6, 1, PULSE_C4FM, { 0xD4, 0x71, 0xC9, 0x63, 0x4D } },
	{ MODEHUNT_NXDN, 10, 3, 2, PULSE_C4FM, { 0xCD, 0xF5, 0x90 } },
	{ MODEHUNT_M17, 8, 6, 3, PULSE_M17, { 0xFF, 0x5D } },                            // a stream frame's
	{ MODEHUNT_M17, 8, 6, 3, PULSE_M17, { 0x55, 0xF7 } },                            // the link setup's
};

// How much of the samples' power the pattern has to explain
#define FIT_LONG          0.85f
#define FIT_SHORT         0.90f    // NXDN, M17
#define FIT_LOOK          0.40f    // with this at the one place, half a sample further is looked at too
#define POWER_LEAST       (400.0f * 400.0f)   // per sample of the line (x 8: 3200): less is no digital mode's

#define FRAME_M17_US      40000u
#define FRAME_NXDN_US     80000u
#define SAMPLE_US         (1000000u / MODEHUNT_HZ)
#define TOLERANCE_US      200u     // a symbol at 4800/s

static void huntFound(modeHunt_t *h, uint8_t mode, uint32_t fromUs)
{
	if (h->found == MODEHUNT_NONE)
	{
		h->found = mode;
		h->foundUs = fromUs;
	}
}

static bool huntAt(const modeHunt_t *h, uint8_t which, uint32_t at, uint32_t *t)
{
	for (uint8_t i = 0; i < MODEHUNT_TIMES; i++)
	{
		uint32_t before = h->times[which][i];

		if ((before != 0u) && ((before + TOLERANCE_US - at) <= (2u * TOLERANCE_US)))
		{
			*t = before;
			return true;
		}
	}
	return false;
}

// A short sync at t: true when `need` of them (this one too) are there a frame apart; *from: the first one's time
static bool huntRepeats(modeHunt_t *h, uint8_t which, uint32_t t, uint32_t frameUs, uint8_t need, uint32_t *from)
{
	uint8_t seen = 1u;

	*from = t;
	for (uint8_t f = 1u; f <= need; f++) // one of them may be lost
	{
		uint32_t before;

		if (huntAt(h, which, (t - (f * frameUs)), &before))
		{
			seen++;
			*from = before;
		}
	}
	h->times[which][h->timesAt[which]] = (t | 1u); // never 0
	h->timesAt[which] = (uint8_t) ((h->timesAt[which] + 1u) % MODEHUNT_TIMES);
	return (seen >= need);
}

static void huntHit(modeHunt_t *h, uint8_t mode, uint32_t t)
{
	uint32_t from = t;

	if (((mode != MODEHUNT_M17) || huntRepeats(h, 0, t, FRAME_M17_US, 3u, &from)) &&
			((mode != MODEHUNT_NXDN) || huntRepeats(h, 1, t, FRAME_NXDN_US, 2u, &from)))
	{
		huntFound(h, mode, from);
	}
}

// n: even, or the last tap is 0
static inline int32_t dot(const int16_t *x, const int16_t *s, uint32_t n)
{
	int32_t c = 0;

#if defined(__ARM_FEATURE_DSP)
	for (const int16_t *end = (s + n); s < end; s += 4, x += 4)
	{
		int32_t a, b, p, q;

		memcpy(&a, x, 4);
		memcpy(&p, s, 4);
		memcpy(&b, (x + 2), 4);
		memcpy(&q, (s + 2), 4);
		c = __smlad(a, p, c);
		c = __smlad(b, q, c);
	}
#else
	for (uint32_t i = 0; i < n; i++)
	{
		c += (x[i] * s[i]);
	}
#endif
	return c;
}

// The pattern's share of the power of the samples from x on (0 .. 1), 0 when it is upside down
static inline float huntFit(const modeHunt_t *h, uint8_t p, uint8_t half, const int16_t *x, float power)
{
	int32_t c = dot(x, h->shape[p][half], ((LENGTHS[PATTERNS[p].length] + 3u) & ~3u));

	return ((c <= 0) ? 0.0f : ((((float) c * (float) c)) / (power * h->power[p][half])));
}

void modeHuntReset(modeHunt_t *h)
{
	memset(h->times, 0, sizeof(h->times));
	memset(h->peak, 0, sizeof(h->peak));
	h->found = MODEHUNT_NONE;
	h->windowSquares = 0;
	h->windowN = 0;
	h->quiet = 0;
	h->skip = MODEHUNT_TAPS;
}

void modeHuntOpen(modeHunt_t *h, int16_t *keep)
{
	memset(h, 0, sizeof(*h));
	h->keep = keep;
	for (uint8_t p = 0; p < MODEHUNT_PATTERNS; p++)
	{
		const pattern_t *a = &PATTERNS[p];
		int32_t n = LENGTHS[a->length];

		for (uint8_t half = 0; half < 2u; half++)
		{
			int32_t v[MODEHUNT_TAPS];
			int32_t mean = 0;

			for (int32_t k = 0; k < n; k++)
			{
				int32_t at = ((20 * k * a->tenths) + (half ? (10 * a->tenths) : 0)); // 1/200 of a symbol

				v[k] = 0;
				for (int32_t j = 0; j < a->nsyms; j++)
				{
					static const int8_t LEVEL[4] = { 1, 3, -1, -3 };
					int32_t d = (at - (200 * j));
					int32_t i;

					d = ((d < 0) ? -d : d);
					i = (d / 20);
					if (i < (PULSE_LEN - 1))
					{
						v[k] += (LEVEL[(a->syms[j / 4] >> (6 - (2 * (j % 4)))) & 3] *
								((a->pulse[i] * (20 - (d % 20))) + (a->pulse[i + 1] * (d % 20)))) / 20;
					}
				}
				mean += v[k];
			}
			h->power[p][half] = 0.0f;
			for (int32_t k = 0; k < n; k++)
			{
				h->shape[p][half][k] = (int16_t) (v[k] - (mean / n));
				h->power[p][half] += ((float) h->shape[p][half][k] * (float) h->shape[p][half][k]);
			}
		}
	}
	modeHuntReset(h);
}

modeHuntFound_t modeHuntFeed(modeHunt_t *h, const int16_t *s, uint16_t n, uint32_t tUs)
{
	n = ((n > MODEHUNT_FEED) ? MODEHUNT_FEED : n);
	if ((h->skip < MODEHUNT_TAPS) && ((tUs - h->nextUs + SAMPLE_US) > (2u * SAMPLE_US)))
	{
		modeHuntReset(h);     // samples were lost: another time
	}

	for (uint16_t i = 0; i < n; i++)
	{
		h->keep[h->keepAt] = s[i];
		h->keepAt = (uint16_t) ((h->keepAt + 1u) % MODEHUNT_KEEP);
		h->line[MODEHUNT_TAPS + i] = (int16_t) (s[i] / 8);

		// A sub-tone (67 .. 254 Hz) under an FM carrier would keep it from ever being quiet
		int32_t v = (s[i] - (h->low / 4));

		h->low += v;
		h->windowSquares += (uint64_t) ((int64_t) v * v);
		if (++h->windowN >= MODEHUNT_WINDOW)
		{
			bool quiet = ((h->windowSquares / MODEHUNT_WINDOW) < ((uint64_t) MODEHUNT_QUIET * MODEHUNT_QUIET));

			h->quiet = (uint16_t) (quiet ? ((h->quiet < 0xFFFFu) ? (h->quiet + 1u) : h->quiet) : 0u);
			h->sounds += (((h->windowSquares / MODEHUNT_WINDOW) >= ((uint64_t) MODEHUNT_EMPTY * MODEHUNT_EMPTY)) ? 1u : 0u);
			h->windowSquares = 0;
			h->windowN = 0;
		}
	}

	for (uint16_t i = 0; i < n; i++)
	{
		const int16_t *newest = &h->line[MODEHUNT_TAPS + i];
		float power[MODEHUNT_LENGTHS];

		for (uint8_t l = 0; l < MODEHUNT_LENGTHS; l++)
		{
			int32_t in = newest[0];
			int32_t out = newest[-(int32_t) LENGTHS[l]];

			h->sum[l] += (in - out);
			h->squares[l] += ((in * in) - (out * out));
			power[l] = ((float) h->squares[l] - (((float) h->sum[l] * (float) h->sum[l]) / (float) LENGTHS[l]));
			power[l] = ((power[l] < (POWER_LEAST * (float) LENGTHS[l])) ? 0.0f : power[l]);
		}
		if (h->skip != 0u)
		{
			h->skip--;
			continue;
		}
		for (uint8_t p = 0; p < MODEHUNT_PATTERNS; p++)
		{
			const pattern_t *a = &PATTERNS[p];
			const int16_t *x = (newest - LENGTHS[a->length] + 1);
			float fit = 0.0f;
			uint32_t t = (tUs + (i * SAMPLE_US) - ((LENGTHS[a->length] - 1u) * SAMPLE_US));

			if (power[a->length] != 0.0f)
			{
				fit = huntFit(h, p, 0, x, power[a->length]);
				if (fit >= FIT_LOOK)
				{
					float later = huntFit(h, p, 1, x, power[a->length]);

					if (later > fit)
					{
						fit = later;
						t -= (SAMPLE_US / 2u);
					}
				}
			}
			if ((fit >= ((a->nsyms < 20u) ? FIT_SHORT : FIT_LONG)) && (fit > h->peak[p].fit))
			{
				h->peak[p].fit = fit;
				h->peak[p].t = t;
				h->peak[p].age = 0;
			}
			else if ((h->peak[p].fit != 0.0f) && (++h->peak[p].age >= 3u))
			{
				h->peak[p].fit = 0.0f;
				huntHit(h, a->mode, h->peak[p].t);
			}
		}
	}
	memmove(h->line, &h->line[n], (MODEHUNT_TAPS * sizeof(h->line[0])));
	h->nextUs = (tUs + (n * SAMPLE_US));
	return (modeHuntFound_t) h->found;
}

uint16_t modeHuntReplay(const modeHunt_t *h, uint16_t *first, uint32_t *tUs)
{
	// 10 ms before the pattern: the decoder's modem settles on them
	uint32_t n = (((h->nextUs - h->foundUs) / SAMPLE_US) + 80u);

	if (n > MODEHUNT_KEEP)
	{
		n = MODEHUNT_KEEP;
	}
	*first = (uint16_t) ((h->keepAt + MODEHUNT_KEEP - n) % MODEHUNT_KEEP);
	*tUs = (h->nextUs - (n * SAMPLE_US));
	return (uint16_t) n;
}
