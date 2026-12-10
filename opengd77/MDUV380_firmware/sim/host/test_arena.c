// TA8BMO simulation: the mode arena's ownership rules (application/source/functions/modeArena.c, built as it is).
// The scenarios are the ones the radio goes through: APRS decoding on FM, a recording starting and ending, a move to
// P25 / YSF, the hotspot ending the mode, and the order the main loop and the I2S interrupt can meet in.
#include "sim_common.h"
#include "main.h"
#include "functions/modeArena.h"

static void scenarioPowerOn(void)
{
	bool fresh = false;

	CHECK(modeArenaOwner() == MODE_ARENA_FREE, "power on: the arena is free", "%s", modeArenaOwnerName());
	CHECK(modeArenaAprsTake(&fresh) && fresh, "APRS takes it on the first audio block, afresh", "fresh=%d", fresh);
	CHECK(modeArenaAprsTake(&fresh) && !fresh, "the next block: still APRS's, not fresh (no reset each block)", "fresh=%d", fresh);
	CHECK(sim_primask == 0, "the interrupt mask is put back", "primask=%u", sim_primask);
}

static void scenarioRecording(void)
{
	bool fresh = false;

	CHECK(modeArenaAcquire(MODE_ARENA_RECORDER), "a recording starts: the recorder takes it from APRS", "%s", modeArenaOwnerName());
	CHECK(!modeArenaAprsTake(&fresh), "APRS stands aside while recording", "%s", modeArenaOwnerName());
	CHECK(!modeArenaAcquire(MODE_ARENA_DIGITAL), "P25 / YSF is refused while the recorder has it", "refusals=%u", modeArenaRefusals());
	CHECK(modeArenaRefusals() == 1, "the refusal is counted (RAM page 'ref')", "%u", modeArenaRefusals());
	modeArenaRelease(MODE_ARENA_DIGITAL);
	CHECK(modeArenaOwner() == MODE_ARENA_RECORDER, "a give-back by someone who does not hold it changes nothing", "%s", modeArenaOwnerName());
	modeArenaRelease(MODE_ARENA_RECORDER);
	CHECK(modeArenaOwner() == MODE_ARENA_FREE, "the recording ends: free", "%s", modeArenaOwnerName());
	CHECK(modeArenaAprsTake(&fresh) && fresh, "APRS takes it back afresh (its decoders start again)", "fresh=%d", fresh);
}

static void scenarioDigital(void)
{
	bool fresh = false;

	CHECK(modeArenaAcquire(MODE_ARENA_DIGITAL), "P25 mode starts: takes it from APRS", "%s", modeArenaOwnerName());
	CHECK(modeArenaAcquire(MODE_ARENA_DIGITAL), "asking again while holding it is fine", "%s", modeArenaOwnerName());
	CHECK(!modeArenaAprsTake(&fresh), "APRS cannot take it during P25", "%s", modeArenaOwnerName());
	CHECK(!modeArenaAcquire(MODE_ARENA_RECORDER), "the recorder cannot take it during P25", "%s", modeArenaOwnerName());
	modeArenaRelease(MODE_ARENA_DIGITAL);
	CHECK(modeArenaAcquire(MODE_ARENA_DIGITAL), "P25 -> YSF: given back and taken again", "%s", modeArenaOwnerName());
	modeArenaRelease(MODE_ARENA_DIGITAL);
	CHECK(modeArenaOwner() == MODE_ARENA_FREE, "YSF -> FM: free", "%s", modeArenaOwnerName());
}

static void scenarioBadOwner(void)
{
	CHECK(!modeArenaAcquire(MODE_ARENA_APRS), "APRS cannot use the main loop's take (only modeArenaAprsTake)", "%s", modeArenaOwnerName());
	CHECK(!modeArenaAcquire(MODE_ARENA_FREE), "'free' is not an owner", "%s", modeArenaOwnerName());
	CHECK(modeArenaOwner() == MODE_ARENA_FREE, "nothing changed", "%s", modeArenaOwnerName());
}

// The I2S interrupt can arrive between any two steps of the main loop. Every interleaving of "APRS block" with the
// main loop's take must end with one owner, and APRS must never be left believing it has a buffer someone else uses.
static void scenarioInterleave(void)
{
	int bad = 0;

	for (int k = 0; k < 1000; k++)
	{
		bool fresh;
		bool aprsHas;

		modeArenaRelease(modeArenaOwner());
		if (simRand() & 1u)
		{
			(void) modeArenaAprsTake(&fresh);
		}
		modeArenaOwner_t who = (simRand() & 1u) ? MODE_ARENA_DIGITAL : MODE_ARENA_RECORDER;
		bool got = modeArenaAcquire(who);

		aprsHas = modeArenaAprsTake(&fresh);
		if (!got || aprsHas || (modeArenaOwner() != who))
		{
			bad++;
		}
	}
	CHECK(bad == 0, "1000 random orders of interrupt and main loop: one owner, APRS always out", "bad=%d", bad);
	modeArenaRelease(modeArenaOwner());
}

static void scenarioAlignment(void)
{
	CHECK((((uintptr_t) modeArenaMem) & 7u) == 0, "the arena is 8-byte aligned", "%p", (void *) modeArenaMem);
	CHECK(MODE_ARENA_SIZE >= 18344u, "the arena holds the largest owner (P25 / YSF / NXDN / M17 / D-STAR, 18344 bytes)", "%u", (unsigned) MODE_ARENA_SIZE);
}

int main(void)
{
	simBegin("arena");
	simSeed(1);
	scenarioPowerOn();
	scenarioRecording();
	scenarioDigital();
	scenarioBadOwner();
	scenarioInterleave();
	scenarioAlignment();
	return simEnd();
}
