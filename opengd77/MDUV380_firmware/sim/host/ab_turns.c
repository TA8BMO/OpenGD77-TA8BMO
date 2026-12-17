// See ab_turns.cjs. Time goes in 1 ms steps, one uiAbTick() each.
// The receiver model: side 0 is a DMR frequency, side 1 a quiet one. Audio comes ACQ_START ms after an over begins when
// the receiver was on it already, ACQ_LATE ms after the retune when it joins in the middle (HR-C6000: late entry,
// timeslot agreement, then voice), and stops with the over.
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#define RADIO_MODE_NONE 0
#define RADIO_MODE_ANALOG 1
#define RADIO_MODE_DIGITAL 2
#define DMR_MODE_DMO 2
#define CODEPLUG_CSS_TONE_NONE 0xFFFF
#define UI_CPS 1
#define UI_HOTSPOT_MODE 2
#define UI_POWER_OFF 3
#define RADIO_DEVICE_PRIMARY 0
#define ACQ_START 420
#define ACQ_LATE 1300
typedef struct { uint8_t chMode; uint16_t rxTone; uint32_t rxFreq; } chan_t;
typedef struct { chan_t ch; bool valid; uint32_t skipUntil; uint8_t skipReason; uint8_t unread; uint8_t idle; char heardAt[6]; } abSide_t;
#include "ab_defines.h"
static struct
{
	struct { uint8_t hang; } set;
	abSide_t side[2];
	uint32_t t, lastAudio, lookTime, signalTime, talkTime;
	uint8_t sel, cur, state, looks;
	int8_t heardSide;
	bool vfo, running, stale, wasTx, replyDue, needDraw, haveCaller, dmrSeen;
} ab;
static uint32_t now_, tuned, overFrom, overTo;
static chan_t *currentChannelData;
static struct { int trxDMRModeRx; } dev = { DMR_MODE_DMO }, *currentRadioDevice = &dev;
static int melody_play_, *melody_play = NULL;

// What the receiver makes of the signal: a hotspot keeps its carrier up between its slots, and whether its frames are
// recognised (HRC6000DmrSeen) and how long joining takes are not known for every hotspot: both are varied (issue #15)
static uint32_t acqLate = ACQ_LATE;
static bool framesSeen = true, steady = false, noVoice = false;

// A carrier that is up without the wanted call: idleFrom .. overFrom. junkOn/junkOff: a signal of another kind, on and off
static uint32_t idleFrom = 0xFFFFFFFFU, junkOn = 0, junkOff = 0;

static bool idling(void) { return ((ab.cur == 0) && (now_ >= idleFrom) && (now_ < overFrom)); }
static bool junk(void) { return ((ab.cur == 0) && (junkOn != 0) && ((now_ % (junkOn + junkOff)) < junkOn)); }
static bool onAir(void) { return ((ab.cur == 0) && (now_ >= overFrom) && (now_ < overTo)); }
static uint32_t ticksGetMillis(void) { return now_; }
static bool abAudio(void)
{
	uint32_t from = ((tuned <= overFrom) ? (overFrom + ACQ_START) : (tuned + acqLate));
	return (onAir() && (noVoice == false) && (now_ >= from));
}
static bool HRC6000DmrSeen(void)
{
	uint32_t from = ((idleFrom < overFrom) ? idleFrom : overFrom);
	return (framesSeen && (onAir() || idling()) && ((now_ - ((tuned > from) ? tuned : from)) > 180U));
}
static bool trxFrequencyIsBusy(void) { return (idling() || junk() || (onAir() && (steady || (((now_ - overFrom) % 60U) < 30U)))); } // a simplex station: every other 30 ms
static bool trxCarrierDetected(int d) { (void) d; return trxFrequencyIsBusy(); }
static uint32_t HRC6000GetReceivedTgOrPcId(void) { return ((framesSeen && onAir() && (noVoice == false) && ((now_ - ((tuned > overFrom) ? tuned : overFrom)) > 360U)) ? 1U : 0U); }
static bool HRC6000CheckTalkGroupFilter(void) { return true; }
static void abTune(uint8_t side) { ab.cur = side; currentChannelData = &ab.side[side].ch; ab.dmrSeen = false; tuned = now_; }
static void abState(uint8_t state);
static void abHop(void) { abTune(1 - ab.cur); abState(AB_SEARCH); }
static bool uiAbEnabled(void) { return true; }
static void abFollowVfo(void) {}
static void abToneWatch(uint32_t n) { (void) n; }
static bool uiVFOModeNewScreenActive(void) { return true; }
static void abBuildOther(void) {}
static bool abTransmitting(void) { return false; }
static bool abMayRun(void) { return true; }
static int menuSystemGetCurrentMenuNumber(void) { return 0; }
static bool abAtRoot(void) { return true; }
static int trxGetMode(void) { return RADIO_MODE_DIGITAL; }
static chan_t *abChannel(uint8_t s) { return &ab.side[s].ch; }
static void abForceSelected(void) {}
static bool voicePromptsIsPlaying(void) { return false; }
static bool voiceRecorderIsPlaying(void) { return false; }
static int abTyped(void) { return 0; }
static bool uiChannelModeClockText(char *b, size_t n) { (void) b; (void) n; return false; }
#include "ab_under_test.h"

