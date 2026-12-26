/*
 * Copyright (C) 2026 TA8BMO
 * License: LICENSE-TA8BMO.txt (SPDX-License-Identifier: LicenseRef-TA8BMO-1.0). Every firmware with this code, or a part of it,
 * shows "Based on TA8BMO All Mode - github.com/TA8BMO/OpenGD77-TA8BMO" on its Credits screen
 *
 * The "ALL" mode (allMode.h): which receiver the radio is on.
 */
#include <string.h>
#include "functions/allMode.h"
#include "functions/aprs.h"
#include "functions/codeplug.h"
#include "functions/p25RxTest.h"
#include "functions/settings.h"
#include "functions/ticks.h"
#include "functions/trx.h"
#include "functions/voiceRecorder.h"
#include "hardware/HR-C6000.h"
#include "user_interface/menuSystem.h"
#include "user_interface/uiAbMode.h"
#include "user_interface/uiGlobals.h"
#include "user_interface/uiUtilities.h"

#define ALL_HANG_MS          3000U   // how long the mode stays after the last thing heard: the answer comes back in it
#define ALL_LOOK_MS          40U     // between two looks at the carrier
#define ALL_LOOKS            2U      // this many in a row count
#define ALL_QUIET_MS         64U     // a carrier with nothing on it for this long is FM, or a digital repeater's before its data:
#define ALL_SOUND_MS         260U    // ... what comes on it then decides. A digital mode begins with its pattern, FM has none in this time
#define ALL_FM_MS            1000U   // without a quiet moment it is FM after this long without a pattern: D-STAR's comes every 420 ms
#define ALL_SETTLE_MS        100U    // the samples are behind the carrier
#define ALL_PROVE_MS         900U    // a mode just found has to be heard within this, or it was none
#define ALL_PROVE_DMR_MS     3000U   // the HR-C6000 can take over two seconds to join a DMR call in progress
#define ALL_OTHER_MS         600U    // a carrier that is not the mode's any more for this long: another mode's
#define ALL_RETRY_MS         500U
#define ALL_BURST_MS         1200U   // FM: carriers shorter than this ...
#define ALL_BURSTS           2U      // ... so many in a row are no talk, but another mode's data: it kept the radio on FM for good

enum { ALL_OFF = 0, ALL_SEARCH, ALL_DIGITAL, ALL_DMR, ALL_FM };
enum { ALL_TX_FM = 0, ALL_TX_DMR = 6 }; // between them digModeKind_t's

static struct
{
	uint8_t state;
	uint8_t tx;          // the mode heard last: PTT's
	uint8_t looks;       // looks in a row that found a carrier (saturates)
	bool proven;         // the mode was heard since it was started
	int channel;         // the channel all.tx was heard on: another one starts with none
	uint32_t freq;
	uint32_t lookTime;
	uint32_t carrier;    // since when there is a carrier without a mode
	uint32_t since;      // the state began
	uint32_t heard;      // the mode was heard last
	uint32_t tried;      // the search could not start (another user of its memory)
	uint32_t opened;     // FM: the carrier came, 0: there is none
	uint8_t bursts;      // FM: short carriers in a row
	bool quiet;          // the search: the carrier was quiet once
	uint16_t sounds;     // ... digModeHuntSounds() when it came
	uint16_t afterQuiet; // ... and when it was quiet
	uint32_t sounded;    // ... there is something on it since, 0: nothing yet
	bool doubt;          // data was taken for FM on this frequency: FM has to last ALL_FM_MS here, until a talk was heard
} all;

const char *allModeTxName(void)
{
	static const char *const NAMES[] = { "FM", "P25", "YSF", "NXDN", "M17", "D-STAR", "DMR" };

	return NAMES[all.tx];
}

uint8_t allModeTxKind(void)
{
	return (((all.tx != ALL_TX_FM) && (all.tx != ALL_TX_DMR)) ? all.tx : 0U);
}

// Between two modes the radio is on the DMR receiver for a moment, and it is tried when the search takes something for DMR:
// that alone is no DMR. The screens said so after every burst of another mode
bool allModeIsLooking(void)
{
	return ((currentChannelData != NULL) && digModeIsAll(currentChannelData) && (trxGetMode() == RADIO_MODE_DIGITAL) && (p25ModeIsOn() == false) &&
			((all.state == ALL_SEARCH) || ((all.state == ALL_DMR) && (all.proven == false))));
}

static void allState(uint8_t state)
{
	uint32_t now = ticksGetMillis();

	all.state = state;
	all.since = now;
	all.heard = now;
	all.carrier = now;
	all.looks = 0;
	all.proven = false;
	uiDataGlobal.displayQSOState = QSO_DISPLAY_DEFAULT_SCREEN;
}

static void allDmrReceiver(void)
{
	p25ModeStop(); // the search too
	if (trxGetMode() != RADIO_MODE_DIGITAL)
	{
		trxSetModeAndBandwidth(RADIO_MODE_DIGITAL, false);
	}
}

