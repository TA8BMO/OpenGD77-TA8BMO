/*
 * Copyright (C) 2019-2024 Roger Clark, VK3KYY / G4KYF
 *                         Colin Durbridge, G4EML
 *                         Daniel Caujolle-Bert, F1RMB
 * Modifications Copyright (C) 2026 TA8BMO (see LICENSE-TA8BMO.txt)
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
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 * HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
 * ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE
 * USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 */

#include "user_interface/uiAbMode.h"
#include "user_interface/uiGlobals.h"
#include "functions/trx.h"
#include "user_interface/menuSystem.h"
#include "user_interface/uiUtilities.h"
#include "user_interface/uiLocalisation.h"
#include "functions/toneFinder.h"
#include "functions/p25RxTest.h"
#include "functions/digModes.h"
#include "functions/dmrAes.h"
#include "user_interface/uiModern.h"

// Mode (TA8BMO): all the modes SK2+* steps through, not only FM and DMR.
// Channel memory and Web CPS share the same mode tag. VFO uses the running mode.
enum { DETAILS_MODE_FM = 0, DETAILS_MODE_DMR, DETAILS_MODE_P25, DETAILS_MODE_C4FM, DETAILS_MODE_NXDN, DETAILS_MODE_M17, DETAILS_MODE_DSTAR, DETAILS_MODE_ALL, DETAILS_MODE_NUM };
#define DETAILS_IS_DMR ((detailsMode == DETAILS_MODE_DMR) || (detailsMode == DETAILS_MODE_ALL)) // ALL keeps DMR's settings
static const char * const DETAILS_MODE_NAMES[DETAILS_MODE_NUM] __attribute__((section(".hiconst.cdm"))) = { "FM", "DMR", "P25", "YSF", "NXDN", "M17", "D-STAR", "ALL" };
static int detailsMode = DETAILS_MODE_FM;
static uint8_t detailsAesAtEntry = 0;
static uint8_t detailsAes = 0; // the DMR key's place (dmrAes.c), on its own: the mode can be changed before or after it
static int detailsModePending = -1;
static int detailsModeAtEntry;
static struct_codeplugChannel_t tmpChannel; // defined further down

UM_CODE __attribute__((noinline)) static int detailsModeRunning(void)
{
	if (digModeIsAll(currentChannelData))
	{
		return DETAILS_MODE_ALL;
	}
	if (p25ModeIsOn() == false)
	{
		return ((currentChannelData->chMode == RADIO_MODE_ANALOG) ? DETAILS_MODE_FM : DETAILS_MODE_DMR);
	}
	if (c4fmModeIsOn())
	{
		return DETAILS_MODE_C4FM;
	}
	if (nxdnModeIsOn())
	{
		return DETAILS_MODE_NXDN;
	}
	if (m17ModeIsOn())
	{
		return DETAILS_MODE_M17;
	}
	if (dstarModeIsOn())
	{
		return DETAILS_MODE_DSTAR;
	}
	return DETAILS_MODE_P25;
}

UM_CODE __attribute__((noinline)) static void detailsModeStep(int inc)
{
	int m = detailsMode + inc;

	if ((m < 0) || (m >= DETAILS_MODE_NUM))
	{
		return;
	}
	if ((detailsMode == DETAILS_MODE_FM) && (m != DETAILS_MODE_FM))
	{
		codeplugChannelSetFlag(&tmpChannel, CHANNEL_FLAG_BW_25K, 0);// clear 25kHz bit, as for DMR
	}
	detailsMode = m;
	tmpChannel.chMode = ((m == DETAILS_MODE_FM) ? RADIO_MODE_ANALOG : RADIO_MODE_DIGITAL);
}

// The VFO in use: on the VFO screen, or as side B of the channel screen.
UM_CODE __attribute__((noinline)) static bool detailsOnVfo(void)
{
	return (uiDataGlobal.currentSelectedChannelNumber == CH_DETAILS_VFO_CHANNEL);
}

UM_CODE __attribute__((noinline)) static void detailsVfoKeepMode(int m)
{
	uint8_t mode = ((m >= DETAILS_MODE_P25) ? (uint8_t) m : 0);

	if ((digModeIsAll(currentChannelData) ? DETAILS_MODE_ALL : digModeVfoMode(currentChannelData)) != mode)
	{
		digModeVfoSetMode(currentChannelData, mode);
		settingsSetVFODirty();
		uiAbVfoStore();
	}
}

// The VFO's ALL mark, with SK2+*: on, or off again
UM_CODE __attribute__((noinline)) void menuChannelDetailsVfoSetAll(bool on)
{
	p25ModeStop();
	detailsVfoKeepMode(on ? DETAILS_MODE_ALL : DETAILS_MODE_DMR);
}

UM_CODE __attribute__((noinline)) void menuChannelDetailsRememberMode(void)
{
	if (detailsOnVfo())
	{
		detailsVfoKeepMode(detailsModeRunning());
	}
}

// The channel or VFO screen has loaded its channel: the digital mode that goes with it. A channel's own was started by
// the channel loader; a VFO has the one it was left in, and not what the other VFO or the channel before it was using.
UM_CODE __attribute__((noinline)) void menuChannelDetailsApplyMode(void)
{
	int m = detailsModePending; // chosen in Channel Details just now, else -1
	int want = 0;
	bool on = false;

	detailsModePending = -1;
	if (codeplugChannelDigitalMode(currentChannelData) != 0)
	{
		return; // The channel loader has already started the saved mode.
	}
	if (detailsOnVfo())
	{
		if (m >= 0)
		{
			detailsVfoKeepMode(m);
		}
		else if ((digModesBootMode() != 0) && (currentChannelData->chMode == RADIO_MODE_DIGITAL))
		{
			detailsVfoKeepMode(digModesBootMode()); // up to the first v2.0.1 there was one mode for both VFOs
		}
		digModesSetBootMode(0);
		want = digModeVfoMode(currentChannelData);
	}
	if (p25ModeIsOn())
	{
		if (detailsModeRunning() == want)
		{
			return;
		}
		if (trxGetMode() == RADIO_MODE_DIGITAL) // on FM it ends by itself
		{
			p25ModeStop();
		}
	}
	if ((want < DETAILS_MODE_P25) || (trxGetMode() != RADIO_MODE_DIGITAL))
	{
		return;
	}
	switch (want)
	{
		case DETAILS_MODE_P25:   on = p25ModeStart();   break;
		case DETAILS_MODE_C4FM:  on = c4fmModeStart();  break;
		case DETAILS_MODE_NXDN:  on = nxdnModeStart();  break;
		case DETAILS_MODE_M17:   on = m17ModeStart();   break;
		default:                 on = dstarModeStart(); break;
	}
	if (on)
	{
		lastHeardClearLastID();
	}
	else if (m >= 0)
	{
		soundSetMelody(MELODY_ERROR_BEEP); // stays on DMR
	}
}

// Called while nothing happens: the monitor, the spectrum, a DTMF call or a busy decoder can leave the VFO on DMR. The
// channel screen does the same for a channel with a mode of its own.
UM_CODE __attribute__((noinline)) bool menuChannelDetailsRestoreVfoMode(void)
{
	static uint32_t lastTry = 0;

	if ((detailsOnVfo() == false) || p25ModeIsOn() || uiAbIsRunning() || uiDataGlobal.Scan.active || uiDataGlobal.Scan.toneActive || monitorModeData.isEnabled ||
			uiDataGlobal.DTMFContactList.isKeying || trxTransmissionEnabled || trxIsTransmitting || (settingsUsbMode == USB_MODE_HOTSPOT) ||
			(trxGetMode() != RADIO_MODE_DIGITAL) || (digModeVfoMode(currentChannelData) == 0) || ((ticksGetMillis() - lastTry) < 750U))
	{
		return false;
	}
	lastTry = ticksGetMillis();
	menuChannelDetailsApplyMode();
	return p25ModeIsOn();
}

static void detailsTargetText(const char **left, char *buf, size_t len);
static void updateScreen(bool isFirstRun, bool allowedToSpeakUpdate);
static void updateCursor(bool moved);
static void handleEvent(uiEvent_t *ev);
static void cssDecrementFromEvent(uiEvent_t *ev, uint16_t *tone, uint8_t *index, CodeplugCSSTypes_t *type);
static void cssIncrementFromEvent(uiEvent_t *ev, uint16_t *tone, uint8_t *index, CodeplugCSSTypes_t *type);
static bool saveChanges(uiEvent_t *ev);
static void resetChannelData(void);
static void applyShiftOffset(bool increase);
static void exitCallback(void *data);
static void toneProbeRight(void);
static int toneProbeShown = -1; // the input tone test's progress last drawn


static uint8_t RxCSSIndex = 0;
static uint8_t TxCSSIndex = 0;
static CodeplugCSSTypes_t RxCSSType = CSS_TYPE_NONE;
static CodeplugCSSTypes_t TxCSSType = CSS_TYPE_NONE;
static const char CHANNEL_UNSET[5] = { 0xFF, 0xDE, 0xAD, 0xBE, 0xEF };
static struct_codeplugChannel_t tmpChannel =  // update a temporary copy of the channel and only write back if green menu is pressed
{
		.name = { 0xFF, 0xDE, 0xAD, 0xBE, 0xEF }
};
static char channelName[SCREEN_LINE_BUFFER_SIZE];
static int namePos;
static bool nameInError = false;
static uint8_t shiftOffsets[] = { 0, 6, 10, 15, 16, 20, 46, 50, 70, 76, 90, 94 };
static int8_t shiftOffsetMax = (sizeof(shiftOffsets) - 1);
static int8_t shiftOffsetIndex = 0; // Beware, could be negative;

static menuStatus_t menuChannelDetailsExitCode = MENU_STATUS_SUCCESS;

// 5-Tone ANI on-radio editing state (ASELSAN-style direct 5-digit keypad entry).
// Digits are edited in this buffer and only written to tmpChannel when complete, so
// leading zeros are preserved and a cancel keeps the previous value.
static bool    fiveToneEditActive = false;
static uint8_t fiveToneEditDigits[5] = { 0, 0, 0, 0, 0 };
static uint8_t fiveToneEditCursor = 0;

enum
{
	CH_DETAILS_NAME = 0,
	CH_DETAILS_RXFREQ,
	CH_DETAILS_TXFREQ,
	CH_DETAILS_MODE,
	CH_DETAILS_DMRID,
	CH_DETAILS_DMR_CC,
	CH_DETAILS_DMR_TS,
	CH_DETAILS_RXGROUP,
	CH_DETAILS_CONTACT,
	CH_DETAILS_RXCSS,
	CH_DETAILS_TXCSS,
	CH_DETAILS_FIVE_TONE,
	CH_DETAILS_FIVE_TONE_REPLY,
	CH_DETAILS_BANDWIDTH,
	CH_DETAILS_FREQ_STEP,
	CH_DETAILS_TOT,
	CH_DETAILS_RXONLY,
	CH_DETAILS_ZONE_SKIP,
	CH_DETAILS_ALL_SKIP,
	CH_DETAILS_VOX,
	CH_DETAILS_POWER,
	CH_DETAILS_SQUELCH,
	CH_DETAILS_NO_BEEP,
	CH_DETAILS_NO_ECO,
	CH_DETAILS_TA_TX_TS1,
	CH_DETAILS_TA_TX_TS2,
	CH_DETAILS_APRS_CONFIG,
	CH_DETAILS_DMR_FORCE_DMO,
	CH_DETAILS_TONE_PROBE, // after the others, so their QuickKey numbers are unchanged
	CH_DETAILS_DELETE, // last, so the QuickKey numbers of the items above are unchanged
	CH_DETAILS_AES, // shown only when the radio has a key, or the channel asks for one
	NUM_CH_DETAILS_ITEMS
};

UM_CODE __attribute__((noinline)) static int detailsCount(void)
{
	return ((dmrAesHasKeys() || (detailsAes != 0u) || (detailsAesAtEntry != 0u)) ? NUM_CH_DETAILS_ITEMS : CH_DETAILS_AES);
}

// The channel's key: none, or the next one there is
UM_CODE __attribute__((noinline)) static void detailsAesStep(int inc)
{
	int slot = detailsAes;

	if (DETAILS_IS_DMR == false)
	{
		return;
	}
	do
	{
		slot += inc;
	} while ((slot > 0) && (slot <= (int) DMRAES_SLOTS) && (dmrAesSlots()[slot - 1].id == 0u));
	if ((slot >= 0) && (slot <= (int) DMRAES_SLOTS))
	{
		detailsAes = (uint8_t) slot;
	}
}
// The last item in the list is used so that we automatically get a total number of items in the list

