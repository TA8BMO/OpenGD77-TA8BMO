/*
 * Copyright (C) 2026 TA8BMO
 *
 * A/B listening on the channel screen (TA8BMO).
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
 */
#include "user_interface/uiAbMode.h"
#include "user_interface/uiGlobals.h"
#include "user_interface/menuSystem.h"
#include "user_interface/uiUtilities.h"
#include "user_interface/uiLocalisation.h"
#include "functions/dmrSms.h"
#include "functions/allMode.h"
#include "functions/trx.h"
#include "functions/settings.h"
#include "functions/codeplug.h"
#include "user_interface/uiModern.h"
#include "functions/sound.h"
#include "functions/ticks.h"
#include "functions/voicePrompts.h"
#include "functions/voiceRecorder.h"
#include "functions/toneFinder.h"
#include "functions/aprs.h"
#include "functions/fiveToneDecode.h"
#include "functions/dtmfDecode.h"
#include "functions/morseDecode.h"
#if __has_include("functions/p25RxTest.h")
#include "functions/p25RxTest.h" // All Mode, where the firmware has it
#include "functions/digModes.h"
#endif
#include "hardware/EEPROM.h"
#include "hardware/HR-C6000.h"
#include "utils.h"
#include <string.h>
#include <stddef.h>

// ---------------------------------------------------------------------------
// A/B: two channels listened to in turn.
//
// The radio has one receiver, so "at the same time" is taking turns: a few tens
// of milliseconds on each side, and staying where there is something to hear.
//
// One side is SELECTED: it is the ordinary channel screen's own channel, in the
// ordinary places (channelScreenChannelData, currentZone, the override TG...), so
// every key, menu and PTT works on it exactly as without A/B. The other side is a
// copy kept here. "cur" is the side the receiver is on at the moment. While it is
// on the other side, currentChannelData points at the copy; before anything that
// could act on the channel - a key, PTT, a menu that is not on the list below -
// the receiver is put back on the selected side first.
//
// B can also be the VFO: a copy of the VFO in use, written back when it changes.
//
// The VFO screen works the same way with VFO A and VFO B as the sides. Both of
// them are in memory for good, in settingsVFOChannel[], so nothing is copied, and
// the selected side is always nonVolatileSettings.currentVFONumber. It has a pair
// of side records of its own (ab.side points at the pair in use), so the channel
// screen finds its two channels as it left them.
// ---------------------------------------------------------------------------

#define AB_HOLD_KEY_MS     1000  // stays on the selected side after a key
#define AB_SKIP_MS         3000  // a signal that gave no audio is passed over for this long
// DMR frames without a call are a repeater or hotspot between two overs, or one with traffic on its other timeslot, and a
// call that is not let through is followed by the next one: ours comes on the same carrier. So these are passed over for
// less, that its beginning is not lost
#define AB_SKIP_IDLE_MS    1000
#define AB_IDLE_SKIPS      4     // after so many in a row the looks get shorter (AB_CHECK_DMR_AGAIN_MS): one that stays on for good must not keep the receiver from the other side
// The scan's own fastest steps. The squelch is measured only every 25ms, so while
// taking turns the carrier is looked for directly, as the scan does it.
#define AB_DWELL_FM_MS     30
#define AB_DWELL_DMR_MS    32
#define AB_DWELL_DMO_MS    62    // a simplex DMR station is only on the air half the time
#define AB_SETTLE_MS       10    // after retuning, before the noise figure means anything
#define AB_LOOK_MS         4     // between two looks
#define AB_TONE_SHOWN_MS   300000U // a 5-Tone or DTMF caller stays on the screen this long
#define AB_CHECK_FM_MS     300
#define AB_CHECK_TONE_MS   600
#define AB_CHECK_DMR_MS    900
// A DMR call caught in the middle (always, when taking turns) needs, after the
// retune: the colour code found again (8 frames), the late entry and the
// timeslot agreed (5 frames), then the voice. About 1-1.5s, more than
// AB_CHECK_DMR_MS. So once DMR frames are seen on the side it is waited for
// this long. So is a signal that has just come up, recognised or not: giving it up after AB_CHECK_DMR_MS and then
// passing it over for AB_SKIP_MS left the first 4 seconds of a hotspot's call silent (GitHub issue #15). What gave
// nothing in that time is most likely not DMR: from then on it gets AB_CHECK_DMR_MS, until the side has been found
// without a carrier AB_QUIET_LOOKS times in a row (a second or two).
#define AB_CHECK_DMR_SYNC_MS 3000
#define AB_CHECK_DMR_AGAIN_MS 1800 // one that has been looked at before and is only idling, or carries a call that is not for us
#define AB_QUIET_LOOKS     15
#define AB_CHECK_CALL_MS   1000  // and this much longer when a call that is let through has begun by then: its voice is next
// P25, C4FM, NXDN, M17 and D-STAR: only a carrier is looked for while taking turns. Where there is one the side's decoder is
// started. In this time its sync has to come: D-STAR's returns every 420ms only, P25's every 180, the others' sooner
#define AB_CHECK_DIG_MS    1100
#define AB_CHECK_DIG_SYNC_MS 2500 // and once it has, a voice to follow it (data, or an encrypted call, has none)
#define AB_DIG_RETRY_MS    100   // the decoder did not start (the recorder still had its memory): again after this
#define AB_CHECK_LOST_MS   120
#define AB_CHECK_LOST_DMR_MS 400 // DMR: the voice sync comes every 360ms, and the squelch may flicker until then
#define AB_END_FM_MS       300
#define AB_END_DMR_MS      700
// After a DMR transmission, however short "Wait" is: a hotspot or the network answers (unlink, parrot) after a few
// seconds and often only briefly, too short to be found again while taking turns (GitHub issue #15)
#define AB_REPLY_DMR_MS    5000

// A signal this recent counts as still there: a simplex DMR station is on the air only every other 30ms
#define AB_SIGNAL_MS       120

#define AB_STORE_ADDR      0x6A10 // free space after the call log's clear mark (0x6A00..0x6A07), same 4K sector
// The channel screen's bits of nonVolatileSettings.tsManualOverride, see
// tsSetManualOverride() and tsSetContactHasBeenOverriden().
#define AB_TS_SHIFT        (2 * (int) CHANNEL_CHANNEL)
#define AB_TS_CONTACT_BIT  (1U << ((3 * 2) + (int) CHANNEL_CHANNEL))
#define AB_TS_BITS         ((3U << AB_TS_SHIFT) | AB_TS_CONTACT_BIT)

#define AB_STORE_MAGIC     0x31424141U // "AAB1"

typedef enum
{
	AB_SEARCH = 0, // taking turns
	AB_CHECK,      // a signal: is it one we are meant to hear?
	AB_LOCK,       // hearing it
	AB_HANG,       // it stopped: wait for the answer
	AB_HOLD        // a key was pressed: the selected side for a moment
} abState_t;

// What the DMR code keeps in global variables for the channel in use.
typedef struct
{
	struct_codeplugRxGroup_t rxGroup;
	struct_codeplugContact_t contact;
	int      lastLoadedRxGroup;
	uint32_t tgOrPc;
	uint32_t dmrId;
	int      ts;
} abLive_t;

typedef struct
{
	struct_codeplugChannel_t ch;
	abLive_t live;
	char     label[20];     // zone and channel number, as shown
	uint32_t overrideTG;
	uint16_t tsBits;
	int16_t  tgIndex;
	int16_t  zone;
	int16_t  number;        // channel number, 1..1024; 0: none
	bool     valid;
	uint32_t skipUntil;     // passed over until then; 0: not
	uint8_t  unread;        // DMR: the signal here gave nothing when it was waited for; counts down on looks without a carrier
	uint8_t  idle;          // DMR: how many times in a row there were frames without a call
	uint8_t  skipReason;    // 0: none, 1: tone, 2: nothing to hear, 3: a DMR call of another talkgroup, 4: DMR without a call
	char     heardAt[6];    // "14:30", empty when nothing was heard
	char     lastCall[11];  // the last digital caller heard on this side, kept until another one
	char     lastAt[6];     // and when, "14:30"; empty without a clock
	uint32_t lastFreq;      // on this frequency: shown only while the side is still on it
} abSide_t;

typedef struct
{
	uint32_t magic;
	uiAbSettings_t set;
	uint8_t  selected;
	int16_t  zone;
	int16_t  number;
	uint16_t sum;
} abStore_t;

typedef struct
{
	uiAbSettings_t set;
	abSide_t store[2][2];   // [0]: the channel screen's sides, [1]: the VFO screen's
	abSide_t *side;         // the pair in use
	abStore_t stored;       // what is in the flash now
	uint32_t t;             // when the state started
	uint32_t lastAudio;
	uint32_t footerTime;
	uint32_t liveTime;
	uint8_t  sel;
	uint8_t  cur;
	uint8_t  state;
	int8_t   heardSide;     // last side something was heard on, -1 after a key
	uint8_t  chSel;         // the channel screen's selected side, while on the VFO screen
	bool     vfo;           // on the VFO screen
	uint8_t  looks;         // carriers seen in a row since the retune
	uint32_t lookTime;      // when the carrier was last looked for
	uint32_t signalTime;    // when a signal was last there while waiting (AB_HANG, AB_HOLD); 0: not since the state began
	uint32_t talkTime;      // when the conversation being heard began
	uint32_t toneTime;      // when the last 5-Tone or DTMF code came in
	int8_t   toneSide;      // and on which side; -1: none to show
	bool     drawnRx;       // the selected side was drawn as receiving
	bool     running;
	bool     stale;         // the other side has to be read again
	bool     wasTx;
	bool     replyDue;  // the side was just transmitted on in DMR: its answer is waited for
	bool     needDraw;
	bool     haveCaller;    // the DMR caller on screen belongs to the side being heard
	bool     dmrSeen;       // DMR frames, or the side's digital mode's, came in since the last retune
	uint8_t  keepDst;       // the selected side's M17 or D-STAR destination while its decoder is off
	int16_t  keepFor;       // and whose it is: the channel, or a VFO (AB_KEEP_VFO); 0: none
	uint32_t digTry;        // no attempt to start the decoder before this
} ab_t;

#define AB_KEEP_VFO        (-2) // and with the side added

__attribute__((section(".ccmnoload"))) static ab_t ab; // CCM, not cleared at start: abInit() does it
static bool abReady = false;

static const uint8_t AB_HANG_SECONDS[3] = { 2, 5, 10 };

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------
static bool abIsVfo(uint8_t side)
{
	return ((ab.vfo == false) && (side == 1) && (ab.set.bIsVfo != 0));
}

static int abRootMenu(void)
{
	return (ab.vfo ? UI_VFO_MODE : UI_CHANNEL_MODE);
}

static bool abAtRoot(void)
{
	return (menuSystemGetRootMenuNumber() == abRootMenu());
}

// How many digits, or what number, have been typed and not taken over yet.
static int abTyped(void)
{
	return (ab.vfo ? uiDataGlobal.FreqEnter.index : uiChannelModeTypedNumber());
}

// The range scan of the VFO screen, running or only set up.
static bool abRangeScan(void)
{
	return (ab.vfo && uiVFOModeIsRangeScan());
}

static struct_codeplugChannel_t *abChannel(uint8_t side)
{
	if (ab.vfo)
	{
		return &settingsVFOChannel[side];
	}
	return ((side == ab.sel) ? &channelScreenChannelData : &ab.side[side].ch);
}

// All Mode: P25, C4FM, NXDN, M17 or D-STAR. Their decoder belongs to the side the receiver is on and runs only where
// there is something to decode, or after a key. Firmware without those modes has none of this.
typedef struct
{
	const char *name;
	char target[SCREEN_LINE_BUFFER_SIZE];
	char code[8];
	bool inCall;
} abDigital_t;

#if __has_include("functions/p25RxTest.h")
static bool abDigitalOn(void)
{
	return p25ModeIsOn();
}

static uint8_t abProgrammedMode(uint8_t side)
{
	return ((ab.vfo || abIsVfo(side)) ? digModeVfoMode(abChannel(side)) : codeplugChannelDigitalMode(abChannel(side)));
}

static void abLeaveManualDigital(void)
{
	// On the other side already: the decoder is that side's
	if ((ab.cur == ab.sel) && abDigitalOn() && (codeplugChannelDigitalMode(abChannel(ab.sel)) == 0)) // a VFO's own mode too: nothing else stops it
	{
		p25ModeStop();
	}
}

// A P25 trunk is followed all the time: its control channel tells where the calls are
static bool abNeedsAll(uint8_t side)
{
	return digModeIsAll(abChannel(side)) || ((abProgrammedMode(side) == 2) &&
			(((codeplugChannelDigitalMode(abChannel(side)) == 2) ? abChannel(side)->encrypt : digModesGlobal()->p25Trunk) != 0));
}

static int16_t abKeepId(uint8_t side)
{
	return ((ab.vfo || abIsVfo(side)) ? (int16_t) (AB_KEEP_VFO - side) :
			((side == ab.sel) ? (int16_t) uiDataGlobal.currentSelectedChannelNumber : ab.side[side].number));
}

// The settings the digital modes work with: this side's channel's own, or the radio's
static void abDigitalSettings(uint8_t side)
{
	bool own = ((ab.vfo == false) && (abIsVfo(side) == false));

	digModeChannelPrepare((own ? abChannel(side) : NULL), (own ? abKeepId(side) : 0));
}

// Before the receiver leaves a side
static void abDigitalStop(void)
{
	if (abDigitalOn())
	{
		if (ab.cur == ab.sel)
		{
			ab.keepDst = ((digModeKind() == DIGMODE_DSTAR) ? dstarDstIndex() : m17DstIndex());
			ab.keepFor = abKeepId(ab.sel);
		}
		p25ModeStop();
	}
}

// The decoder of the side the receiver is on. byKey: at once, else not over a voice prompt or a beep
static bool abDigitalStart(bool byKey)
{
	uint32_t now = ticksGetMillis();
	uint8_t mode = abProgrammedMode(ab.cur);

	if (abDigitalOn())
	{
		return true;
	}
	if ((mode == 0) || (trxGetMode() != RADIO_MODE_DIGITAL) ||
			((byKey == false) && (((int32_t) (now - ab.digTry) < 0) || voicePromptsIsPlaying() || (melody_play != NULL))))
	{
		return false;
	}
	ab.digTry = (now + AB_DIG_RETRY_MS);
	abDigitalSettings(ab.cur);
	digModeRestart((digModeKind_t) (mode - 1), ((codeplugChannelDigitalMode(abChannel(ab.cur)) == 6) ? abChannel(ab.cur)->encrypt : 0));
	if (abDigitalOn() && (ab.cur == ab.sel) && (ab.keepFor != 0) && (ab.keepFor == abKeepId(ab.sel)))
	{
		if (mode == 6)
		{
			dstarDstIndexSet(ab.keepDst);
		}
		else if ((mode == 5) && (codeplugChannelDigitalMode(abChannel(ab.cur)) == 5))
		{
			m17DstIndexSet(ab.keepDst);
		}
	}
	return abDigitalOn();
}

static bool abDigitalSync(void)
{
	return digModeHasSync();
}

static bool abDigital(abDigital_t *d)
{
	if (p25ModeIsOn() == false)
	{
		return false;
	}

	d->inCall = ((trxTransmissionEnabled == false) && p25ModeInCall());
	digModeTargetText(d->target, sizeof(d->target));
	switch (digModeKind())
	{
		case DIGMODE_YSF:
			d->name = "YSF";
			snprintf(d->code, sizeof(d->code), "DG%02u", (unsigned) c4fmModeDgid());
			break;
		case DIGMODE_NXDN:
			d->name = (nxdnModeIsFast() ? "NX96" : "NXDN");
			snprintf(d->code, sizeof(d->code), "RAN%u", (unsigned) nxdnModeRan());
			break;
		case DIGMODE_M17:
			d->name = "M17";
			snprintf(d->code, sizeof(d->code), "CAN%u", (unsigned) m17ModeCan());
			break;
		case DIGMODE_DSTAR:
			d->name = "DSTAR";
			d->code[0] = 0;
			break;
		default:
			d->name = "P25";
			snprintf(d->code, sizeof(d->code), "N%03X", (unsigned) p25ModeNac());
			break;
	}
	return true;
}

// The digital mode of a side, whether its decoder is on or not. False: FM or DMR
static bool abDigitalOf(uint8_t side, abDigital_t *d)
{
	static const char *const modes[] = { "P25", "YSF", "NXDN", "M17", "DSTAR" };
	uint8_t mode;

	if ((side == ab.cur) && abDigital(d))
	{
		return true;
	}
	mode = abProgrammedMode(side);
	if (mode == 0)
	{
		return false;
	}
	d->name = modes[mode - 2];
	d->inCall = false;
	digModeStoredText(abChannel(side), mode, (((side == ab.sel) && (ab.keepFor != 0) && (ab.keepFor == abKeepId(side))) ? (int) ab.keepDst : -1),
			d->target, sizeof(d->target), d->code, sizeof(d->code));
	return true;
}
#else
static bool abDigitalOn(void)
{
	return false;
}

static uint8_t abProgrammedMode(uint8_t side)
{
	(void) side;
	return 0;
}

static void abLeaveManualDigital(void)
{
}

static bool abNeedsAll(uint8_t side)
{
	(void) side;
	return false;
}

static void abDigitalSettings(uint8_t side)
{
	(void) side;
}

static void abDigitalStop(void)
{
}

static bool abDigitalStart(bool byKey)
{
	(void) byKey;
	return false;
}

static bool abDigitalSync(void)
{
	return false;
}

static bool abDigital(abDigital_t *d)
{
	(void) d;
	return false;
}

static bool abDigitalOf(uint8_t side, abDigital_t *d)
{
	(void) side;
	(void) d;
	return false;
}
#endif

// What takes no turns: a digital mode put on a plain channel for now (SK2 and *), which nothing would start again, and a
// P25 trunk. The receiver stays on the selected side, with manual A/B selection still available.
static bool abManualDigital(void)
{
	return (abDigitalOn() && (ab.cur == ab.sel) && (abProgrammedMode(ab.sel) == 0));
}

static bool abNeedsSelectedReceiver(void)
{
	uint8_t other = 1 - ab.sel;

	return (abManualDigital() || abNeedsAll(ab.sel) || (ab.side[other].valid && abNeedsAll(other)));
}

static bool abAudio(void)
{
	return ((getAudioAmpStatus() & AUDIO_AMP_MODE_RF) != 0);
}

static bool abTransmitting(void)
{
	return (trxTransmissionEnabled || trxIsTransmitting || (aprsTxProgress != APRS_TX_IDLE) || (menuSystemGetCurrentMenuNumber() == UI_TX_SCREEN));
}

static bool abStopped(uint8_t state)
{
	return ((state == AB_LOCK) || (state == AB_HANG));
}

