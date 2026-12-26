/*
 * Copyright (C) 2026 TA8BMO
 * License: LICENSE-TA8BMO.txt (SPDX-License-Identifier: LicenseRef-TA8BMO-1.0). Every firmware with this code, or a part of it,
 * shows "Based on TA8BMO All Mode - github.com/TA8BMO/OpenGD77-TA8BMO" on its Credits screen
 *
 * Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
 * following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following
 *    disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the
 *    following disclaimer in the documentation and/or other materials provided with the distribution.
 * 3. Use of this source code or binary releases for commercial purposes is strictly forbidden. This includes, without
 *    limitation, incorporation in a commercial product or incorporation into a product or project which allows
 *    commercial use.
 *
 * THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED
 * TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL
 * THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
 * BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */
#ifndef _OPENGD77_MODEARENA_H_
#define _OPENGD77_MODEARENA_H_

#include <stdbool.h>
#include <stdint.h>

// The mode arena (RAM plan, stage 3): one block of CCM shared by work buffers that are never needed at the same time.
// Each of them used to have CCM of its own all the time; now they take turns:
//
//  - DIGITAL:  the P25 / YSF / NXDN / M17 receiver, voice and transmitter (p25RxTest.c). Only on a DMR channel with
//              the mode on.
//  - RECORDER: the FM receive recorder's PCM queue, encoded frames and page being written (voiceRecorder.c). Only
//              while a recording is being made, which is only on an FM channel.
//  - APRS:     the AFSK decoder's HDLC states (aprsDecode.c). Only on an FM channel, and never while recording.
//
//  - SSTV:     two seconds of audio as frequencies and the row being made (sstv.c). Only while its screen is open;
//              taken and given back as DIGITAL and RECORDER are.
//
// The rules:
//  1. An owner touches its buffers only between taking the arena and giving it back. Whatever is in the arena when
//     it is taken is someone else's leftovers: the new owner clears what it needs.
//  2. DIGITAL and RECORDER are taken and given back from the main loop (the task the UI runs in), never from an
//     interrupt. Either one is refused while the other holds the arena.
//  3. APRS is the lowest: it takes the arena only when it is free (from the I2S interrupt, modeArenaAprsTake), never
//     gives it back, and loses it to DIGITAL or RECORDER at any time. Every time it takes the arena afresh its
//     decoders start again from nothing - a packet that was half way through is lost, as it was before when the
//     recorder started (the decoder stood aside then too).
//  4. Every owner's buffers are checked against MODE_ARENA_SIZE when it is compiled (_Static_assert): one that grows
//     past it stops the build rather than overwriting the memory after the arena.
// New digital modes (NXDN, M17, ...) go in as DIGITAL: they are never on at the same time as P25 or YSF.

#define MODE_ARENA_SIZE 18856u   // the largest owner: P25 / YSF / NXDN / M17 / D-STAR (M17's Codec2 scratch, D-STAR's link, the P25 trunk follower)

typedef enum
{
	MODE_ARENA_FREE = 0,
	MODE_ARENA_DIGITAL,
	MODE_ARENA_RECORDER,
	MODE_ARENA_APRS,
	MODE_ARENA_SSTV
} modeArenaOwner_t;

extern uint8_t modeArenaMem[MODE_ARENA_SIZE];   // 8-byte aligned, in CCM: not DMA-able, not cleared at start-up

bool modeArenaAcquire(modeArenaOwner_t who);     // DIGITAL or RECORDER, main loop: false if the other one holds it
void modeArenaRelease(modeArenaOwner_t who);     // main loop: no effect unless who holds it
bool modeArenaAprsTake(bool *fresh);             // interrupt or task: false unless free or APRS's; *fresh: just taken
modeArenaOwner_t modeArenaOwner(void);
const char *modeArenaOwnerName(void);            // for the Memory page
uint32_t modeArenaRefusals(void);                // DIGITAL / RECORDER asks that were refused (each other's)

#endif