// The TG row (CH_DETAILS_CONTACT): what the channel transmits to when it is chosen. In DMR a contact, whose number can
// be typed; on a channel with a mode of its own that mode's target, as Web CPS has it.
static char targetDigits[9];           // being typed; empty: not typing

static bool detailsTargetIsOwn(void)
{
	return ((detailsMode >= DETAILS_MODE_P25) && (codeplugChannelDigitalMode(&tmpChannel) == detailsMode));
}

static uint32_t detailsTargetMax(void)
{
	switch (detailsMode)
	{
		case DETAILS_MODE_DMR:
		case DETAILS_MODE_ALL:   return MAX_TG_OR_PC_VALUE;
		case DETAILS_MODE_C4FM:  return DIGM_DGID_MAX;
		case DETAILS_MODE_DSTAR: return DIGM_DST_NUM_MAX;
		default:                 return DIGM_TG_MAX;
	}
}

static bool detailsTargetCanType(void)
{
	return (DETAILS_IS_DMR || (detailsTargetIsOwn() && (detailsMode != DETAILS_MODE_M17)));
}

static void detailsTargetStep(int inc)
{
	if (detailsMode == DETAILS_MODE_M17)
	{
		tmpChannel.encrypt = (uint8_t) ((tmpChannel.encrypt + m17DstCount() + inc) % m17DstCount());
	}
	else if ((inc > 0) ? (tmpChannel.VFOoffsetFreq < detailsTargetMax()) : (tmpChannel.VFOoffsetFreq > 0))
	{
		tmpChannel.VFOoffsetFreq += inc;
	}
}

// The digits typed become the target. False: not a number for this mode, or no room for a new contact
static bool detailsTargetTake(void)
{
	uint32_t v = strtoul(targetDigits, NULL, 10);

	targetDigits[0] = 0;
	if (v > detailsTargetMax())
	{
		return false;
	}
	if (DETAILS_IS_DMR == false)
	{
		tmpChannel.VFOoffsetFreq = (uint16_t) v;
		return true;
	}
	int contact = ((v == 0U) ? 0 : uiChannelModeContactForTalkgroup(v, tmpChannel.contact));

	if ((v != 0U) && (contact < 1))
	{
		return false;
	}
	tmpChannel.contact = (uint16_t) contact;
	return true;
}

// Typing on the TG row. True: the event was for it
static bool detailsTargetEvent(uiEvent_t *ev)
{
	size_t n = strlen(targetDigits);
	int key;

	if ((menuDataGlobal.currentItemIndex != CH_DETAILS_CONTACT) || (detailsTargetCanType() == false) || ((ev->events & KEY_EVENT) == 0) ||
			(menuDataGlobal.menuOptionsSetQuickkey != 0) || (menuDataGlobal.menuOptionsTimeout > 0) || BUTTONCHECK_DOWN(ev, BUTTON_SK2))
	{
		return false;
	}
	key = menuGetKeypadKeyValue(ev, true);
	if ((key >= 0) && (key <= 9))
	{
		if (n < (sizeof(targetDigits) - 1U))
		{
			targetDigits[n] = (char) ('0' + key);
			targetDigits[n + 1U] = 0;
		}
	}
	else if (n == 0U)
	{
		return false;
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN))
	{
		if (detailsTargetTake() == false)
		{
			menuChannelDetailsExitCode |= MENU_STATUS_ERROR;
		}
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_LEFT)
#if defined(PLATFORM_RT84_DM1701) || defined(PLATFORM_MD2017)
			|| KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_DECREMENT)
#endif
	)
	{
		targetDigits[n - 1U] = 0;
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
	{
		targetDigits[0] = 0;
	}
	else
	{
		return true; // nothing else until Green or Red
	}
	updateScreen(false, true);
	return true;
}

menuStatus_t menuChannelDetails(uiEvent_t *ev, bool isFirstRun)
{
	if (isFirstRun)
	{
		menuDataGlobal.menuOptionsSetQuickkey = 0;
		menuDataGlobal.menuOptionsTimeout = 0;
		menuDataGlobal.numItems = NUM_CH_DETAILS_ITEMS; // detailsCount(), when the channel is there
		uiDataGlobal.FreqEnter.index = 0;
		nameInError = false;
		shiftOffsetIndex = 0;
		fiveToneEditActive = false;
		targetDigits[0] = 0;

		if (memcmp(tmpChannel.name, CHANNEL_UNSET, 5) == 0) // Check if the channel was already loaded (TX Screen was triggered within this menu)
		{
			memcpy(&tmpChannel, currentChannelData, CHANNEL_DATA_STRUCT_SIZE);
			uint8_t savedMode = codeplugChannelDigitalMode(currentChannelData);
			detailsMode = (savedMode != 0) ? savedMode : detailsModeRunning();
			detailsModeAtEntry = detailsMode;
			detailsAes = detailsAesAtEntry = dmrAesStoredSlot(currentChannelData, uiDataGlobal.currentSelectedChannelNumber);
		}

		freqEnterReset();

		RxCSSType = codeplugGetCSSType(tmpChannel.rxTone);
		RxCSSIndex = cssGetToneIndex(tmpChannel.rxTone, RxCSSType);

		TxCSSType = codeplugGetCSSType(tmpChannel.txTone);
		TxCSSIndex = cssGetToneIndex(tmpChannel.txTone, TxCSSType);

		codeplugUtilConvertBufToString(tmpChannel.name, channelName, 16);
		namePos = strlen(channelName);

		if ((uiDataGlobal.currentSelectedChannelNumber == CH_DETAILS_VFO_CHANNEL) && (namePos == 0)) // In VFO, and VFO has no name in the codeplug
		{
			snprintf(channelName, SCREEN_LINE_BUFFER_SIZE, "VFO %s", (nonVolatileSettings.currentVFONumber == 0 ? "A" : "B"));
			namePos = 5;
		}

		voicePromptsInit();
		voicePromptsAppendPrompt(PROMPT_SILENCE);
		voicePromptsAppendLanguageString(currentLanguage->channel_details);
		voicePromptsAppendLanguageString(currentLanguage->menu);
		voicePromptsAppendPrompt(PROMPT_SILENCE);

		menuSystemRegisterExitCallback(exitCallback, NULL);

		updateScreen(true, true);
		updateCursor(true);

		return (MENU_STATUS_LIST_TYPE | MENU_STATUS_SUCCESS);
	}
	else
	{
		menuChannelDetailsExitCode = MENU_STATUS_SUCCESS;

		updateCursor(false);

		if (ev->hasEvent || (menuDataGlobal.menuOptionsTimeout > 0))
		{
			handleEvent(ev);
		}
		else
		{
			// The input tone test moves on by itself: show each tone as it is
			// tried, and the answer, without waiting for a key.
			uint16_t tone;
			int tried, count;
			int shown = ((toneProbeStatus(&tone, &tried, &count) << 8) | (tried & 0xFF));

			if (shown != toneProbeShown)
			{
				toneProbeShown = shown;
				updateScreen(false, false);
			}
		}
	}
	return menuChannelDetailsExitCode;
}

static void detailsTargetText(const char **left, char *buf, size_t len)
{
	struct_codeplugContact_t c;
	char name[17];

	*left = "TG";
	if (detailsMode == DETAILS_MODE_FM)
	{
		snprintf(buf, len, "%s", currentLanguage->n_a);
	}
	else if (targetDigits[0] != 0)
	{
		snprintf(buf, len, "%s_", targetDigits);
	}
	else if (DETAILS_IS_DMR)
	{
		if ((tmpChannel.contact == 0) || (codeplugContactGetDataForIndex(tmpChannel.contact, &c) == false))
		{
			snprintf(buf, len, "%s", currentLanguage->none);
			return;
		}
		if (c.callType == CONTACT_CALLTYPE_PC)
		{
			*left = "PC";
		}
		codeplugUtilConvertBufToString(c.name, name, 16);
		// A contact named after its number (one made here, "TG 286") does not say it twice
		snprintf(buf, len, "%u", (unsigned) c.tgNumber);
		if ((strncmp(name, "TG ", 3) != 0) || (strcmp((name + 3), buf) != 0))
		{
			size_t n = strlen(buf);

			snprintf((buf + n), (len - n), " %s", name);
		}
	}
	else if (detailsTargetIsOwn() == false)
	{
		snprintf(buf, len, "%s", LANG7("# tu\226u", "# key", "tecla #", "\352\353\340\342. #", "#-Taste", "touche #", "tecla #", "klaw. #", "tasto #")); // the mode was chosen just now, or a VFO: the # key's
	}
	else if (detailsMode == DETAILS_MODE_M17)
	{
		*left = LANG7("Hedef", "Dest", "Dest.", "\326\345\353\374", "Ziel", "Dest", "Dest", "Cel", "Dest");
		snprintf(buf, len, "%s", m17DstText(tmpChannel.encrypt % m17DstCount()));
	}
	else if (detailsMode == DETAILS_MODE_DSTAR)
	{
		*left = "Refl.";
		snprintf(buf, len, "%s%03u%c", dstarReflTypeText(tmpChannel.artsInterval & 3U), (unsigned) tmpChannel.VFOoffsetFreq,
				(char) ('A' + (((tmpChannel.rxSignaling & 31U) < 26U) ? (tmpChannel.rxSignaling & 31U) : 0U)));
	}
	else
	{
		if (detailsMode == DETAILS_MODE_C4FM)
		{
			*left = "DG-ID";
		}
		if ((tmpChannel.VFOoffsetFreq == 0) && (detailsMode != DETAILS_MODE_C4FM))
		{
			snprintf(buf, len, "%s", currentLanguage->none);
			return;
		}
		snprintf(buf, len, "%u", (unsigned) tmpChannel.VFOoffsetFreq);
	}
}

static void updateCursor(bool moved)
{
	if (uiDataGlobal.currentSelectedChannelNumber != CH_DETAILS_VFO_CHANNEL)
	{
		displayThemeApply(THEME_ITEM_BG, THEME_ITEM_BG_MENU_ITEM_SELECTED);

		switch (menuDataGlobal.currentItemIndex)
		{
		case CH_DETAILS_NAME:
			menuUpdateCursor(MIN(namePos, 15), moved, true);
			break;
		}

		displayThemeResetToDefault();
	}
}

