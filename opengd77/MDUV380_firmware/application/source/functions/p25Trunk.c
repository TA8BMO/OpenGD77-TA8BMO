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

#include <string.h>
#include "functions/p25Trunk.h"

#define P25TRUNK_HI(name)    __attribute__((section(".hiconst.p25trunk." name)))   // above the DMR codec, not in .text
#define P25TRUNK_HOLD_MS     2000u    // every talk group: after a call its own answers come first for this long
#define P25TRUNK_ENC_NOTE_MS 3000u

P25TRUNK_HI("hook") static void trunkTuneHook(uint32_t hz, uint8_t what, uint32_t id, void *ctx)
{
	p25Trunk_t *t = (p25Trunk_t *) ctx;

	(void) what;
	(void) id;
	t->tuneHz = hz;
	t->tunePending = true;
}

static const p25_follow_hooks_t trunkHooks = { .tune = trunkTuneHook, .fallback = NULL, .send = NULL };

P25TRUNK_HI("begin") void p25TrunkBegin(p25Trunk_t *t, uint8_t mode, uint32_t controlHz, uint16_t tg, uint32_t now)
{
	memset(t, 0, sizeof(*t));
	t->mode = mode;
	t->cc.hz = controlHz;
	t->cc.site = 0xFF;
	t->cfg.wacn = P25_FOLLOW_WACN_ANY;
	t->cfg.sysid = P25_FOLLOW_SYSID_ANY;
	t->cfg.nac = P25_NAC_ANY;
	t->cfg.flags = (uint8_t)(P25_FOLLOW_SKIP_ENC | P25_FOLLOW_NO_UNIT | ((mode == P25_TRUNK_ALL) ? P25_FOLLOW_ALL_GROUPS : 0u));
	t->cfg.hold_ms = ((mode == P25_TRUNK_ALL) ? P25TRUNK_HOLD_MS : 0u);
	t->cfg.talk_group = tg;
	t->cfg.ncc = 1;
	t->cfg.cc = &t->cc;
	p25_follow_begin(&t->fo, &t->cfg, &trunkHooks, t, now);
}

P25TRUNK_HI("end") void p25TrunkEnd(p25Trunk_t *t)
{
	p25_follow_end(&t->fo);
	t->mode = P25_TRUNK_OFF;
	t->tunePending = false;
}

P25TRUNK_HI("tg") void p25TrunkSetTg(p25Trunk_t *t, uint16_t tg)
{
	t->cfg.talk_group = tg;
}

P25TRUNK_HI("ison") bool p25TrunkIsOn(const p25Trunk_t *t)
{
	return (t->mode != P25_TRUNK_OFF);
}

P25TRUNK_HI("invoice") bool p25TrunkInVoice(const p25Trunk_t *t)
{
	return ((t->fo.view.state == P25_FOLLOW_VOICE) && (t->tunePending == false) && t->call.have_alg && (t->call.algid == P25_ALGID_CLEAR));
}

P25TRUNK_HI("hascc") bool p25TrunkHasControl(const p25Trunk_t *t)
{
	return ((t->fo.view.state == P25_FOLLOW_CONTROL) || (t->fo.view.state == P25_FOLLOW_VOICE));
}

P25TRUNK_HI("encnote") bool p25TrunkEncNote(const p25Trunk_t *t, uint32_t now, uint16_t *tg)
{
	*tg = t->fo.view.refused_tg;
	return (t->encSeen && (t->fo.view.refused == P25_REFUSE_ENC) && ((now - t->encMs) < P25TRUNK_ENC_NOTE_MS));
}

P25TRUNK_HI("note") static void trunkNoteEnc(p25Trunk_t *t, uint32_t now)
{
	if (t->fo.view.enc_skip != t->encSkips)
	{
		t->encSkips = t->fo.view.enc_skip;
		t->encMs = now;
		t->encSeen = true;
	}
}

// What the call says of itself
P25TRUNK_HI("fields") static void trunkCallFields(p25Trunk_t *t, const p25_rx_unit_t *u)
{
	uint8_t buf[P25_HDR_BYTES];
	p25_lc_t lc;

	switch (u->duid)
	{
		case P25_DUID_HDU:
			memset(&t->call, 0, sizeof(t->call));   // a new call, whatever the last one was
			if (p25_hdu_get(u->air, buf) >= 0)
			{
				t->call.algid = buf[10];
				t->call.have_alg = true;
			}
			break;
		case P25_DUID_LDU1:
			if ((p25_ldu_lc_get(u->air, buf) >= 0) && p25_lc_parse(buf, &lc))
			{
				t->call.lc = lc;
				t->call.have_lc = true;
			}
			break;
		case P25_DUID_LDU2:
			if (p25_ldu_es_get(u->air, buf) >= 0)
			{
				t->call.algid = buf[9];
				t->call.have_alg = true;
			}
			break;
		default:
			return;
	}
	t->call.nac = u->nac;
}

P25TRUNK_HI("unit") bool p25TrunkUnit(p25Trunk_t *t, const p25_rx_unit_t *u, uint32_t now)
{
	bool voice = ((u->duid == P25_DUID_LDU1) || (u->duid == P25_DUID_LDU2));

	if ((t->mode == P25_TRUNK_OFF) || t->tunePending)
	{
		return false;    // of the channel being left
	}
	if (t->fo.view.state == P25_FOLLOW_VOICE)
	{
		trunkCallFields(t, u);
	}
	p25_follow_unit(&t->fo, u, now);
	if (t->tunePending == false)
	{
		p25_follow_call(&t->fo, &t->call, now);   // encrypted, or another talk group's: it goes back
	}
	trunkNoteEnc(t, now);
	return (voice && p25TrunkInVoice(t));
}

P25TRUNK_HI("tick") void p25TrunkTick(p25Trunk_t *t, uint32_t now)
{
	if (t->mode != P25_TRUNK_OFF)
	{
		p25_follow_tick(&t->fo, now);
	}
}

P25TRUNK_HI("wanted") bool p25TrunkTuneWanted(const p25Trunk_t *t, uint32_t *hz)
{
	*hz = t->tuneHz;
	return ((t->mode != P25_TRUNK_OFF) && t->tunePending);
}

P25TRUNK_HI("tuned") void p25TrunkTuned(p25Trunk_t *t, uint32_t now)
{
	memset(&t->call, 0, sizeof(t->call));
	t->tunePending = false;
	p25_follow_retuned(&t->fo, now);
}