// The receiver on side 0 in this state, an over of 8 s beginning `after` ms later: the milliseconds of it not heard
static uint32_t lost(uint8_t state, uint8_t hang, uint32_t after)
{
	uint32_t heard = 0;

	memset(&ab, 0, sizeof(ab));
	ab.set.hang = hang;
	ab.side[0].ch = ab.side[1].ch = (chan_t) { RADIO_MODE_DIGITAL, CODEPLUG_CSS_TONE_NONE, 43500000U };
	ab.side[0].valid = ab.side[1].valid = true;
	ab.running = true;
	now_ = 100000U;
	abTune(0);
	now_ += 5000U;
	abState(state);
	overFrom = (now_ + after);
	overTo = (overFrom + 8000U);
	for (; now_ < overTo; now_++)
	{
		uiAbTick(false);
		heard += (abAudio() ? 1U : 0U);
	}
	return ((overTo - overFrom) - heard);
}

// After a key or a change of side in the middle of an over: the receiver was set up again `late` ms into it
static uint32_t lostJoin(uint32_t late)
{
	uint32_t heard = 0, from;

	(void) lost(AB_HOLD, 0, 60000U);
	now_ += 60000U;
	overFrom = (now_ - late);
	overTo = (now_ + 8000U);
	abTune(0);
	abState(AB_HOLD);
	from = now_;
	for (; now_ < overTo; now_++)
	{
		uiAbTick(false);
		heard += (abAudio() ? 1U : 0U);
	}
	return ((overTo - from) - heard);
}

static int failures;
static void report(const char *what, uint32_t worst, uint32_t limit)
{
	printf("[%s] A/B: %s: at most %u ms lost (limit %u)\n", ((worst <= limit) ? "PASS" : "FAIL"), what, (unsigned) worst, (unsigned) limit);
	failures += (worst > limit);
}

