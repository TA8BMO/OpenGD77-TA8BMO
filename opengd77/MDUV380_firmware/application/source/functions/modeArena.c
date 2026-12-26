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
#include "main.h"
#include "functions/modeArena.h"

// The rules are in modeArena.h.
//
// The owner is one byte, so the I2S interrupt reading it always sees a whole value. The main loop's take and give
// back are done with interrupts off, so the interrupt never runs between the main loop's look and its write. The
// interrupt's own take needs nothing of the sort: the main loop cannot run while an interrupt does.

__attribute__((section(".ccmnoload"), aligned(8))) uint8_t modeArenaMem[MODE_ARENA_SIZE];

static volatile uint8_t arenaOwner = MODE_ARENA_FREE;   // .bss: free from power on
static volatile uint32_t arenaRefusals = 0;

bool modeArenaAcquire(modeArenaOwner_t who)
{
	bool ok;
	uint32_t primask;

	if ((who != MODE_ARENA_DIGITAL) && (who != MODE_ARENA_RECORDER) && (who != MODE_ARENA_SSTV))
	{
		return false;
	}

	primask = __get_PRIMASK();
	__disable_irq();
	ok = ((arenaOwner == MODE_ARENA_FREE) || (arenaOwner == MODE_ARENA_APRS) || (arenaOwner == (uint8_t) who));
	if (ok)
	{
		arenaOwner = (uint8_t) who;   // APRS, if it had it, finds this at its next block and stands aside
	}
	else
	{
		arenaRefusals++;
	}
	__set_PRIMASK(primask);

	return ok;
}

void modeArenaRelease(modeArenaOwner_t who)
{
	uint32_t primask = __get_PRIMASK();

	__disable_irq();
	if (arenaOwner == (uint8_t) who)
	{
		arenaOwner = MODE_ARENA_FREE;
	}
	__set_PRIMASK(primask);
}

bool modeArenaAprsTake(bool *fresh)
{
	bool ok;
	uint32_t primask = __get_PRIMASK();

	__disable_irq();   // for the benchmark, which calls this from the main loop; in the I2S interrupt only a moment's hold
	*fresh = (arenaOwner == MODE_ARENA_FREE);
	ok = (*fresh || (arenaOwner == MODE_ARENA_APRS));
	if (*fresh)
	{
		arenaOwner = MODE_ARENA_APRS;
	}
	__set_PRIMASK(primask);

	return ok;
}

modeArenaOwner_t modeArenaOwner(void)
{
	return (modeArenaOwner_t) arenaOwner;
}

const char *modeArenaOwnerName(void)
{
	switch (arenaOwner)
	{
		case MODE_ARENA_DIGITAL:
			return "DIG";
		case MODE_ARENA_RECORDER:
			return "REC";
		case MODE_ARENA_APRS:
			return "APRS";
		case MODE_ARENA_SSTV:
			return "SSTV";
		default:
			return "free";
	}
}

uint32_t modeArenaRefusals(void)
{
	return arenaRefusals;
}