static void abState(uint8_t state)
{
	if (ab.state != state)
	{
		if (abStopped(ab.state) || abStopped(state))
		{
			ab.needDraw = true;
			if (abStopped(state) == false)
			{
				ab.haveCaller = false;
			}
		}
		ab.state = state;
		if (state == AB_CHECK)
		{
			ab.dmrSeen = false; // only what comes in during this check
		}
	}
	ab.t = ticksGetMillis();
	ab.signalTime = 0;
}

// Screens the radio may go on taking turns behind. None of them touches the
// channel without a key, and a key puts the receiver back first.
static bool abMenuAllows(int menu)
{
	switch (menu)
	{
		case UI_CHANNEL_MODE:
		case UI_VFO_MODE:
		case UI_LOCK_SCREEN:
		case MENU_MAIN_MENU:
		case MENU_CONTACTS_MENU:
		case MENU_OPTIONS:
		case MENU_GENERAL:
		case MENU_RADIO:
		case MENU_DISPLAY:
		case MENU_SOUND:
		case MENU_LANGUAGE:
		case MENU_THEME:
		case MENU_LAST_HEARD:
		case MENU_RADIO_INFOS:
		case MENU_FIRMWARE_INFO:
		case UI_APRS_LOG:
		case UI_USER_MANUAL:
		case UI_AB_OPTIONS:
		case UI_KEY_SHORTCUTS:
		case UI_APRS_AUTO:
		case UI_BATTERY:
		case UI_NET_REMINDER:
		case UI_SCAN_PRIORITY:
		case UI_DMR_AES:
		case UI_REPEATERS:
		case UI_APRS_INBOX:
		case UI_DMR_SMS:
		case UI_DMR_SMS_NEW:
		case UI_APRS_NEW:
		case UI_APRS_DIGI_SET:
		case UI_HELP:
			return true;
		default:
			return MENU_IS_GROUP(menu); // the main menu's groups are lists, like the main menu
	}
}

// Both sides on the same thing: nothing to take turns between.
static bool abSame(void)
{
	const struct_codeplugChannel_t *a = abChannel(0);
	const struct_codeplugChannel_t *b = abChannel(1);

	if ((a->rxFreq != b->rxFreq) || (a->chMode != b->chMode))
	{
		return false;
	}

	if (a->chMode == RADIO_MODE_ANALOG)
	{
		return (a->rxTone == b->rxTone);
	}

	if (abProgrammedMode(0) != abProgrammedMode(1))
	{
		return false;
	}
	if (abProgrammedMode(0) != 0)
	{
		return true;
	}

	return ((a->txColor == b->txColor) && (a->contact == b->contact) && (a->rxGroupList == b->rxGroupList) &&
			((a->flag2 & 0x40) == (b->flag2 & 0x40)));
}

static bool abMayRun(void)
{
	return ((abNeedsSelectedReceiver() == false) && (aprsToolIsAway() == false) && ab.side[1 - ab.sel].valid && (abChannel(ab.sel)->rxFreq != 0) && abAtRoot() && (abRangeScan() == false) &&
			((ab.vfo == false) || uiVFOModeNewScreenActive()) && abMenuAllows(menuSystemGetCurrentMenuNumber()) &&
			(uiDataGlobal.Scan.active == false) && (uiDataGlobal.Scan.toneActive == false) &&
			(monitorModeData.isEnabled == false) && (uiDataGlobal.displayChannelSettings == false) &&
			(settingsUsbMode != USB_MODE_HOTSPOT) && (trxGetMode() != RADIO_MODE_NONE) &&
			(toneFinderIsBusy() == false) && (abSame() == false));
}

// ---------------------------------------------------------------------------
// What is remembered: a record of its own in the settings' flash sector, written
// when the radio is switched off and when the settings are changed.
// ---------------------------------------------------------------------------
static uint16_t abStoreSum(const abStore_t *s)
{
	const uint8_t *p = (const uint8_t *) s;
	uint16_t sum = 0x5AA5U;

	for (size_t i = 0; i < offsetof(abStore_t, sum); i++)
	{
		sum = (uint16_t) ((sum << 1) | (sum >> 15));
		sum ^= p[i];
	}
	return sum;
}

static void abInit(void)
{
	abStore_t s;

	if (abReady)
	{
		return;
	}

	memset(&ab, 0, sizeof(ab));
	ab.side = ab.store[0];
	ab.set.hang = 1;
	ab.set.enabled = 1;
	ab.heardSide = -1;
	ab.stale = true;
	ab.state = AB_HOLD;

	if (EEPROM_Read(AB_STORE_ADDR, (uint8_t *) &s, sizeof(s)) && (s.magic == AB_STORE_MAGIC) && (s.sum == abStoreSum(&s)) &&
			(s.set.enabled <= 1) && (s.set.layout <= 1) && (s.set.bIsVfo <= 1) && (s.set.pttLastHeard <= 1) && (s.set.hang <= 2) && (s.selected <= 1))
	{
		ab.set = s.set;
		ab.stored = s;
		ab.sel = s.selected;
		ab.side[1 - ab.sel].zone = s.zone;
		ab.side[1 - ab.sel].number = s.number;
	}
	ab.cur = ab.sel;
	abReady = true;
}

void uiAbSave(void)
{
	abStore_t s;

	if (abReady == false)
	{
		return;
	}

	memset(&s, 0, sizeof(s)); // the padding too: it is part of what is compared
	s.magic = AB_STORE_MAGIC;
	s.set = ab.set;
	s.selected = (ab.vfo ? ab.chSel : ab.sel);
	s.zone = ab.store[0][1 - s.selected].zone;
	s.number = ab.store[0][1 - s.selected].number;
	s.sum = abStoreSum(&s);


	if ((memcmp(&s, &ab.stored, sizeof(s)) != 0) && EEPROM_Write(AB_STORE_ADDR, (uint8_t *) &s, sizeof(s)))
	{
		ab.stored = s;
	}
}

// ---------------------------------------------------------------------------
// The VFO as side B
// ---------------------------------------------------------------------------
static void abVfoRead(struct_codeplugChannel_t *ch)
{
	char name[SCREEN_LINE_BUFFER_SIZE];

	memcpy(ch, &settingsVFOChannel[nonVolatileSettings.currentVFONumber], sizeof(struct_codeplugChannel_t));
	snprintf(name, sizeof(name), "VFO %c", ((nonVolatileSettings.currentVFONumber == 0) ? 'A' : 'B'));
	codeplugUtilConvertStringToBuf(name, (char *) &ch->name, 16);
	ch->NOT_IN_CODEPLUG_flag = 0; // treated as a channel: it uses the channel's timeslot override
	ch->NOT_IN_CODEPLUG_CALCULATED_DISTANCE_X10 = -1;
}

// Everything but the name goes back to the VFO.
void uiAbContactChanged(void)
{
	if (abReady)
		ab.stale = true;
}

void uiAbVfoStore(void)
{
	if (uiAbSelectedIsVfo())
	{
		struct_codeplugChannel_t *vfo = &settingsVFOChannel[nonVolatileSettings.currentVFONumber];

		memcpy(&vfo->rxFreq, &channelScreenChannelData.rxFreq, (CODEPLUG_CHANNEL_DATA_STRUCT_SIZE - 16));
		settingsSetVFODirty();
	}
}

void uiAbVfoLoad(void)
{
	abVfoRead(&channelScreenChannelData);
}

bool uiAbVfoSetFrequency(uint32_t freq)
{
	int32_t delta = ((int32_t) freq - (int32_t) channelScreenChannelData.rxFreq);
	uint32_t tx = (uint32_t) ((int32_t) channelScreenChannelData.txFreq + delta);

	if (trxGetBandFromFrequency((int) freq) == FREQUENCY_OUT_OF_BAND)
	{
		return false;
	}

	channelScreenChannelData.rxFreq = freq;
	channelScreenChannelData.txFreq = ((trxGetBandFromFrequency((int) tx) != FREQUENCY_OUT_OF_BAND) ? tx : freq);
	uiAbVfoStore();
	return true;
}

bool uiAbVfoStep(int direction)
{
	int step = VFO_FREQ_STEP_TABLE[(channelScreenChannelData.VFOflag5 >> 4) & 0x07];

	return uiAbVfoSetFrequency((uint32_t) ((int32_t) channelScreenChannelData.rxFreq + (direction * step)));
}

// ---------------------------------------------------------------------------
// The two sides
// ---------------------------------------------------------------------------
static void abLiveSave(abLive_t *l)
{
	memcpy(&l->rxGroup, &currentRxGroupData, sizeof(l->rxGroup));
	memcpy(&l->contact, &currentContactData, sizeof(l->contact));
	l->lastLoadedRxGroup = lastLoadedRxGroup;
	l->tgOrPc = trxTalkGroupOrPcId;
	l->dmrId = trxDMRID;
	l->ts = trxGetDMRTimeSlot();
}

static void abLiveRestore(const abLive_t *l)
{
	memcpy(&currentRxGroupData, &l->rxGroup, sizeof(l->rxGroup));
	memcpy(&currentContactData, &l->contact, sizeof(l->contact));
	lastLoadedRxGroup = l->lastLoadedRxGroup;
	trxTalkGroupOrPcId = l->tgOrPc;
	trxDMRID = l->dmrId;
}

// As uiVFOModeLoadChannelData() tests it.
static bool abContactValid(const struct_codeplugContact_t *c)
{
	return ((c->name[0] != 0) && (c->tgNumber != 0) && (c->tgNumber <= 9999999));
}

// The same choices uiChannelModeLoadChannelData() makes, without touching the radio.
static void abLivePrepare(uint8_t side)
{
	abSide_t *s = &ab.side[side];
	struct_codeplugChannel_t *ch = abChannel(side);
	abLive_t *l = &s->live;
	uint32_t id = codeplugChannelGetOptionalDMRID(ch);
	int tsChannel = (ab.vfo ? side : (int) CHANNEL_CHANNEL);
	int manualTs = ((s->tsBits >> (2 * tsChannel)) & 0x03);
	int channelTs = ((codeplugChannelGetFlag(ch, CHANNEL_FLAG_TIMESLOT_TWO) != 0) ? 1 : 0);
	bool groupValid;

	memset(l, 0, sizeof(*l));
	l->lastLoadedRxGroup = -1; // anything that needs it reads it

	if (ch->chMode == RADIO_MODE_ANALOG)
	{
		if (codeplugAPRSChannelIsBeaconOnly(ch))
		{
			ch->rxTone = CODEPLUG_CSS_TONE_NONE;
			ch->txTone = CODEPLUG_CSS_TONE_NONE;
			codeplugChannelSetFlag(ch, CHANNEL_FLAG_VOX, 0);
		}
		l->dmrId = uiDataGlobal.userDMRId;
		return;
	}

	l->dmrId = ((uiDataGlobal.manualOverrideDMRId != 0) ? uiDataGlobal.manualOverrideDMRId : ((id != 0) ? id : uiDataGlobal.userDMRId));

	groupValid = codeplugRxGroupGetDataForIndex(ch->rxGroupList, &l->rxGroup);
	if (groupValid)
	{
		l->lastLoadedRxGroup = ch->rxGroupList;
		if (!ab.vfo && !abIsVfo(side) && s->tgIndex < 0)
		{
			s->tgIndex = (ch->contact != 0) ? l->rxGroup.NOT_IN_CODEPLUG_numTGsInGroup : 0;
		}
		else if (s->tgIndex >= l->rxGroup.NOT_IN_CODEPLUG_numTGsInGroup + ((!ab.vfo && !abIsVfo(side)) ? 1 : 0))
		{
			s->tgIndex = 0;
		}
	}

	if (groupValid && (s->tgIndex >= 0) && (s->tgIndex < l->rxGroup.NOT_IN_CODEPLUG_numTGsInGroup))
	{
		codeplugContactGetDataForIndex(l->rxGroup.contacts[s->tgIndex], &l->contact);
	}
	else
	{
		codeplugContactGetDataForIndex(ch->contact, &l->contact);
	}

	if (ab.vfo && (s->overrideTG == 0) && (abContactValid(&l->contact) == false))
	{
		l->ts = channelTs; // a VFO without a contact is on TG 9
		l->tgOrPc = 9;
		return;
	}

	if ((s->overrideTG == 0) && ((l->contact.reserve1 & CODEPLUG_CONTACT_FLAG_NO_TS_OVERRIDE) == 0x00) && ((s->tsBits & (1U << ((3 * 2) + tsChannel))) == 0))
	{
		l->ts = (((l->contact.reserve1 & CODEPLUG_CONTACT_FLAG_TS_OVERRIDE_TIMESLOT_MASK) != 0) ? 1 : 0);
	}
	else if (manualTs != 0)
	{
		l->ts = (manualTs - 1);
	}
	else
	{
		l->ts = channelTs;
	}

	l->tgOrPc = ((s->overrideTG != 0) ? s->overrideTG : codeplugContactGetPackedId(&l->contact));
}

static void abLabel(char *buf, size_t len, const struct_codeplugZone_t *zone, int index)
{
	char name[SCREEN_LINE_BUFFER_SIZE];

	if (CODEPLUG_ZONE_IS_ALLCHANNELS(*zone))
	{
		snprintf(buf, len, "%.14s %d", currentLanguage->all_channels, index);
	}
	else
	{
		codeplugUtilConvertBufToString((char *) zone->name, name, 16);
		snprintf(buf, len, "%.14s %d", name, (index + 1));
	}
}

// Reads the other side from the codeplug. A channel that is not there any more
// - deleted, or moved by an edit - is replaced by the next one of the selected
// side's zone.
static void abBuildOther(void)
{
	abSide_t *s = &ab.side[1 - ab.sel];
	int index = -1;

	ab.stale = false;
	s->skipUntil = 0;
	s->skipReason = 0;
	s->unread = 0;
	s->idle = 0;

	if (ab.vfo)
	{
		// The talkgroup set by hand is one for both VFOs, as it is without A/B.
		s->overrideTG = nonVolatileSettings.overrideTG;
		s->tsBits = nonVolatileSettings.tsManualOverride;
		s->tgIndex = nonVolatileSettings.currentIndexInTRxGroupList[SETTINGS_VFO_A_MODE + (1 - ab.sel)];
		s->valid = (trxGetBandFromFrequency((int) abChannel(1 - ab.sel)->rxFreq) != FREQUENCY_OUT_OF_BAND);
		abChannel(1 - ab.sel)->libreDMR_Power = 0; // the VFOs use the master power
		abLivePrepare(1 - ab.sel);
		return;
	}

	if (abIsVfo(1 - ab.sel))
	{
		abVfoRead(&s->ch);
		snprintf(s->label, sizeof(s->label), "VFO");
		s->valid = (trxGetBandFromFrequency((int) s->ch.rxFreq) != FREQUENCY_OUT_OF_BAND);
		abLivePrepare(1 - ab.sel);
		return;
	}

	s->valid = false;

	if ((s->number > 0) && (s->zone >= 0) && (s->zone < codeplugZonesGetCount()))
	{
		struct_codeplugZone_t zone;

		if (codeplugZoneGetDataForNumber(s->zone, &zone))
		{
			if (CODEPLUG_ZONE_IS_ALLCHANNELS(zone))
			{
				index = (codeplugAllChannelsIndexIsInUse(s->number) ? s->number : -1);
			}
			else
			{
				for (int i = 0; i < zone.NOT_IN_CODEPLUGDATA_numChannelsInZone; i++)
				{
					if (zone.channels[i] == s->number)
					{
						index = i;
						break;
					}
				}
			}

			if (index >= 0)
			{
				abLabel(s->label, sizeof(s->label), &zone, index);
			}
		}
	}

	if (index < 0)
	{
		int count = currentZone.NOT_IN_CODEPLUGDATA_numChannelsInZone;

		if (count <= 0)
		{
			return;
		}

		s->overrideTG = 0;
		s->tsBits = 0;
		s->tgIndex = 0;
		s->zone = nonVolatileSettings.currentZone;
		index = codeplugGetLastUsedChannelInCurrentZone();

		if (CODEPLUG_ZONE_IS_ALLCHANNELS(currentZone))
		{
			for (int i = 0; i < currentZone.NOT_IN_CODEPLUGDATA_highestIndex; i++)
			{
				index = ((index % currentZone.NOT_IN_CODEPLUGDATA_highestIndex) + 1);
				if (codeplugAllChannelsIndexIsInUse(index))
				{
					break;
				}
			}
			s->number = index;
		}
		else
		{
			index = ((index + 1) % count);
			s->number = currentZone.channels[index];
		}
		abLabel(s->label, sizeof(s->label), &currentZone, index);
	}

	codeplugChannelGetDataForIndex(s->number, &s->ch);
	// A memory channel always starts from its own stored destination.
	s->overrideTG = 0;
	s->tgIndex = -1;
	if (trxGetBandFromFrequency((int) s->ch.rxFreq) == FREQUENCY_OUT_OF_BAND)
	{
		return; // nothing to listen to
	}
	s->valid = true;
	abLivePrepare(1 - ab.sel);
}

// The selected side out of the channel screen's variables, into its copy.
static void abCapture(void)
{
	abSide_t *s = &ab.side[ab.sel];
	abSide_t *o = &ab.side[1 - ab.sel];

	memcpy(&s->ch, &channelScreenChannelData, sizeof(s->ch));
	s->overrideTG = nonVolatileSettings.overrideTG;
	s->tsBits = (nonVolatileSettings.tsManualOverride & AB_TS_BITS);
	s->tgIndex = nonVolatileSettings.currentIndexInTRxGroupList[SETTINGS_CHANNEL_MODE];
	s->skipUntil = 0;
	s->skipReason = 0;
	s->unread = 0;
	s->idle = 0;

	if (abIsVfo(ab.sel))
	{
		snprintf(s->label, sizeof(s->label), "VFO");
		s->valid = true;
	}
	else
	{
		s->zone = nonVolatileSettings.currentZone;
		s->number = (int16_t) uiDataGlobal.currentSelectedChannelNumber;
#if __has_include("functions/p25RxTest.h")
		// SK2+* changes the running decoder only. Keep that choice with this
		// side in RAM, without writing a temporary override to the codeplug.
		if ((ab.cur == ab.sel) && abDigitalOn() && (codeplugChannelDigitalMode(&s->ch) == 0) && (digModeIsAll(&s->ch) == false))
		{
			digModeChannelEncode(&s->ch, (uint8_t)digModeKind() + 1u);
		}
#endif
		s->valid = (currentZone.NOT_IN_CODEPLUGDATA_numChannelsInZone > 0);
		abLabel(s->label, sizeof(s->label), &currentZone, codeplugGetLastUsedChannelInCurrentZone());

		// The same channel on both sides: what was changed on one shows on the other.
		if ((o->number == s->number) && (abIsVfo(1 - ab.sel) == false) && (o->ch.chMode == s->ch.chMode))
		{
			memcpy(&o->ch, &s->ch, sizeof(s->ch));
		}
	}

	if (ab.cur == ab.sel)
	{
		abLiveSave(&s->live);
	}
}