static void updateScreen(bool isFirstRun, bool allowedToSpeakUpdate)
{
	int mNum = 0;
	char buf[SCREEN_LINE_BUFFER_SIZE * 2]; // label and value
	int tmpVal;
	int val_before_dp;
	int val_after_dp;
	struct_codeplugRxGroup_t rxGroupBuf;
	char tmpBuf[SCREEN_LINE_BUFFER_SIZE];
	const char *leftSide = NULL;// initialise to please the compiler
	const char *rightSideConst = NULL;// initialise to please the compiler
	char rightSideVar[SCREEN_LINE_BUFFER_SIZE];
	voicePrompt_t rightSideUnitsPrompt;
	const char *rightSideUnitsStr;

	codeplugUtilConvertBufToString(tmpChannel.name, tmpBuf, 16);
	menuPageSetChanged((detailsMode != detailsModeAtEntry) || (detailsAes != detailsAesAtEntry) || (strcmp(tmpBuf, channelName) != 0) ||
			(memcmp(&tmpChannel, currentChannelData, CODEPLUG_CHANNEL_DATA_STRUCT_SIZE) != 0));
	displayClearBuf();

	bool settingOption = uiQuickKeysShowChoices(buf, SCREEN_LINE_BUFFER_SIZE, currentLanguage->channel_details);

	if (uiDataGlobal.FreqEnter.index != 0)
	{
		snprintf(buf, SCREEN_LINE_BUFFER_SIZE, "%c%c%c%s%c%c%c%c%c%s", uiDataGlobal.FreqEnter.digits[0], uiDataGlobal.FreqEnter.digits[1], uiDataGlobal.FreqEnter.digits[2], (menuDataGlobal.currentItemIndex == CH_DETAILS_DMRID) ? "" : ".",
				uiDataGlobal.FreqEnter.digits[3], uiDataGlobal.FreqEnter.digits[4], uiDataGlobal.FreqEnter.digits[5], uiDataGlobal.FreqEnter.digits[6], uiDataGlobal.FreqEnter.digits[7], (menuDataGlobal.currentItemIndex == CH_DETAILS_DMRID) ? "" : " MHz");
		displayPrintCentered(32, buf, FONT_SIZE_3);
	}
	else
	{
		keypadAlphaEnable = (menuDataGlobal.currentItemIndex == CH_DETAILS_NAME);

		for (int i = MENU_START_ITERATION_VALUE; i <= MENU_END_ITERATION_VALUE; i++)
		{
			if ((settingOption == false) || (i == 0))
			{
				mNum = menuGetMenuOffset(detailsCount(), i);
				if (mNum == MENU_OFFSET_BEFORE_FIRST_ENTRY)
				{
					continue;
				}
				else if (mNum == MENU_OFFSET_AFTER_LAST_ENTRY)
				{
					break;
				}

				buf[0] = 0;
				leftSide = NULL;
				rightSideConst = NULL;
				rightSideVar[0] = 0;
				rightSideUnitsPrompt = PROMPT_SILENCE;// use PROMPT_SILENCE as flag that the unit has not been set
				rightSideUnitsStr = NULL;

				switch(mNum)
				{
					case CH_DETAILS_NAME:
						strncpy(rightSideVar, channelName, SCREEN_LINE_BUFFER_SIZE);
					break;
					case CH_DETAILS_MODE:
						leftSide = currentLanguage->mode;
						strcpy(rightSideVar, DETAILS_MODE_NAMES[detailsMode]);
						break;
					break;
					case CH_DETAILS_DMRID:
						leftSide = currentLanguage->dmr_id;
						if ((DETAILS_IS_DMR == false) || codeplugChannelDigitalMode(&tmpChannel))
						{
							rightSideConst = currentLanguage->n_a;
						}
						else
						{
							uint32_t dmrID = codeplugChannelGetOptionalDMRID(&tmpChannel);
							if (dmrID == 0)
							{
								rightSideConst = currentLanguage->none;
							}
							else
							{
								snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "%u", dmrID);
							}
						}
						break;
					case CH_DETAILS_DMR_CC:
						leftSide = currentLanguage->colour_code;
						rightSideConst = currentLanguage->n_a;
						if (tmpChannel.chMode == RADIO_MODE_ANALOG)
						{
							rightSideConst = currentLanguage->n_a;
						}
						else
						{
							snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "%u", tmpChannel.txColor);
						}
						break;
					case CH_DETAILS_DMR_TS:
						leftSide = currentLanguage->timeSlot;
						if (tmpChannel.chMode == RADIO_MODE_ANALOG)
						{
							rightSideConst = currentLanguage->n_a;
						}
						else
						{
							snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "%u", ((codeplugChannelGetFlag(&tmpChannel, CHANNEL_FLAG_TIMESLOT_TWO) != 0) ? 2 : 1));
						}
						break;
					case CH_DETAILS_RXGROUP:
						leftSide = currentLanguage->tg_list;
						if (tmpChannel.chMode == RADIO_MODE_DIGITAL)
						{
							if (tmpChannel.rxGroupList == 0)
							{
								rightSideConst = currentLanguage->none;
							}
							else
							{
								codeplugRxGroupGetDataForIndex(tmpChannel.rxGroupList, &rxGroupBuf);
								codeplugUtilConvertBufToString(rxGroupBuf.name, tmpBuf, 16);
								snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "%s", tmpBuf);
							}
						}
						else
						{
							rightSideConst = currentLanguage->n_a;
						}
						break;
					case CH_DETAILS_CONTACT:
						detailsTargetText(&leftSide, rightSideVar, (SCREEN_LINE_BUFFER_SIZE - 6)); // with "DG-ID:" still one line
						break;
					case CH_DETAILS_RXCSS:
						if ((tmpChannel.chMode == RADIO_MODE_ANALOG) && (codeplugAPRSChannelIsBeaconOnly(&tmpChannel) == false))
						{
							if (RxCSSType == CSS_TYPE_CTCSS)
							{
								snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "Rx CTCSS:%u.%uHz", tmpChannel.rxTone / 10 , tmpChannel.rxTone % 10);
							}
							else if (RxCSSType & CSS_TYPE_DCS)
							{
								dcsPrintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "Rx DCS:", tmpChannel.rxTone);
							}
							else
							{
								snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "Rx CSS:%s", currentLanguage->none);
							}
						}
						else
						{
							snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "Rx CSS:%s", currentLanguage->n_a);
						}
						break;
					case CH_DETAILS_TXCSS:
						if ((tmpChannel.chMode == RADIO_MODE_ANALOG) && (codeplugAPRSChannelIsBeaconOnly(&tmpChannel) == false))
						{
							if  (TxCSSType == CSS_TYPE_CTCSS)
							{
								snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "Tx CTCSS:%u.%uHz", tmpChannel.txTone / 10 , tmpChannel.txTone % 10);
							}
							else if (TxCSSType & CSS_TYPE_DCS)
							{
								dcsPrintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "Tx DCS:", tmpChannel.txTone);
							}
							else
							{
								snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "Tx CSS:%s", currentLanguage->none);
							}
						}
						else
						{
							snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "Tx CSS:%s", currentLanguage->n_a);
						}
						break;
					case CH_DETAILS_FIVE_TONE:
						if (tmpChannel.chMode == RADIO_MODE_ANALOG)
						{
							if (fiveToneEditActive)
							{
								// Editing: show the 5 digits with a [ ] cursor around the active one
								char b[SCREEN_LINE_BUFFER_SIZE];
								int n = 0;
								b[n++] = '5'; b[n++] = 'T'; b[n++] = ':';
								for (int k = 0; (k < 5) && (n < (SCREEN_LINE_BUFFER_SIZE - 4)); k++)
								{
									if (k == fiveToneEditCursor)
									{
										b[n++] = '['; b[n++] = '0' + fiveToneEditDigits[k]; b[n++] = ']';
									}
									else
									{
										b[n++] = '0' + fiveToneEditDigits[k];
									}
								}
								b[n] = 0;
								strncpy(rightSideVar, b, SCREEN_LINE_BUFFER_SIZE);
							}
							else
							{
								uint8_t d[5];
								aniTxMode_t mode = codeplugChannelGetFiveTone(&tmpChannel, d);
								const char *modeStr = (mode == ANI_MODE_PTT_START) ? "St" :
										((mode == ANI_MODE_PTT_END) ? "En" :
										((mode == ANI_MODE_PTT_BOTH) ? "St+En" : currentLanguage->off));
								snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "5T:%u%u%u%u%u %s",
										d[0], d[1], d[2], d[3], d[4], modeStr);
							}
						}
						else
						{
							snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "5T:%s", currentLanguage->n_a);
						}
						break;
					case CH_DETAILS_FIVE_TONE_REPLY:
						if (tmpChannel.chMode == RADIO_MODE_ANALOG)
						{
							snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, LANG7("5T Cevap:%s", "5T Reply:%s", "5T Resp.:%s", "5T \xCE\xF2\xE2\xE5\xF2:%s", "5T Antw.:%s", "5T R\xE9p.:%s", "5T Resp.:%s", "Odp. 5T:%s", "Risp. 5T:%s"),
									(codeplugChannelGetFiveToneReply(&tmpChannel) ? currentLanguage->on : currentLanguage->off));
						}
						else
						{
							snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, LANG7("5T Cevap:%s", "5T Reply:%s", "5T Resp.:%s", "5T \xCE\xF2\xE2\xE5\xF2:%s", "5T Antw.:%s", "5T R\xE9p.:%s", "5T Resp.:%s", "Odp. 5T:%s", "Risp. 5T:%s"), currentLanguage->n_a);
						}
						break;
					case CH_DETAILS_RXFREQ:
						rightSideUnitsPrompt = PROMPT_MEGAHERTZ;
						rightSideUnitsStr = "MHz";
						val_before_dp = tmpChannel.rxFreq / 100000;
						val_after_dp = tmpChannel.rxFreq - val_before_dp * 100000;
						snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "Rx:%d.%05d", val_before_dp, val_after_dp);
						break;
					case CH_DETAILS_TXFREQ:
						rightSideUnitsPrompt = PROMPT_MEGAHERTZ;
						rightSideUnitsStr = "MHz";
						val_before_dp = tmpChannel.txFreq / 100000;
						val_after_dp = tmpChannel.txFreq - val_before_dp * 100000;
						snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "Tx:%d.%05d", val_before_dp, val_after_dp);
						break;
					case CH_DETAILS_BANDWIDTH:
						// Bandwidth
						leftSide = currentLanguage->bandwidth;
						if (tmpChannel.chMode == RADIO_MODE_DIGITAL)
						{
							rightSideConst = currentLanguage->n_a;
						}
						else
						{
							rightSideUnitsPrompt = PROMPT_KILOHERTZ;
							rightSideUnitsStr = "kHz";
							snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "%s", ((codeplugChannelGetFlag(&tmpChannel, CHANNEL_FLAG_BW_25K) != 0)) ? "25" : "12.5");
						}
						break;
					case CH_DETAILS_FREQ_STEP:
						rightSideUnitsPrompt = PROMPT_KILOHERTZ;
						rightSideUnitsStr = "kHz";
						leftSide = currentLanguage->stepFreq;
						tmpVal = VFO_FREQ_STEP_TABLE[((tmpChannel.VFOflag5 >> 4) & 0x07)] / 100;
						snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "%u.%02u", tmpVal, VFO_FREQ_STEP_TABLE[((tmpChannel.VFOflag5 >> 4) & 0x07)] - (tmpVal * 100));
						break;
					case CH_DETAILS_TOT:// TOT
						leftSide = currentLanguage->tot;
						if (tmpChannel.tot != 0)
						{
							rightSideUnitsPrompt = PROMPT_SECONDS;
							rightSideUnitsStr = "s";

							snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "%u", tmpChannel.tot * 15);
						}
						else
						{
							rightSideConst = currentLanguage->off;
						}
						break;
					case CH_DETAILS_RXONLY:
						leftSide = currentLanguage->rx_only;
						rightSideConst = ((codeplugChannelGetFlag(&tmpChannel, CHANNEL_FLAG_RX_ONLY) != 0) ? currentLanguage->yes : currentLanguage->no);
						break;
					case CH_DETAILS_ZONE_SKIP:						// Zone Scan Skip Channel (Using CPS Auto Scan flag)
						leftSide = currentLanguage->zone_skip;
						rightSideConst = ((codeplugChannelGetFlag(&tmpChannel, CHANNEL_FLAG_ZONE_SKIP) != 0) ? currentLanguage->yes : currentLanguage->no);
						break;
					case CH_DETAILS_ALL_SKIP:					// All Scan Skip Channel (Using CPS Lone Worker flag)
						leftSide = currentLanguage->all_skip;
						rightSideConst = ((codeplugChannelGetFlag(&tmpChannel, CHANNEL_FLAG_ALL_SKIP) != 0) ? currentLanguage->yes : currentLanguage->no);
						break;
					case CH_DETAILS_VOX:
						if (tmpChannel.chMode == RADIO_MODE_DIGITAL || (codeplugAPRSChannelIsBeaconOnly(&tmpChannel) == false))
						{
							rightSideConst = ((codeplugChannelGetFlag(&tmpChannel, CHANNEL_FLAG_VOX) != 0) ? currentLanguage->on : currentLanguage->off);
						}
						else
						{
							rightSideConst = currentLanguage->n_a;
						}
						snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "VOX:%s", rightSideConst);
						break;
					case CH_DETAILS_POWER:
						leftSide = currentLanguage->channel_power;
						if (uiDataGlobal.currentSelectedChannelNumber == CH_DETAILS_VFO_CHANNEL)
						{
							rightSideConst = currentLanguage->n_a;
						}
						else
						{
							if (tmpChannel.libreDMR_Power == 0)
							{
								rightSideConst = currentLanguage->from_master;
							}
							else
							{
								int powerIndex = tmpChannel.libreDMR_Power - 1;
								snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "%s%s", getPowerLevel(powerIndex), getPowerLevelUnit(powerIndex));
							}
						}
						break;
					case CH_DETAILS_SQUELCH:
						leftSide = currentLanguage->squelch;
						if (tmpChannel.chMode == RADIO_MODE_DIGITAL)
						{
							rightSideConst = currentLanguage->n_a;
						}
						else
						{
							if (tmpChannel.sql == 0)
							{
								rightSideConst = currentLanguage->from_master;
							}
							else
							{
								snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "%u%%", (5 * (tmpChannel.sql - 1)));
							}
						}
						break;
					case CH_DETAILS_NO_BEEP:
						leftSide = currentLanguage->beep;
						rightSideConst = ((codeplugChannelGetFlag(&tmpChannel, CHANNEL_FLAG_NO_BEEP) != 0) ? currentLanguage->no : currentLanguage->yes);
						break;
					case CH_DETAILS_NO_ECO:
						leftSide = currentLanguage->eco;
						rightSideConst = ((codeplugChannelGetFlag(&tmpChannel, CHANNEL_FLAG_NO_ECO) != 0) ? currentLanguage->no : currentLanguage->yes);
						break;
					case CH_DETAILS_TA_TX_TS1:
					case CH_DETAILS_TA_TX_TS2:
						{
							bool isTS1 = (mNum == CH_DETAILS_TA_TX_TS1);

							leftSide = (isTS1 ? currentLanguage->transmitTalkerAliasTS1 : currentLanguage->transmitTalkerAliasTS2);
							if (tmpChannel.chMode == RADIO_MODE_DIGITAL)
							{
								switch(codeplugGetTATxForTS(&tmpChannel, (isTS1 ? 0 : 1)))
								{
									case TA_TX_OFF:
										rightSideConst = currentLanguage->off;
										break;
									case TA_TX_APRS:
										rightSideConst = currentLanguage->APRS;
										break;
									case TA_TX_TEXT:
										rightSideConst = currentLanguage->ta_text;
										break;
									case TA_TX_BOTH:
										rightSideConst = currentLanguage->both;
										break;
								}
							}
							else
							{
								rightSideConst = currentLanguage->n_a;
							}
						}
						break;
					case CH_DETAILS_APRS_CONFIG:
						leftSide = currentLanguage->APRS;
						// A DMR channel can have one too: its beacons go out in FM, on
						// the config's own frequency. One without a frequency sends none.
						if (tmpChannel.aprsConfigIndex == 0)
						{
							rightSideConst = currentLanguage->none;
						}
						else
						{
							char nameBuf[9];
							codeplugAPRS_Config_t aprsConfig;

							if (codeplugAPRSGetDataForIndex(tmpChannel.aprsConfigIndex, &aprsConfig))
							{
								codeplugUtilConvertBufToString((char *)&aprsConfig.name, nameBuf, sizeof(aprsConfig.name));
							}
							else
							{
								snprintf(nameBuf, sizeof(nameBuf), "%s", "INVALID");
							}

							snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "%s", nameBuf);
						}
						break;
					case CH_DETAILS_DMR_FORCE_DMO:
						leftSide = currentLanguage->dmr_force_dmo;
						if (tmpChannel.chMode == RADIO_MODE_ANALOG)
						{
							rightSideConst = currentLanguage->n_a;
						}
						else
						{
							rightSideConst = ((codeplugChannelGetFlag(&tmpChannel, CHANNEL_FLAG_FORCE_DMO) != 0) ? currentLanguage->yes : currentLanguage->no);
						}
						break;
					case CH_DETAILS_AES:
						leftSide = currentLanguage->dmrAes;
						if (DETAILS_IS_DMR == false)
						{
							rightSideConst = currentLanguage->n_a;
						}
						else
						{
							uint8_t slot = detailsAes;

							if (slot == 0u)
							{
								rightSideConst = currentLanguage->off;
							}
							else if (dmrAesSlots()[slot - 1u].id == 0u)
							{
								rightSideConst = "?"; // its key is gone: no transmission until there is one again
							}
							else
							{
								snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "%s %u", LANG7("Anahtar", "Key", "Clave", "\312\353\376\367", "Schl.", "Cl\351", "Chave", "Klucz", "Chiave"), dmrAesSlots()[slot - 1u].id);
							}
						}
						break;
					case CH_DETAILS_TONE_PROBE:
						// The repeater input tone test (toneFinder.c): the tone being
						// tried and how far through, or what it found - ">" for Right
						// to put it in TX CSS.
						if ((tmpChannel.chMode == RADIO_MODE_ANALOG) && (tmpChannel.txFreq != tmpChannel.rxFreq))
						{
							uint16_t tone;
							int tried, count;
							char toneText[8];
							int state = toneProbeStatus(&tone, &tried, &count);

							if (codeplugGetCSSType(tone) == CSS_TYPE_CTCSS)
							{
								snprintf(toneText, sizeof(toneText), "%u.%u", (unsigned) (tone / 10), (unsigned) (tone % 10));
							}
							else
							{
								toneText[0] = 0;
							}

							if (state == TONE_PROBE_WAITING)
							{
								snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "%s %d/%d", LANG7("Me\226gul", "Busy", "Ocupado", "Занят", "Belegt", "Occup\xE9", "Ocupado", "Zaj\206ty", "Occupato"), tried, count);
							}
							else if (state == TONE_PROBE_RUNNING)
							{
								snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "%s %d/%d", toneText, tried, count);
							}
							else if (state == TONE_PROBE_FOUND)
							{
								snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "%s:%s>", LANG7("Giri\226 ton", "Input tone", "Tono ent.", "\xD2\xEE\xED \xE2\xF5.", "Eing.-Ton", "Ton entr\xE9""e", "Tom entr.", "Ton wej\215cia", "Tono ingr."), toneText);
							}
							else if (state == TONE_PROBE_NOT_FOUND)
							{
								snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "%s:%s", LANG7("Giri\226 ton", "Input tone", "Tono ent.", "\xD2\xEE\xED \xE2\xF5.", "Eing.-Ton", "Ton entr\xE9""e", "Tom entr.", "Ton wej\215cia", "Tono ingr."), currentLanguage->none);
							}
							else
							{
								snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "%s:%s", LANG7("Giri\226 ton", "Input tone", "Tono ent.", "\xD2\xEE\xED \xE2\xF5.", "Eing.-Ton", "Ton entr\xE9""e", "Tom entr.", "Ton wej\215cia", "Tono ingr."), currentLanguage->off);
							}
						}
						else
						{
							snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "%s:%s", LANG7("Giri\226 ton", "Input tone", "Tono ent.", "\xD2\xEE\xED \xE2\xF5.", "Eing.-Ton", "Ton entr\xE9""e", "Tom entr.", "Ton wej\215cia", "Tono ingr."), currentLanguage->n_a);
						}
						break;
					case CH_DETAILS_DELETE:
						// An action rather than a setting: no "label:value", just the name.
						snprintf(rightSideVar, SCREEN_LINE_BUFFER_SIZE, "%s", menuChannelZoneDeleteLabel());
						break;
				}

				if (leftSide != NULL)
				{
					snprintf(buf, sizeof(buf), "%s:%s", leftSide, (rightSideVar[0] ? rightSideVar : (rightSideConst ? rightSideConst : "")));
				}
				else
				{
					strcpy(buf, rightSideVar);
				}

				if ((i == 0) && allowedToSpeakUpdate && (uiDataGlobal.FreqEnter.index == 0))
				{
					if (!isFirstRun && (menuDataGlobal.menuOptionsSetQuickkey == 0))
					{
						voicePromptsInit();
					}

					if ((mNum == CH_DETAILS_NAME) && (rightSideVar[0] == 0))
					{
						if (nameInError)
						{
							voicePromptsAppendLanguageString(currentLanguage->error);
							voicePromptsAppendPrompt(PROMPT_SILENCE);
						}
						voicePromptsAppendLanguageString(currentLanguage->name);
						voicePromptsAppendPrompt(PROMPT_SILENCE);
						voicePromptsAppendLanguageString(currentLanguage->none);
					}
					else if ((mNum == CH_DETAILS_RXCSS) || (mNum == CH_DETAILS_TXCSS))
					{
						if (tmpChannel.chMode == RADIO_MODE_ANALOG)
						{
							switch (mNum)
							{
								case CH_DETAILS_RXCSS:
									announceCSSCode(tmpChannel.rxTone, RxCSSType, DIRECTION_RECEIVE, true, AUDIO_PROMPT_MODE_VOICE_LEVEL_3);
									break;
								case CH_DETAILS_TXCSS:
									announceCSSCode(tmpChannel.txTone, TxCSSType, DIRECTION_TRANSMIT, true, AUDIO_PROMPT_MODE_VOICE_LEVEL_3);
									break;
								default:
									break;
							}
						}
						else
						{
							voicePromptsAppendString(((mNum == CH_DETAILS_RXCSS) ? "Rx CSS" : "Tx CSS"));
							voicePromptsAppendLanguageString(currentLanguage->n_a);
						}
					}
					else if (mNum == CH_DETAILS_VOX)
					{
						voicePromptsAppendPrompt(PROMPT_VOX);
						voicePromptsAppendLanguageString(rightSideConst);
					}
					else if ((mNum == CH_DETAILS_POWER) &&
							((tmpChannel.libreDMR_Power != 0) && (uiDataGlobal.currentSelectedChannelNumber != CH_DETAILS_VFO_CHANNEL)))
					{
						char buf2[17];
						char *p;

						voicePromptsAppendLanguageString(leftSide);
						memcpy(buf2, rightSideVar, 17);
						if ((p = strstr(buf2, "mW")))
						{
							*p = 0;
							voicePromptsAppendString(buf2);
							voicePromptsAppendPrompt(PROMPT_MILLIWATTS);
						}
						else if (strstr(buf2, "+W-"))
						{
							voicePromptsAppendLanguageString(currentLanguage->user_power);
						}
						else if ((p = strstr(buf2, "W")))
						{
							*p = 0;
							voicePromptsAppendString(buf2);
							voicePromptsAppendPrompt((((tmpChannel.libreDMR_Power - 1) == 4) ? PROMPT_WATT : PROMPT_WATTS));
						}
					}
					else
					{
						if (leftSide != NULL)
						{
							voicePromptsAppendLanguageString(leftSide);
						}

						if ((rightSideVar[0] != 0) || ((rightSideVar[0] == 0) && (rightSideConst == NULL)))
						{
							voicePromptsAppendString(rightSideVar);
						}
						else
						{
							voicePromptsAppendLanguageString(rightSideConst);
						}

						if (rightSideUnitsPrompt != PROMPT_SILENCE)
						{
							voicePromptsAppendPrompt(rightSideUnitsPrompt);
						}

						if (rightSideUnitsStr != NULL)
						{
							strncat(rightSideVar, rightSideUnitsStr, SCREEN_LINE_BUFFER_SIZE);
						}
					}

					if (menuDataGlobal.menuOptionsTimeout != -1)
					{
						promptsPlayNotAfterTx();
					}
					else
					{
						menuDataGlobal.menuOptionsTimeout = 0;// clear flag indicating that a QuickKey has just been set
					}
				}

				// QuickKeys
				if (menuDataGlobal.menuOptionsTimeout > 0)
				{
					menuDisplaySettingOption(leftSide, (rightSideVar[0] ? rightSideVar : rightSideConst));
				}
				else
				{
					if (rightSideUnitsStr != NULL)
					{
						strncat(buf, rightSideUnitsStr, SCREEN_LINE_BUFFER_SIZE);
					}

					switch(mNum)
					{
						case CH_DETAILS_NAME:
						case CH_DETAILS_DELETE: // no ':' to split at - the default case would look for one
							menuDisplayEntry(i, mNum, buf, -1, THEME_ITEM_FG_MENU_ITEM, THEME_ITEM_FG_OPTIONS_VALUE, THEME_ITEM_BG);
							break;

						default:
							menuDisplayEntry(i, mNum, buf, (((leftSide != NULL) ? strlen(leftSide) : (strchr(rightSideVar, ':') - rightSideVar)) + 1), THEME_ITEM_FG_MENU_ITEM, THEME_ITEM_FG_OPTIONS_VALUE, THEME_ITEM_BG);
							break;
					}
				}
			}
		}
	}
	displayRender();
}

