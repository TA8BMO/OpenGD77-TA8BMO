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
typedef struct { chan_t ch; bool valid; uint32_t skipUntil; uint8_t skipReason; char heardAt[6]; } abSide_t;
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

static bool onAir(void) { return ((ab.cur == 0) && (now_ >= overFrom) && (now_ < overTo)); }
static uint32_t ticksGetMillis(void) { return now_; }
static bool abAudio(void)
{
	uint32_t from = ((tuned <= overFrom) ? (overFrom + ACQ_START) : (tuned + ACQ_LATE));
	return (onAir() && (now_ >= from));
}
static bool HRC6000DmrSeen(void) { return (onAir() && ((now_ - ((tuned > overFrom) ? tuned : overFrom)) > 180U)); }
static bool trxFrequencyIsBusy(void) { return (onAir() && (((now_ - overFrom) % 60U) < 30U)); } // a simplex station: every other 30 ms
static bool trxCarrierDetected(int d) { (void) d; return trxFrequencyIsBusy(); }
static uint32_t HRC6000GetReceivedTgOrPcId(void) { return 0; }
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
	printf("[SUMMARY] ab_turns: %d failed\n", failures);
	return failures;
}