// And the other way round. False when the channel is not in its zone any more.
static bool abApply(uint8_t side)
{
	abSide_t *s = &ab.side[side];
	bool found = true;

	ab.sel = side;
	settingsSet(nonVolatileSettings.overrideTG, s->overrideTG);
	uiDataGlobal.tgBeforePcMode = 0;
	settingsSet(nonVolatileSettings.tsManualOverride, ((nonVolatileSettings.tsManualOverride & ~AB_TS_BITS) | s->tsBits));
	settingsSet(nonVolatileSettings.currentIndexInTRxGroupList[SETTINGS_CHANNEL_MODE], s->tgIndex);

	if (abIsVfo(side))
	{
		uiDataGlobal.currentSelectedChannelNumber = CH_DETAILS_VFO_CHANNEL;
	}
	else
	{
		settingsSet(nonVolatileSettings.currentZone, s->zone);
		uiChannelInitializeCurrentZone();

		if (CODEPLUG_ZONE_IS_ALLCHANNELS(currentZone))
		{
			found = codeplugAllChannelsIndexIsInUse(s->number);
			if (found)
			{
				codeplugSetLastUsedChannelInCurrentZone(s->number);
			}
		}
		else
		{
			found = false;
			for (int i = 0; i < currentZone.NOT_IN_CODEPLUGDATA_numChannelsInZone; i++)
			{
				if (currentZone.channels[i] == s->number)
				{
					codeplugSetLastUsedChannelInCurrentZone(i);
					found = true;
					break;
				}
			}
			if (found == false)
			{
				codeplugSetLastUsedChannelInCurrentZone(0);
			}
		}
		uiDataGlobal.currentSelectedChannelNumber = s->number;
	}
	uiChannelModeSetTsOwner(uiDataGlobal.currentSelectedChannelNumber); // tsBits above are this side's own

	memcpy(&channelScreenChannelData, &s->ch, sizeof(channelScreenChannelData));
	return found;
}

static void abTune(uint8_t side);

// The VFO screen's way: the receiver first, when it is not there already, and then
// nothing is left to load.
static void abSelectVfo(uint8_t side, bool announce)
{
	uint32_t tg = nonVolatileSettings.overrideTG;
	struct_codeplugChannel_t *ch = abChannel(side);

	menuPrivateCallClear();
	uiDataGlobal.reverseRepeaterVFO = false;
	ab.keepFor = 0;

	if (ab.cur != side)
	{
		abBuildOther(); // keys may have changed the talkgroup since
		abTune(side);
		abState(AB_HOLD);
	}
	else if (tg != nonVolatileSettings.overrideTG)
	{
		ab.side[side].overrideTG = nonVolatileSettings.overrideTG;
		abLivePrepare(side);
		abLiveRestore(&ab.side[side].live);
	}

	ab.side[side].skipUntil = 0;
	ab.side[side].unread = 0;
	ab.side[side].idle = 0;
	ab.side[side].skipReason = 0;
	ab.side[side].heardAt[0] = 0;
	ab.keepFor = 0; // what abTune() kept was the side's that is being left
	ab.sel = side;
	settingsSet(nonVolatileSettings.currentVFONumber, side);
	currentChannelData = ch;
	(void) abDigitalStart(true);
	if ((ch->chMode == RADIO_MODE_DIGITAL) && (nonVolatileSettings.overrideTG == 0) && (abContactValid(&currentContactData) == false))
	{
		settingsSet(nonVolatileSettings.overrideTG, 9);
	}
	trxSetPowerFromLevel(nonVolatileSettings.txPowerLevel);
	uiVFOModeSideSelected();
	if (ch->chMode == RADIO_MODE_ANALOG)
	{
		aprsBeaconingResetTimers();
	}
	if (announce && (abAudio() == false))
	{
		announceItem(PROMPT_SEQUENCE_CHANNEL_NAME_OR_VFO_FREQ, PROMPT_THRESHOLD_2);
	}
	ab.stale = true;
	ab.needDraw = true;
}

static void abSelect(uint8_t side, bool announce)
{
	bool found;

	if (side == ab.sel)
	{
		return;
	}

	if (ab.vfo)
	{
		abSelectVfo(side, announce);
		return;
	}

	bool onIt = (ab.cur == side) && (abNeedsSelectedReceiver() == false);
	ab.keepFor = 0; // each side starts with its own stored destination
	uiChannelModeSaveSquelch(); // belongs to the channel being left
	menuPrivateCallClear();
	abCapture();
	abLeaveManualDigital();
	uiDataGlobal.reverseRepeaterChannel = false;
	uiDataGlobal.talkaround = false;
	ab.side[side].skipUntil = 0;
	ab.side[side].unread = 0;
	ab.side[side].idle = 0;
	ab.side[side].skipReason = 0;
	ab.side[side].heardAt[0] = 0;
	found = abApply(side);

	if (onIt && found)
	{
		// The receiver is already there, perhaps on a conversation: leave it alone.
		currentChannelData = &channelScreenChannelData;
		if (abIsVfo(side) == false)
		{
			uiChannelModeTargetIsDefault();
		}
		trxSetPowerFromLevel((channelScreenChannelData.libreDMR_Power != 0) ? (channelScreenChannelData.libreDMR_Power - 1) : nonVolatileSettings.txPowerLevel);
		if (announce && (abAudio() == false))
		{
			announceItem(PROMPT_SEQUENCE_CHANNEL_NAME_OR_VFO_FREQ, PROMPT_THRESHOLD_2);
		}
	}
	else
	{
		if (onIt == false)
		{
			abLiveRestore(&ab.side[side].live);
		}
		ab.cur = side;
		currentChannelData = &channelScreenChannelData;
		HRC6000ClearColorCodeSynchronisation();
		uiDataGlobal.rxBeepState = RX_BEEP_UNSET;
		lastHeardClearLastID();
		uiChannelModeLoadChannelData(found, announce);
		menuChannelDetailsApplyMode(); // side B as the VFO: the mode it was left in
		if ((currentChannelData->chMode == RADIO_MODE_DIGITAL) && (abDigitalOn() == false) && (abProgrammedMode(side) == 0))
		{
			HRC6000PresetColorCode(); // as abTune(): a call that is going on is heard sooner
		}
		abState(AB_HOLD);
	}

	ab.needDraw = true;
}

// Moves the receiver. The order is that of uiChannelModeLoadChannelData().
static void abTune(uint8_t side)
{
	struct_codeplugChannel_t *ch = abChannel(side);
	bool sel = (side == ab.sel);
	bool reverse = (sel && (ab.vfo ? uiDataGlobal.reverseRepeaterVFO : uiDataGlobal.reverseRepeaterChannel));
	uint32_t rxFreq = (reverse ? ch->txFreq : ch->rxFreq);
	uint32_t txFreq = ((sel && (ab.vfo == false) && uiDataGlobal.talkaround) ? rxFreq : (reverse ? ch->rxFreq : ch->txFreq));

	abDigitalStop();
	abLiveSave(&ab.side[ab.cur].live);
	disableAudioAmp(AUDIO_AMP_MODE_RF);
	LedWrite(LED_GREEN, 0);
	uiDataGlobal.rxBeepState = RX_BEEP_UNSET;

	ab.cur = side;
	currentChannelData = ch;
	abLiveRestore(&ab.side[side].live);
	abDigitalSettings(side);
	ab.digTry = ticksGetMillis();

	HRC6000ClearActiveDMRID();
	HRC6000DmrSeenReset();
	ab.dmrSeen = false;
	trxSetFrequency(rxFreq, txFreq, (((ch->chMode == RADIO_MODE_DIGITAL) && (reverse || codeplugChannelGetFlag(ch, CHANNEL_FLAG_FORCE_DMO))) ? DMR_MODE_DMO : DMR_MODE_AUTO));
	trxSetModeAndBandwidth(ch->chMode, (codeplugChannelGetFlag(ch, CHANNEL_FLAG_BW_25K) != 0));

	if (ch->chMode == RADIO_MODE_ANALOG)
	{
		trxSetRxCSS(RADIO_DEVICE_PRIMARY, ch->rxTone);
	}
	else
	{
		trxSetDMRColourCode(ch->txColor);
		HRC6000PresetColorCode();
		trxSetDMRTimeSlot(ab.side[side].live.ts, true);
	}

	// A caller that was on the screen belongs to the side just left.
	if (uiDataGlobal.displayQSOStatePrev != QSO_DISPLAY_DEFAULT_SCREEN)
	{
		lastHeardClearLastID();
		uiDataGlobal.displayQSOStatePrev = QSO_DISPLAY_DEFAULT_SCREEN;
		uiDataGlobal.isDisplayingQSOData = false;
		if (uiDataGlobal.displayQSOState != QSO_DISPLAY_IDLE)
		{
			uiDataGlobal.displayQSOState = QSO_DISPLAY_DEFAULT_SCREEN;
		}
		ab.needDraw = true;
	}
}

// The selected side's variables back, the radio left as it is: something else is
// about to set it, or has already taken it.
static void abForceSelected(void)
{
	if (ab.cur != ab.sel)
	{
		if (trxGetMode() == RADIO_MODE_DIGITAL)
		{
			abDigitalStop(); // the other side's; on FM it ends by itself
		}
		ab.cur = ab.sel;
		abDigitalSettings(ab.sel);
		abLiveRestore(&ab.side[ab.sel].live);
		if (abAtRoot())
		{
			currentChannelData = abChannel(ab.sel);
		}
		HRC6000ClearColorCodeSynchronisation();
		uiDataGlobal.rxBeepState = RX_BEEP_UNSET;
		if (abChannel(ab.sel)->chMode == RADIO_MODE_DIGITAL)
		{
			trxSetDMRColourCode(abChannel(ab.sel)->txColor);
		}
	}
}

// To the VFO screen's pair of sides, or back to the channel screen's.
static void abUsePair(bool vfo)
{
	if (ab.vfo == vfo)
	{
		return;
	}

	if (vfo)
	{
		ab.chSel = ab.sel;
	}
	ab.vfo = vfo;
	ab.side = ab.store[vfo ? 1 : 0];
	ab.sel = (vfo ? (nonVolatileSettings.currentVFONumber & 1) : ab.chSel);
	ab.cur = ab.sel;
	ab.stale = true;
	ab.running = false;
	ab.wasTx = false;
	ab.haveCaller = false;
	ab.heardSide = -1;
	ab.toneSide = -1;
	ab.state = AB_HOLD;
	ab.t = ticksGetMillis();
	for (int i = 0; i < 2; i++)
	{
		ab.side[i].heardAt[0] = 0;
		ab.side[i].skipReason = 0;
		ab.side[i].skipUntil = 0;
		ab.side[i].unread = 0;
		ab.side[i].idle = 0;
	}
}

// The quick menu and the dual watch change the VFO in use on their own.
static void abFollowVfo(void)
{
	uint8_t n = (nonVolatileSettings.currentVFONumber & 1);

	if (ab.vfo && (ab.sel != n))
	{
		ab.sel = n;
		ab.cur = n;
		ab.heardSide = -1;
		ab.stale = true;
		ab.needDraw = true;
	}
}

static void abHop(void)
{
	if (ab.vfo && ab.stale && (ab.cur == ab.sel))
	{
		abBuildOther();
		ab.needDraw = true;
		if (ab.side[1 - ab.sel].valid == false)
		{
			return;
		}
	}
	abTune(1 - ab.cur);
	abState(AB_SEARCH);
}

// ---------------------------------------------------------------------------
// What the rest of the firmware calls
// ---------------------------------------------------------------------------
bool uiAbEnabled(void)
{
	return (abReady && (ab.set.enabled != 0));
}

bool uiAbSelectedIsB(void)
{
	return (uiAbEnabled() && (ab.sel != 0));
}

bool uiAbSelectedIsVfo(void)
{
	return (uiAbEnabled() && abIsVfo(ab.sel));
}

bool uiAbIsRunning(void)
{
	return (uiAbEnabled() && ab.running);
}

// Taking turns, or not sure yet: no start-of-signal beep.
bool uiAbIsSearching(void)
{
	return (uiAbIsRunning() && (abStopped(ab.state) == false));
}

bool uiAbIsOnSelected(void)
{
	return ((uiAbEnabled() == false) || (ab.cur == ab.sel));
}

// For the decoders that drop what they have when the channel changes: the
// channel the operator is on, not the side the receiver happens to be on.
uint32_t uiAbWatchedRxFreq(void)
{
	return ((uiAbIsOnSelected() == false) ? abChannel(ab.sel)->rxFreq : currentChannelData->rxFreq);
}

// The channel screen is starting. True when its channel is the VFO, which may
// have been changed on the VFO screen and so has to be read again.
bool uiAbBeforeScreenStart(void)
{
	abInit();

	if (uiAbEnabled())
	{
		abForceSelected();
	}
	abUsePair(false);
	if (uiAbEnabled() == false)
	{
		return false;
	}

	if (channelScreenChannelData.rxFreq == 0)
	{
		ab.stale = true;
	}
	return uiAbSelectedIsVfo();
}

// The same for the VFO screen, which loads its VFO again in any case.
void uiAbBeforeVfoScreenStart(void)
{
	abInit();
	if (uiAbEnabled())
	{
		abForceSelected();
	}
	abUsePair(true);
	abFollowVfo();
	ab.stale = true;
}

void uiAbAfterScreenStart(void)
{
	if (uiAbEnabled())
	{
		if (ab.stale || abIsVfo(1 - ab.sel) || (ab.side[1 - ab.sel].valid == false))
		{
			abBuildOther();
		}
		ab.needDraw = true;
	}
}

// uiChannelModeLoadChannelData() is about to set the radio.
void uiAbBeforeLoad(void)
{
	if (uiAbEnabled())
	{
		abForceSelected();
		if (ab.state != AB_HANG)
		{
			abState(AB_HOLD);
		}
	}
}

// The selected side works in P25 ... D-STAR, also at the moments its decoder is off because the sides take turns
bool uiAbSelectedIsDigital(void)
{
	return (uiAbIsRunning() && (abProgrammedMode(ab.sel) != 0));
}

// The screen is up and the sides can be swapped.
bool uiAbKeysActive(void)
{
	return (uiAbScreenActive() && (abManualDigital() == false));
}

const struct_codeplugChannel_t *uiAbSelectedChannel(void)
{
	return abChannel(ab.sel);
}

void uiAbToggle(void)
{
	if (abTransmitting() || (ab.side[1 - ab.sel].valid == false))
	{
		soundSetMelody(MELODY_ERROR_BEEP);
		return;
	}
	ab.heardSide = -1;
	abSelect((1 - ab.sel), true);
}

// The side being heard becomes the selected one: a private call has to be
// answered where it came in.
void uiAbSelectCurrent(void)
{
	if (uiAbEnabled() && (ab.cur != ab.sel) && abAtRoot())
	{
		abSelect(ab.cur, false);
	}
}

void uiAbGoSelected(void)
{
	if (uiAbEnabled() && abAtRoot())
	{
		if (ab.cur != ab.sel)
		{
			abTune(ab.sel);
			abState(AB_HOLD);
		}
		// Off while taking turns, but what comes now (the PTT, a key, automatic APRS) goes by the mode that is on
		if (ab.running)
		{
			(void) abDigitalStart(true);
		}
	}
}

// A key or button, before anything acts on it.
void uiAbKeyEvent(const keyboardCode_t *keys, uint32_t buttons, bool pttPressed)
{
	int menu = menuSystemGetCurrentMenuNumber();

	if ((uiAbIsRunning() == false) || abTransmitting())
	{
		return;
	}

	if (pttPressed)
	{
		if (PTTLocked || (MENU_TX_BLOCKED(menu) && (dmrSmsTxIsOn() == false)))
		{
			return;
		}
		// A text message, or the answer to one, is for the selected side: not for the one that spoke last
		if ((dmrSmsTxIsOn() == false) && (ab.set.pttLastHeard != 0) && (ab.heardSide >= 0) && (ab.heardSide != ab.sel))
		{
			abSelect((uint8_t) ab.heardSide, false);
		}
		uiAbGoSelected();
		return;
	}

	if (keypadLocked)
	{
		return;
	}

	if ((ab.side[0].heardAt[0] != 0) || (ab.side[1].heardAt[0] != 0))
	{
		ab.side[0].heardAt[0] = 0;
		ab.side[1].heardAt[0] = 0;
		ab.needDraw = true;
	}

	// Red on its own swaps the sides, and must not cut off what is being heard:
	// the swap sorts the receiver out itself.
	// So must SK2 when it is the one that swaps (Key shortcuts, as it comes from v2.1 on). Held longer it is the monitor's
	bool swap = ((keys->key == KEY_RED) ? ((buttons & (BUTTON_SK1 | BUTTON_SK2)) == 0) :
			((keys->key == 0) && ((buttons & (BUTTON_SK2 | BUTTON_SK2_SHORT_UP)) != 0) && ((buttons & (BUTTON_SK1 | BUTTON_SK2_LONG_DOWN | BUTTON_SK2_EXTRA_LONG_DOWN)) == 0) &&
					(digModesKeyAction(KEYS_SLOT_SK2_SHORT) == KEYS_ACT_AB_SWAP)));

	if ((menu == abRootMenu()) && swap && (abTyped() == 0))
	{
		if (abStopped(ab.state) == false)
		{
			abState(AB_HOLD); // no hop between the press and the release
		}
		return;
	}

	if (keys->key != 0)
	{
		ab.heardSide = -1;
	}
	if (ab.vfo)
	{
		ab.stale = true; // the key may change the talkgroup, which the VFOs share
	}

	uiAbGoSelected();
	if (abStopped(ab.state) == false)
	{
		abState(AB_HOLD);
	}
}

// A carrier on the side the receiver is on, without waiting for the squelch.
static bool abCarrier(uint32_t now)
{
	if (((now - ab.t) < AB_SETTLE_MS) || ((now - ab.lookTime) < AB_LOOK_MS))
	{
		return false;
	}
	if ((int32_t) (ab.lookTime - ab.t) <= 0)
	{
		ab.looks = 0; // the first look since the retune
	}
	ab.lookTime = now;
	// In DMR a default squelch set fully open would call every channel busy.
	if ((currentChannelData->chMode == RADIO_MODE_DIGITAL) ? trxFrequencyIsBusy() : trxCarrierDetected(RADIO_DEVICE_PRIMARY))
	{
		ab.looks++;
	}
	else
	{
		ab.looks = 0;
	}
	return (ab.looks >= 2); // one alone can be what is left of the frequency before
}

