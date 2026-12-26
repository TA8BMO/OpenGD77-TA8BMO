/*
 * Copyright (C) 2026 TA8BMO
 *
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
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 * HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
 * ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE
 * USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 */
#ifndef _OPENGD77_TONE_FINDER_H_
#define _OPENGD77_TONE_FINDER_H_

#include "main.h"

// Finds the CTCSS or DCS of the station being received, and only shows it: the
// channel's or VFO's own settings are never changed.

// 0 on the channel or VFO screen: starts a search, or stops one under way
// (and stops the input tone test, if that is what is running).
void toneFinderToggle(void);

// Repeater input tone test, from Channel Details: the radio keys up briefly
// with each CTCSS tone in turn until the repeater answers. Start is false when
// it cannot run here (not FM, not a repeater channel, receive only).
bool toneProbeStart(void);
void toneProbeStop(void);

enum
{
	TONE_PROBE_OFF = 0,
	TONE_PROBE_RUNNING,
	TONE_PROBE_FOUND,
	TONE_PROBE_NOT_FOUND,
	TONE_PROBE_WAITING  // running, but the repeater is in use (or the squelch open): waiting for quiet
};

// What it is doing: the tone being tried (or found), and how far through.
int toneProbeStatus(uint16_t *tone, int *tried, int *count);

// Stops the finder and the input tone test, if either is running.
void toneFinderStop(void);

// Main loop, every pass.
void toneFinderTick(void);

bool toneFinderIsBusy(void); // a search or the input tone test is under way

// What to show, for the line under the channel name: progress while searching,
// then the tone found (or that there was none). False when there is nothing.
// ageMs is how long ago that changed; active is true while still searching.
bool toneFinderGetText(char *buf, size_t len, uint32_t *ageMs, bool *active);

// The candidates the finder walks through (50 CTCSS, 83 DCS, 83 DCS inverted),
// in codeplug form, and how one is shown: also used by the near signal finder.
int tfCandidateCount(void);
uint16_t tfCandidate(int i);
void tfFormatTone(char *out, size_t len, uint16_t tone);

#endif /* _OPENGD77_TONE_FINDER_H_ */