static void updateFrequency(int frequency)
{
	switch (menuDataGlobal.currentItemIndex)
	{
		case CH_DETAILS_RXFREQ:
			tmpChannel.rxFreq = frequency;
			break;
		case CH_DETAILS_TXFREQ:
			tmpChannel.txFreq = frequency;
			break;
	}

	freqEnterReset();
}

static void handleEvent(uiEvent_t *ev)
{
	int tmpVal;
	struct_codeplugRxGroup_t rxGroupBuf;
	struct_codeplugContact_t contactBuf;
	//bool isDirty = false;

	if ((menuDataGlobal.menuOptionsTimeout > 0) && (!BUTTONCHECK_DOWN(ev, BUTTON_SK2)))
	{
		menuDataGlobal.menuOptionsTimeout--;
		if (menuDataGlobal.menuOptionsTimeout == 0)
		{
			resetChannelData();
			menuSystemPopPreviousMenu();
			return;
		}
	}

	if (ev->events & FUNCTION_EVENT)
	{
		if (ev->function == FUNC_REDRAW)
		{
			updateScreen(false, false);
			return;
		}
		else if ((QUICKKEY_TYPE(ev->function) == QUICKKEY_MENU) && (QUICKKEY_ENTRYID(ev->function) < detailsCount()))
		{
			menuDataGlobal.currentItemIndex = QUICKKEY_ENTRYID(ev->function);
		}

		if ((QUICKKEY_FUNCTIONID(ev->function) != 0) &&
			((menuDataGlobal.currentItemIndex != CH_DETAILS_NAME) && (menuDataGlobal.currentItemIndex != CH_DETAILS_RXFREQ) && (menuDataGlobal.currentItemIndex != CH_DETAILS_TXFREQ)))
		{
			menuDataGlobal.menuOptionsTimeout = 1000;
		}

		updateScreen(false, true);
	}

	if (ev->events & BUTTON_EVENT)
	{
		if (BUTTONCHECK_SHORTUP(ev, BUTTON_SK1))
		{
			if (menuDataGlobal.currentItemIndex == CH_DETAILS_RXCSS)
			{
				announceCSSCode(tmpChannel.rxTone, RxCSSType, DIRECTION_RECEIVE, true, PROMPT_THRESHOLD_NEVER_PLAY_IMMEDIATELY);
			}
			else if (menuDataGlobal.currentItemIndex == CH_DETAILS_TXCSS)
			{
				announceCSSCode(tmpChannel.txTone, TxCSSType, DIRECTION_TRANSMIT, true, PROMPT_THRESHOLD_NEVER_PLAY_IMMEDIATELY);
			}
		}

		if (repeatVoicePromptOnSK1(ev))
		{
			return;
		}
	}

	if ((menuDataGlobal.currentItemIndex == CH_DETAILS_RXFREQ) || (menuDataGlobal.currentItemIndex == CH_DETAILS_TXFREQ) ||
			((menuDataGlobal.currentItemIndex == CH_DETAILS_DMRID) && DETAILS_IS_DMR && !codeplugChannelDigitalMode(&tmpChannel)))
	{
		if (uiDataGlobal.FreqEnter.index != 0)
		{
			if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN))
			{
				int number = freqEnterRead(0, 8, (menuDataGlobal.currentItemIndex == CH_DETAILS_DMRID));

				if (((menuDataGlobal.currentItemIndex == CH_DETAILS_RXFREQ) || (menuDataGlobal.currentItemIndex == CH_DETAILS_TXFREQ))
						&& (trxGetBandFromFrequency(number) != FREQUENCY_OUT_OF_BAND))
				{
					updateFrequency(number);
				}
				else if ((menuDataGlobal.currentItemIndex == CH_DETAILS_DMRID)
						&& (((number >= MIN_TG_OR_PC_VALUE) && (number <= MAX_TG_OR_PC_VALUE)) || (number == 0)))
				{
					codeplugChannelSetOptionalDMRID(&tmpChannel, number);
					freqEnterReset();
				}
				else
				{
					menuChannelDetailsExitCode |= MENU_STATUS_ERROR;
				}
				updateScreen(false, true);
				return;
			}
			else if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
			{
				freqEnterReset();
				updateScreen(false, true);
				return;
			}
			else if (KEYCHECK_SHORTUP(ev->keys, KEY_LEFT))
			{
				char buf[17];

				uiDataGlobal.FreqEnter.index--;
				uiDataGlobal.FreqEnter.digits[uiDataGlobal.FreqEnter.index] = '-';

				voicePromptsInit();
				snprintf(buf, 17, "%c%c%c%s%c%c%c%c%c", uiDataGlobal.FreqEnter.digits[0], uiDataGlobal.FreqEnter.digits[1], uiDataGlobal.FreqEnter.digits[2], (menuDataGlobal.currentItemIndex == CH_DETAILS_DMRID) ? "" : ".",
						uiDataGlobal.FreqEnter.digits[3], uiDataGlobal.FreqEnter.digits[4], uiDataGlobal.FreqEnter.digits[5], uiDataGlobal.FreqEnter.digits[6], uiDataGlobal.FreqEnter.digits[7]);
				buf[(menuDataGlobal.currentItemIndex != CH_DETAILS_DMRID) ? ((uiDataGlobal.FreqEnter.index > 2) ? (uiDataGlobal.FreqEnter.index + 1) : uiDataGlobal.FreqEnter.index) : uiDataGlobal.FreqEnter.index] = 0;
				voicePromptsAppendString(buf);
				if (menuDataGlobal.currentItemIndex != CH_DETAILS_DMRID)
				{
					voicePromptsAppendPrompt(PROMPT_MEGAHERTZ);
				}
				voicePromptsPlay();

				updateScreen(false, true);

				return;
			}
		}

		if ((uiDataGlobal.FreqEnter.index < 8))
		{
			if (!BUTTONCHECK_DOWN(ev, BUTTON_SK2))
			{
				int keyval = menuGetKeypadKeyValue(ev, true);

				if ((keyval != 99) &&
						((menuDataGlobal.currentItemIndex == CH_DETAILS_DMRID) || (((uiDataGlobal.FreqEnter.index == 0) && (keyval == 0)) == false)))
				{
					voicePromptsInit();
					voicePromptsAppendInteger(keyval);
					voicePromptsPlay();

					uiDataGlobal.FreqEnter.digits[uiDataGlobal.FreqEnter.index] = (char) keyval + '0';
					uiDataGlobal.FreqEnter.index++;

					if (uiDataGlobal.FreqEnter.index == 8)
					{
						int number = freqEnterRead(0, 8, (menuDataGlobal.currentItemIndex == CH_DETAILS_DMRID));

						if (((menuDataGlobal.currentItemIndex == CH_DETAILS_RXFREQ) || (menuDataGlobal.currentItemIndex == CH_DETAILS_TXFREQ))
								&& (trxGetBandFromFrequency(number) != FREQUENCY_OUT_OF_BAND))
						{
							updateFrequency(number);
						}
						else if ((menuDataGlobal.currentItemIndex == CH_DETAILS_DMRID)
								&& (((number >= MIN_TG_OR_PC_VALUE) && (number <= MAX_TG_OR_PC_VALUE)) || (number == 0)))
						{
							codeplugChannelSetOptionalDMRID(&tmpChannel, number);
							freqEnterReset();
						}
						else
						{
							uiDataGlobal.FreqEnter.index--;
							uiDataGlobal.FreqEnter.digits[uiDataGlobal.FreqEnter.index] = '-';
							soundSetMelody(MELODY_ERROR_BEEP);
						}
					}
					updateScreen(false, true);
					return;
				}
			}
			else
			{
				if (KEYCHECK_PRESS_NUMBER(ev->keys))
				{
					soundSetMelody(MELODY_ERROR_BEEP);
				}
			}
		}
	}

	if (detailsTargetEvent(ev))
	{
		return;
	}

	// 5-Tone ANI direct keypad entry (ASELSAN-style): typed digits, cursor, save/cancel.
	// Handled before the generic list key handling so these keys are captured here.
	// Leading zeros are preserved because the 5 digits are edited/stored individually.
	if ((menuDataGlobal.currentItemIndex == CH_DETAILS_FIVE_TONE) && (tmpChannel.chMode == RADIO_MODE_ANALOG))
	{
		int aniKeyval = menuGetKeypadKeyValue(ev, true);

		// A number key 0-9: type a digit directly (leading zeros allowed, e.g. 03310)
		if ((aniKeyval != 99) && !BUTTONCHECK_DOWN(ev, BUTTON_SK2) && !BUTTONCHECK_DOWN(ev, BUTTON_SK1))
		{
			if (fiveToneEditActive == false)
			{
				codeplugChannelGetFiveTone(&tmpChannel, fiveToneEditDigits); // start from stored code
				fiveToneEditActive = true;
				fiveToneEditCursor = 0;
			}

			if (fiveToneEditCursor > 4)
			{
				fiveToneEditCursor = 4;
			}
			fiveToneEditDigits[fiveToneEditCursor] = (uint8_t) aniKeyval;

			if (fiveToneEditCursor < 4)
			{
				fiveToneEditCursor++;
			}
			else
			{
				// 5th digit typed: the code is complete (kept with Green, as every row of this page); enable ANI (PTT-start) if it was Off
				// A freshly entered code defaults to "send at PTT start" (start only) -
				// the common case. The mode can still be changed afterwards with the
				// left/right keys. Forcing it here also avoids inheriting a stale ANI
				// mode from a previously-unused codeplug byte.
				codeplugChannelSetFiveTone(&tmpChannel, fiveToneEditDigits, ANI_MODE_PTT_START);
				fiveToneEditActive = false;
			}
			updateScreen(false, true);
			return;
		}

		if (fiveToneEditActive)
		{
			if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN))
			{
				// A freshly entered code defaults to "send at PTT start" (start only) -
				// the common case. The mode can still be changed afterwards with the
				// left/right keys. Forcing it here also avoids inheriting a stale ANI
				// mode from a previously-unused codeplug byte.
				codeplugChannelSetFiveTone(&tmpChannel, fiveToneEditDigits, ANI_MODE_PTT_START);
				fiveToneEditActive = false;
				updateScreen(false, true);
				return;
			}
			else if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
			{
				fiveToneEditActive = false; // cancel: keep previous stored value
				updateScreen(false, true);
				return;
			}
			else if (KEYCHECK_SHORTUP(ev->keys, KEY_LEFT))
			{
				if (fiveToneEditCursor > 0)
				{
					fiveToneEditCursor--;
				}
				updateScreen(false, true);
				return;
			}
			else if (KEYCHECK_SHORTUP(ev->keys, KEY_RIGHT))
			{
				if (fiveToneEditCursor < 4)
				{
					fiveToneEditCursor++;
				}
				updateScreen(false, true);
				return;
			}
			else if (BUTTONCHECK_DOWN(ev, BUTTON_SK2))
			{
				fiveToneEditDigits[fiveToneEditCursor] = (fiveToneEditDigits[fiveToneEditCursor] + 1) % 10; // knob-like up
				updateScreen(false, true);
				return;
			}
			else if (BUTTONCHECK_DOWN(ev, BUTTON_SK1))
			{
				fiveToneEditDigits[fiveToneEditCursor] = (fiveToneEditDigits[fiveToneEditCursor] + 9) % 10; // knob-like down
				updateScreen(false, true);
				return;
			}
		}
	}

	// Delete Channel: green opens the password / "are you sure" screen instead of
	// saving. Only for a channel that exists - not the VFO, and not the stand-in
	// shown for an empty zone, whose number is 0.
	if ((menuDataGlobal.currentItemIndex == CH_DETAILS_DELETE) && (ev->events & KEY_EVENT) &&
			KEYCHECK_SHORTUP(ev->keys, KEY_GREEN) && (menuDataGlobal.menuOptionsSetQuickkey == 0) && (menuDataGlobal.menuOptionsTimeout == 0))
	{
		if (codeplugAllChannelsIndexIsInUse(uiDataGlobal.currentSelectedChannelNumber))
		{
			menuChannelZoneStartDelete(uiDataGlobal.currentSelectedChannelNumber);
		}
		else
		{
			menuChannelDetailsExitCode |= MENU_STATUS_ERROR;
		}
		return;
	}

	// Not entering a frequency numeric digit
	bool allowedToSpeakUpdate = true;

	if ((ev->events & KEY_EVENT) && (menuDataGlobal.menuOptionsSetQuickkey == 0) && (menuDataGlobal.menuOptionsTimeout == 0))
	{
		if (KEYCHECK_PRESS(ev->keys, KEY_DOWN))
		{
			fiveToneEditActive = false; // leaving the item cancels any in-progress 5-Tone edit
			menuSystemMenuIncrement(&menuDataGlobal.currentItemIndex, detailsCount());
			updateScreen(false, true);
			menuChannelDetailsExitCode |= MENU_STATUS_LIST_TYPE;
		}
		else if (KEYCHECK_PRESS(ev->keys, KEY_UP))
		{
			fiveToneEditActive = false; // leaving the item cancels any in-progress 5-Tone edit
			menuSystemMenuDecrement(&menuDataGlobal.currentItemIndex, detailsCount());
			updateScreen(false, true);
			menuChannelDetailsExitCode |= MENU_STATUS_LIST_TYPE;
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN))
		{
			if (strlen(channelName) == 0) // Do not permit empty names, like CPS does
			{
				menuDataGlobal.currentItemIndex = CH_DETAILS_NAME;
				nameInError = true;
				updateScreen(false, true);
				nameInError = false;
				menuChannelDetailsExitCode |= MENU_STATUS_ERROR;
			}
			else
			{
				bool saving = ((menuPageIsChanged() || (BUTTONCHECK_DOWN(ev, BUTTON_SK2) != 0)) && (uiDataGlobal.currentSelectedChannelNumber > 0));

				if (saveChanges(ev))
				{
					menuSystemPopAllAndDisplayRootMenu();
					if (saving)
					{
						uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, 1000,
								LANG7("Kaydedildi", "Saved", "Guardado", "\321\356\365\360\340\355\345\355\356", "Gespeichert", "Sauv\351", "Salvo", "Zapisano", "Salvato"), false);
					}
				}
				else
				{
					menuChannelDetailsExitCode |= MENU_STATUS_ERROR;
				}
			}
			return;
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
		{
			menuSystemPopPreviousMenu();
			return;
		}
		else if (KEYCHECK_SHORTUP_NUMBER(ev->keys) && BUTTONCHECK_DOWN(ev, BUTTON_SK2))
		{
			menuDataGlobal.menuOptionsSetQuickkey = ev->keys.key;
			updateScreen(false, false);
		}
	}

	if ((ev->events & (KEY_EVENT | FUNCTION_EVENT)) && (menuDataGlobal.menuOptionsSetQuickkey == 0))
	{
		if (KEYCHECK_LONGDOWN(ev->keys, KEY_RIGHT) || KEYCHECK_LONGDOWN_REPEAT(ev->keys, KEY_RIGHT))
		{
			if (menuDataGlobal.currentItemIndex == CH_DETAILS_NAME)
			{
				namePos = strlen(channelName);
				updateScreen(false, !voicePromptsIsPlaying());
			}
			else if ((menuDataGlobal.currentItemIndex == CH_DETAILS_RXCSS) || (menuDataGlobal.currentItemIndex == CH_DETAILS_TXCSS))
			{
				goto handlesRightKey;
			}
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_RIGHT)
#if defined(PLATFORM_RT84_DM1701) || defined(PLATFORM_MD2017)
				|| KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_INCREMENT)