int main(void)
{
	uint32_t w;

	(void) melody_play_;
	for (uint8_t hang = 0; hang < 3; hang++)
	{
		char what[60];
		uint32_t end = (AB_HANG_SECONDS[hang] * 1000U);

		w = 0;
		for (uint32_t a = 0; a < (end - 200U); a += 7U) { uint32_t l = lost(AB_HANG, hang, a); if (l > w) w = l; }
		snprintf(what, sizeof(what), "answer within the %u s wait", (unsigned) (end / 1000U));
		report(what, w, (ACQ_START + 10U));
		w = 0;
		for (uint32_t a = (end - 200U); a < (end + 4000U); a += 7U) { uint32_t l = lost(AB_HANG, hang, a); if (l > w) w = l; }
		snprintf(what, sizeof(what), "answer after the %u s wait", (unsigned) (end / 1000U));
		report(what, w, (ACQ_LATE + 250U));
	}
	w = 0;
	for (uint32_t a = 40U; a < 6000U; a += 13U) { uint32_t l = lostJoin(a); if (l > w) w = l; }
	report("a key or change of side during an over", w, (ACQ_LATE + 10U));
	// A hotspot: steady carrier, frames recognised or not, joining slower than the model above
	steady = true;
	for (int seen = 0; seen < 2; seen++)
	{
		framesSeen = (seen != 0);
		for (acqLate = 1300U; acqLate <= 2500U; acqLate += 600U)
		{
			char what[80];

			w = 0;
			for (uint32_t a = 1800U; a < 9000U; a += 7U) { uint32_t l = lost(AB_HANG, 0, a); if (l > w) w = l; }
			snprintf(what, sizeof(what), "hotspot, joining takes %u ms, frames %s", (unsigned) acqLate, (seen ? "recognised" : "not recognised"));
			report(what, w, (acqLate + 250U));
		}
	}
	// The same carrier stays up between two overs (idle frames): the next over after a wait of `idle` ms on it
	framesSeen = true;
	for (acqLate = 1300U; acqLate <= 2500U; acqLate += 600U)
	{
		char what[80];

		w = 0;
		for (uint32_t idle = 200U; idle < 12000U; idle += 11U)
		{
			idleFrom = 108000U; // lost() starts at 105000
			uint32_t l = lost(AB_HANG, 0, 3000U + idle);
			if (l > w) w = l;
		}
		idleFrom = 0xFFFFFFFFU;
		snprintf(what, sizeof(what), "the next over on a carrier that stayed up, joining takes %u ms", (unsigned) acqLate);
		report(what, w, (1000U + ACQ_START + acqLate + 50U)); // it began too late in one check: the pause, then joining late
	}
	// Something that is not DMR, on and off on the DMR side: how long the receiver is away from the other side
	framesSeen = false;
	acqLate = ACQ_LATE;
	// 1.5 s at a time is also what a short over looks like, so each one is waited for: the other side pays for it
	for (int k = 0; k < 2; k++)
	{
		uint32_t away = 0, run = 0, worst = 0;

		junkOn = (k ? 4000U : 1500U);
		junkOff = (k ? 1000U : 1500U);
		(void) lost(AB_HOLD, 0, 600000U);
		overFrom = overTo = 0;
		abTune(0);
		abState(AB_SEARCH);
		for (uint32_t begin = now_; now_ < (begin + 60000U); now_++)
		{
			uiAbTick(false);
			run = ((ab.cur == 0) ? (run + 1U) : 0U);
			away += ((ab.cur == 0) ? 1U : 0U);
			if (((now_ - begin) > 8000U) && (run > worst)) worst = run;
		}
		report((k ? "noise 4 s on, 1 s off: each look at it" : "noise 1.5 s on and off: each look at it"), worst, (k ? 1400U : 2000U));
		report("the same, share of a minute in 0.1 %", (away / 60U), (k ? 700U : 850U));
		junkOn = 0;
	}
	// Idle for longer than AB_IDLE_SKIPS short pauses: back to the long pause, no worse than without them
	framesSeen = true;
	w = 0;
	for (uint32_t idle = 20000U; idle < 40000U; idle += 11U)
	{
		idleFrom = 108000U;
		uint32_t l = lost(AB_HANG, 0, 3000U + idle);
		if (l > w) w = l;
	}
	idleFrom = 0xFFFFFFFFU;
	report("the next over on a carrier idle for 20 to 40 s", w, (AB_SKIP_MS + ACQ_START + ACQ_LATE + 50U));
	// A short over that is missed, frames not recognised, and a real one 1.5 to 8 s later
	framesSeen = false;
	{
		uint32_t never = 0;

		w = 0;
		for (uint32_t gap = 1500U; gap < 8000U; gap += 50U)
		{
			for (uint32_t a = 0; a < 170U; a += 10U)
			{
				uint32_t heard = 0;

				(void) lost(AB_HOLD, 0, 600000U);
				overFrom = overTo = 0;
				abTune(1);
				abState(AB_SEARCH);
				for (uint32_t end = (now_ + 2000U + a); now_ < end; now_++) uiAbTick(false);
				noVoice = true;                           // too short to be heard
				overFrom = now_; overTo = (now_ + 1250U);
				for (; now_ < (overTo + gap); now_++) uiAbTick(false);
				noVoice = false;
				overFrom = now_; overTo = (now_ + 8000U);
				for (; now_ < overTo; now_++) { uiAbTick(false); heard += (abAudio() ? 1U : 0U); }
				never += (heard == 0U);
				if ((8000U - heard) > w) w = (8000U - heard);
			}
		}
		report("the over after a short one that was missed", w, (ACQ_LATE + 250U));
		report("the same, overs never heard", never, 0U);
	}
	// A repeater that idles for good: three quarters of the time (a check of 3 s, a pause of 3 s with looks in between)
	{
		uint32_t away = 0;

		framesSeen = true;
		(void) lost(AB_HOLD, 0, 60000U);
		idleFrom = now_;
		overFrom = (now_ + 120000U);
		overTo = (overFrom + 1U);
		for (uint32_t begin = now_; now_ < overFrom; now_++)
		{
			uiAbTick(false);
			away += (((ab.cur == 0) && ((now_ - begin) > 30000U)) ? 1U : 0U);
		}
		idleFrom = 0xFFFFFFFFU;
		report("a repeater idling for good, share of the time in 0.1 %", (away / 90U), 800U);
	}
	// A carrier with nothing to hear on the DMR side must not keep the receiver from the other one for long
	framesSeen = false;
	acqLate = ACQ_LATE;
	noVoice = true;
	{
		uint32_t away = 0, run = 0, worstLater = 0;

		(void) lost(AB_HOLD, 0, 60000U);
		overFrom = now_;
		overTo = (now_ + 60000U);
		for (uint32_t begin = now_; now_ < overTo; now_++)
		{
			uiAbTick(false);
			run = ((ab.cur == 0) ? (run + 1U) : 0U);
			away += ((ab.cur == 0) ? 1U : 0U);
			if (((now_ - begin) > 8000U) && (run > worstLater)) worstLater = run;
		}
		printf("       a steady carrier without a call took %u %% of a minute\n", (unsigned) (away / 600U));
		report("a steady carrier without a call, each later look at it", worstLater, 1000U);
		report("the same, share of a minute in 0.1 %", (away / 60U), 700U);
	}
	printf("[SUMMARY] ab_turns: %d failed\n", failures);
	return failures;
}