// The wait on this side (AB_HANG, AB_HOLD) is over. A call that has just begun gives no audio for up to a second in DMR:
// hopping away then would lose it, and finding it again in the middle costs a second or two more (GitHub issue #15).
// So where there is a signal it is checked first, with that state's own limits.
static void abWaitOver(uint32_t now)
{
	// Signed: set in this very turn it can be a millisecond ahead (now | 1), and the signal was then taken for none
	if ((ab.signalTime != 0) && ((int32_t) (now - ab.signalTime) <= (int32_t) AB_SIGNAL_MS))
	{
		abState(AB_CHECK);
		ab.lastAudio = now;
	}
	else
	{
		abHop();
	}
}

// The 5-Tone and DTMF decoders keep the last code; which side it came in on is
// kept here.
static void abToneWatch(uint32_t now)
{
	char code[FIVETONE_CODE_LEN + DTMF_DECODE_CODE_LEN + 2];
	uint32_t age = 0xFFFFFFFFU;
	uint32_t a = 0;

	if (fiveToneDecodeGetLast(code, &a))
	{
		age = a;
	}
	if (dtmfDecodeGetLast(code, &a) && (a < age))
	{
		age = a;
	}

	if (age >= AB_TONE_SHOWN_MS)
	{
		if (ab.toneSide >= 0)
		{
			ab.toneSide = -1;
			ab.needDraw = true;
		}
		return;
	}

	if ((ab.toneSide < 0) || ((uint32_t) ((now - age) - ab.toneTime + 3U) > 6U))
	{
		ab.toneSide = (int8_t) ab.cur;
		ab.toneTime = (now - age);
		ab.needDraw = true;
	}
}

// Taking turns ends: the selected side goes on in its own mode, as without A/B. Not where something else took the
// receiver; the channel and the VFO screen start the mode again after that
static void abDigitalLeave(void)
{
	if ((uiDataGlobal.Scan.active == false) && (uiDataGlobal.Scan.toneActive == false) && (monitorModeData.isEnabled == false) &&
			(settingsUsbMode != USB_MODE_HOTSPOT))
	{
		(void) abDigitalStart(true);
	}
}

void uiAbTick(bool hasSignal)
{
	uint32_t now = ticksGetMillis();
	abSide_t *s;
	bool audio;
	bool busy;

	if (uiAbEnabled() == false)
	{
		return;
	}

	abFollowVfo();
	abToneWatch(now);
	if (ab.vfo && ab.stale && (ab.side[1 - ab.sel].valid == false) && uiVFOModeNewScreenActive())
	{
		abBuildOther(); // the VFO in use was changed behind our back
	}

	// Never while transmitting, whichever side that is on.
	if (abTransmitting())
	{
		ab.wasTx = true;
		return;
	}

	if (abMayRun() == false)
	{
		int menu = menuSystemGetCurrentMenuNumber();

		if (ab.cur != ab.sel)
		{
			if (abAtRoot() && (menu != UI_CPS) && (menu != UI_HOTSPOT_MODE) &&
					(menu != UI_POWER_OFF) && (trxGetMode() != RADIO_MODE_NONE) && (abChannel(ab.sel)->rxFreq != 0))
			{
				abTune(ab.sel);
				abDigitalLeave();
			}
			else
			{
				abForceSelected();
			}
		}
		else if (ab.running && abAtRoot() && (menu != UI_CPS) && (menu != UI_HOTSPOT_MODE) && (menu != UI_POWER_OFF))
		{
			abDigitalLeave(); // stopped on the selected side, between two looks at it
		}
		if (ab.running)
		{
			ab.running = false;
			abState(AB_HOLD);
			ab.needDraw = true;
		}
		ab.wasTx = false;
		return;
	}

	if ((ab.running == false) || ab.wasTx)
	{
		// After transmitting, wait for the answer where the transmission was.
		ab.running = true;
		abState(ab.wasTx ? AB_HANG : AB_HOLD);
		ab.replyDue = (ab.wasTx && (currentChannelData->chMode == RADIO_MODE_DIGITAL));
		ab.wasTx = false;
		ab.needDraw = true;
		return;
	}

	s = &ab.side[ab.cur];
	audio = abAudio();

	for (int i = 0; i < 2; i++)
	{
		// The reason stays a little longer than the pause itself, so that it does
		// not blink while the same signal is tried again.
		if ((ab.side[i].skipReason != 0) && ((int32_t) (now - ab.side[i].skipUntil) > 1500))
		{
			ab.side[i].skipReason = 0;
			ab.side[i].skipUntil = 0;
			ab.needDraw = true;
		}
	}

	if (audio && (ab.state != AB_LOCK))
	{
		ab.talkTime = now;
		ab.replyDue = false;
		abState(AB_LOCK);
		ab.lastAudio = now;
		ab.heardSide = (int8_t) ab.cur;
		s->skipReason = 0;
		s->skipUntil = 0;
		s->unread = 0;
		s->idle = 0;
		s->heardAt[0] = 0;
		return;
	}

	// Nothing may be cut short by a hop: prompts, beeps, a recording, a number
	// being typed.
	busy = (voicePromptsIsPlaying() || (melody_play != NULL) || voiceRecorderIsPlaying() || (abTyped() > 0));

	// Staying here, or a signal here: with the side's own decoder
	if ((ab.state != AB_SEARCH) && (abProgrammedMode(ab.cur) != 0))
	{
		if (abDigitalStart(false) && abDigitalSync())
		{
			ab.dmrSeen = true;
			hasSignal = true;
		}
	}

	if (((ab.state == AB_HANG) || (ab.state == AB_HOLD)) &&
			(abCarrier(now) || hasSignal || ((currentChannelData->chMode == RADIO_MODE_DIGITAL) && HRC6000DmrSeen())))
	{
		ab.signalTime = (now | 1U); // never 0
	}

	switch (ab.state)
	{
		case AB_SEARCH:
		{
			bool skipping = ((s->skipUntil != 0) && ((int32_t) (now - s->skipUntil) < 0));
			bool carrier = (abCarrier(now) || hasSignal);

			if (carrier && (s->unread != 0))
			{
				s->unread = AB_QUIET_LOOKS; // in a row
			}
			if (carrier && (skipping == false))
			{
				abState(AB_CHECK);
				ab.lastAudio = now;
			}
			else if (busy)
			{
				ab.t = now;
			}
			else
			{
				uint32_t dwell = ((currentChannelData->chMode == RADIO_MODE_ANALOG) ? AB_DWELL_FM_MS :
						((currentRadioDevice->trxDMRModeRx == DMR_MODE_DMO) ? AB_DWELL_DMO_MS : AB_DWELL_DMR_MS));

				if ((now - ab.t) >= dwell)
				{
					if ((s->unread != 0) && (carrier == false) && (ab.looks == 0) && ((int32_t) (ab.lookTime - ab.t) > 0))
					{
						s->unread--;
						s->idle = 0;
					}
					// The signal that was passed over has ended: the next one is somebody else's, and is
					// listened to at once instead of losing its beginning to what is left of the pause.
					if (skipping && (carrier == false) && (ab.looks == 0) && ((int32_t) (ab.lookTime - ab.t) > 0))
					{
						s->skipUntil = (now | 1U); // never 0
					}
					abHop();
				}
			}
		}
			break;

		case AB_CHECK:
			{
				bool fm = (currentChannelData->chMode == RADIO_MODE_ANALOG);
				bool tone = (fm && (currentChannelData->rxTone != CODEPLUG_CSS_TONE_NONE));
				bool dig = (abProgrammedMode(ab.cur) != 0);
				uint32_t limit;

				if ((fm == false) && (dig == false) && HRC6000DmrSeen())
				{
					ab.dmrSeen = true;
				}
				limit = (fm ? (tone ? AB_CHECK_TONE_MS : AB_CHECK_FM_MS) : ((ab.dmrSeen || (s->unread == 0)) ? AB_CHECK_DMR_SYNC_MS : AB_CHECK_DMR_MS));
				if (dig)
				{
					limit = (ab.dmrSeen ? AB_CHECK_DIG_SYNC_MS : AB_CHECK_DIG_MS);
				}
				else if ((fm == false) && (HRC6000GetReceivedTgOrPcId() != 0))
				{
					limit = (HRC6000CheckTalkGroupFilter() ? (AB_CHECK_DMR_SYNC_MS + AB_CHECK_CALL_MS) : AB_CHECK_DMR_AGAIN_MS);
				}
				else if (ab.dmrSeen && (s->idle >= AB_IDLE_SKIPS))
				{
					limit = AB_CHECK_DMR_AGAIN_MS;
				}

				if (hasSignal || ((fm == false) && HRC6000DmrSeen()) || abCarrier(now))
				{
					ab.lastAudio = now; // here: when there was a signal at all
				}

				if ((now - ab.lastAudio) > (fm ? AB_CHECK_LOST_MS : AB_CHECK_LOST_DMR_MS))
				{
					abHop(); // gone again. Not counted as unread: it may have been a short over, and the next one is waited for
				}
				else if (busy)
				{
					ab.t = now;
				}
				else if ((now - ab.t) > limit)
				{
					// 3: a DMR call was decoded, but its talkgroup is not let through
					// 4: DMR frames came in, but no call could be read from them
					uint8_t reason = (tone ? 1 : ((fm || dig) ? 2 : ((HRC6000GetReceivedTgOrPcId() != 0) ? 3 : (ab.dmrSeen ? 4 : 2))));

					if (s->skipReason != reason)
					{
						s->skipReason = reason;
						ab.needDraw = true;
					}
					s->unread = AB_QUIET_LOOKS;
					s->idle = ((reason == 4) ? ((s->idle < 255U) ? (s->idle + 1U) : s->idle) : 0U);
					s->skipUntil = ((now + ((reason >= 3) ? AB_SKIP_IDLE_MS : AB_SKIP_MS)) | 1U); // never 0
					abHop();
				}
			}
			break;

		case AB_LOCK:
			if (audio)
			{
				ab.lastAudio = now;
			}
			else if ((now - ab.lastAudio) > ((currentChannelData->chMode == RADIO_MODE_ANALOG) ? AB_END_FM_MS : AB_END_DMR_MS))
			{
				abState(AB_HANG);
			}
			break;

		case AB_HANG:
			if ((busy == false) && ((now - ab.t) > (AB_HANG_SECONDS[ab.set.hang] * 1000U)) &&
					((ab.replyDue == false) || ((now - ab.t) > AB_REPLY_DMR_MS)))
			{
				if ((ab.cur != ab.sel) && (uiChannelModeClockText(s->heardAt, sizeof(s->heardAt)) == false))
				{
					s->heardAt[0] = 0;
				}
				abWaitOver(now);
			}
			break;

		case AB_HOLD:
		default:
			if ((busy == false) && ((now - ab.t) > AB_HOLD_KEY_MS))
			{
				abWaitOver(now);
			}
			break;
	}
}

// ---------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------
void uiAbGetSettings(uiAbSettings_t *set)
{
	abInit();
	*set = ab.set;
}

// From the settings menu. Whatever has to be read again is read when the
// channel screen starts.
void uiAbSetSettings(const uiAbSettings_t *set)
{
	uint32_t tg = nonVolatileSettings.overrideTG;
	bool vfoScreen;
	bool wasVfo;
	bool isVfo = ((set->enabled != 0) && (set->bIsVfo != 0));

	if (uiAbEnabled())
	{
		uiAbGoSelected();
		abForceSelected();
	}

	// What follows is about the channel screen's sides. The VFO screen takes its
	// own pair again when it starts.
	vfoScreen = ab.vfo;
	abUsePair(false);
	wasVfo = uiAbSelectedIsVfo();

	if (wasVfo && (isVfo == false))
	{
		// B stops being the VFO while it is selected: A takes over.
		(void) abApply(0);
		ab.cur = 0;
		channelScreenChannelData.rxFreq = 0;
		if (vfoScreen)
		{
			settingsSet(nonVolatileSettings.overrideTG, tg); // the VFO's now
			uiDataGlobal.currentSelectedChannelNumber = CH_DETAILS_VFO_CHANNEL;
		}
	}
	else if ((wasVfo == false) && isVfo && (ab.sel == 1))
	{
		// The channel in use was B: it stays in use, as A.
		ab.sel = 0;
		ab.cur = 0;
	}

	if (set->bIsVfo != ab.set.bIsVfo)
	{
		ab.side[1].number = 0; // a channel: the next one of the zone
	}

	ab.set = *set;
	ab.stale = true;
	ab.running = false;
	ab.heardSide = -1;
	ab.state = AB_HOLD;
	ab.t = ticksGetMillis();
	ab.side[0].heardAt[0] = 0;
	ab.side[1].heardAt[0] = 0;
}

// ---------------------------------------------------------------------------
// The screen
// ---------------------------------------------------------------------------
#if defined(AB_PALETTE_SCREEN)
// The All Mode firmware has no room left before the DMR codec; as Codec2's code
// does there, the drawing goes to the flash after it (STM32F405VGTX_FLASH.ld).
#define AB_HI_CODE __attribute__((section(".hiconst.ab")))
#else
#define AB_HI_CODE
#endif

enum { AB_ROLE_OFF = 0, AB_ROLE_SEL, AB_ROLE_RX, AB_ROLE_HANG, AB_ROLE_TX };

typedef struct
{
	uint32_t frame;
	uint32_t pad;
	uint32_t band;
	uint32_t letter;
} abLook_t;

static const abLook_t AB_LOOK[5] =
{
	{ 0x2A374CU, 0x0A0F17U, 0x26334AU, 0xB4C0D4U }, // the other side
	{ 0x4FD8FFU, 0x0C1C2CU, 0x4FD8FFU, 0x04202CU }, // selected
	{ 0x3BD16FU, 0x0A2415U, 0x3BD16FU, 0x04200FU }, // receiving
	{ 0x3BD16FU, 0x0B1710U, 0x1E6B3CU, 0xD8FFE6U }, // waiting for the answer
	{ 0xFF4A3DU, 0x2A0D0DU, 0xFF4A3DU, 0x2A0505U }, // transmitting
};

#define AB_CYAN   0x4FD8FFU
#define AB_AMBER  0xFFC857U
#define AB_GREEN  0x3BD16FU
#define AB_ORANGE 0xFF9F40U
#define AB_RED    0xFF4A3DU
#define AB_GREY   0x9AA6BDU
#define AB_DIM    0x7C879BU
#define AB_WHITE  0xE8EEF8U
#define AB_UNLIT  0x24302AU
#define AB_VIOLET 0xC9A7FFU

#define AB_TEXT_X  25
#define AB_RIGHT_X 155
#define AB_POP_X   ((DISPLAY_SIZE_X - AB_POP_W) / 2)
#define AB_POP_W   132
#define AB_POP_H   38
// The boxes, from under the header to the footer: two equal ones, or a big and a small one
#define AB_FULL_H  SCR_SEL(51, 48)
#define AB_BIG_H   SCR_SEL(72, 67)
#define AB_SMALL_H SCR_SEL(30, 29)
#define AB_TOP_Y   SCR_SEL(15, 14)
#define AB_FULL2_Y SCR_SEL(67, 63)
#define AB_BIG2_Y  SCR_SEL(46, 44)  // the big one under the small one
#define AB_SMALL2_Y SCR_SEL(88, 82) // the small one under the big one

bool uiAbScreenActive(void)
{
	return (uiAbEnabled() && abAtRoot() && (abChannel(ab.sel)->rxFreq != 0) &&
			(ab.vfo ? uiVFOModeNewScreenActive() : (uiDataGlobal.Scan.toneActive == false)) && (monitorModeData.isEnabled == false) &&
			(uiDataGlobal.displayChannelSettings == false) && (settingsUsbMode != USB_MODE_HOTSPOT));
}

static void abColour(uint32_t rgb)
{
	uint16_t c = uiUtilityScreenColour(rgb, umOnLight(rgb)); // "Colour" (Display Options) and SK1 + Red: this screen stayed dark

	displaySetForegroundAndBackgroundColours(c, c);
}

static void abFill(int16_t x, int16_t y, int16_t w, int16_t h, uint32_t rgb)
{
	abColour(rgb);
	displayFillRect(x, y, w, h, false);
}

static void abText(int16_t x, int16_t y, const char *text, ucFont_t font, uint32_t rgb)
{
	abColour(rgb);
	displayPrintCore(x, y, text, font, TEXT_ALIGN_LEFT, false);
}

static void abTextRight(int16_t y, const char *text, uint32_t rgb)
{
	abText((int16_t) (AB_RIGHT_X - ((int) strlen(text) * 6)), y, text, FONT_SIZE_1, rgb);
}

static void abTextCentre(int16_t y, const char *text, ucFont_t font, uint32_t rgb)
{
	int w = ((font == FONT_SIZE_1) ? 6 : 8);

	abText((int16_t) (AB_POP_X + ((AB_POP_W - ((int) strlen(text) * w)) / 2)), y, text, font, rgb);
}

// A box with its corners taken off.
static void abRound(int16_t x, int16_t y, int16_t w, int16_t h, uint32_t rgb)
{
	abFill((x + 2), y, (w - 4), h, rgb);
	abFill(x, (y + 2), w, (h - 4), rgb);
	abFill((x + 1), (y + 1), (w - 2), (h - 2), rgb);
}

static void abFrame(int16_t y, int16_t h, int role)
{
	const abLook_t *l = &AB_LOOK[role];

	abRound(1, y, 158, h, l->frame);
	abRound(2, (y + 1), 156, (h - 2), l->pad);
	abFill(2, (y + 3), 20, (h - 6), l->band);
	abFill(3, (y + 2), 19, (h - 4), l->band);
	abFill(4, (y + 1), 18, (h - 2), l->band);
}

static int abSignal(void)
{
	int dbm = trxGetRSSIdBm(RADIO_DEVICE_PRIMARY);

	for (int i = 15; i > 0; i--)
	{
		if (dbm >= DBM_LEVELS[i])
		{
			return i;
		}
	}
	return 0;
}

// Receiving without taking turns: a range scan stopped here, the same channel on
// both sides, or a digital mode.
static bool abStillRx(void)
{
	abDigital_t d;

	if (ab.running || trxTransmissionEnabled)
	{
		return false;
	}
	return (abDigital(&d) ? d.inCall : abAudio());
}

static int abRole(uint8_t side)
{
	if (trxTransmissionEnabled)
	{
		return ((side == ab.cur) ? AB_ROLE_TX : AB_ROLE_OFF);
	}
	if (ab.running && (side == ab.cur) && (ab.state == AB_LOCK))
	{
		return AB_ROLE_RX;
	}
	if (ab.running && (side == ab.cur) && (ab.state == AB_HANG))
	{
		return AB_ROLE_HANG;
	}
	if ((side == ab.sel) && abStillRx())
	{
		return AB_ROLE_RX;
	}
	return ((side == ab.sel) ? AB_ROLE_SEL : AB_ROLE_OFF);
}