#endif
				|| (QUICKKEY_FUNCTIONID(ev->function) == FUNC_RIGHT))
		{
			handlesRightKey:
			if (menuDataGlobal.menuOptionsTimeout > 0)
			{
				menuDataGlobal.menuOptionsTimeout = 1000;
			}

			switch(menuDataGlobal.currentItemIndex)
			{
				case CH_DETAILS_NAME:
					if (uiDataGlobal.currentSelectedChannelNumber != CH_DETAILS_VFO_CHANNEL)
					{
						moveCursorRightInString(channelName, &namePos, 16, BUTTONCHECK_DOWN(ev, BUTTON_SK2));
						updateCursor(true);
						allowedToSpeakUpdate = (strlen(channelName) == 0);
					}
					break;
				case CH_DETAILS_RXFREQ:
				case CH_DETAILS_TXFREQ:
					applyShiftOffset(true);
					break;
				case CH_DETAILS_MODE:
					detailsModeStep(1);
					break;
				case CH_DETAILS_DMR_CC:
					if (tmpChannel.chMode == RADIO_MODE_DIGITAL)
					{
						if (tmpChannel.txColor < 15)
						{
							tmpChannel.txColor++;
							trxSetDMRColourCode(tmpChannel.txColor);
						}
					}
					break;
				case CH_DETAILS_DMR_TS:
					if (tmpChannel.chMode == RADIO_MODE_DIGITAL)
					{
						codeplugChannelSetFlag(&tmpChannel, CHANNEL_FLAG_TIMESLOT_TWO, 1);
					}
					break;
				case CH_DETAILS_RXCSS:
					if (tmpChannel.chMode == RADIO_MODE_ANALOG)
					{
						bool voicePromptWasPlaying = voicePromptsIsPlaying();

						cssIncrementFromEvent(ev, &tmpChannel.rxTone, &RxCSSIndex, &RxCSSType);
						trxSetRxCSS(RADIO_DEVICE_PRIMARY, tmpChannel.rxTone);
						announceCSSCode(tmpChannel.rxTone, RxCSSType,
								(((voicePromptWasPlaying == false) && (nonVolatileSettings.audioPromptMode > AUDIO_PROMPT_MODE_VOICE_LEVEL_2)) ? DIRECTION_RECEIVE : DIRECTION_NONE),
								(voicePromptWasPlaying == false), AUDIO_PROMPT_MODE_VOICE_LEVEL_1);
						allowedToSpeakUpdate = false;
					}
					break;
				case CH_DETAILS_TXCSS:
					if (tmpChannel.chMode == RADIO_MODE_ANALOG)
					{
						bool voicePromptWasPlaying = voicePromptsIsPlaying();

						cssIncrementFromEvent(ev, &tmpChannel.txTone, &TxCSSIndex, &TxCSSType);
						announceCSSCode(tmpChannel.txTone, TxCSSType,
								(((voicePromptWasPlaying == false) && (nonVolatileSettings.audioPromptMode > AUDIO_PROMPT_MODE_VOICE_LEVEL_2)) ? DIRECTION_TRANSMIT : DIRECTION_NONE),
								(voicePromptWasPlaying == false), AUDIO_PROMPT_MODE_VOICE_LEVEL_1);
						allowedToSpeakUpdate = false;
					}
					break;
				case CH_DETAILS_FIVE_TONE:
					// Right/increment cycles the ANI transmit mode forward (Off->St->En->Both).
					// Digit entry / cursor is handled earlier in the keypad-entry block.
					if (tmpChannel.chMode == RADIO_MODE_ANALOG)
					{
						uint8_t d[5];
						aniTxMode_t m = codeplugChannelGetFiveTone(&tmpChannel, d);
						m = (aniTxMode_t)((m + 1) % ANI_MODE_MAX);
						codeplugChannelSetFiveTone(&tmpChannel, d, m);
					}
					break;
				case CH_DETAILS_FIVE_TONE_REPLY:
					if (tmpChannel.chMode == RADIO_MODE_ANALOG)
					{
						codeplugChannelSetFiveToneReply(&tmpChannel, true);
					}
					break;
				case CH_DETAILS_BANDWIDTH:
					if (tmpChannel.chMode == RADIO_MODE_ANALOG)
					{
						codeplugChannelSetFlag(&tmpChannel, CHANNEL_FLAG_BW_25K, 1);// set 25kHz bit
					}
					break;
				case CH_DETAILS_FREQ_STEP:
					tmpVal = (tmpChannel.VFOflag5 >> 4) + 1;
					if (tmpVal > 7)
					{
						tmpVal = 7;
					}
					tmpChannel.VFOflag5 &= 0x0F;
					tmpChannel.VFOflag5 |= tmpVal << 4;
					break;
				case CH_DETAILS_TOT:
					if (tmpChannel.tot < 255)
					{
						tmpChannel.tot++;
					}
					break;
				case CH_DETAILS_RXONLY:
					codeplugChannelSetFlag(&tmpChannel, CHANNEL_FLAG_RX_ONLY, 1);// set Channel RX-Only Bit
					break;
				case CH_DETAILS_ZONE_SKIP:
					codeplugChannelSetFlag(&tmpChannel, CHANNEL_FLAG_ZONE_SKIP, 1);// set Channel Zone Skip bit (was Auto Scan)
					break;
				case CH_DETAILS_ALL_SKIP:
					codeplugChannelSetFlag(&tmpChannel, CHANNEL_FLAG_ALL_SKIP, 1);// set Channel All Skip bit (was Lone Worker)
					break;
				case CH_DETAILS_RXGROUP:
					if (tmpChannel.chMode == RADIO_MODE_DIGITAL)
					{
						tmpVal = SAFE_MIN((tmpChannel.rxGroupList + 1), CODEPLUG_RX_GROUPLIST_MAX);

						while (tmpVal <= CODEPLUG_RX_GROUPLIST_MAX) // 1 .. CODEPLUG_RX_GROUPLIST_MAX, codeplugRxGroupGetDataForIndex() is using (index - 1)
						{
							if (codeplugRxGroupGetDataForIndex(tmpVal, &rxGroupBuf))
							{
								tmpChannel.rxGroupList = tmpVal;
								break;
							}
							tmpVal++;
						}

						// RxGroup OR Contact could be selected at once
						if (tmpChannel.rxGroupList > 0)
						{
							tmpChannel.contact = 0;
						}
					}
					break;
				case CH_DETAILS_CONTACT:
					if (detailsTargetIsOwn())
					{
						detailsTargetStep(1);
						break;
					}
					if (DETAILS_IS_DMR)
					{
						tmpVal = SAFE_MIN((tmpChannel.contact + 1), CODEPLUG_CONTACTS_MAX);

						while (tmpVal <= CODEPLUG_CONTACTS_MAX) // 1 .. CODEPLUG_CONTACTS_MAX, codeplugContactGetDataForIndex() is using (index - 1)
						{
							if (codeplugContactGetDataForIndex(tmpVal, &contactBuf) && (contactBuf.name[0] != 0xFF))
							{
								tmpChannel.contact = tmpVal;
								break;
							}
							tmpVal++;
						}
					}
					break;
				case CH_DETAILS_VOX:
					codeplugChannelSetFlag(&tmpChannel, CHANNEL_FLAG_VOX, 1);
					break;
				case CH_DETAILS_POWER:
					if ((uiDataGlobal.currentSelectedChannelNumber != CH_DETAILS_VFO_CHANNEL) &&
						(tmpChannel.libreDMR_Power < (MAX_POWER_SETTING_NUM + CODEPLUG_MIN_PER_CHANNEL_POWER)))
					{

							tmpChannel.libreDMR_Power++;
					}
					break;
				case CH_DETAILS_SQUELCH:
					if (tmpChannel.chMode == RADIO_MODE_ANALOG)
					{
						if (tmpChannel.sql < CODEPLUG_MAX_VARIABLE_SQUELCH)
						{
							tmpChannel.sql++;
						}
					}
					break;
				case CH_DETAILS_NO_BEEP:
					codeplugChannelSetFlag(&tmpChannel, CHANNEL_FLAG_NO_BEEP, 0);
					break;
				case CH_DETAILS_NO_ECO:
					codeplugChannelSetFlag(&tmpChannel, CHANNEL_FLAG_NO_ECO, 0);
					break;
				case CH_DETAILS_TA_TX_TS1:
				case CH_DETAILS_TA_TX_TS2:
					if (tmpChannel.chMode == RADIO_MODE_DIGITAL)
					{
						bool isTS1 = (menuDataGlobal.currentItemIndex == CH_DETAILS_TA_TX_TS1);
						taTxEnum_t v = codeplugGetTATxForTS(&tmpChannel, (isTS1 ? 0 : 1));

						if (v < TA_TX_BOTH)
						{
							v++;
							codeplugSetTATxForTS(&tmpChannel, (isTS1 ? 0 : 1), v);
						}
					}
					break;
				case CH_DETAILS_APRS_CONFIG:
					if (tmpChannel.aprsConfigIndex < codeplugAPRSConfigGetCount())
					{
						tmpChannel.aprsConfigIndex++;
					}
					break;
				case CH_DETAILS_DMR_FORCE_DMO:
					if (tmpChannel.chMode == RADIO_MODE_DIGITAL)
					{
						codeplugChannelSetFlag(&tmpChannel, CHANNEL_FLAG_FORCE_DMO, 1);// Set Channel DMR Force DMO Bit
					}
					break;
				case CH_DETAILS_TONE_PROBE:
					toneProbeRight();
					break;
				case CH_DETAILS_AES:
					detailsAesStep(1);
					break;
			}

			if (ev->events & FUNCTION_EVENT)
			{
				saveChanges(ev);
			}

			updateScreen(false, allowedToSpeakUpdate);
		}
		else if (KEYCHECK_LONGDOWN(ev->keys, KEY_LEFT) || KEYCHECK_LONGDOWN_REPEAT(ev->keys, KEY_LEFT))
		{
			if (menuDataGlobal.currentItemIndex == CH_DETAILS_NAME)
			{
				namePos = 0;
				updateScreen(false, !voicePromptsIsPlaying());
			}
			else if ((menuDataGlobal.currentItemIndex == CH_DETAILS_RXCSS) || (menuDataGlobal.currentItemIndex == CH_DETAILS_TXCSS))
			{
				goto handlesLeftKey;
			}
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_LEFT)
#if defined(PLATFORM_RT84_DM1701) || defined(PLATFORM_MD2017)
				|| KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_DECREMENT)
