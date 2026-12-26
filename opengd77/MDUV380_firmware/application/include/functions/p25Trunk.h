/*
 * Copyright (C) 2026 TA8BMO
 *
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
#ifndef _OPENGD77_P25TRUNK_H_
#define _OPENGD77_P25TRUNK_H_

#include <stdint.h>
#include <stdbool.h>
#include "functions/rfP25Follow.h"

// All Mode: listening to a P25 Phase 1 trunked system. The channel's frequency is the control channel; RadioFoundry's
// follower (rfP25Follow.c) reads the grants there and says where to tune. This part keeps the rules of this radio:
//  - nothing is ever sent (the follower's transmit side is compiled out, and there is no send hook)
//  - an encrypted call gives no voice: an LDU is played only after the call said it is clear (its header, or the
//    encryption sync of an LDU2)
//  - a tune is only asked for here: the caller does it when it is out of the receive chain (p25TrunkTuneWanted)
// No RTOS or chip call: the PC test (sim/host/test_trunk.c) runs it as the radio does. All calls come from one task
typedef enum { P25_TRUNK_OFF = 0, P25_TRUNK_TG, P25_TRUNK_ALL, P25_TRUNK_MODES } p25TrunkMode_t;

typedef struct
{
	p25_follow_t fo;
	p25_follow_cfg_t cfg;
	p25_follow_cc_t cc;
	p25_call_t call;         // the call on the voice channel, put together from its units
	uint8_t mode;            // p25TrunkMode_t
	bool tunePending;
	uint32_t tuneHz;
	uint16_t encSkips;       // view.enc_skip as last seen
	bool encSeen;
	uint32_t encMs;          // ... and when it last moved
} p25Trunk_t;

void p25TrunkBegin(p25Trunk_t *t, uint8_t mode, uint32_t controlHz, uint16_t tg, uint32_t now);
void p25TrunkEnd(p25Trunk_t *t);
void p25TrunkSetTg(p25Trunk_t *t, uint16_t tg);
// A unit from the framer: true when it is a voice unit to play
bool p25TrunkUnit(p25Trunk_t *t, const p25_rx_unit_t *u, uint32_t now);
void p25TrunkTick(p25Trunk_t *t, uint32_t now);
bool p25TrunkTuneWanted(const p25Trunk_t *t, uint32_t *hz);
void p25TrunkTuned(p25Trunk_t *t, uint32_t now);   // the receiver is there, what it hears is the new channel
bool p25TrunkIsOn(const p25Trunk_t *t);
bool p25TrunkInVoice(const p25Trunk_t *t);         // on a voice channel, the call known to be clear
bool p25TrunkHasControl(const p25Trunk_t *t);      // a control channel is held (or was, under the call)
bool p25TrunkEncNote(const p25Trunk_t *t, uint32_t now, uint16_t *tg);   // an encrypted call was just passed over

#endif