static void allHunt(uint32_t now)
{
	all.tried = now;
	allDmrReceiver();
	if (digModeHuntStart())
	{
		all.carrier = now;
		uiDataGlobal.displayQSOState = QSO_DISPLAY_DEFAULT_SCREEN;
	}
}

// The search has a carrier, and no mode in it. One with nothing on it yet is waited with: there is nothing to hear, and a P25
// repeater that keys up a moment before its data was taken for FM and heard as beeps (24 December 2026)
static bool allSoundsLikeFm(uint32_t now)
{
	uint16_t sounds = digModeHuntSounds();
	uint32_t on;

	if ((now - all.carrier) < ALL_SETTLE_MS)
	{
		all.sounds = sounds; // the last of the noise before it
		all.sounded = 0;
		all.quiet = false;
		return false;
	}
	on = (((uint32_t) (uint16_t) (sounds - all.sounds)) * 16U);
	if (all.doubt)
	{
		return (on >= ALL_FM_MS);
	}
	if ((all.sounded == 0U) && (on >= ALL_QUIET_MS))
	{
		all.sounded = ((now != 0U) ? now : 1U);
	}
	if ((all.quiet == false) && (digModeHuntQuietMs() >= ALL_QUIET_MS))
	{
		all.quiet = true;
		all.afterQuiet = sounds;
	}
	return ((all.quiet && ((((uint32_t) (uint16_t) (sounds - all.afterQuiet)) * 16U) >= ALL_SOUND_MS)) ||
			((all.sounded != 0U) && ((now - all.sounded) >= (ALL_FM_MS - ALL_SETTLE_MS - ALL_QUIET_MS))));
}

static void allGoSearch(void)
{
	allDmrReceiver();
	allState(ALL_SEARCH);
	allHunt(all.since); // at once: a call that begins now is not missed
}

static void allGoDmr(void)
{
	allDmrReceiver();
	HRC6000DmrSeenReset();
	allState(ALL_DMR); // the PTT's mode only when it was heard
}

static void allGoFm(void)
{
	p25ModeStop();
	trxSetModeAndBandwidth(RADIO_MODE_ANALOG, (codeplugChannelGetFlag(currentChannelData, CHANNEL_FLAG_BW_25K) != 0));
	trxSetRxCSS(RADIO_DEVICE_PRIMARY, CODEPLUG_CSS_TONE_NONE); // everything is to be heard
	trxSetTxCSS(currentChannelData->txTone);
	all.tx = ALL_TX_FM;
	all.opened = 0;
	all.bursts = 0;
	allState(ALL_FM);
}

// A carrier, looked for at most every ALL_LOOK_MS
static bool allCarrier(uint32_t now)
{
	if ((now - all.lookTime) >= ALL_LOOK_MS)
	{
		bool busy = ((all.state == ALL_FM) ? trxCarrierDetected(RADIO_DEVICE_PRIMARY) : trxFrequencyIsBusy());

		all.lookTime = now;
		all.looks = (busy ? ((all.looks < 255U) ? (all.looks + 1U) : all.looks) : 0U);
	}
	return (all.looks >= ALL_LOOKS);
}

// The mode's own signal is here now, or not: is it time to look for another one?
static bool allIsOver(uint32_t now, bool heard, bool carrier)
{
	if (heard)
	{
		all.proven = true;
		all.heard = now;
	}
	if (heard || (carrier == false))
	{
		all.carrier = now;
	}
	return ((all.proven ? (now - all.heard) : 0U) >= ALL_HANG_MS) || ((all.proven == false) && ((now - all.since) >= ((all.state == ALL_DMR) ? ALL_PROVE_DMR_MS : ALL_PROVE_MS))) ||
			(all.proven && ((now - all.carrier) >= ALL_OTHER_MS));
}

// Somebody else has the receiver (A/B, a scan, the monitor, a tool): it is an ordinary DMR channel for them
static void allLeave(void)
{
	if ((all.state == ALL_SEARCH) || ((all.state == ALL_DIGITAL) && (monitorModeData.isEnabled == false)))
	{
		p25ModeStop();
	}
	else if ((all.state == ALL_FM) && (monitorModeData.isEnabled == false) && (uiAbIsRunning() == false) && (trxGetMode() == RADIO_MODE_ANALOG) &&
			(currentChannelData->chMode == RADIO_MODE_DIGITAL))
	{
		trxSetModeAndBandwidth(RADIO_MODE_DIGITAL, false);
	}
	all.state = ALL_OFF;
}