// The DMR caller on this side: their name or ID, and the talkgroup.
// On FM the 5-Tone or DTMF caller: their code, or the name it has in the contacts.
static bool abToneText(uint8_t side, char *buf, size_t len)
{
	char ft[FIVETONE_CODE_LEN + 1];
	char dt[DTMF_DECODE_CODE_LEN + 1];
	char name[17];
	const char *shown;
	uint32_t ftAge = 0;
	uint32_t dtAge = 0;
	bool haveFt = fiveToneDecodeGetLast(ft, &ftAge);
	bool haveDt = dtmfDecodeGetLast(dt, &dtAge);
	bool dtmf = (haveDt && ((haveFt == false) || (dtAge < ftAge)));

	if ((side != ab.toneSide) || ((haveFt || haveDt) == false) || (abChannel(side)->chMode != RADIO_MODE_ANALOG))
	{
		return false;
	}

	shown = (dtmf ? dt : ft);
	if (codeplugDTMFContactFindNameForCode(shown, name))
	{
		shown = name;
	}
	snprintf(buf, len, "%s %.17s", (dtmf ? "DT" : "5T"), shown);
	return true;
}

static void abInfoText(uint8_t side, char *buf, size_t len);

static uint32_t abFrequency(uint8_t side, bool tx);

// The caller being heard stays on its side after the call: the callsign (up to
// the first space) and the time, while the side is still on that frequency.
static void abNoteCaller(uint8_t side, const char *who)
{
	abSide_t *s = &ab.side[side];
	int i;

	for (i = 0; (who[i] != 0) && (who[i] != ' ') && (i < (int) (sizeof(s->lastCall) - 1)); i++)
	{
		s->lastCall[i] = who[i];
	}
	s->lastCall[i] = 0;
	if (uiChannelModeClockText(s->lastAt, sizeof(s->lastAt)) == false)
	{
		s->lastAt[0] = 0;
	}
	s->lastFreq = abFrequency(side, false);
}

static bool abLastCall(uint8_t side)
{
	const abSide_t *s = &ab.side[side];

	return ((s->lastCall[0] != 0) && (s->lastFreq == abFrequency(side, false)));
}

// "Son: TA1ABC" on the left, the time on the right
static void abDrawLastCall(uint8_t side, int16_t y)
{
	char buf[SCREEN_LINE_BUFFER_SIZE];
	const abSide_t *s = &ab.side[side];

	snprintf(buf, sizeof(buf), "%s %s", LANG7("Son:", "Last:", "\xDAlt:", "\xCF\xEE\xF1\xEB:", "Zul:", "Dern:", "\xDAlt:", "Ost.:", "Ultimo:"), s->lastCall);
	abText(AB_TEXT_X, y, buf, FONT_SIZE_1, AB_GREEN);
	if (s->lastAt[0] != 0)
	{
		abTextRight(y, s->lastAt, AB_GREY);
	}
}

static bool abCaller(uint8_t side, char *who, size_t whoLen, char *group, size_t groupLen)
{
	abDigital_t d;

	if (trxTransmissionEnabled)
	{
		return false;
	}

	if ((side == ab.cur) && abDigital(&d))
	{
		if ((d.inCall == false) || (LinkHead == NULL) || (LinkHead->id == 0))
		{
			return false;
		}
		ab.haveCaller = true;
	}
	else if ((side == ab.cur) && (abChannel(side)->chMode == RADIO_MODE_ANALOG))
	{
		// Only a code of this conversation.
		if (((ab.running ? abStopped(ab.state) : abAudio()) == false) || ((int32_t) (ab.toneTime - ab.talkTime) < 0))
		{
			return false;
		}
		abInfoText(side, group, groupLen);
		return abToneText(side, who, whoLen);
	}
	else if ((side != ab.cur) || ((ab.running ? abStopped(ab.state) : abAudio()) == false) ||
			(abChannel(side)->chMode != RADIO_MODE_DIGITAL) || (digModeIsAll(abChannel(side)) && (trxGetMode() == RADIO_MODE_ANALOG)) || (LinkHead == NULL) || (LinkHead->id == 0))
	{
		return false;
	}

	if (HRC6000GetReceivedTgOrPcId() != 0)
	{
		ab.haveCaller = true;
	}
	if (ab.haveCaller == false)
	{
		return false;
	}

	if ((LinkHead->contact[0] != 0) && (strncmp(LinkHead->contact, "ID:", 3) != 0))
	{
		snprintf(who, whoLen, "%s", LinkHead->contact);
	}
	else if (LinkHead->talkerAlias[0] != 0)
	{
		snprintf(who, whoLen, "%s", LinkHead->talkerAlias);
	}
	else
	{
		snprintf(who, whoLen, "%u", (unsigned) LinkHead->id);
	}
	abNoteCaller(side, who);

	if (abDigitalOn())
	{
		snprintf(group, groupLen, "%s", LinkHead->talkgroup);
	}
	else if ((LinkHead->talkGroupOrPcId >> 24) == PC_CALL_FLAG)
	{
		snprintf(group, groupLen, "%s", currentLanguage->private_call);
	}
	else
	{
		snprintf(group, groupLen, "TG %u", (unsigned) (LinkHead->talkGroupOrPcId & 0xFFFFFFU));
	}
	return true;
}

static void abName(uint8_t side, char *buf) // buf: SCREEN_LINE_BUFFER_SIZE
{
	codeplugUtilConvertBufToString((char *) abChannel(side)->name, buf, 16);
}

// The mode ALL, listening for whatever comes. Once it has found something the
// card has that mode's own name and target, like the header of the other screens.
static bool abSearches(uint8_t side)
{
	return (digModeIsAll(abChannel(side)) && ((side != ab.cur) || allModeIsLooking()));
}

// Is it FM on this side now? Also the mode ALL that has found FM: its channel is a digital one, and the screen said DMR
static bool abOnFm(uint8_t side)
{
	return ((abChannel(side)->chMode == RADIO_MODE_ANALOG) || ((side == ab.cur) && digModeIsAll(abChannel(side)) && (trxGetMode() == RADIO_MODE_ANALOG)));
}

static void abInfoText(uint8_t side, char *buf, size_t len)
{
	struct_codeplugChannel_t *ch = abChannel(side);
	abDigital_t d;

	if (abSearches(side))
	{
		snprintf(buf, len, "ALL");
	}
	else if (abDigitalOf(side, &d))
	{
		snprintf(buf, len, "%s%s%s", d.name, ((d.code[0] != 0) ? " " : ""), d.code);
	}
	else if (abOnFm(side) == false)
	{
		int ts = ((side == ab.cur) ? trxGetDMRTimeSlot() : ab.side[side].live.ts);

		snprintf(buf, len, "TS%d CC%u", (ts + 1), (unsigned) ch->txColor);
	}
	else
	{
		char tone[12] = { 0 };

		if (ch->txTone != CODEPLUG_CSS_TONE_NONE)
		{
			uiChannelModeToneText(tone, sizeof(tone), 'T', ch->txTone);
		}
		else if (ch->rxTone != CODEPLUG_CSS_TONE_NONE)
		{
			uiChannelModeToneText(tone, sizeof(tone), 'R', ch->rxTone);
		}
		snprintf(buf, len, "%s%s%s", ((codeplugChannelGetFlag(ch, CHANNEL_FLAG_BW_25K) != 0) ? "FM" : "FMN"), ((tone[0] != 0) ? " " : ""), tone);
	}
}

static uint32_t abFrequency(uint8_t side, bool tx)
{
	const struct_codeplugChannel_t *ch = abChannel(side);
	bool reverse = ((side == ab.sel) && (ab.vfo ? uiDataGlobal.reverseRepeaterVFO : uiDataGlobal.reverseRepeaterChannel));
	uint32_t rx = (reverse ? ch->txFreq : ch->rxFreq);

	if (tx == false)
	{
		return rx;
	}
	return (((side == ab.sel) && (ab.vfo == false) && uiDataGlobal.talkaround) ? rx : (reverse ? ch->rxFreq : ch->txFreq));
}

static void abFrequencyText(uint32_t freq, char *buf, size_t len)
{
	snprintf(buf, len, "%u.%05u", (unsigned) (freq / 100000U), (unsigned) (freq % 100000U));
}

// The tone finder's answer, or how far it is, on the selected side.
static bool abFinderText(uint8_t side, char *buf, size_t len)
{
	uint32_t age = 0;
	bool active = false;

	return ((side == ab.sel) && (abChannel(side)->chMode == RADIO_MODE_ANALOG) && toneFinderGetText(buf, len, &age, &active) &&
			(active || ((side != ab.toneSide) && (age < AB_TONE_SHOWN_MS)) || (age < (ticksGetMillis() - ab.toneTime))));
}

// What the status line has before anything else: the tone finder, a 5-Tone or
// DTMF caller, or a digital mode.
static bool abNotice(uint8_t side, char *buf, size_t len, uint32_t *colour)
{
	abDigital_t d;

	*colour = 0xD2C3FFU;
	if (abDigitalOf(side, &d) && ((side == ab.sel) || (abNeedsSelectedReceiver() == false)))
	{
		if ((side != ab.cur) && ((ab.side[side].skipReason != 0) || (ab.side[side].heardAt[0] != 0)))
		{
			return false; // what became of it says more than its target
		}
		if (ab.vfo == false)
		{
			return false; // a channel's box has the target in its second line already
		}
		snprintf(buf, len, "%s", d.target);
		*colour = ((side == ab.sel) ? 0x7FE3FFU : AB_DIM);
		return true;
	}
	if ((side != ab.sel) && abNeedsSelectedReceiver())
	{
		snprintf(buf, len, "%s", LANG7("Bu modda dinlenmez", "Not in this mode", "No en este modo", "\xCD\xE5 \xE2 \xFD\xF2\xEE\xEC \xF0\xE5\xE6\xE8\xEC\xE5", "Nicht in dem Modus", "Pas dans ce mode", "N\xE3o neste modo", "Nie w tym trybie", "Non in questo modo"));
		*colour = 0x7C879BU;
		return true;
	}
	return (abFinderText(side, buf, len) || abToneText(side, buf, len));
}

static const char *abSkipText(uint8_t side)
{
	if (ab.side[side].skipReason == 3)
	{
		return LANG7("Ba\x96ka TG", "Other TG", "Otro TG", "\xC4\xF0\xF3\xE3\xE0\xFF TG", "Andere TG", "Autre TG", "Outro TG", "Inna TG", "Altro TG");
	}
	if (ab.side[side].skipReason == 4)
	{
		return LANG7("DMR sessiz", "DMR silent", "DMR sin voz", "DMR \xF2\xE8\xF5\xEE", "DMR stumm", "DMR muet", "DMR sem voz", "DMR cisza", "DMR muto");
	}
	return ((ab.side[side].skipReason == 1) ?
			LANG7("Ton uymuyor", "Wrong tone", "Otro tono", "\xC4\xF0\xF3\xE3\xEE\xE9 \xF2\xEE\xED", "Falscher Ton", "Autre ton", "Outro tom", "Z\210y ton", "Tono errato") :
			LANG7("Bo\x96 sinyal", "No audio", "Sin audio", "\xCD\xE5\xF2 \xE7\xE2\xF3\xEA\xE0", "Kein Ton", "Sans audio", "Sem \xE1udio", "Brak audio", "Nessun audio"));
}

// The zone and channel, or what there is to say instead. True when it was the
// zone, so the caller may put something at the right.
AB_HI_CODE static bool abStatusLine(uint8_t side, int role, int16_t y)
{
	char buf[SCREEN_LINE_BUFFER_SIZE];
	const abSide_t *s = &ab.side[side];
	int typed = uiChannelModeTypedNumber();

	if ((role == AB_ROLE_RX) && ab.vfo) // elsewhere the signal is a badge at the top of the box
	{
		int level = abSignal();

		if (level <= 9)
		{
			snprintf(buf, sizeof(buf), "S%d", level);
		}
		else
		{
			snprintf(buf, sizeof(buf), "S9+%d", ((level - 9) * 10));
		}
		abText(AB_TEXT_X, y, buf, FONT_SIZE_1, ((level <= 9) ? AB_GREEN : ((level <= 12) ? AB_ORANGE : AB_RED)));
		for (int i = 0; i < 15; i++)
		{
			abFill((int16_t) (65 + (i * 6)), (y + 1), 5, 6, ((i < level) ? ((i < 9) ? AB_GREEN : ((i < 12) ? AB_ORANGE : AB_RED)) : AB_UNLIT));
		}
		return false;
	}

	// The channel scan: the selected side walks the zone, the other one is not listened to
	if ((ab.vfo == false) && uiDataGlobal.Scan.active && (role != AB_ROLE_HANG))
	{
		if (side == ab.sel)
		{
			abText(AB_TEXT_X, y, ((uiDataGlobal.Scan.state == SCAN_STATE_PAUSED) ? LANG7("Durdu", "Paused", "Pausa", "\317\340\363\347\340", "Pause", "Pause", "Pausa", "Pauza", "In pausa") : LANG7("Taran\223yor", "Scanning", "Buscando", "\321\352\340\355", "Suchlauf", "Recherche", "Buscando", "Skanowanie", "Scansione")), FONT_SIZE_1, AB_AMBER);
		}
		else
		{
			abText(AB_TEXT_X, y, LANG7("Taramada dinlenmez", "Not during a scan", "No durante escaneo", "\315\345 \357\360\350 \361\352\340\355\345", "Nicht beim Scan", "Pas pendant scan", "N\xE3o durante scan", "Nie podczas skanu", "Non in scansione"), FONT_SIZE_1, AB_DIM);
		}
		return false;
	}

	if ((side == ab.sel) && (typed > 0))
	{
		if (abIsVfo(side))
		{
			char digits[12];

			snprintf(digits, sizeof(digits), "%d", typed);
			snprintf(buf, sizeof(buf), "%s %.3s%s%s_", LANG7("Frekans", "Freq.", "Frec.", "\xD7\xE0\xF1\xF2\xEE\xF2\xE0", "Frequenz", "Fr\xE9q.", "Freq.", "Cz\206st.", "Freq."), digits,
					((strlen(digits) > 3) ? "." : ""), ((strlen(digits) > 3) ? (digits + 3) : ""));
		}
		else
		{
			snprintf(buf, sizeof(buf), "%s %d_", LANG7("Kanal no:", "Channel:", "Canal:", "\xCA\xE0\xED\xE0\xEB:", "Kanal:", "Canal:", "Canal:", "Kana\210:", "Canale:"), typed);
		}
		abText(AB_TEXT_X, y, buf, FONT_SIZE_1, AB_AMBER);
		return false;
	}

	{
		char note[22]; // the line holds 21 of these characters
		uint32_t colour;

		if (abNotice(side, note, sizeof(note), &colour))
		{
			abText(AB_TEXT_X, y, note, FONT_SIZE_1, colour);
			return false;
		}
	}

	if (s->skipReason != 0)
	{
		abText(AB_TEXT_X, y, abSkipText(side), FONT_SIZE_1, AB_AMBER);
		return false;
	}

	if (abLastCall(side))
	{
		abDrawLastCall(side, y);
		return false;
	}

	if (s->heardAt[0] != 0)
	{
		snprintf(buf, sizeof(buf), "%s %s", LANG7("Duyuldu", "Heard", "O\xED""do", "\xD1\xEB\xFB\xF8\xED\xEE", "Geh\xF6rt", "Entendu", "Ouvido", "S\210yszany", "Sentito"), s->heardAt);
		abText(AB_TEXT_X, y, buf, FONT_SIZE_1, AB_AMBER);
		return false;
	}

	if (side == ab.sel)
	{
		if (abIsVfo(side))
		{
			snprintf(buf, sizeof(buf), "VFO");
		}
		else
		{
			abLabel(buf, sizeof(buf), &currentZone, codeplugGetLastUsedChannelInCurrentZone());
		}
	}
	else if (s->valid)
	{
		snprintf(buf, sizeof(buf), "%s", s->label);
	}
	else
	{
		snprintf(buf, sizeof(buf), "-");
	}
	abText(AB_TEXT_X, y, buf, FONT_SIZE_1, ((role == AB_ROLE_SEL) ? AB_GREY : AB_DIM));
	return true;
}

static const char *abLetter(uint8_t side)
{
	return ((side == 0) ? "A" : "B");
}

// ---------------------------------------------------------------------------
// The VFO screen has no channel names: the frequency takes their room, with the
// repeater shift and the mode below it.
// ---------------------------------------------------------------------------
static bool abVfoTyping(uint8_t side)
{
	return (ab.vfo && (side == ab.sel) && (uiDataGlobal.FreqEnter.index > 0) && (trxTransmissionEnabled == false));
}

static bool abVfoTxFocus(uint8_t side)
{
	return (ab.vfo && (side == ab.sel) && uiVFOModeIsTXFocused() && (trxTransmissionEnabled == false));
}

// A frequency without its last two digits: 145.600
static void abKHzText(uint32_t freq, char *buf, size_t len)
{
	snprintf(buf, len, "%u.%03u", (unsigned) (freq / 100000U), (unsigned) ((freq / 100U) % 1000U));
}

// The shift, or nothing at all when both frequencies are the same.
static void abShiftText(uint8_t side, char *buf, size_t len)
{
	int shift = ((int) abFrequency(side, true) - (int) abFrequency(side, false));
	int size = ((shift < 0) ? -shift : shift);

	buf[0] = 0;
	if (shift != 0)
	{
		snprintf(buf, len, "%c%d.%03d", ((shift < 0) ? '-' : '+'), (size / 100000), ((size / 100) % 1000));
	}
}

static void abGroupText(uint8_t side, char *buf, size_t len)
{
	uint32_t tg = ((side == ab.cur) ? trxTalkGroupOrPcId : ab.side[side].live.tgOrPc);

	if ((side == ab.cur) && digModeIsAll(abChannel(side)) && (allModeIsLooking() || (trxGetMode() == RADIO_MODE_ANALOG)))
	{
		snprintf(buf, len, "TX:%s", allModeTxName()); // DMR's TG is of no use there
		return;
	}
	snprintf(buf, len, "%s %u", (((tg >> 24) == PC_CALL_FLAG) ? "PC" : "TG"), (unsigned) (tg & 0xFFFFFFU));
}

