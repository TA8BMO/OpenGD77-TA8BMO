/*
 * Copyright (C) 2026 TA8BMO
 *
 * Key shortcuts (TA8BMO): Options > Key shortcuts chooses what SK1 (short and long), SK2 and Red (short and long) do on
 * the channel and VFO screens. Only those keys on their own: every key held with SK1 or SK2, and every menu, work as
 * before. A key left on "Standard" does what it did before there was a choice.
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
#include <string.h>
#include <stdio.h>
#include "user_interface/uiKeyShortcuts.h"
#include "user_interface/uiAbMode.h"
#include "user_interface/uiGlobals.h"
#include "user_interface/uiUtilities.h"
#include "user_interface/uiLocalisation.h"
#include "functions/settings.h"
#include "functions/sound.h"
#include "functions/voicePrompts.h"
#include "functions/aprs.h"
#include "functions/aprsAuto.h"
#include "user_interface/uiHelp.h"
#include "functions/trx.h"
#include "functions/p25RxTest.h"
#include "hardware/HR-C6000.h"
#include "io/keyboard.h"
#if defined(HAS_GPS)
#include "interfaces/gps.h"
#endif

#define KEYS_LINE_CHARS  19   // a menu row in the classic style: what is past it is cut off

// ---------------------------------------------------------------------------
// The keys
// ---------------------------------------------------------------------------
int keyShortcutsButtonSlot(const uiEvent_t *ev)
{
	static bool bothHeld;   // SK1 and SK2 down together since the last time both were up
	static bool longDone;   // SK1's long press has had its action: not again until it is let go
	bool sk1 = (BUTTONCHECK_DOWN(ev, BUTTON_SK1) != 0);
	bool sk2 = (BUTTONCHECK_DOWN(ev, BUTTON_SK2) != 0);

	if ((ev->events & BUTTON_EVENT) == 0)
	{
		return -1;
	}

	if (sk1 == false)
	{
		longDone = false;
	}

	if (sk1 && sk2)
	{
		bothHeld = true;
		return -1;
	}
	if (bothHeld)
	{
		if ((sk1 == false) && (sk2 == false))
		{
			bothHeld = false;
		}
		return -1; // the reverse repeater, or the other key still down after it
	}

	if (BUTTONCHECK_SHORTUP(ev, BUTTON_SK1) && (sk2 == false))
	{
		return KEYS_SLOT_SK1_SHORT;
	}
	if (BUTTONCHECK_LONGDOWN(ev, BUTTON_SK1) && (sk2 == false) && (longDone == false))
	{
		longDone = true;
		return KEYS_SLOT_SK1_LONG;
	}
	if (BUTTONCHECK_SHORTUP(ev, BUTTON_SK2) && (sk1 == false))
	{
		return KEYS_SLOT_SK2_SHORT;
	}
	return -1;
}

static void keysAbOnOff(void)
{
	uiAbSettings_t set;

	uiAbGetSettings(&set);
	set.enabled = ((set.enabled != 0) ? 0 : 1);
	uiAbSetSettings(&set);
	uiAbSave();
	menuSystemPopAllAndDisplayRootMenu();
}

// The "DMR Monitor" of the VFO's quick menu: on is every filter off. The filters from before are kept with the shortcuts,
// so that turning it off, after a power cycle too, puts back what the user had.
static void keysDmrMonitor(void)
{
	uint8_t destination = DMR_DESTINATION_FILTER_NONE;
	uint8_t ccTs = DMR_CCTS_FILTER_NONE;
	bool on;
	char text[SCREEN_LINE_BUFFER_SIZE];

	if ((trxGetMode() != RADIO_MODE_DIGITAL) || p25ModeIsOn() || uiDataGlobal.Scan.active)
	{
		soundSetMelody(MELODY_ERROR_BEEP); // not on DMR, or scanning
		return;
	}

	on = ((nonVolatileSettings.dmrDestinationFilter != DMR_DESTINATION_FILTER_NONE) || (nonVolatileSettings.dmrCcTsFilter != DMR_CCTS_FILTER_NONE));
	if (on)
	{
		digModesKeepDmrFilters(nonVolatileSettings.dmrDestinationFilter, nonVolatileSettings.dmrCcTsFilter);
		(void) digModesSave();
	}
	else if ((digModesKeptDmrFilters(&destination, &ccTs) == false) || (destination >= NUM_DMR_DESTINATION_FILTER_LEVELS) ||
			(ccTs >= NUM_DMR_CCTS_FILTER_LEVELS))
	{
		destination = DMR_DESTINATION_FILTER_NONE; // turned on in the quick menu: off as there
		ccTs = DMR_CCTS_FILTER_CC_TS;
	}

	settingsSet(nonVolatileSettings.dmrDestinationFilter, destination);
	settingsSet(nonVolatileSettings.dmrCcTsFilter, ccTs);
	if (ccTs & DMR_CC_FILTER_PATTERN)
	{
		trxSetDMRColourCode(currentChannelData->txColor); // the search may have moved it
	}
	HRC6000InitDigitalDmrRx();
	HRC6000ResyncTimeSlot();
	disableAudioAmp(AUDIO_AMP_MODE_RF);

	snprintf(text, sizeof(text), "DMR Mon.: %s", (on ? currentLanguage->on : currentLanguage->off));
	uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, 1500, text, true);
}

// ---------------------------------------------------------------------------
// APRS by hand
// ---------------------------------------------------------------------------
static void keysTell(const char *text, bool error)
{
	uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, (error ? 2000 : 1500), text, true);
	if (error)
	{
		soundSetMelody(MELODY_ERROR_BEEP);
	}
}

void aprsKeyToggle(void)
{
	aprsAutoSettings_t s = *aprsAutoGet();
	char text[SCREEN_LINE_BUFFER_SIZE];

	if (aprsBeaconingIsPeriodic())
	{
		aprsBeaconingToggles();
		return;
	}
	s.on = ((s.on != 0u) ? 0u : 1u);
	(void) aprsAutoSet(&s);
	(void) aprsAutoSave();
	snprintf(text, sizeof(text), "%s: %s", LANG7("Oto APRS", "Auto APRS", "APRS auto", "\300\342\362\356 APRS", "Auto-APRS", "APRS auto", "APRS auto", "Auto APRS", "APRS auto"), ((s.on != 0u) ? currentLanguage->on : currentLanguage->off));
	keysTell(text, false);
}

void aprsKeySend(void)
{
	if (aprsBeaconingManualReady())
	{
		// The channel's own beacon, as before: it tells itself what is missing
		if ((aprsBeaconingSendBeacon(false) == false) && (uiNotificationIsVisible() == false))
		{
			aprsAutoHandResult(APRS_HAND_BUSY);
		}
		return;
	}
	aprsAutoSendNow();
}

void aprsAutoHandResult(aprsAutoHand_t how)
{
	switch (how)
	{
		case APRS_HAND_SENT: // "APRS Tx" is on the screen already
			break;
		case APRS_HAND_BUSY:
			keysTell(LANG7("APRS: Me\226gul", "APRS: busy", "APRS: ocupado", "APRS: \347\340\355\377\362\356", "APRS: belegt", "APRS : occup\351", "APRS: ocupado", "APRS: zaj\206te", "APRS: occupato"), true);
			break;
		case APRS_HAND_CABLE:
			keysTell(LANG7("USB kablosu tak\223l\223", "USB cable is in", "Cable USB puesto", "USB-\352\340\341\345\353\374 \342\361\362\340\342\353\345\355", "USB-Kabel steckt", "C\342ble USB branch\351", "Cabo USB ligado", "Kabel USB wpi\206ty", "Cavo USB inserito"), true);
			break;
		case APRS_HAND_HOTSPOT:
			keysTell("Hotspot", true);
			break;
		case APRS_HAND_NO_POSITION:
			keysTell(LANG7("Konum yok", "No position", "Sin posici\363n", "\315\345\362 \352\356\356\360\344\350\355\340\362", "Keine Position", "Pas de position", "Sem posi\347\343o", "Brak pozycji", "Nessuna posizione"), true);
			break;
		default:
			keysTell(LANG7("\307a\230r\223/frekans?", "Callsign/freq.?", "Indicativo/frec.?", "\317\356\347\373\342\355\356\351/\367\340\361\362\356\362\340?", "Rufz./Frequenz?", "Indicatif/fr\351q. ?", "Indicativo/freq.?", "Znak/cz\206st.?", "Nominativo/freq.?"), true);
			break;
	}
}

bool keyShortcutsRun(int action, bool isChannelScreen)
{
	switch (action)
	{
		case KEYS_ACT_AB_ON_OFF:
			keysAbOnOff();
			return true;

#if !defined(PLATFORM_GD77S)
		case KEYS_ACT_APRS_SEND:
			aprsKeySend();
			return true;

		case KEYS_ACT_APRS_AUTO:
			aprsKeyToggle();
			return true;
#endif

		case KEYS_ACT_NIGHT:
			uiChannelModeOrVFOModeThemeDaytimeChange(true, isChannelScreen);
			return true;

		case KEYS_ACT_LAST_HEARD:
			menuSystemPushNewMenu(MENU_LAST_HEARD);
			return true;

		case KEYS_ACT_KEY_LOCK:
			keypadLocked = true;
			menuSystemPopAllAndDisplayRootMenu();
			menuSystemPushNewMenu(UI_LOCK_SCREEN);
			return true;

		case KEYS_ACT_DMR_MONITOR:
			keysDmrMonitor();
			return true;

		case KEYS_ACT_PANEL:
			menuSystemPushNewMenu(UI_QUICK_PANEL);
			return true;

		case KEYS_ACT_REPEATERS:
			menuSystemPushNewMenu(UI_REPEATERS);
			return true;

		case KEYS_ACT_GPS:
#if defined(HAS_GPS)
			if (nonVolatileSettings.gps > GPS_NOT_DETECTED)
			{
				gpsOnUsingQuickKey(nonVolatileSettings.gps == GPS_MODE_OFF);
				return true;
			}
#endif
			soundSetMelody(MELODY_ERROR_BEEP);
			return true;

		default:
			return false;
	}
}

// ---------------------------------------------------------------------------
// Options > Key shortcuts
// ---------------------------------------------------------------------------
#if defined(HAS_GPS)
#define KEYS_MENU_ACTIONS  KEYS_NUM_ACTIONS
#else
#define KEYS_MENU_ACTIONS  KEYS_ACT_GPS   // no GPS to switch
#endif

static uint8_t keysEdit[KEYS_NUM_SLOTS]; // changed here, kept by Green

const char *keyShortcutsSlotLabel(int slot)
{
	switch (slot)
	{
		case KEYS_SLOT_SK1_SHORT:
			return "SK1";
		case KEYS_SLOT_SK1_LONG:
			return LANG7("SK1 uzun", "SK1 long", "SK1 largo", "SK1 \344\353\350\355.", "SK1 lang", "SK1 long", "SK1 longo", "SK1 d\210ugi", "SK1 lungo");
		case KEYS_SLOT_SK2_SHORT:
			return "SK2";
		case KEYS_SLOT_RED_SHORT:
			return LANG7("K\223rm\223z\223", "Red", "Rojo", "\312\360\340\361\355\340\377", "Rot", "Rouge", "Vermelha", "Czerwony", "Rosso");
		default:
			return LANG7("K\223rm. uzun", "Red long", "Rojo largo", "\312\360\340\361\355.\344\353\350\355.", "Rot lang", "Rouge long", "Verm. longo", "Czerw. d\210.", "Rosso lungo");
	}
}

const char *keyShortcutsActionLabel(int action)
{
	switch (action)
	{
		case KEYS_ACT_AB_SWAP:
			return LANG7("A/B de\230i\226", "A/B swap", "A/B cambio", "A/B \361\354\345\355\340", "A/B wechsel", "A/B bascule", "A/B troca", "A/B zmiana", "A/B scambio");
		case KEYS_ACT_AB_ON_OFF:
			return LANG7("A/B a\347/kapa", "A/B on/off", "A/B s\355/no", "A/B \342\352\353/\342\373\352\353", "A/B ein/aus", "A/B on/off", "A/B lig/desl", "A/B w\210/wy\210", "A/B on/off");
		case KEYS_ACT_VFO_CHANNEL:
			return LANG7("VFO/Kanal", "VFO/Channel", "VFO/Canal", "VFO/\312\340\355\340\353", "VFO/Kanal", "VFO/Canal", "VFO/Canal", "VFO/Kana\210", "VFO/Canale");
		case KEYS_ACT_APRS_SEND:
			return LANG7("APRS g\366nder", "APRS send", "APRS enviar", "APRS \357\356\361\353\340\362\374", "APRS senden", "APRS envoi", "APRS enviar", "APRS nadaj", "APRS invia");
		case KEYS_ACT_APRS_AUTO:
			return LANG7("APRS oto", "APRS auto", "APRS auto", "APRS \340\342\362\356", "APRS auto", "APRS auto", "APRS auto", "APRS auto", "APRS auto");
		case KEYS_ACT_NIGHT:
			return LANG7("Gece/g\374nd\374z", "Night/day", "Noche/d\355a", "\315\356\367\374/\344\345\355\374", "Nacht/Tag", "Nuit/jour", "Noite/dia", "Noc/dzie\213", "Notte/giorno");
		case KEYS_ACT_QUICK_MENU:
			return LANG7("H\223zl\223 men\374", "Quick menu", "Men\372 r\341pido", "\301\373\361\362\360. \354\345\355\376", "Schnellmen\374", "Menu rapide", "Menu r\341pido", "Szybkie menu", "Menu rapido");
		case KEYS_ACT_LAST_HEARD:
			return LANG7("Son duyulan", "Last heard", "\332ltimos", "\317\356\361\353\345\344\355\350\345", "Zul. geh\366rt", "Derniers", "\332ltimos", "Ostatnie", "Ultimi");
		case KEYS_ACT_SCAN:
			return LANG7("Tarama", "Scan", "Escanear", "\321\352\340\355", "Suchlauf", "Balayage", "Varredura", "Skanuj", "Scansione");
		case KEYS_ACT_KEY_LOCK:
			return LANG7("Tu\226 kilidi", "Key lock", "Bloqueo", "\301\353\356\352\350\360\356\342\352\340", "Tastensperre", "Verrou", "Bloqueio", "Blokada", "Blocco");
		case KEYS_ACT_DMR_MONITOR:
			return LANG7("DMR Monitor", "DMR Monitor", "Monitor DMR", "DMR Monitor", "DMR Monitor", "Moniteur DMR", "Monitor DMR", "Monitor DMR", "Monitor DMR");
		case KEYS_ACT_PANEL:
			return LANG7("H\223zl\223 panel", "Quick panel", "Panel r\341pido", "\301\373\361\362\360.\357\340\355\345\353\374", "Schnellpanel", "Panneau", "Painel r\341p.", "Panel", "Pannello");
		case KEYS_ACT_REPEATERS:
			return LANG7("Yak\223n r\366le", "Repeaters", "Repetidores", "\320\345\357\350\362\345\360\373", "Relais", "Relais", "Repetidores", "Przemienniki", "Ripetitori");
		case KEYS_ACT_GPS:
			return LANG7("GPS a\347/kapa", "GPS on/off", "GPS s\355/no", "GPS \342\352\353/\342\373\352\353", "GPS ein/aus", "GPS on/off", "GPS lig/desl", "GPS w\210/wy\210", "GPS on/off");
		default:
			return LANG7("Standart", "Standard", "Est\341ndar", "\321\362\340\355\344\340\360\362", "Standard", "Standard", "Padr\343o", "Standard", "Standard");
	}
}

static void keysMenuDraw(bool isFirstRun)
{
	char label[SCREEN_LINE_BUFFER_SIZE];
	char buf[SCREEN_LINE_BUFFER_SIZE * 2];

	menuPageSetChanged(false);
	for (int s = 0; s < KEYS_NUM_SLOTS; s++)
	{
		if ((keysEdit[s] != digModesKeyAction(s)) && (digModesKeyAction(s) < KEYS_MENU_ACTIONS))
		{
			menuPageSetChanged(true);
		}
	}
	displayClearBuf();
	menuDisplayTitle(currentLanguage->keyShortcuts);

	for (int i = MENU_START_ITERATION_VALUE; i <= MENU_END_ITERATION_VALUE; i++)
	{
		int item = menuGetMenuOffset(KEYS_NUM_SLOTS, i);
		const char *value;
		int room;

		if (item == MENU_OFFSET_BEFORE_FIRST_ENTRY)
		{
			continue;
		}
		else if (item == MENU_OFFSET_AFTER_LAST_ENTRY)
		{
			break;
		}

		value = keyShortcutsActionLabel(keysEdit[item]);
		snprintf(label, sizeof(label), "%s", keyShortcutsSlotLabel(item));
		// The classic rows cut off what does not fit: the key's name is shortened rather than the action
		room = (KEYS_LINE_CHARS - 1 - (int) strlen(value));
		if ((uiUtilityNewScreen() == false) && (room >= 3) && ((int) strlen(label) > room))
		{
			label[room - 1] = '.';
			label[room] = 0;
		}
		snprintf(buf, sizeof(buf), "%s:%s", label, value);

		if (i == 0)
		{
			if (isFirstRun == false)
			{
				voicePromptsInit();
			}
			voicePromptsAppendString(keyShortcutsSlotLabel(item));
			voicePromptsAppendPrompt(PROMPT_SILENCE);
			voicePromptsAppendString(value);
			promptsPlayNotAfterTx();
		}

		menuDisplayEntry(i, item, buf, (strlen(label) + 1), THEME_ITEM_FG_MENU_ITEM, THEME_ITEM_FG_OPTIONS_VALUE, THEME_ITEM_BG);
	}

	displayRender();
}

static void keysMenuChange(int direction)
{
	int slot = menuDataGlobal.currentItemIndex;

	if ((slot >= 0) && (slot < KEYS_NUM_SLOTS))
	{
		keysEdit[slot] = (uint8_t) ((keysEdit[slot] + KEYS_MENU_ACTIONS + direction) % KEYS_MENU_ACTIONS);
	}
}

menuStatus_t menuKeyShortcuts(uiEvent_t *ev, bool isFirstRun)
{
	menuStatus_t status = MENU_STATUS_SUCCESS;

	if (isFirstRun)
	{
		for (int s = 0; s < KEYS_NUM_SLOTS; s++)
		{
			keysEdit[s] = digModesKeyAction(s);
			if (keysEdit[s] >= KEYS_MENU_ACTIONS)
			{
				keysEdit[s] = KEYS_ACT_STANDARD;
			}
		}
		menuDataGlobal.numItems = KEYS_NUM_SLOTS;
		menuDataGlobal.menuOptionsSetQuickkey = 0;
		menuDataGlobal.menuOptionsTimeout = 0;
		voicePromptsInit();
		keysMenuDraw(true);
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
		keysMenuDraw(false);
		return status;
	}

	if ((ev->events & KEY_EVENT) == 0)
	{
		return status;
	}

	if (KEYCHECK_PRESS(ev->keys, KEY_DOWN))
	{
		menuSystemMenuIncrement(&menuDataGlobal.currentItemIndex, KEYS_NUM_SLOTS);
		status |= MENU_STATUS_LIST_TYPE;
	}
	else if (KEYCHECK_PRESS(ev->keys, KEY_UP))
	{
		menuSystemMenuDecrement(&menuDataGlobal.currentItemIndex, KEYS_NUM_SLOTS);
		status |= MENU_STATUS_LIST_TYPE;
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN))
	{
		for (int s = 0; s < KEYS_NUM_SLOTS; s++)
		{
			digModesSetKeyAction(s, keysEdit[s]);
		}
		(void) digModesSave(); // written only when something changed
		menuSystemPopAllAndDisplayRootMenu();
		return status;
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
	{
		menuSystemPopPreviousMenu(); // nothing kept
		return status;
	}
	else if (KEYCHECK_PRESS(ev->keys, KEY_RIGHT)
#if defined(PLATFORM_RT84_DM1701) || defined(PLATFORM_MD2017)
			|| KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_INCREMENT)
#endif
	)
	{
		keysMenuChange(1);
	}
	else if (KEYCHECK_PRESS(ev->keys, KEY_LEFT)
#if defined(PLATFORM_RT84_DM1701) || defined(PLATFORM_MD2017)
			|| KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_DECREMENT)
#endif
	)
	{
		keysMenuChange(-1);
	}
	else
	{
		return status;
	}

	keysMenuDraw(false);
	return status;
}