#endif
				|| (QUICKKEY_FUNCTIONID(ev->function) == FUNC_LEFT))
		{
			handlesLeftKey:
			if (menuDataGlobal.menuOptionsTimeout > 0)
			{
				menuDataGlobal.menuOptionsTimeout = 1000;
			}

			switch(menuDataGlobal.currentItemIndex)
			{
				case CH_DETAILS_NAME:
					if (uiDataGlobal.currentSelectedChannelNumber != CH_DETAILS_VFO_CHANNEL)
					{
						moveCursorLeftInString(channelName, &namePos, BUTTONCHECK_DOWN(ev, BUTTON_SK2));
						updateCursor(true);
						allowedToSpeakUpdate = (strlen(channelName) == 0);
					}
					break;
				case CH_DETAILS_RXFREQ:
				case CH_DETAILS_TXFREQ:
					applyShiftOffset(false);
					break;
				case CH_DETAILS_MODE:
					detailsModeStep(-1);
					break;
				case CH_DETAILS_DMR_CC:
					if (tmpChannel.chMode == RADIO_MODE_DIGITAL)
					{
						if (tmpChannel.txColor > 0)
						{
							tmpChannel.txColor--;
							trxSetDMRColourCode(tmpChannel.txColor);
						}
					}
					break;
				case CH_DETAILS_DMR_TS:
					if (tmpChannel.chMode == RADIO_MODE_DIGITAL)
					{
						codeplugChannelSetFlag(&tmpChannel, CHANNEL_FLAG_TIMESLOT_TWO, 0);
					}
					break;
				case CH_DETAILS_RXCSS:
					if (tmpChannel.chMode == RADIO_MODE_ANALOG)
					{
						bool voicePromptWasPlaying = voicePromptsIsPlaying();

						cssDecrementFromEvent(ev, &tmpChannel.rxTone, &RxCSSIndex, &RxCSSType);
						trxSetRxCSS(RADIO_DEVICE_PRIMARY, tmpChannel.rxTone);
						announceCSSCode(tmpChannel.rxTone, RxCSSType,
								(((voicePromptWasPlaying == false) && (nonVolatileSettings.audioPromptMode > AUDIO_PROMPT_MODE_VOICE_LEVEL_2)) ? DIRECTION_RECEIVE : DIRECTION_NONE),
								(voicePromptWasPlaying == false), AUDIO_PROMPT_MODE_VOICE_LEVEL_1);
						allowedToSpeakUpdate = false;
					}
					break;
				case CH_DETAILS_TXCSS:
					if (tmpChannel.chMode == RADIO_MODE_ANALOG)
					{
						bool voicePromptWasPlaying = voicePromptsIsPlaying();

						cssDecrementFromEvent(ev, &tmpChannel.txTone, &TxCSSIndex, &TxCSSType);
						announceCSSCode(tmpChannel.txTone, TxCSSType,
								(((voicePromptWasPlaying == false) && (nonVolatileSettings.audioPromptMode > AUDIO_PROMPT_MODE_VOICE_LEVEL_2)) ? DIRECTION_TRANSMIT : DIRECTION_NONE),
								(voicePromptWasPlaying == false), AUDIO_PROMPT_MODE_VOICE_LEVEL_1);
						allowedToSpeakUpdate = false;
					}
					break;
				case CH_DETAILS_FIVE_TONE:
					if (tmpChannel.chMode == RADIO_MODE_ANALOG)
					{
						// Left/decrement cycles the ANI transmit mode backward.
						uint8_t d[5];
						aniTxMode_t m = codeplugChannelGetFiveTone(&tmpChannel, d);
						m = (aniTxMode_t)((m + ANI_MODE_MAX - 1) % ANI_MODE_MAX);
						codeplugChannelSetFiveTone(&tmpChannel, d, m);
					}
					break;
				case CH_DETAILS_FIVE_TONE_REPLY:
					if (tmpChannel.chMode == RADIO_MODE_ANALOG)
					{
						codeplugChannelSetFiveToneReply(&tmpChannel, false);
					}
					break;
				case CH_DETAILS_BANDWIDTH:
					if (tmpChannel.chMode == RADIO_MODE_ANALOG)
					{
						codeplugChannelSetFlag(&tmpChannel, CHANNEL_FLAG_BW_25K, 0);// clear 25kHz bit
					}
					break;
				case CH_DETAILS_FREQ_STEP:
					tmpVal = ((tmpChannel.VFOflag5 >> 4) & 0x07) - 1;
					if (tmpVal < 0)
					{
						tmpVal = 0;
					}
					tmpChannel.VFOflag5 &= 0x0F;
					tmpChannel.VFOflag5 |= tmpVal << 4;
					break;
				case CH_DETAILS_TOT:
					if (tmpChannel.tot > 0)
					{
						tmpChannel.tot--;
					}
					break;
				case CH_DETAILS_RXONLY:
					codeplugChannelSetFlag(&tmpChannel, CHANNEL_FLAG_RX_ONLY, 0);// clear Channel RX-Only Bit
					break;
				case CH_DETAILS_ZONE_SKIP:
					codeplugChannelSetFlag(&tmpChannel, CHANNEL_FLAG_ZONE_SKIP, 0);// clear Channel Zone Skip Bit (was Auto Scan bit)
					break;
				case CH_DETAILS_ALL_SKIP:
					codeplugChannelSetFlag(&tmpChannel, CHANNEL_FLAG_ALL_SKIP, 0);// clear Channel All Skip Bit (was Lone Worker bit)
					break;
				case CH_DETAILS_RXGROUP:
					if (tmpChannel.chMode == RADIO_MODE_DIGITAL)
					{
						tmpVal = tmpChannel.rxGroupList;

						tmpVal = SAFE_MAX((tmpVal - 1), 0);

						if (tmpVal == 0)
						{
							tmpChannel.rxGroupList = tmpVal;
						}
						else
						{
							while (tmpVal > 0)
							{
								if (codeplugRxGroupGetDataForIndex(tmpVal, &rxGroupBuf))
								{
									tmpChannel.rxGroupList = tmpVal;
									break;
								}
								tmpVal--;
							}
						}

						// RxGroup OR Contact could be selected at once
						if (tmpChannel.rxGroupList > 0)
						{
							tmpChannel.contact = 0;
						}
					}
					break;
				case CH_DETAILS_CONTACT:
					if (detailsTargetIsOwn())
					{
						detailsTargetStep(-1);
						break;
					}
					if (DETAILS_IS_DMR)
					{
						tmpVal = tmpChannel.contact;

						tmpVal = SAFE_MAX((tmpVal - 1), 0);

						if (tmpVal == 0)
						{
							tmpChannel.contact = tmpVal;
						}
						else
						{
							while (tmpVal > 0)
							{
								if (codeplugContactGetDataForIndex(tmpVal, &contactBuf) && (contactBuf.name[0] != 0xFF))
								{
									tmpChannel.contact = tmpVal;
									break;
								}
								tmpVal--;
							}
						}
					}
					break;
				case CH_DETAILS_VOX:
					codeplugChannelSetFlag(&tmpChannel, CHANNEL_FLAG_VOX, 0);
					break;
				case CH_DETAILS_POWER:
					if ((uiDataGlobal.currentSelectedChannelNumber != CH_DETAILS_VFO_CHANNEL) &&
						(tmpChannel.libreDMR_Power > 0))
					{
						tmpChannel.libreDMR_Power--;
					}
					break;
				case CH_DETAILS_SQUELCH:
					if (tmpChannel.chMode == RADIO_MODE_ANALOG)
					{
						if (tmpChannel.sql >= CODEPLUG_MIN_VARIABLE_SQUELCH) // Here, we permit to reach 0 value, aka global squelch setting.
						{
							tmpChannel.sql--;
						}
					}
					break;
				case CH_DETAILS_NO_BEEP:
					codeplugChannelSetFlag(&tmpChannel, CHANNEL_FLAG_NO_BEEP, 1);
					break;
				case CH_DETAILS_NO_ECO:
					codeplugChannelSetFlag(&tmpChannel, CHANNEL_FLAG_NO_ECO, 1);
					break;
				case CH_DETAILS_TA_TX_TS1:
				case CH_DETAILS_TA_TX_TS2:
					if (tmpChannel.chMode == RADIO_MODE_DIGITAL)
					{
						bool isTS1 = (menuDataGlobal.currentItemIndex == CH_DETAILS_TA_TX_TS1);
						taTxEnum_t v = codeplugGetTATxForTS(&tmpChannel, (isTS1 ? 0 : 1));

						if (v > TA_TX_OFF)
						{
							v--;
							codeplugSetTATxForTS(&tmpChannel, (isTS1 ? 0 : 1), v);
						}
					}
					break;
				case CH_DETAILS_APRS_CONFIG:
					if (tmpChannel.aprsConfigIndex > 0)
					{
						tmpChannel.aprsConfigIndex--;
					}
					break;
				case CH_DETAILS_DMR_FORCE_DMO:
					if (tmpChannel.chMode == RADIO_MODE_DIGITAL)
					{
						codeplugChannelSetFlag(&tmpChannel, CHANNEL_FLAG_FORCE_DMO, 0);// Clear Channel DMR Force DMO Bit
					}
					break;
				case CH_DETAILS_TONE_PROBE:
					toneProbeStop();
					break;
				case CH_DETAILS_AES:
					detailsAesStep(-1);
					break;
			}

			if (ev->events & FUNCTION_EVENT)
			{
				saveChanges(ev);
			}

			updateScreen(false, allowedToSpeakUpdate);
		}
		else if (!BUTTONCHECK_DOWN(ev, BUTTON_SK2) && (menuDataGlobal.currentItemIndex == CH_DETAILS_NAME) && (uiDataGlobal.currentSelectedChannelNumber != CH_DETAILS_VFO_CHANNEL))
		{
			// vk3kyy - Commented this out, as BUTTON_SK2 is now changed in the enclosing if, as this was needed so that QuicKeys worked (see also next comment below)
			//if (!BUTTONCHECK_DOWN(ev, BUTTON_SK2))
			{
				if ((ev->keys.event == KEY_MOD_PREVIEW) && (namePos < 16))
				{
					channelName[namePos] = ev->keys.key;
					updateCursor(true);
					announceChar(ev->keys.key);
					updateScreen(false, false);
				}
				else if ((ev->keys.event == KEY_MOD_PRESS) && (namePos < 16))
				{
					channelName[namePos] = ev->keys.key;
					if ((namePos < strlen(channelName)) && (namePos < 15))
					{
						namePos++;
					}
					updateCursor(true);
					announceChar(ev->keys.key);
					updateScreen(false, false);
				}
			}
			/*
			 * vk3kyy - needed to stop this code because it interferes with the QuickKeys and saveing of the channel SK2 + Green
			 * And I don't know what it was intended to do.
			else
			{
				keyboardReset();
				keypadAlphaEnable = true;
				soundSetMelody(MELODY_ERROR_BEEP);
			}*/
		}
		else if ((ev->keys.event & KEY_MOD_PRESS) && (menuDataGlobal.menuOptionsTimeout > 0))
		{
			menuDataGlobal.menuOptionsTimeout = 0;
			resetChannelData();
			menuSystemPopPreviousMenu();
			return;
		}
	}

	if (uiQuickKeysIsStoring(ev))
	{
		uiQuickKeysStore(ev, &menuChannelDetailsExitCode);

		updateScreen(false, true);
	}
}