// The large digits: the frequency, the transmit frequency while that is being set
// or used, or the digits as they are typed.
AB_HI_CODE static void abVfoDigits(uint8_t side, int role, int16_t y)
{
	char buf[12];
	uint32_t colour;
	uint32_t freq;

	if (abVfoTyping(side) && (abRangeScan() == false))
	{
		int next = uiDataGlobal.FreqEnter.index;

		for (int i = 0; i < 8; i++)
		{
			char c = uiDataGlobal.FreqEnter.digits[i];
			bool big = (i < 6);
			int16_t x = (int16_t) (big ? (AB_TEXT_X + ((i + ((i > 2) ? 1 : 0)) * 16)) : (AB_TEXT_X + 114 + ((i - 6) * 6)));

			if ((i < next) && (c >= '0') && (c <= '9'))
			{
				buf[0] = c;
				buf[1] = 0;
				abText(x, (big ? y : (y + 15)), buf, (big ? FONT_SIZE_4 : FONT_SIZE_1), AB_WHITE);
			}
			else if (big)
			{
				abFill((x + 2), (y + 26), 12, 2, ((i == next) ? AB_AMBER : 0x3C4B63U));
			}
			else
			{
				abFill(x, (y + 22), 5, 1, ((i == next) ? AB_AMBER : 0x3C4B63U));
			}
		}
		abText((AB_TEXT_X + 48), y, ".", FONT_SIZE_4, AB_WHITE);
		return;
	}

	if (role == AB_ROLE_TX)
	{
		freq = abFrequency(side, true);
		colour = 0xFF7A45U;
	}
	else if (abVfoTxFocus(side))
	{
		freq = abFrequency(side, true);
		colour = AB_VIOLET;
	}
	else
	{
		freq = abFrequency(side, false);
		colour = ((role == AB_ROLE_OFF) ? 0x6FA3B5U : AB_CYAN);
	}

	abKHzText(freq, buf, sizeof(buf));
	abText(AB_TEXT_X, y, buf, FONT_SIZE_4, colour);
	snprintf(buf, sizeof(buf), "%02u", (unsigned) (freq % 100U));
	abText((AB_TEXT_X + 114), (y + 15), buf, FONT_SIZE_1, colour);
}

// The range scan: from where to where, and how far it has got.
static void abVfoScanLine(uint8_t side, int16_t y)
{
	char low[8];
	char high[8];
	uint32_t from = nonVolatileSettings.vfoScanLow[side];
	uint32_t to = nonVolatileSettings.vfoScanHigh[side];
	uint32_t freq = abFrequency(side, false);
	bool typing = abVfoTyping(side);
	uint32_t colour = (typing ? AB_WHITE : (uiDataGlobal.Scan.active ? AB_AMBER : AB_GREY));
	int16_t x = 71;

	if (typing)
	{
		const char *d = (const char *) uiDataGlobal.FreqEnter.digits;

		snprintf(low, sizeof(low), "%.3s.%.3s", d, (d + 3));
		snprintf(high, sizeof(high), "%.3s.%.3s", (d + 6), (d + 9));
	}
	else
	{
		abKHzText(from, low, sizeof(low));
		abKHzText(to, high, sizeof(high));
	}

	abText(AB_TEXT_X, y, low, FONT_SIZE_1, colour);
	abTextRight(y, high, colour);
	abFill(71, (y + 3), 38, 1, 0x5A4A20U);
	if ((to > from) && (freq > from))
	{
		x = (int16_t) (71 + (((((freq < to) ? freq : to) - from) / 100U) * 34U) / SAFE_MAX(((to - from) / 100U), 1U));
	}
	for (int i = 0; i < 4; i++)
	{
		abFill((x + i), (y + i), 1, (7 - (2 * i)), colour);
	}
}

// The line below the digits. In the big box the shift has a line of its own.
AB_HI_CODE static void abVfoStatus(uint8_t side, int role, int16_t y, bool big)
{
	char left[22]; // the line holds 21 of these characters
	char right[SCREEN_LINE_BUFFER_SIZE];
	const abSide_t *s = &ab.side[side];
	bool off = (role == AB_ROLE_OFF);
	bool dmr = (abChannel(side)->chMode == RADIO_MODE_DIGITAL);
	uint32_t leftColour = (off ? 0x7C6FA0U : AB_VIOLET);
	uint32_t rightColour = (off ? AB_DIM : AB_GREY);

	if ((role == AB_ROLE_RX) || (role == AB_ROLE_HANG))
	{
		(void) abStatusLine(side, role, y);
		return;
	}

	if (abRangeScan())
	{
		if (side == ab.sel)
		{
			abVfoScanLine(side, y);
		}
		else
		{
			abText(AB_TEXT_X, y, LANG7("Taramada dinlenmez", "Not during a scan", "No durante escaneo", "\xCD\xE5 \xEF\xF0\xE8 \xF1\xEA\xE0\xED\xE5", "Nicht beim Scan", "Pas pendant scan", "N\xE3o durante scan", "Nie podczas skanu", "Non in scansione"), FONT_SIZE_1, AB_DIM);
		}
		return;
	}

	if (abVfoTyping(side))
	{
		abText(AB_TEXT_X, y, LANG7("Ye\x96il: tamam", "Green: OK", "Verde: OK", "\xC7\xE5\xEB\xB8\xED\xE0\xFF: OK", "Gr\xFCn: OK", "Vert: OK", "Verde: OK", "Zielony: OK", "Verde: OK"), FONT_SIZE_1, AB_AMBER);
		if (abVfoTxFocus(side))
		{
			abTextRight(y, "TX", AB_VIOLET);
		}
		return;
	}

	if (abVfoTxFocus(side))
	{
		abText(AB_TEXT_X, y, LANG7("TX ayar\x93", "Set TX", "Ajuste TX", "\xC2\xE2\xEE\xE4 TX", "TX setzen", "R\xE9gl. TX", "Ajuste TX", "Ustaw TX", "Imposta TX"), FONT_SIZE_1, AB_VIOLET);
		abKHzText(abFrequency(side, false), left, sizeof(left));
		snprintf(right, sizeof(right), "RX %.10s", left);
		abTextRight(y, right, AB_GREY);
		return;
	}

	if (abNotice(side, left, sizeof(left), &leftColour))
	{
		abText(AB_TEXT_X, y, left, FONT_SIZE_1, leftColour);
		abInfoText(side, right, sizeof(right));
		if ((abProgrammedMode(side) || ((side == ab.sel) && abDigitalOn())) && ((strlen(left) + 1 + strlen(right)) <= 21))
		{
			abTextRight(y, right, rightColour);
		}
		return;
	}
	leftColour = (off ? 0x7C6FA0U : AB_VIOLET);

	if (s->skipReason != 0)
	{
		abText(AB_TEXT_X, y, abSkipText(side), FONT_SIZE_1, AB_AMBER);
		return;
	}

	if (abLastCall(side))
	{
		abDrawLastCall(side, y);
		return;
	}

	if (s->heardAt[0] != 0)
	{
		snprintf(left, sizeof(left), "%s %s", LANG7("Duyuldu", "Heard", "O\xED""do", "\xD1\xEB\xFB\xF8\xED\xEE", "Geh\xF6rt", "Entendu", "Ouvido", "S\210yszany", "Sentito"), s->heardAt);
		abText(AB_TEXT_X, y, left, FONT_SIZE_1, AB_AMBER);
		return;
	}

	abInfoText(side, right, sizeof(right));
	if (dmr)
	{
		abGroupText(side, left, sizeof(left));
		leftColour = (off ? 0x5F93A0U : 0x7FE3FFU);
	}
	else if (big)
	{
		abText(AB_TEXT_X, y, right, FONT_SIZE_1, rightColour);
		abShiftText(side, left, sizeof(left));
		abTextRight(y, left, leftColour);
		return;
	}
	else
	{
		char shift[12];

		abShiftText(side, shift, sizeof(shift));
		snprintf(left, sizeof(left), "TX%s", ((shift[0] != 0) ? shift : "=RX"));
	}

	abText(AB_TEXT_X, y, left, FONT_SIZE_1, leftColour);
	{
		const char *info = right;

		if ((strlen(left) + 1 + strlen(info)) > 21) // what fits: the tone alone, then
		{
			info = strchr(right, ' ');
			info = ((info != NULL) ? (info + 1) : "");
		}
		abTextRight(y, info, rightColour);
	}
}

// The big box's middle line.
static void abVfoMiddle(uint8_t side, int16_t y)
{
	char buf[SCREEN_LINE_BUFFER_SIZE];
	uint32_t tx = abFrequency(side, true);

	if (abVfoTyping(side))
	{
		abText(AB_TEXT_X, y, LANG7("A\x96""a\x98\x93: sil", "Down: delete", "Abajo: borrar", "\xC2\xED\xE8\xE7: \xF3\xE4\xE0\xEB\xE8\xF2\xFC", "Ab: l\xF6schen", "Bas: effacer", "Baixo: apagar", "D\363\210: usu\213", "Gi\371: cancella"), FONT_SIZE_1, AB_GREY);
	}
	else if (abVfoTxFocus(side))
	{
		char shift[12];

		abShiftText(side, shift, sizeof(shift));
		snprintf(buf, sizeof(buf), "%s %s", LANG7("Fark", "Shift", "Desp.", "\xD1\xE4\xE2\xE8\xE3", "Ablage", "D\xE9""cal", "Desl.", "Przes.", "Shift"), ((shift[0] != 0) ? shift : "0"));
		abText(AB_TEXT_X, y, buf, FONT_SIZE_2, AB_GREY);
	}
	else
	{
		snprintf(buf, sizeof(buf), "TX %u.%03u %02u", (unsigned) (tx / 100000U), (unsigned) ((tx / 100U) % 1000U), (unsigned) (tx % 100U));
		abText(AB_TEXT_X, y, buf, FONT_SIZE_2, AB_VIOLET);
	}
}

// ---------------------------------------------------------------------------
// What a box says. The frequency is small; the room goes to what matters in that
// mode: on DMR the caller, their name, the talkgroup, timeslot and colour code;
// on the other digital modes the caller, target and code; on FM the tone, the
// width and the shift, or the 5-Tone/DTMF caller. The signal is a small badge
// at the top right instead of a bar of its own.
// ---------------------------------------------------------------------------
typedef struct
{
	char title[22];  uint32_t titleC;  // the big line
	char key[22];    uint32_t keyC;    // the second, medium line
	char keyR[8];                      // how long the conversation has gone on
	char l3[22];     uint32_t l3C;  char l3R[22]; uint32_t l3RC;
	char l4[22];     uint32_t l4C;  char l4R[22]; uint32_t l4RC;
	char eq[22];     uint32_t eqC;  char eqR[22]; uint32_t eqRC; // the equal box's third line
	char last[22];   uint32_t lastC;   // instead of the zone line, when set
	bool rxLine;                       // equal box: l4 instead of the zone line while receiving
} abBox_t;

static uint32_t abRxSince;
static bool abRxSeen;

static int abTalkSecs(void)
{
	uint32_t now = ticksGetMillis();

	if (abRxSeen == false)
	{
		abRxSeen = true;
		abRxSince = ((ab.running && ((int32_t) (now - ab.talkTime) >= 0) && ((now - ab.talkTime) < 3600000U)) ? ab.talkTime : now);
	}
	return (int) ((now - abRxSince) / 1000U);
}

// Copies at most max characters.
static void abCopy(char *to, size_t len, const char *from, int max)
{
	if (max < 0)
	{
		max = 0;
	}
	snprintf(to, len, "%.*s", max, from);
}

// Left and right on one line of small characters; the left gives way.
static void abPair(int16_t y, const char *left, uint32_t lc, const char *right, uint32_t rc)
{
	char buf[22];
	int room = (21 - ((right[0] != 0) ? ((int) strlen(right) + 1) : 0));

	if (left[0] != 0)
	{
		abCopy(buf, sizeof(buf), left, room);
		abText(AB_TEXT_X, y, buf, FONT_SIZE_1, lc);
	}
	if (right[0] != 0)
	{
		abTextRight(y, right, rc);
	}
}

// The signal: "S7", "S9+20". Returns where it begins.
static int16_t abBadge(int16_t y)
{
	char buf[8];
	int level = abSignal();
	uint32_t colour = ((level <= 9) ? AB_GREEN : ((level <= 12) ? AB_ORANGE : AB_RED));
	int16_t w;
	int16_t x;

	if (level <= 9)
	{
		snprintf(buf, sizeof(buf), "S%d", level);
	}
	else
	{
		snprintf(buf, sizeof(buf), "S9+%d", ((level - 9) * 10));
	}
	w = (int16_t) ((strlen(buf) * 6) + 5);
	x = (int16_t) (156 - w);
	abRound(x, y, w, 11, colour);
	abText((x + 3), (y + 2), buf, FONT_SIZE_1, 0x0B1A10U);
	return x;
}

// A padlock to the left of the badge while an encrypted call is on. Returns where it begins
static int16_t abLock(int16_t badgeX, int16_t y)
{
	return (uiUtilityDrawLockIcon((int16_t) (badgeX - 9), y) ? (int16_t) (badgeX - 10) : badgeX);
}

// "TA1ABC Ali Veli": the callsign, and the name after it.
static void abSplitWho(const char *who, char *call, size_t callLen, char *name, size_t nameLen)
{
	int i;
	const char *rest;

	for (i = 0; (who[i] != 0) && (who[i] != ' ') && (i < (int) (callLen - 1)); i++)
	{
		call[i] = who[i];
	}
	call[i] = 0;
	rest = (who + i);
	while ((*rest != 0) && (*rest != ' '))
	{
		rest++;
	}
	while (*rest == ' ')
	{
		rest++;
	}
	snprintf(name, nameLen, "%s", rest);
}

static const char *abShiftWord(void)
{
	return LANG7("Kayd\x93rma", "Shift", "Despl.", "\xD1\xE4\xE2\xE8\xE3", "Ablage", "D\xE9""cal.", "Deslc.", "Przes.", "Shift");
}

static const char *abSimplexWord(void)
{
	return LANG7("Simpleks", "Simplex", "S\xEDmplex", "\xD1\xE8\xEC\xEF\xEB\xE5\xEA\xF1", "Simplex", "Simplex", "Simplex", "Simpleks", "Simplex");
}

// FM: the tone that is sent and the one that opens the squelch.
static void abToneLine(const struct_codeplugChannel_t *ch, char *buf, size_t len, uint32_t *colour)
{
	char tx[12] = { 0 };
	char rx[12] = { 0 };

	if (ch->txTone != CODEPLUG_CSS_TONE_NONE)
	{
		uiChannelModeToneText(tx, sizeof(tx), 'T', ch->txTone);
	}
	if (ch->rxTone != CODEPLUG_CSS_TONE_NONE)
	{
		uiChannelModeToneText(rx, sizeof(rx), 'R', ch->rxTone);
	}

	*colour = 0x7FE3FFU;
	if ((tx[0] == 0) && (rx[0] == 0))
	{
		snprintf(buf, len, "%s", LANG7("Tonsuz", "No tone", "Sin tono", "\xC1\xE5\xE7 \xF2\xEE\xED\xE0", "Kein Ton", "Sans ton", "Sem tom", "Brak tonu", "No tono"));
		*colour = AB_DIM;
	}
	else if ((tx[0] != 0) && (rx[0] != 0) && (strcmp((tx + 1), (rx + 1)) == 0))
	{
		snprintf(buf, len, "%s %s", LANG7("Ton", "Tone", "Tono", "\xD2\xEE\xED", "Ton", "Ton", "Tom", "Ton", "Tono"), (tx + 1));
	}
	else if ((tx[0] != 0) && (rx[0] != 0))
	{
		snprintf(buf, len, "%s %s", tx, rx);
	}
	else
	{
		snprintf(buf, len, "%s", ((tx[0] != 0) ? tx : rx));
	}
}

AB_HI_CODE static void abBoxText(uint8_t side, int role, abBox_t *b)
{
	char who[MAX_DMR_ID_CONTACT_TEXT_LENGTH + 1];
	char group[SCREEN_LINE_BUFFER_SIZE + 8];
	char kHz[12];
	char shift[12];
	char info[24];
	struct_codeplugChannel_t *ch = abChannel(side);
	bool off = (role == AB_ROLE_OFF);
	bool call = abCaller(side, who, sizeof(who), group, sizeof(group));
	abDigital_t d;
	bool dig = abDigitalOf(side, &d);

	memset(b, 0, sizeof(*b));
	abKHzText(abFrequency(side, false), kHz, sizeof(kHz));
	abShiftText(side, shift, sizeof(shift));
	abInfoText(side, info, sizeof(info));

	b->titleC = (off ? 0xB4A070U : AB_AMBER);
	b->keyC = (off ? AB_DIM : 0x7FE3FFU);
	b->l3C = b->l4C = b->eqC = (off ? AB_DIM : AB_GREY);
	b->l3RC = b->l4RC = b->eqRC = (off ? 0x6FA3B5U : AB_CYAN);
	b->lastC = 0xFFB347U;

	if (role == AB_ROLE_RX)
	{
		int secs = abTalkSecs();

		snprintf(b->keyR, sizeof(b->keyR), "%d:%02d", ((secs / 60) % 100), (secs % 60));
	}

	// The shift line, the same for every mode
	if (shift[0] != 0)
	{
		snprintf(b->l4, sizeof(b->l4), "%s %s", abShiftWord(), shift);
	}
	else
	{
		snprintf(b->l4, sizeof(b->l4), "%s", abSimplexWord());
		b->l4C = AB_DIM;
	}

	if (call && (dig == false) && (ch->chMode == RADIO_MODE_ANALOG))
	{
		// A 5-Tone or DTMF caller on FM
		abName(side, b->title);
		abCopy(b->key, sizeof(b->key), who, 20);
		b->keyC = 0xD2C3FFU;
		snprintf(b->l3, sizeof(b->l3), "%s", info);
		snprintf(b->l3R, sizeof(b->l3R), "%s", kHz);
		snprintf(b->eq, sizeof(b->eq), "%s", info);
		snprintf(b->eqR, sizeof(b->eqR), "%s", kHz);
		return;
	}

	if (call)
	{
		// DMR or another digital mode: who, and where they are talking
		char name[MAX_DMR_ID_CONTACT_TEXT_LENGTH + 1];
		char id[14];
		char dist[16];
		bool haveDist = ((LinkHead != NULL) && uiAprsDistanceText(LinkHead->locationLat, LinkHead->locationLon, dist, sizeof(dist)));

		abSplitWho(who, b->title, 14, name, sizeof(name));
		b->titleC = 0xFFFFFFU;
		abCopy(b->key, sizeof(b->key), group, 20);
		snprintf(id, sizeof(id), "%u", (unsigned) ((LinkHead != NULL) ? LinkHead->id : 0));
		if (strcmp(id, b->title) == 0)
		{
			id[0] = 0; // the number is the title already
		}

		abCopy(b->l3, sizeof(b->l3), name, 20);
		b->l3C = 0xD8E6F0U;
		snprintf(b->l3R, sizeof(b->l3R), "%s", id);
		b->l3RC = AB_GREY;

		snprintf(b->l4, sizeof(b->l4), "%s", info);
		b->l4C = AB_VIOLET;
		snprintf(b->l4R, sizeof(b->l4R), "%s", kHz);
		b->l4RC = AB_CYAN;

		snprintf(b->eq, sizeof(b->eq), "%s", name);
		b->eqC = 0xD8E6F0U;
		snprintf(b->eqR, sizeof(b->eqR), "%s", (haveDist ? dist : id));
		b->eqRC = (haveDist ? 0xFFB347U : AB_GREY);
		b->rxLine = true;

		if (haveDist)
		{
			snprintf(b->last, sizeof(b->last), "%s", dist);
		}
		return;
	}

	abName(side, b->title);

	if (abSearches(side))
	{
		snprintf(d.target, sizeof(d.target), "ALL");
		if (side == ab.cur)
		{
			digModeTargetText(d.target, sizeof(d.target)); // with the mode the PTT answers in
		}
		dig = true;
	}

	if (dig)
	{
		// All Mode, nobody talking: the target and the mode's code
		abCopy(b->key, sizeof(b->key), d.target, 20);
		snprintf(b->l3, sizeof(b->l3), "%s", info);
		b->l3C = (off ? AB_DIM : AB_VIOLET);
		snprintf(b->l3R, sizeof(b->l3R), "%s", kHz);
		snprintf(b->eq, sizeof(b->eq), "%s", info);
		b->eqC = b->l3C;
		snprintf(b->eqR, sizeof(b->eqR), "%s", kHz);
		return;
	}

	if (ch->chMode == RADIO_MODE_DIGITAL)
	{
		abGroupText(side, b->key, sizeof(b->key));
		snprintf(b->l3, sizeof(b->l3), "%s", info);
		b->l3C = (off ? AB_DIM : AB_VIOLET);
		snprintf(b->l3R, sizeof(b->l3R), "%s", kHz);
		snprintf(b->eq, sizeof(b->eq), "%s", info);
		b->eqC = b->l3C;
		snprintf(b->eqR, sizeof(b->eqR), "%s", kHz);
		return;
	}

	// FM
	abToneLine(ch, b->key, sizeof(b->key), &b->keyC);
	if (off && (b->keyC != AB_DIM))
	{
		b->keyC = 0x6FA3B5U;
	}
	snprintf(b->l3, sizeof(b->l3), "%s %s", ((codeplugChannelGetFlag(ch, CHANNEL_FLAG_BW_25K) != 0) ? "FM" : "FMN"),
			((codeplugChannelGetFlag(ch, CHANNEL_FLAG_BW_25K) != 0) ? "25k" : "12.5k"));
	snprintf(b->l3R, sizeof(b->l3R), "%s", kHz);
	snprintf(b->eq, sizeof(b->eq), "%s%s%s", ((codeplugChannelGetFlag(ch, CHANNEL_FLAG_BW_25K) != 0) ? "FM" : "FMN"), ((shift[0] != 0) ? " " : ""), shift);
	snprintf(b->eqR, sizeof(b->eqR), "%s", kHz);
}

