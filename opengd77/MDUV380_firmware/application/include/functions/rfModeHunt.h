/*
 * Copyright (C) 2026 TA8BMO
 * License: LICENSE-TA8BMO.txt (SPDX-License-Identifier: LicenseRef-TA8BMO-1.0). Every firmware with this code, or a part of it,
 * shows "Based on TA8BMO All Mode - github.com/TA8BMO/OpenGD77-TA8BMO" on its Credits screen
 *
 * Which digital mode is on the frequency: each new sample of the FM copy (p25RxTest.c), with the ones before it, is
 * compared with what the modes' sync patterns look like there (a normalised correlation: the level and the receiver's
 * offset do not matter). The soft modem that receives the modes does this better, and at its symbol timing, but three of
 * them side by side took almost all of the processor's time.
 *
 * A pattern of 20 or 24 symbols (P25, C4FM, DMR, D-STAR) says it on its own. M17's 8 and NXDN's 10 symbols also turn up in
 * noise and in other signals (M17's, all outer symbols, in D-STAR's two levels), so theirs have to come again after a
 * frame - M17's twice.
 * The newest samples are kept: the mode's own decoder is given them from the pattern on, and so misses nothing of the call.
 *
 * FM is told by what no digital mode does: they all modulate without a pause, so a carrier that is quiet for a moment
 * (before the speaker begins, between two words) is an FM one.
 *
 * No RTOS or board call: sim/host/test_modehunt.c runs it as it is.
 */
#ifndef _OPENGD77_RFMODEHUNT_H_
#define _OPENGD77_RFMODEHUNT_H_

#include <stdbool.h>
#include <stdint.h>

// 1 .. 5: digModeKind_t's numbers
typedef enum { MODEHUNT_NONE = 0, MODEHUNT_P25, MODEHUNT_YSF, MODEHUNT_NXDN, MODEHUNT_M17, MODEHUNT_DSTAR, MODEHUNT_DMR } modeHuntFound_t;

#define MODEHUNT_HZ       8000u    // the FM copy's sample rate
#define MODEHUNT_KEEP     960u     // samples kept: 120 ms
#define MODEHUNT_TIMES    12u      // the last short syncs' times
#define MODEHUNT_WINDOW   128u     // samples: 16 ms
#define MODEHUNT_QUIET    5500u    // a window's RMS below this is no digital mode's: NXDN's, the lowest, is about 9000
#define MODEHUNT_EMPTY    3000u    // below this a carrier has nothing on it at all: soft speech and a sub-tone are over it
#define MODEHUNT_PATTERNS 9u
#define MODEHUNT_LENGTHS  4u       // different pattern lengths, in samples
#define MODEHUNT_TAPS     40u      // the longest (even)
#define MODEHUNT_FEED     256u     // samples at once, at most

typedef struct
{
	int16_t shape[MODEHUNT_PATTERNS][2][MODEHUNT_TAPS];   // what each pattern looks like, its mean taken off: with a sample on
	                                                      // the first symbol, and half a sample after it
	float power[MODEHUNT_PATTERNS][2];                    // ... the sum of its squares
	int16_t line[MODEHUNT_TAPS + MODEHUNT_FEED + 1];       // the samples / 8: the last ones of the feed before, and the new ones
	int32_t sum[MODEHUNT_LENGTHS];                        // over the last samples of each length
	int32_t squares[MODEHUNT_LENGTHS];
	struct
	{
		float fit;                       // the best one of the peak being climbed, 0: none
		uint32_t t;
		uint8_t age;
	} peak[MODEHUNT_PATTERNS];
	uint32_t times[2][MODEHUNT_TIMES];   // M17's and NXDN's syncs
	uint8_t timesAt[2];
	uint8_t found;                       // modeHuntFound_t
	uint16_t skip;                       // samples until the line is this signal's
	uint32_t foundUs;                    // when the found signal's first pattern began
	uint32_t nextUs;                     // the time of the next sample
	uint64_t windowSquares;              // the window being filled
	uint16_t windowN;
	uint16_t quiet;                      // whole quiet windows in a row, saturates
	uint16_t sounds;                     // windows with something in them, counted through and round; never set back
	uint16_t keepAt;
	int16_t *keep;                       // the caller's MODEHUNT_KEEP samples, a ring: they outlive this struct
	int32_t low;                         // the slow part of the signal (a sub-tone, the offset), x 4
} modeHunt_t;

void modeHuntOpen(modeHunt_t *h, int16_t *keep);
void modeHuntReset(modeHunt_t *h);          // the signal is another one from here on
// n samples (MODEHUNT_FEED at most), the first at tUs. MODEHUNT_NONE: not known yet
modeHuntFound_t modeHuntFeed(modeHunt_t *h, const int16_t *s, uint16_t n, uint32_t tUs);
// The kept samples from the found pattern's beginning (and a little before it) to the newest: how many, and where the first
// one is in the ring, and its time
uint16_t modeHuntReplay(const modeHunt_t *h, uint16_t *first, uint32_t *tUs);
// How long the carrier has been quiet, ms: over about 60 it is FM
static inline uint32_t modeHuntQuietMs(const modeHunt_t *h)
{
	return ((uint32_t) h->quiet * 16u);
}

#endif