void allModeTick(void)
{
	uint32_t now = ticksGetMillis();
	int menu = menuSystemGetCurrentMenuNumber();
	bool carrier;

	if ((currentChannelData == NULL) || (digModeIsAll(currentChannelData) == false))
	{
		if (all.state != ALL_OFF)
		{
			// The channel was changed, and its loader has set the receiver up. The search is not its concern
			if (digModeHuntIsOn())
			{
				p25ModeStop();
			}
			all.state = ALL_OFF;
		}
		return;
	}
	if (trxTransmissionEnabled || trxIsTransmitting)
	{
		all.heard = all.carrier = now;
		return;
	}
	if (uiDataGlobal.Scan.active || uiDataGlobal.Scan.toneActive || uiAbIsRunning() || monitorModeData.isEnabled || uiDataGlobal.DTMFContactList.isKeying ||
			(settingsUsbMode == USB_MODE_HOTSPOT) || aprsToolIsAway() || voiceRecorderIsPlaying() || (menu == UI_DMR_FINDER))
	{
		if (all.state != ALL_OFF)
		{
			allLeave();
		}
		return;
	}
	if ((menu != UI_VFO_MODE) && (menu != UI_CHANNEL_MODE) && (menu != UI_LOCK_SCREEN) && (menu != MENU_LAST_HEARD) && (menu != MENU_MAIN_MENU))
	{
		return; // as it is until the way back: the page may be a tool's
	}
	if (all.channel != uiDataGlobal.currentSelectedChannelNumber)
	{
		// What was heard on the channel before says nothing about this one: FM went out as M17 there. Nothing heard yet is
		// FM, as at power-on; a step of the VFO keeps it
		if ((menuSystemGetRootMenuNumber() == UI_CHANNEL_MODE) && (all.channel != 0))
		{
			all.tx = ALL_TX_FM;
		}
		all.channel = uiDataGlobal.currentSelectedChannelNumber;
	}
	if ((all.state == ALL_OFF) || (all.freq != currentChannelData->rxFreq))
	{
		all.freq = currentChannelData->rxFreq;
		all.doubt = false;
		allGoSearch();
	}

	switch (all.state)
	{
		case ALL_SEARCH:
			if (p25ModeIsOn())
			{
				all.tx = (uint8_t) digModeKind(); // found, and already started
				lastHeardClearLastID();
				allState(ALL_DIGITAL);
				break;
			}
			if (digModeHuntIsOn() == false)
			{
				if ((now - all.tried) >= ALL_RETRY_MS)
				{
					allHunt(now);
				}
				break;
			}
			if (digModeHuntFound() != 0U)
			{
				allGoDmr();
				break;
			}
			if (allCarrier(now) == false)
			{
				all.carrier = now;
			}
			else if (allSoundsLikeFm(now))
			{
				allGoFm();
			}
			break;

		case ALL_DIGITAL:
			if (p25ModeIsOn() == false)
			{
				allGoSearch(); // ended by somebody else
				break;
			}
			carrier = allCarrier(now);
			if (allIsOver(now, (digModeHasSync() || p25ModeInCall()), carrier))
			{
				allGoSearch();
			}
			break;

		case ALL_DMR:
			if (trxGetMode() != RADIO_MODE_DIGITAL)
			{
				allGoSearch();
				break;
			}
			{
				bool heard = (HRC6000DmrSeen() || (slotState != DMR_STATE_IDLE));

				if (heard && (all.proven == false))
				{
					all.tx = ALL_TX_DMR;
					headerRowIsDirty = true;
					if (uiDataGlobal.displayQSOState == QSO_DISPLAY_IDLE)
					{
						uiDataGlobal.displayQSOState = QSO_DISPLAY_DEFAULT_SCREEN; // DMR now, not ALL
					}
				}
				carrier = allCarrier(now);
				if (allIsOver(now, heard, carrier))
				{
					allGoSearch();
				}
			}
			break;

		case ALL_FM:
			if (allCarrier(now))
			{
				all.heard = now;
				all.opened = ((all.opened == 0U) ? ((now != 0U) ? now : 1U) : all.opened);
				all.doubt = (all.doubt && ((now - all.opened) < (2U * ALL_BURST_MS)));
			}
			else if (all.opened != 0U)
			{
				all.bursts = (((now - all.opened) < ALL_BURST_MS) ? (all.bursts + 1U) : 0U);
				all.opened = 0;
			}
			if (((now - all.heard) >= ALL_HANG_MS) || (all.bursts >= ALL_BURSTS))
			{
				all.doubt = (all.doubt || (all.bursts >= ALL_BURSTS));
				allGoSearch();
			}
			else if (trxGetMode() != RADIO_MODE_ANALOG)
			{
				uint32_t heard = all.heard; // the channel was loaded again, after a transmission for one
				uint8_t bursts = all.bursts;

				allGoFm();
				all.heard = heard;
				all.bursts = bursts;
			}
			break;

		default:
			break;
	}
}

void allModePtt(void)
{
	if (((all.state != ALL_SEARCH) && ((all.state != ALL_DMR) || all.proven)) || (currentChannelData == NULL) || (digModeIsAll(currentChannelData) == false))
	{
		return;
	}
	if (all.tx == ALL_TX_FM)
	{
		allGoFm();
	}
	else if (all.tx == ALL_TX_DMR)
	{
		allGoDmr();
	}
	else
	{
		if (p25ModeIsOn() == false)
		{
			p25ModeStop();
			digModeRestart((digModeKind_t) all.tx, 0);
		}
		allState(p25ModeIsOn() ? ALL_DIGITAL : ALL_DMR);
	}
	all.proven = true; // the answer gets its time
}

void allModeSent(void)
{
	all.heard = all.carrier = ticksGetMillis();
}