// The big line with the badge beside it while receiving, and the medium line
// with how long the conversation has gone on.
static void abBoxTop(const abBox_t *b, int role, int16_t y, ucFont_t keyFont, int16_t keyY)
{
	char buf[22];
	int16_t right = 157;
	int keyW = 8;
	int room;

	if (role == AB_ROLE_RX)
	{
		right = abLock(abBadge((y + 3)), (y + 5));
	}
	abCopy(buf, sizeof(buf), b->title, ((right - 2 - AB_TEXT_X) / 8));
	abText(AB_TEXT_X, (y + 2), buf, FONT_SIZE_3, b->titleC);

	room = ((AB_RIGHT_X - AB_TEXT_X - ((b->keyR[0] != 0) ? (((int) strlen(b->keyR) * 6) + 4) : 0)) / keyW);
	abCopy(buf, sizeof(buf), b->key, room);
	abText(AB_TEXT_X, keyY, buf, keyFont, b->keyC);
	if (b->keyR[0] != 0)
	{
		abTextRight((keyY + ((keyFont == FONT_SIZE_3) ? 5 : 0)), b->keyR, AB_WHITE);
	}
}

// One of two equal boxes.
AB_HI_CODE static void abDrawFull(uint8_t side, int16_t y)
{
	int role = abRole(side);
	char who[SCREEN_LINE_BUFFER_SIZE];
	char group[SCREEN_LINE_BUFFER_SIZE];
	abBox_t b;

	abFrame(y, AB_FULL_H, role);
	abText(4, (y + 3), abLetter(side), FONT_SIZE_4, AB_LOOK[role].letter);
	if (side == ab.sel)
	{
		abText(3, (y + SCR_SEL(40, 38)), "PTT", FONT_SIZE_1, AB_LOOK[role].letter);
	}

	if (ab.vfo && (abCaller(side, who, sizeof(who), group, sizeof(group)) == false))
	{
		abVfoDigits(side, role, (y + 3));
		abVfoStatus(side, role, (y + SCR_SEL(39, 38)), false);
		return;
	}

	abBoxText(side, role, &b);
	abBoxTop(&b, role, y, FONT_SIZE_2, (y + SCR_SEL(19, 18)));
	abPair((y + SCR_SEL(29, 28)), b.eq, b.eqC, b.eqR, b.eqRC);
	if ((role == AB_ROLE_RX) && b.rxLine)
	{
		abPair((y + SCR_SEL(39, 38)), b.l4, b.l4C, b.l4R, b.l4RC);
	}
	else
	{
		(void) abStatusLine(side, role, (y + SCR_SEL(39, 38)));
	}
}

// The small box.
static void abDrawSmall(uint8_t side, int16_t y)
{
	char buf[SCREEN_LINE_BUFFER_SIZE];
	int role = abRole(side);
	bool off = (role == AB_ROLE_OFF);
	const abSide_t *s = &ab.side[side];

	abFrame(y, AB_SMALL_H, role);
	abText(8, (y + ((side == ab.sel) ? 2 : 7)), abLetter(side), FONT_SIZE_3, AB_LOOK[role].letter);
	if (side == ab.sel)
	{
		abText(3, (y + SCR_SEL(20, 19)), "PTT", FONT_SIZE_1, AB_LOOK[role].letter);
	}

	if (ab.vfo)
	{
		abFrequencyText(abFrequency(side, false), buf, sizeof(buf));
		abText(AB_TEXT_X, (y + 2), buf, FONT_SIZE_3, (off ? 0x6FA3B5U : AB_CYAN));
		abVfoStatus(side, (off ? AB_ROLE_OFF : AB_ROLE_SEL), (y + 19), false);
		return;
	}

	abName(side, buf);
	abText(AB_TEXT_X, (y + 4), buf, FONT_SIZE_2, (off ? 0xB4A070U : AB_AMBER));
	abFrequencyText(abFrequency(side, false), buf, sizeof(buf));
	abText(AB_TEXT_X, (y + 18), buf, FONT_SIZE_1, (off ? 0x6FA3B5U : AB_CYAN));

	if ((side != ab.sel) && abNeedsSelectedReceiver())
	{
		abTextRight((y + 18), LANG7("Dinlenmez", "Not heard", "No se oye", "\xCD\xE5 \xF1\xEB\xFB\xF8\xED\xEE", "Stumm", "Non re\xE7u", "Sem sinal", "Nie s\210ysz.", "Non sentito"), AB_DIM);
	}
	else if (abToneText(side, buf, sizeof(buf)))
	{
		buf[12] = 0;
		abTextRight((y + 18), buf, 0xD2C3FFU);
	}
	else if (s->skipReason != 0)
	{
		abTextRight((y + 18), abSkipText(side), AB_AMBER); // at most 12 characters
	}
	else if (abLastCall(side))
	{
		abTextRight((y + 18), s->lastCall, AB_GREEN);
	}
	else if (s->heardAt[0] != 0)
	{
		abTextRight((y + 18), s->heardAt, AB_AMBER);
	}
	else
	{
		abInfoText(side, buf, sizeof(buf));
		buf[12] = 0;
		abTextRight((y + 18), buf, (off ? AB_DIM : AB_GREY));
	}
}

// The big box while someone is talking: the callsign as large as it fits, the
// group with the signal beside it, the name with the frequency, and how long
// with the colour code and slot under the frequency.
AB_HI_CODE static void abDrawBigCall(int role, int16_t y, const abBox_t *b)
{
	char buf[22];
	const char *second = ((b->last[0] != 0) ? b->last : b->l3R); // the distance when known, else the ID
	int16_t right = 157;
	int16_t x = AB_TEXT_X;
	int len = (int) strlen(b->title);

	if ((len * 16) <= (157 - AB_TEXT_X))
	{
		abText(AB_TEXT_X, (y + 2), b->title, FONT_SIZE_4, b->titleC);
	}
	else
	{
		abCopy(buf, sizeof(buf), b->title, ((157 - AB_TEXT_X) / 8));
		abText(AB_TEXT_X, (y + 10), buf, FONT_SIZE_3, b->titleC);
	}

	if (role == AB_ROLE_RX)
	{
		right = abLock(abBadge((y + 35)), (y + 37));
	}
	abCopy(buf, sizeof(buf), b->key, ((right - 3 - AB_TEXT_X) / 8));
	abText(AB_TEXT_X, (y + 37), buf, FONT_SIZE_2, b->keyC);

	abPair((y + SCR_SEL(48, 47)), b->l3, b->l3C, b->l4R, b->l4RC);

	if (b->keyR[0] != 0)
	{
		abText(x, (y + SCR_SEL(59, 57)), b->keyR, FONT_SIZE_1, AB_WHITE);
		x = (int16_t) (x + (((int) strlen(b->keyR) + 1) * 6));
	}
	if (second[0] != 0)
	{
		int room = ((AB_RIGHT_X - ((int) strlen(b->l4) * 6) - 6 - x) / 6);

		abCopy(buf, sizeof(buf), second, room);
		abText(x, (y + SCR_SEL(59, 57)), buf, FONT_SIZE_1, ((b->last[0] != 0) ? b->lastC : AB_GREY));
	}
	abTextRight((y + SCR_SEL(59, 57)), b->l4, b->l4C);
}

// The big box.
static void abDrawBig(uint8_t side, int16_t y)
{
	char who[SCREEN_LINE_BUFFER_SIZE];
	char group[SCREEN_LINE_BUFFER_SIZE];
	int role = abRole(side);
	abBox_t b;

	abFrame(y, AB_BIG_H, role);
	abText(8, (y + 3), abLetter(side), FONT_SIZE_3, AB_LOOK[role].letter);
	if (side == ab.sel)
	{
		abText(3, (y + 22), "PTT", FONT_SIZE_1, AB_LOOK[role].letter);
	}

	if (ab.vfo && (abCaller(side, who, sizeof(who), group, sizeof(group)) == false))
	{
		abVfoDigits(side, role, (y + 3));
		abVfoMiddle(side, (y + 42));
		abVfoStatus(side, role, (y + SCR_SEL(59, 57)), true);
		return;
	}

	abBoxText(side, role, &b);
	if (b.rxLine)
	{
		abDrawBigCall(role, y, &b);
		return;
	}
	abBoxTop(&b, role, y, FONT_SIZE_3, (y + 20));
	abPair((y + 38), b.l3, b.l3C, b.l3R, b.l3RC);
	abPair((y + SCR_SEL(48, 47)), b.l4, b.l4C, b.l4R, b.l4RC);
	if (b.last[0] != 0)
	{
		abText(AB_TEXT_X, (y + SCR_SEL(59, 57)), b.last, FONT_SIZE_1, b.lastC);
	}
	else
	{
		(void) abStatusLine(side, role, (y + SCR_SEL(59, 57)));
	}
}

// Transmitting: the big box's rows in both layouts.
static void abDrawTx(uint8_t side, int16_t y, int seconds)
{
	char buf[SCREEN_LINE_BUFFER_SIZE];
	int total = (abDigitalOn() ? 0 : (abChannel(side)->tot * 15)); // the TX screen counts down when there is a limit
	int gone = ((total != 0) ? (total - seconds) : seconds);

	abFrame(y, AB_BIG_H, AB_ROLE_TX);
	abText(4, (y + 3), abLetter(side), FONT_SIZE_4, AB_LOOK[AB_ROLE_TX].letter);
	abText(3, (y + SCR_SEL(60, 56)), "PTT", FONT_SIZE_1, AB_LOOK[AB_ROLE_TX].letter);

	if (ab.vfo)
	{
		abVfoDigits(side, AB_ROLE_TX, (y + 3));
	}
	else
	{
		abName(side, buf);
		abText(AB_TEXT_X, (y + 2), buf, FONT_SIZE_3, AB_AMBER);
		abFrequencyText(abFrequency(side, true), buf, sizeof(buf));
		abText(AB_TEXT_X, (y + 19), buf, FONT_SIZE_3, 0xFF7A45U);
		abInfoText(side, buf, sizeof(buf));
		buf[9] = 0;
		abTextRight((y + 24), buf, AB_GREY);
	}

	if (gone < 0)
	{
		gone = 0;
	}
	snprintf(buf, sizeof(buf), "%d:%02d", (gone / 60), (gone % 60));
	abText(AB_TEXT_X, (y + SCR_SEL(37, 34)), buf, FONT_SIZE_4, 0xFFFFFFU);
	if (total != 0)
	{
		abTextRight((y + SCR_SEL(42, 40)), LANG7("Kalan", "Left", "Queda", "\xCE\xF1\xF2.", "Rest", "Reste", "Resta", "Zost.", "Restano"), AB_GREY);
		snprintf(buf, sizeof(buf), "%d:%02d", (seconds / 60), (seconds % 60));
		abTextRight((y + SCR_SEL(53, 51)), buf, AB_WHITE);
	}
}

// Clock, battery voltage, temperature: the other screens' footer, on black. The
// VFO screen has the tuning step in the temperature's place.
static void abFooter(void)
{
	char buf[SCREEN_LINE_BUFFER_SIZE];
	int volts, mvolts;
	bool step = (ab.vfo && (trxTransmissionEnabled == false));

	abFill(0, NS_FOOT_Y, DISPLAY_SIZE_X, (DISPLAY_SIZE_Y - NS_FOOT_Y), 0x000000U);
	if (uiChannelModeClockText(buf, sizeof(buf)))
	{
		abText(3, NS_FOOT_Y, buf, FONT_SIZE_1, AB_GREY);
	}
	getBatteryVoltage(&volts, &mvolts);
	snprintf(buf, sizeof(buf), "%d.%dV", volts, mvolts);
	abText((int16_t) (((step ? 130 : DISPLAY_SIZE_X) - ((int) strlen(buf) * 6)) / 2), NS_FOOT_Y, buf, FONT_SIZE_1, 0xFFD84AU);
	if (step)
	{
		char value[10];

		uiVFOModeStepText(value, sizeof(value));
		snprintf(buf, sizeof(buf), "%s %s", LANG7("Ad\x93m", "Step", "Paso", "\xD8\xE0\xE3", "Raster", "Pas", "Passo", "Krok", "Passo"), value);
	}
	else
	{
		snprintf(buf, sizeof(buf), "%d\xB0""C", (getTemperature() / 10));
	}
	abTextRight(NS_FOOT_Y, buf, AB_GREY);
}

// The side that gets the big box of the second layout.
static uint8_t abBigSide(void)
{
	return ((ab.running && abStopped(ab.state)) ? ab.cur : ab.sel);
}

AB_HI_CODE void uiAbDrawHeader(void)
{
	char buf[SCREEN_LINE_BUFFER_SIZE];
	bool tx = trxTransmissionEnabled;
	bool rx = ((tx == false) && (ab.running ? (ab.state == AB_LOCK) : abStillRx()));
	uint8_t side = ((tx || rx) ? ab.cur : ab.sel);
	const struct_codeplugChannel_t *ch = abChannel(side);
	uint8_t power = ((ch->libreDMR_Power != 0) ? (ch->libreDMR_Power - 1) : nonVolatileSettings.txPowerLevel);
	int battery = getBatteryPercentage();
	int16_t w = (int16_t) ((CLAMP(battery, 0, 100) * 13) / 100);
	int16_t leftEnd = 50; // the first column after the mode and CW

	abFill(0, 0, DISPLAY_SIZE_X, 14, (tx ? 0x5A1414U : (rx ? 0x0E4424U : 0x14233FU)));

	if (tx)
	{
		displayThemeResetToDefault();
		if (trxGetMode() == RADIO_MODE_DIGITAL)
		{
			uiUtilityDrawDMRMicLevelBarGraph();
		}
		else
		{
			uiUtilityDrawFMMicLevelBarGraph();
		}
	}

	if (tx || rx)
	{
		snprintf(buf, sizeof(buf), "%s %s", (tx ? "TX" : "RX"), abLetter(side));
		abText(3, 2, buf, FONT_SIZE_2, (tx ? 0xFFB0A8U : 0x8CF5B0U));
	}
	else if ((abRangeScan() || (ab.vfo == false)) && uiDataGlobal.Scan.active)
	{
		abText(3, 2, LANG7("TARA", "SCAN", "SCAN", "\xD1\xCA\xC0\xCD", "SCAN", "SCAN", "SCAN", "SKAN", "SCAN"), FONT_SIZE_2, AB_AMBER); // at most 4 letters: the GPS sign is next
	}
	else
	{
		abText(3, 2, (ab.vfo ? "VFO" : "A/B"), FONT_SIZE_2, AB_CYAN);
	}

	{
		abDigital_t d;
		const char *mode;
		int16_t x = 50;
		uint32_t colour;

		uint8_t saved = abProgrammedMode(side);
		if (saved && !abDigitalOn() && !ab.running)
		{
			static const char *const unavailable[] = { "P25!", "YSF!", "NXDN!", "M17!", "DSTR!" }; // at most 5 letters: the power is next
			mode = unavailable[saved - 2];
			colour = AB_RED;
		}
		else if (abSearches(side))
		{
			mode = "ALL";
			colour = 0x4FB8FFU;
		}
		else if (abDigitalOf(side, &d))
		{
			mode = d.name;
			colour = 0x4FB8FFU;
		}
		else
		{
			mode = (abOnFm(side) ? "FM" : "DMR");
			colour = (abOnFm(side) ? AB_GREEN : 0x4FB8FFU);
		}
		if (strlen(mode) > 4)
		{
			x = 46;
		}
		abText(x, 2, mode, FONT_SIZE_1, colour);
		leftEnd = (int16_t) (x + ((int) strlen(mode) * 6));
	}
	if (uiUtilityDrawLockIcon(38, 2) == false) // in the GPS sign's place while an encrypted call is on
	{
		uiUtilityDrawGpsIcon(41, 6);
	}
	if ((ch->chMode == RADIO_MODE_ANALOG) && morseDecodeHasTextForCurrentChannel())
	{
		abText((leftEnd + 2), 2, "CW", FONT_SIZE_1, 0xFF8080U);
		leftEnd = (int16_t) (leftEnd + 14);
	}

	// The power, then the recorder's dot after it, then the battery figure.
	// When "750mW" and "100%" leave no room for the dot, the power moves to the
	// left, then the battery figure drops its % sign, then the dot gets smaller.
	{
		char bat[8];
		int16_t px = 78;
		int16_t bx;
		int16_t dx;
		int16_t pw;
		int16_t dot = 8;
		bool rec = (voiceRecorderGetEnabled() && (voiceRecorderGetStatus() == VOICE_RECORDER_STATUS_OK));

		snprintf(buf, sizeof(buf), "%s%s", getPowerLevel(power), getPowerLevelUnit(power));
		if (settingsIsOptionBitSet(BIT_BATTERY_VOLTAGE_IN_HEADER))
		{
			int volts;
			int mvolts;

			getBatteryVoltage(&volts, &mvolts);
			snprintf(bat, sizeof(bat), "%d.%dV", volts, mvolts);
		}
		else
		{
			snprintf(bat, sizeof(bat), "%d%%", battery);
		}
		pw = (int16_t) ((int) strlen(buf) * 6);
		bx = (int16_t) (136 - ((int) strlen(bat) * 6));

		if (rec)
		{
			int16_t over = (int16_t) ((px + pw + 2 + dot + 2) - bx);

			if (over > 0)
			{
				px = (int16_t) (px - over);
			}
			if (px < (leftEnd + 2))
			{
				bat[strlen(bat) - 1] = 0;
				bx = (int16_t) (bx + 6);
				px = (int16_t) MIN((px + 6), 78);
			}
			if (px < (leftEnd + 2))
			{
				dot = 6;
				px = (int16_t) (px + 2);
			}
			dx = (int16_t) (px + pw + 2);

			// The recorder: a red dot, hollow while it waits.
			abRound(dx, (int16_t) (2 + ((8 - dot) / 2)), dot, dot, AB_RED);
			if (voiceRecorderIsRecording() == false)
			{
				abRound((int16_t) (dx + 2), (int16_t) (4 + ((8 - dot) / 2)), (int16_t) (dot - 4), (int16_t) (dot - 4), (tx ? 0x5A1414U : (rx ? 0x0E4424U : 0x14233FU)));
			}
		}
		abText(px, 2, buf, FONT_SIZE_1, AB_ORANGE);

		// Automatic APRS, where there is room between the two
		dx = (int16_t) (px + pw + 2 + (rec ? (dot + 2) : 0));
		if ((dx + 9) <= bx)
		{
			uiUtilityDrawAprsIcon((int16_t) (bx - 9), 3);
		}

		// Battery: the figure and a small symbol.
		abText(bx, 2, bat, FONT_SIZE_1, AB_GREY);
	}
	abFill(139, 2, 17, 8, AB_GREY);
	abFill(156, 4, 2, 4, AB_GREY);
	abFill(140, 3, 15, 6, 0x0B1320U);
	if (w > 0)
	{
		abFill(141, 4, w, 4, ((battery <= 20) ? AB_RED : ((battery <= 50) ? 0xFFD84AU : AB_GREEN)));
	}

	displayThemeResetToDefault();
}