static void cssIncrementFromEvent(uiEvent_t *ev, uint16_t *tone, uint8_t *index, CodeplugCSSTypes_t *type)
{
	if (BUTTONCHECK_DOWN(ev, BUTTON_SK2))
	{
		switch (*type)
		{
			case CSS_TYPE_CTCSS:
				if (*index < (TRX_NUM_CTCSS - 1))
				{
					*index = (TRX_NUM_CTCSS - 1);
					*tone = TRX_CTCSSTones[*index];
				}
				else
				{
					*type = CSS_TYPE_DCS;
					*index = 0;
					*tone = TRX_DCSCodes[*index] | CSS_TYPE_DCS;
				}
				break;
			case CSS_TYPE_DCS:
				if (*index < (TRX_NUM_DCS - 1))
				{
					*index = (TRX_NUM_DCS - 1);
					*tone = TRX_DCSCodes[*index] | CSS_TYPE_DCS;
				}
				else
				{
					*type = (CSS_TYPE_DCS | CSS_TYPE_DCS_INVERTED);
					*index = 0;
					*tone = TRX_DCSCodes[*index] | CSS_TYPE_DCS | CSS_TYPE_DCS_INVERTED;
				}
				break;
			case (CSS_TYPE_DCS | CSS_TYPE_DCS_INVERTED):
				if (*index < (TRX_NUM_DCS - 1))
				{
					*index = (TRX_NUM_DCS - 1);
					*tone = TRX_DCSCodes[*index] | CSS_TYPE_DCS | CSS_TYPE_DCS_INVERTED;
				}
				break;
			case CSS_TYPE_NONE:
				*type = CSS_TYPE_CTCSS;
				*index = 0;
				*tone = TRX_CTCSSTones[*index];
				break;
			default:
				break;
		}
	}
	else
	{
		// Step +5, cssIncrement() handles index overflow
		cssIncrement(tone, index, ((ev->keys.event & KEY_MOD_LONG) ? 5 : 1), type, false, false);
	}
}