// The whole screen but the header.
AB_HI_CODE void uiAbDraw(int txTimeSecs)
{
	bool tx = trxTransmissionEnabled;

	ab.needDraw = false;
	ab.drawnRx = abStillRx();
	if ((abRole(0) != AB_ROLE_RX) && (abRole(1) != AB_ROLE_RX))
	{
		abRxSeen = false; // the next conversation counts from nought
	}
	abFill(0, 14, DISPLAY_SIZE_X, (DISPLAY_SIZE_Y - 14), 0x000000U);

	if (tx || (ab.set.layout != 0))
	{
		uint8_t big = (tx ? ab.cur : abBigSide());
		int16_t bigY = ((big == 0) ? AB_TOP_Y : AB_BIG2_Y);

		if (tx)
		{
			abDrawTx(big, bigY, txTimeSecs);
		}
		else
		{
			abDrawBig(big, bigY);
		}
		abDrawSmall((1 - big), ((big == 0) ? AB_SMALL2_Y : AB_TOP_Y));
	}
	else
	{
		abDrawFull(0, AB_TOP_Y);
		abDrawFull(1, AB_FULL2_Y);
	}

	displayThemeResetToDefault();
	abFooter();
	displayThemeResetToDefault();
}

// Between full redraws: the meter or the waiting bar, and the footer.
void uiAbLiveUpdate(uint32_t now)
{
	bool changed = false;
	bool still = abStillRx();

	if (uiUtilityGpsStateChanged())
	{
		uiAbDrawHeader();
		if (uiNotificationIsVisible() == false)
		{
			displayRenderRows(0, 2);
		}
	}

	if (ab.needDraw || (still != ab.drawnRx))
	{
		uiAbDrawHeader();
		uiAbDraw(0);
		displayRender();
		ab.footerTime = now;
		ab.liveTime = now;
		return;
	}

	if ((now - ab.liveTime) < 150)
	{
		return;
	}
	ab.liveTime = now;

	if (still || (ab.running && abStopped(ab.state)))
	{
		// The whole box being heard: the badge, the time and the waiting bar change
		int16_t y;
		int16_t h;

		if (ab.set.layout != 0)
		{
			uint8_t big = abBigSide();

			if (ab.cur == big)
			{
				y = ((big == 0) ? AB_TOP_Y : AB_BIG2_Y);
				h = AB_BIG_H;
				abDrawBig(ab.cur, y);
			}
			else
			{
				y = ((big == 0) ? AB_SMALL2_Y : AB_TOP_Y);
				h = AB_SMALL_H;
				abDrawSmall(ab.cur, y);
			}
		}
		else
		{
			y = ((ab.cur == 0) ? AB_TOP_Y : AB_FULL2_Y);
			h = AB_FULL_H;
			abDrawFull(ab.cur, y);
		}
		displayThemeResetToDefault();
		if (uiNotificationIsVisible() == false)
		{
			displayRenderRows((y / 8), ((y + h + 7) / 8));
		}
		changed = true;
	}

	if ((now - ab.footerTime) > 2000)
	{
		ab.footerTime = now;
		abFooter();
		displayThemeResetToDefault();
		if (uiNotificationIsVisible() == false)
		{
			displayRenderRows((NS_FOOT_Y / 8), (DISPLAY_SIZE_Y / 8));
		}
		changed = true;
	}

	if (changed && uiNotificationIsVisible())
	{
		displayRender(); // draws the pop-up over it again
	}
}

// ---------------------------------------------------------------------------
// Squelch, power, volume and messages: a box in the middle of the screen.
// "save" is the notification code's buffer, large enough for the 132x38 pixels.
// ---------------------------------------------------------------------------
bool uiAbPopupActive(void)
{
	return (uiAbScreenActive() && (trxTransmissionEnabled == false) && (menuSystemGetCurrentMenuNumber() == abRootMenu()));
}

AB_HI_CODE void uiAbDrawPopup(uiNotificationType_t type, const char *message, abPixel_t *save)
{
	char buf[SCREEN_LINE_BUFFER_SIZE];
	abPixel_t *screen = (abPixel_t *) displayGetPrimaryScreenBuffer();
	int percent = -1;
	const char *second = NULL; // a message's second line
	const int16_t y = ((DISPLAY_SIZE_Y - AB_POP_H) / 2); // the middle of the screen

	for (int r = 0; r < AB_POP_H; r++)
	{
		memcpy((save + (r * AB_POP_W)), (screen + ((y + r) * DISPLAY_SIZE_X) + AB_POP_X), (AB_POP_W * sizeof(abPixel_t)));
	}

#if defined(AB_PALETTE_SCREEN)
	displayKeepPixels(save, (AB_POP_H * AB_POP_W)); // their colours stay in the palette until they are put back
#endif
	abRound(AB_POP_X, y, AB_POP_W, AB_POP_H, AB_CYAN);
	abRound((AB_POP_X + 1), (y + 1), (AB_POP_W - 2), (AB_POP_H - 2), 0x0B1320U);

	switch (type)
	{
		case NOTIFICATION_TYPE_SQUELCH:
			{
				int sql = ((abChannel(ab.sel)->sql != 0) ? abChannel(ab.sel)->sql : nonVolatileSettings.squelchDefaults[currentRadioDevice->trxCurrentBand[TRX_RX_FREQ_BAND]]);

				percent = CLAMP((5 * (sql - 1)), 0, 100);
				snprintf(buf, sizeof(buf), "%s %.12s %d%%", abLetter(ab.sel), currentLanguage->squelch, percent);
			}
			break;

#if defined(HAS_SOFT_VOLUME)
		case NOTIFICATION_TYPE_VOLUME:
			percent = ((CLAMP((lastVolume + 32), 0, 62) * 100) / 62);
			snprintf(buf, sizeof(buf), "%.12s %d%%", currentLanguage->volume, percent);
			break;
#endif

		case NOTIFICATION_TYPE_POWER:
			{
				uint8_t power = trxGetPowerLevel();

				snprintf(buf, sizeof(buf), "%s %s%s", abLetter(ab.sel), getPowerLevel(power), getPowerLevelUnit(power));
			}
			break;

		default:
			second = strchr(message, '\n');
			snprintf(buf, sizeof(buf), "%.*s", (int) MIN(strcspn(message, "\n"), 20U), message);
			break;
	}
	if (second != NULL)
	{
		abTextCentre((y + 23), (second + 1), FONT_SIZE_1, AB_AMBER);
	}

	abTextCentre((y + (((percent >= 0) || (second != NULL)) ? 5 : 11)), buf, ((strlen(buf) > 15) ? FONT_SIZE_1 : FONT_SIZE_3), AB_WHITE);
	if (percent >= 0)
	{
		abFill((AB_POP_X + 16), (y + 26), 100, 5, AB_UNLIT);
		if (percent > 0)
		{
			abFill((AB_POP_X + 16), (y + 26), (int16_t) percent, 5, AB_CYAN);
		}
	}

	displayThemeResetToDefault();
	displayRenderWithoutNotification();

	for (int r = 0; r < AB_POP_H; r++)
	{
		memcpy((screen + ((y + r) * DISPLAY_SIZE_X) + AB_POP_X), (save + (r * AB_POP_W)), (AB_POP_W * sizeof(abPixel_t)));
	}
#if defined(AB_PALETTE_SCREEN)
	displayKeepPixels(NULL, 0);
#endif
}

// ---------------------------------------------------------------------------
// Options > A/B listening
// ---------------------------------------------------------------------------
enum
{
	AB_MENU_ENABLED = 0,
	AB_MENU_LAYOUT,
	AB_MENU_B_SIDE,
	AB_MENU_PTT,
	AB_MENU_HANG,
	NUM_AB_MENU_ITEMS
};

static uiAbSettings_t abEdit; // changed here, taken over by Green

static const char *abMenuLabel(int item)
{
	switch (item)
	{
		case AB_MENU_ENABLED:
			return "A/B";
		case AB_MENU_LAYOUT:
			return LANG7("Ekran", "Screen", "Vista", "\xDD\xEA\xF0\xE0\xED", "Bild", "Vue", "Tela", "Ekran", "Schermo");
		case AB_MENU_B_SIDE:
			return LANG7("B taraf\x93", "B side", "Lado B", "C\xF2\xEE\xF0\xEE\xED\xE0 B", "Seite B", "C\xF4t\xE9 B", "Lado B", "Strona B", "Lato B");
		case AB_MENU_PTT:
			return "PTT";
		default:
			return LANG7("Bekleme", "Wait", "Espera", "\xCE\xE6\xE8\xE4\xE0\xED\xE8\xE5", "Warten", "Attente", "Espera", "Czekaj", "Attesa");
	}
}

static void abMenuValue(int item, char *buf, size_t len)
{
	switch (item)
	{
		case AB_MENU_ENABLED:
			snprintf(buf, len, "%s", (abEdit.enabled ? currentLanguage->on : currentLanguage->off));
			break;
		case AB_MENU_LAYOUT:
			snprintf(buf, len, "%s", (abEdit.layout ?
					LANG7("B\xFCy\xFCk+k\xFC\xE7\xFCk", "Big+small", "Grande+peq.", "\xCA\xF0\xF3\xEF\xED+\xEC\xE5\xEB\xEA", "Gro\xDF+klein", "Grand+petit", "Grande+peq.", "Du\222y+ma\210y", "Grande+picc.") :
					LANG7("\x94ki e\x96it", "Two equal", "Dos iguales", "\xC4\xE2\xE0 \xF0\xE0\xE2\xED\xFB\xF5", "Zwei gleich", "Deux \xE9gaux", "Dois iguais", "Dwa r\363wne", "Due uguali")));
			break;
		case AB_MENU_B_SIDE:
			snprintf(buf, len, "%s", (abEdit.bIsVfo ? "VFO" : LANG7("Kanal", "Channel", "Canal", "\xCA\xE0\xED\xE0\xEB", "Kanal", "Canal", "Canal", "Kana\210", "Canale")));
			break;
		case AB_MENU_PTT:
			snprintf(buf, len, "%s", (abEdit.pttLastHeard ?
					LANG7("Son duyulan", "Last heard", "\xDAltimo o\xED""do", "\xCF\xEE\xF1\xEB\xE5\xE4.", "Zul. geh\xF6rt", "Dern. re\xE7u", "\xDAlt. ouvido", "Ost. s\210ysz.", "Ult. sentiti") :
					LANG7("Se\xE7ili", "Selected", "Elegido", "\xC2\xFB\xE1\xF0\xE0\xED\xED\xE0\xFF", "Gew\xE4hlte", "Choisi", "Selec.", "Wybrane", "Scelti")));
			break;
		default:
			snprintf(buf, len, "%u %s", (unsigned) AB_HANG_SECONDS[abEdit.hang], LANG7("sn", "s", "s", "\xF1", "s", "s", "s", "s", "s"));
			break;
	}
}

AB_HI_CODE static void abMenuDraw(bool isFirstRun)
{
	char value[SCREEN_LINE_BUFFER_SIZE];
	char buf[SCREEN_LINE_BUFFER_SIZE * 2];

	uiAbSettings_t before;

	uiAbGetSettings(&before);
	menuPageSetChanged(memcmp(&before, &abEdit, sizeof(before)) != 0);
	displayClearBuf();
	menuDisplayTitle(LANG7("A/B Dinleme", "A/B Listening", "Escucha A/B", "\xCF\xF0\xE8\xB8\xEC A/B", "A/B Empfang", "\xC9""coute A/B", "Escuta A/B", "Nas\210uch A/B", "Ascolto A/B"));

	for (int i = MENU_START_ITERATION_VALUE; i <= MENU_END_ITERATION_VALUE; i++)
	{
		int item = menuGetMenuOffset(NUM_AB_MENU_ITEMS, i);
		const char *label;

		if (item == MENU_OFFSET_BEFORE_FIRST_ENTRY)
		{
			continue;
		}
		else if (item == MENU_OFFSET_AFTER_LAST_ENTRY)
		{
			break;
		}

		label = abMenuLabel(item);
		abMenuValue(item, value, sizeof(value));
		snprintf(buf, sizeof(buf), "%s:%s", label, value);

		if (i == 0)
		{
			if (isFirstRun == false)
			{
				voicePromptsInit();
			}
			voicePromptsAppendString(label);
			voicePromptsAppendPrompt(PROMPT_SILENCE);
			voicePromptsAppendString(value);
			promptsPlayNotAfterTx();
		}

		menuDisplayEntry(i, item, buf, (strlen(label) + 1), THEME_ITEM_FG_MENU_ITEM, THEME_ITEM_FG_OPTIONS_VALUE, THEME_ITEM_BG);
	}

	displayRender();
}

static void abMenuChange(int direction)
{
	uint8_t on = ((direction > 0) ? 1 : 0);

	switch (menuDataGlobal.currentItemIndex)
	{
		case AB_MENU_ENABLED:
			abEdit.enabled = on;
			break;
		case AB_MENU_LAYOUT:
			abEdit.layout = on;
			break;
		case AB_MENU_B_SIDE:
			abEdit.bIsVfo = on;
			break;
		case AB_MENU_PTT:
			abEdit.pttLastHeard = on;
			break;
		default:
			abEdit.hang = (uint8_t) CLAMP((abEdit.hang + direction), 0, 2);
			break;
	}
}

menuStatus_t menuAbOptions(uiEvent_t *ev, bool isFirstRun)
{
	menuStatus_t status = MENU_STATUS_SUCCESS;

	if (isFirstRun)
	{
		uiAbGetSettings(&abEdit);
		menuDataGlobal.numItems = NUM_AB_MENU_ITEMS;
		menuDataGlobal.menuOptionsSetQuickkey = 0;
		menuDataGlobal.menuOptionsTimeout = 0;
		voicePromptsInit();
		abMenuDraw(true);
		return (MENU_STATUS_LIST_TYPE | MENU_STATUS_SUCCESS);
	}

	if (ev->hasEvent == false)
	{
		return status;
	}

	if ((ev->events & BUTTON_EVENT) && repeatVoicePromptOnSK1(ev))
	{
		return status;
	}

	if ((ev->events & FUNCTION_EVENT) && (ev->function == FUNC_REDRAW))
	{
		abMenuDraw(false);
		return status;
	}

	if ((ev->events & KEY_EVENT) == 0)
	{
		return status;
	}

	if (KEYCHECK_PRESS(ev->keys, KEY_DOWN))
	{
		menuSystemMenuIncrement(&menuDataGlobal.currentItemIndex, NUM_AB_MENU_ITEMS);
		status |= MENU_STATUS_LIST_TYPE;
	}
	else if (KEYCHECK_PRESS(ev->keys, KEY_UP))
	{
		menuSystemMenuDecrement(&menuDataGlobal.currentItemIndex, NUM_AB_MENU_ITEMS);
		status |= MENU_STATUS_LIST_TYPE;
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN))
	{
		uiAbSettings_t before;

		uiAbGetSettings(&before);
		if (memcmp(&before, &abEdit, sizeof(before)) != 0)
		{
			uiAbSetSettings(&abEdit);
			uiAbSave();
		}
		menuSystemPopAllAndDisplayRootMenu();
		return status;
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
	{
		menuSystemPopPreviousMenu();
		return status;
	}
	else if (KEYCHECK_PRESS(ev->keys, KEY_RIGHT) || KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_INCREMENT))
	{
		abMenuChange(1);
	}
	else if (KEYCHECK_PRESS(ev->keys, KEY_LEFT) || KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_DECREMENT))
	{
		abMenuChange(-1);
	}
	else
	{
		return status;
	}

	abMenuDraw(false);
	return status;
}