static void cssDecrementFromEvent(uiEvent_t *ev, uint16_t *tone, uint8_t *index, CodeplugCSSTypes_t *type)
{
	if (BUTTONCHECK_DOWN(ev, BUTTON_SK2))
	{
		switch (*type)
		{
			case CSS_TYPE_CTCSS:
				if (*index > 0)
				{
					*index = 0;
					*tone = TRX_CTCSSTones[*index];
				}
				else
				{
					*type = CSS_TYPE_NONE;
					*index = 0;
					*tone = CODEPLUG_CSS_TONE_NONE;
				}
				break;
			case CSS_TYPE_DCS:
				if (*index > 0)
				{
					*index = 0;
					*tone = TRX_DCSCodes[*index] | CSS_TYPE_DCS;
				}
				else
				{
					*type = CSS_TYPE_CTCSS;
					*index = (TRX_NUM_CTCSS - 1);
					*tone = TRX_CTCSSTones[*index];
				}
				break;
			case (CSS_TYPE_DCS | CSS_TYPE_DCS_INVERTED):
				if (*index > 0)
				{
					*index = 0;
					*tone = TRX_DCSCodes[*index] | CSS_TYPE_DCS | CSS_TYPE_DCS_INVERTED;
				}
				else
				{
					*type = CSS_TYPE_DCS;
					*index = (TRX_NUM_DCS - 1);
					*tone = TRX_DCSCodes[*index] | CSS_TYPE_DCS;
				}
				break;
			default:
				break;
		}
	}
	else
	{
		// Step -5 on long press, cssDecrement() handles index < 0
		cssDecrement(tone, index, ((ev->keys.event & KEY_MOD_LONG) ? 5 : 1), type, false, false);
	}
}

// Right on the input tone test: start it - it keys up the radio, so only on
// the channel actually in use, the one being edited here - or, once it has
// found the tone, put that in TX CSS. Like any other change here that is kept
// with Green (and SK2+Green into the codeplug).
static void toneProbeRight(void)
{
	uint16_t tone;
	int tried, count;
	int state = toneProbeStatus(&tone, &tried, &count);

	if ((state == TONE_PROBE_RUNNING) || (state == TONE_PROBE_WAITING))
	{
		return;
	}

	if (state == TONE_PROBE_FOUND)
	{
		tmpChannel.txTone = tone;
		TxCSSType = codeplugGetCSSType(tone);
		TxCSSIndex = cssGetToneIndex(tone, TxCSSType);
		uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, 2000,
				LANG7("TX CSS Ye\x96il:kaydet", "TX CSS Green:keep", "TX CSS Verde:guarda", "TX CSS \xC7\xE5\xEB:\xF1\xEE\xF5\xF0.", "TX CSS Gr\xFCn:speich.", "TX CSS Vert:garder", "TX CSS Verde:manter", "TX CSS Ziel.:zostaw", "TX CSS Verde:tieni"), false);
		return;
	}

	if ((tmpChannel.rxFreq != currentChannelData->rxFreq) || (tmpChannel.txFreq != currentChannelData->txFreq) ||
			(toneProbeStart() == false))
	{
		soundSetMelody(MELODY_NACK_BEEP);
	}
}

// What was changed on this page goes into the stored channel, and only that. The channel in memory may also hold what was
// changed on the main screen for the moment (squelch, power): those are the same in both, and stay out of the codeplug.
static void storeEdits(struct_codeplugChannel_t *stored, const struct_codeplugChannel_t *before)
{
	const struct_codeplugChannel_t *now = &tmpChannel;
	char is[17];
	char was[17];

#define EDITED(field) if (now->field != before->field) { stored->field = now->field; }
#define EDITED_BITS(field) stored->field = (uint8_t) ((stored->field & ~(now->field ^ before->field)) | (now->field & (now->field ^ before->field)))
	codeplugUtilConvertBufToString((char *) now->name, is, 16); // compared as text: what fills it up may be zeros or 0xFF
	codeplugUtilConvertBufToString(stored->name, was, 16);
	if (strcmp(is, was) != 0)
	{
		memcpy(stored->name, now->name, sizeof(stored->name));
	}
	EDITED(rxFreq);
	EDITED(txFreq);
	EDITED(libreDMR_Power);
	EDITED(tot);
	EDITED(rxTone);
	EDITED(txTone);
	EDITED(rxGroupList);
	EDITED(txColor);
	EDITED(aprsConfigIndex);
	EDITED(contact);
	EDITED(VFOoffsetFreq);
	EDITED(sql);
	// The position, and the DMR ID (or a digital mode's own settings), go as a whole
	if ((now->locationLat0 != before->locationLat0) || (now->locationLat1 != before->locationLat1) || (now->locationLat2 != before->locationLat2) ||
			(now->locationLon0 != before->locationLon0) || (now->locationLon1 != before->locationLon1) || (now->locationLon2 != before->locationLon2))
	{
		stored->locationLat0 = now->locationLat0;
		stored->locationLat1 = now->locationLat1;
		stored->locationLat2 = now->locationLat2;
		stored->locationLon0 = now->locationLon0;
		stored->locationLon1 = now->locationLon1;
		stored->locationLon2 = now->locationLon2;
	}
	if ((now->rxSignaling != before->rxSignaling) || (now->artsInterval != before->artsInterval) || (now->encrypt != before->encrypt))
	{
		stored->rxSignaling = now->rxSignaling;
		stored->artsInterval = now->artsInterval;
		stored->encrypt = now->encrypt;
	}
	EDITED(_UNUSED_1);
	EDITED(_UNUSED_2);
	EDITED(VFOflag5);
	EDITED_BITS(LibreDMR_flag1);
	EDITED_BITS(flag1);
	EDITED_BITS(flag2);
	EDITED_BITS(flag3);
	EDITED_BITS(flag4);
#undef EDITED
#undef EDITED_BITS
}

static bool saveChanges(uiEvent_t *ev)
{
	if (uiDataGlobal.currentSelectedChannelNumber != CH_DETAILS_VFO_CHANNEL)
	{
		codeplugUtilConvertStringToBuf(channelName, (char *)&tmpChannel.name, 16);
	}
	int channelNumber = uiDataGlobal.currentSelectedChannelNumber;
	if (channelNumber <= 0)
	{
		dmrAesChannelSet(&tmpChannel, (DETAILS_IS_DMR ? detailsAes : 0));
	}
	bool newContact = (tmpChannel.contact != currentChannelData->contact);
	if (channelNumber > 0)
	{
		digModeChannelSetMode(&tmpChannel, detailsMode);
		dmrAesChannelSet(&tmpChannel, (DETAILS_IS_DMR ? detailsAes : 0)); // a DMR channel's only: FM and the other modes use its place
		if ((ev->events & FUNCTION_EVENT) == 0 && BUTTONCHECK_DOWN(ev, BUTTON_SK2))
		{
			if (!codeplugChannelSaveDataForIndex(channelNumber, &tmpChannel))
			{
				return false;
			}
		}
		else if ((ev->events & FUNCTION_EVENT) == 0)
		{
			// Green too, since v2.1: before, only the mode, the TG and the 5-Tone code were kept, and the rest was gone with
			// the next channel change (#37)
			struct_codeplugChannel_t stored;
			struct_codeplugChannel_t asItWas;

			codeplugChannelGetDataForIndex(channelNumber, &stored);
			memcpy(&asItWas, &stored, sizeof(asItWas));
			if ((detailsMode != detailsModeAtEntry) || ((detailsMode >= DETAILS_MODE_P25) &&
					((tmpChannel.VFOoffsetFreq != currentChannelData->VFOoffsetFreq) || (tmpChannel.encrypt != currentChannelData->encrypt))))
			{
				digModeChannelSetMode(&stored, detailsMode);
			}
			storeEdits(&stored, currentChannelData);
			dmrAesChannelStore(&stored, &asItWas, detailsAes);
			if ((memcmp(&asItWas, &stored, CODEPLUG_CHANNEL_DATA_STRUCT_SIZE) != 0) && !codeplugChannelSaveDataForIndex(channelNumber, &stored))
			{
				return false;
			}
		}
	}

	p25ModeStop();
	detailsModePending = detailsMode;
	memcpy(currentChannelData, &tmpChannel, CODEPLUG_CHANNEL_DATA_STRUCT_SIZE); // Keep runtime-only fields.
	if (newContact && (channelNumber > 0))
	{
		uiChannelModeTargetChanged();
	}
	uiAbVfoStore();

	if ((uiDataGlobal.currentSelectedChannelNumber == CH_DETAILS_VFO_CHANNEL) || (currentChannelData->libreDMR_Power == 0))
	{
		trxSetPowerFromLevel(nonVolatileSettings.txPowerLevel);
	}
	else
	{
		trxSetPowerFromLevel(currentChannelData->libreDMR_Power - 1);
	}

	settingsSetVFODirty();
	settingsSaveIfNeeded(true);
	aprsBeaconingInvalidateFixedPosition(); // Because of possible APRS config changes.
	aprsBeaconingResetTimers(); // Maybe edited the APRS config
	return true;
}

static void resetChannelData(void)
{
	memcpy(tmpChannel.name, CHANNEL_UNSET, 5);
}

static void applyShiftOffset(bool increase)
{
	// Currently entering frequency;
	if (uiDataGlobal.FreqEnter.index != 0)
	{
		return;
	}

	if ((increase && (shiftOffsetIndex < shiftOffsetMax)) ||
			((increase == false) && (shiftOffsetIndex > -shiftOffsetMax)))
	{
		int8_t prevIndex = shiftOffsetIndex;

		shiftOffsetIndex += (increase ? 1 : -1);

		int8_t shitOffsetValue = (shiftOffsets[abs(shiftOffsetIndex)] * ((shiftOffsetIndex < 0) ? -1 : 1));
		uint32_t txFreq = (tmpChannel.rxFreq + (shitOffsetValue * 10000));

		// Check Frequency validity
		if (trxGetBandFromFrequency(txFreq) != FREQUENCY_OUT_OF_BAND)
		{
			char buf[SCREEN_LINE_BUFFER_SIZE];

			tmpChannel.txFreq = txFreq;

			snprintf(buf, SCREEN_LINE_BUFFER_SIZE, "%s%d.%d MHz", ((shiftOffsetIndex < 0) ? "-" : ""),
					(shiftOffsets[abs(shiftOffsetIndex)] / 10),	(shiftOffsets[abs(shiftOffsetIndex)] - ((shiftOffsets[abs(shiftOffsetIndex)] / 10) * 10)));

			uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, 1000, buf, false);
		}
		else
		{
			shiftOffsetIndex = prevIndex;
			uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, 1000, currentLanguage->out_of_band, false);
		}
	}
}

static void exitCallback(void *data)
{
	freqEnterReset();
	resetChannelData();
}

