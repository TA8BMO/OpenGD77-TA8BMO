/*
 * Copyright (C) 2019-2024 Roger Clark, VK3KYY / G4KYF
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
#include "user_interface/uiKeyShortcuts.h"
#include "user_interface/uiAprsAuto.h"
#include "user_interface/uiSstv.h"
#include "user_interface/uiDaily.h"
#include "user_interface/uiScanPriority.h"
#include "user_interface/uiDmrAes.h"
#include "user_interface/uiWiresx.h"
#include "user_interface/uiAprsDigi.h"
#include "user_interface/uiHelp.h"
#include "user_interface/uiGlobals.h"
#include "user_interface/menuSystem.h"
#include "user_interface/uiLocalisation.h"
#include "user_interface/uiUtilities.h"
#include "user_interface/uiModern.h"
#include "functions/digModes.h"

// The main menu groups, defined with the main menu below
extern const menuItemsList_t menuDataGroupChannel, menuDataGroupLogs, menuDataGroupTools, menuDataGroupAprs, menuDataGroupGps, menuDataGroupDisplay, menuDataGroupRadio, menuDataGroupSystem;

menuDataGlobal_t menuDataGlobal =
{
		.currentItemIndex 		= 0, // each menu can re-use this var to hold the position in their display list. To save wasted memory if they each had their own variable
		.startIndex 			= 0, // as above
		.numItems 				= 0, // as above
		.lightTimer 			= -1,
		.currentMenuList		= NULL,

		.controlData =
		{
				.stackPosition 	= 0,
				.stack 			=
				{
						MENU_EMPTY, MENU_EMPTY, MENU_EMPTY, MENU_EMPTY, MENU_EMPTY, MENU_EMPTY, MENU_EMPTY, MENU_EMPTY, MENU_EMPTY, MENU_EMPTY, MENU_EMPTY, MENU_EMPTY, MENU_EMPTY, MENU_EMPTY, MENU_EMPTY, MENU_EMPTY
				}
		},

		/*
		 * ---------------------- IMPORTANT ----------------------------
		 *
		 * The menuFunctions array and the menusData array.....
		 *
		 * MUST match the enum MENU_SCREENS in menuSystem.h
		 *
		 * ---------------------- IMPORTANT ----------------------------
		 */
		.data 					=
		{
				&menuDataMainMenu,
				&menuDataContact,
				NULL,// zone
				NULL,// RadioInfos
				NULL,// RSSI
				NULL,// LastHeard
				&menuDataOptions,// Options
				NULL,// General options
				NULL,// Radio options
				NULL,// Display options
				NULL,// Sound options
				NULL,// SatelliteScreen
#if defined(HAS_GPS)
				NULL,// GPS
#endif
				NULL,// Contact List
				NULL,// DTMF Contact List
				NULL,// Contact Quick List (SK2+#)
				NULL,// Contact List Quick Menu
				NULL,// Contact Details
				NULL,// Language
				NULL,// Calibration
#if defined(HAS_COLOURS)
				NULL,// Theme options
#endif
				NULL,// Quick menu - Channel
				NULL,// Quick menu - VFO
				NULL,// Channel Details
				NULL,// Firmwareinfo
#if !defined(PLATFORM_GD77S)
				NULL,// APRS options
#endif
				NULL,// Digital modes
				// *** Add new menus to be accessed using quickkey (ID: 0..31) above this line ***
				NULL,// MessageBox
				NULL,// hotspot mode
				NULL,// CPS
				NULL,// Numerical entry
				NULL,// Tx
				NULL,// splash
				NULL,// power off
				NULL,// vfo mode
				NULL,// channel mode
				NULL,// Lock screen
				NULL,// Private Call
				NULL,// New Contact
#if defined(HAS_COLOURS)
				NULL,// Theme items browser
				NULL,// Colour picker
#endif
				NULL,// Selective Call 5-Tone
				NULL,// Morse
				NULL,// Fox hunt
				NULL,// Games menu
				NULL,// Snake
				NULL,// Tetris
				NULL,// Breakout
				NULL,// 2048
				NULL,// Dino
				NULL,// Scores
				NULL,// Morse log
				NULL,// APRS log
				NULL,// APRS send message
				NULL,// Morse practice
				NULL,// APRS WhatsApp
				NULL,// APRS e-mail
				NULL,// User manual
				NULL,// New channel / zone, delete channel
				NULL,// DMR finder
				NULL,// A/B listening
				[MENU_GROUP_CHANNEL] = &menuDataGroupChannel,
				[MENU_GROUP_LOGS] = &menuDataGroupLogs,
				[MENU_GROUP_TOOLS] = &menuDataGroupTools,
				[MENU_GROUP_APRS] = &menuDataGroupAprs,
				[MENU_GROUP_GPS] = &menuDataGroupGps,
				[MENU_GROUP_DISPLAY] = &menuDataGroupDisplay,
				[MENU_GROUP_RADIO] = &menuDataGroupRadio,
				[MENU_GROUP_SYSTEM] = &menuDataGroupSystem,
		}
};

// The screens, indexed by MENU_SCREENS. In flash (const): what changes at run time is kept apart below
static const menuFunctionPointer_t menuFunctions[] =
{
		menuDisplayMenuList,// display Main menu using the menu display system
		menuDisplayMenuList,// display Contact menu using the menu display system
		menuZoneList,
		menuRadioInfos,
		menuRSSIScreen,
		menuLastHeard,
		menuDisplayMenuList,
		menuGeneralOptions,
		menuRadioOptions,
		menuDisplayOptions,
		menuSoundOptions,
#if defined(USING_EXTERNAL_DEBUGGER)
		menuSoundOptions,// hack to remove satellite screen from the build when external debugger is selected, otherwise there is not enough space in the ROM to build the firmware
#else
		menuSatelliteScreen,
#endif
#if defined(HAS_GPS)
		menuGPS,
#endif
		menuContactList,
		menuContactList,
		menuContactList,
		menuContactListSubMenu,
		menuContactDetails,
		menuLanguage,
		menuCalibration,
#if defined(HAS_COLOURS)
		menuThemeOptions,
#endif
		uiChannelModeQuickMenu,
		uiVFOModeQuickMenu,
		menuChannelDetails,
		menuFirmwareInfoScreen,
#if !defined(PLATFORM_GD77S)
		menuAPRSOptions,
#endif
		menuDigitalModes,
		// *** Add new menus to be accessed using quickkey (ID: 0..31) above this line ***
		uiMessageBox,
		menuHotspotMode,
		uiCPS,
		menuNumericalEntry,
		menuTxScreen,
		uiSplashScreen,
		uiPowerOff,
		uiVFOMode,
		uiChannelMode,
		menuLockScreen,
		menuPrivateCall,
		menuContactDetails, // Contact New
#if defined(HAS_COLOURS)
		menuThemeItemsBrowser,
		menuColourPicker,
#endif
		menuSelectiveCall5Tone,
		menuMorse,
		menuFoxHunt,
		menuGamesRemoved, // MENU_GAMES to UI_GAME_SCORES: the games were removed,
		menuGamesRemoved, // the slots are kept so that no menu number moves
		menuGamesRemoved,
		menuGamesRemoved,
		menuGamesRemoved,
		menuGamesRemoved,
		menuGamesRemoved,
		menuMorseLog,
		menuAPRSLog,
		menuAPRSSend,
		menuMorseTrain,
		menuAPRSWhatsApp,
		menuAPRSEmail,
		menuUserManual,
		menuChannelZone,
		menuDMRFinder,
		menuP25Test,
		menuCloseCall,
		menuAbOptions,
		menuKeyShortcuts,
		menuAprsAuto,
		menuHelp,
		menuQuickPanel,
		menuBattery,
		menuNetReminder,
		menuScanPriority,
		menuDmrAes,
		menuWiresx,
		menuRepeaters,
		menuAprsInbox,
		menuAprsDigiSet,
		menuAprsDigi,
		menuSstv,
		menuDmrSms,
		menuDmrSmsWrite,
		menuDmrSmsNew,
		menuAPRSNew,
		menuDisplayMenuList, // MENU_GROUP_CHANNEL
		menuDisplayMenuList, // MENU_GROUP_LOGS
		menuDisplayMenuList, // MENU_GROUP_TOOLS
		menuDisplayMenuList, // MENU_GROUP_APRS
		menuDisplayMenuList, // MENU_GROUP_GPS
		menuDisplayMenuList, // MENU_GROUP_DISPLAY
		menuDisplayMenuList, // MENU_GROUP_RADIO
		menuDisplayMenuList, // MENU_GROUP_SYSTEM
};

// This table is indexed by the MENU_SCREENS enum, and nothing about a mismatch
// shows up at compile time - the screen simply jumps through whatever entry
// happens to sit at that index, which is a hard fault. Adding a screen means
// adding to both, in the same place; this catches forgetting one of them.
_Static_assert(((sizeof(menuFunctions) / sizeof(menuFunctions[0])) == NUM_MENU_ENTRIES),
		"menuFunctions[] and the MENU_SCREENS enum are out of step");

// The run-time part of the menu table (it was in the table, in RAM, 16 bytes a screen): the exit callback is the
// screen's at one place on the stack (it is cleared each time a screen opens and set again by the screen), the
// list position is kept per screen so a screen opens again where it was left
static struct
{
	menuExitCallback_t exitCallback;
	void *data;
} menuExit[16];// as menuDataGlobal.controlData.stack[]
static int16_t menuLastItemIndex[NUM_MENU_ENTRIES];

_Static_assert((sizeof(menuExit) / sizeof(menuExit[0])) == (sizeof(menuDataGlobal.controlData.stack) / sizeof(menuDataGlobal.controlData.stack[0])),
		"menuExit[] and the menu stack are out of step");

// The stack can hold MENU_EMPTY (-1: the start-up failure screen); that has no entry
static int16_t *menuLastItemIndexOf(int menuNumber)
{
	static int16_t none;

	return (((menuNumber >= 0) && (menuNumber < NUM_MENU_ENTRIES)) ? &menuLastItemIndex[menuNumber] : &none);
}

static void menuSystemCheckForFirstEntryAudible(menuStatus_t status)
{
	if (nonVolatileSettings.audioPromptMode >= AUDIO_PROMPT_MODE_BEEP)
	{
		// If VP is currently playing, we should not set the next beep, otherwise it
		// will be played at the wrong time (e.g  entering TG/PC input window, ACK beep will be
		// played on the next beep playback event
		if ((nonVolatileSettings.audioPromptMode >= AUDIO_PROMPT_MODE_VOICE_THRESHOLD) && voicePromptsIsPlaying())
		{
			return;
		}

		if (status & MENU_STATUS_ERROR)
		{
			nextKeyBeepMelody = (int16_t *)MELODY_ERROR_BEEP;
		}
		else if (((status & MENU_STATUS_LIST_TYPE) && (menuDataGlobal.currentItemIndex == 0)) || (status & MENU_STATUS_FORCE_FIRST))
		{
			nextKeyBeepMelody = (int16_t *)MELODY_KEY_BEEP_FIRST_ITEM;
		}
		else if (status & MENU_STATUS_INPUT_TYPE)
		{
			nextKeyBeepMelody = (int16_t *)MELODY_ACK_BEEP;
		}
	}
}

static bool pageChanged = false;

void menuPageSetChanged(bool changed)
{
	pageChanged = changed;
}

bool menuPageIsChanged(void)
{
	switch (menuSystemGetCurrentMenuNumber())
	{
		case MENU_GENERAL:
		case MENU_RADIO:
		case MENU_DISPLAY:
		case MENU_SOUND:
		case MENU_DIGITAL_MODES:
		{
			settingsStruct_t now;

			if (pageChanged || (originalNonVolatileSettings.magicNumber == 0xDEADBEEF))
			{
				return pageChanged;
			}
			// The GPS writes the position in there by itself
			memcpy(&now, &nonVolatileSettings, sizeof(now));
			now.locationLat = originalNonVolatileSettings.locationLat;
			now.locationLon = originalNonVolatileSettings.locationLon;
			return (memcmp(&originalNonVolatileSettings, &now, sizeof(now)) != 0);
		}

		case MENU_APRS:
		case MENU_CHANNEL_DETAILS:
		case UI_AB_OPTIONS:
		case UI_KEY_SHORTCUTS:
		case UI_APRS_AUTO:
		case UI_BATTERY:
		case UI_NET_REMINDER:
		case UI_SCAN_PRIORITY:
		case UI_DMR_AES:
		case UI_APRS_DIGI_SET:
			return pageChanged;

		default:
			return false;
	}
}

void menuPageTellDropped(int menu)
{
	uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, 2000, ((menu == MENU_CHANNEL_DETAILS) ?
			LANG7("Kaydedilmedi\nYe\226il tu\226 uygular", "Not saved\nGreen applies", "No guardado\nVerde aplica", "\315\345 \361\356\365\360\340\355\345\355\356\n\307\345\353\270\355\340\377 \357\360\350\354\345\355\377\345\362", "Verworfen\nGr\374n \374bernimmt", "Non enregistr\351\nVert applique", "N\343o salvo\nVerde aplica", "Nie zapisano\nZielony stosuje", "Non salvato\nVerde applica") :
			LANG7("Kaydedilmedi\nYe\226il tu\226 kaydeder", "Not saved\nGreen saves", "No guardado\nVerde guarda", "\315\345 \361\356\365\360\340\355\345\355\356\n\307\345\353\270\355\340\377 \361\356\365\360\340\355\377\345\362", "Verworfen\nGr\374n speichert", "Non enregistr\351\nVert enregistre", "N\343o salvo\nVerde salva", "Nie zapisano\nZielony zapisuje", "Non salvato\nVerde salva")), true);
}

static void menuSystemPushMenuFirstRun(void)
{
	uiEvent_t ev = { .buttons = 0, .keys = NO_KEYCODE, .rotary = 0, .function = 0, .events = NO_EVENT, .hasEvent = false, .time = ticksGetMillis() };
	menuStatus_t status;

	if (uiNotificationIsVisible() && uiNotificationHasTimedOut())
	{
		uiNotificationHide(false);
	}

	// Due to QuickKeys, menu list won't go through menuDisplayMenuList() first, so those
	// two members won't get always initialized. Hence, we need to tag them as uninitialized,
	// and check if they got initialized after entering a menu.
	menuDataGlobal.numItems = INT32_MIN;
	pageChanged = false;
	menuDataGlobal.currentMenuList = NULL;
	menuDataGlobal.currentItemIndex = (*menuLastItemIndexOf(menuDataGlobal.controlData.stack[menuDataGlobal.controlData.stackPosition]));
	menuExit[menuDataGlobal.controlData.stackPosition].exitCallback = NULL;
	menuExit[menuDataGlobal.controlData.stackPosition].data = NULL;
	displayLightTrigger(false);

	// This only happens when on Cal Data or Flash init errors.
	if (menuDataGlobal.controlData.stack[menuDataGlobal.controlData.stackPosition] == MENU_EMPTY)
	{
		status = MENU_STATUS_SUCCESS;
		displayClearBuf();
		displayPrintCentered(((DISPLAY_SIZE_Y - FONT_SIZE_3_HEIGHT) >> 1), globalFailureMessage, FONT_SIZE_3);
		displayRender();
	}
	else
	{
		status = menuFunctions[menuDataGlobal.controlData.stack[menuDataGlobal.controlData.stackPosition]](&ev, true);
	}

	if (menuDataGlobal.numItems == INT32_MIN)
	{
		menuDataGlobal.numItems = ((menuDataGlobal.data[menuDataGlobal.controlData.stack[menuDataGlobal.controlData.stackPosition]] != NULL) ? menuDataGlobal.data[menuDataGlobal.controlData.stack[menuDataGlobal.controlData.stackPosition]]->numItems : 0);
	}

	if (menuDataGlobal.currentMenuList == NULL)
	{
		menuDataGlobal.currentMenuList = ((menuDataGlobal.data[menuDataGlobal.controlData.stackPosition] != NULL) ? (menuItemNewData_t *)menuDataGlobal.data[menuDataGlobal.controlData.stackPosition]->items : NULL);
	}

	if (menuDataGlobal.currentItemIndex > menuDataGlobal.numItems)
	{
		menuDataGlobal.currentItemIndex = 0;
	}
	menuSystemCheckForFirstEntryAudible(status);
}

int menuSystemGetLastItemIndex(int stackPos)
{
	if ((stackPos >= 0) && (stackPos <= menuDataGlobal.controlData.stackPosition))
	{
		return (*menuLastItemIndexOf(menuDataGlobal.controlData.stack[stackPos]));
	}

	return -1;
}

void menuSystemRegisterExitCallback(menuExitCallback_t f, void *data)
{
	menuExit[menuDataGlobal.controlData.stackPosition].exitCallback = f;
	menuExit[menuDataGlobal.controlData.stackPosition].data = data;
}

void menuSystemPushNewMenu(int menuNumber)
{
	if (menuDataGlobal.controlData.stackPosition < 15)
	{
		keyboardReset();
		(*menuLastItemIndexOf(menuDataGlobal.controlData.stack[menuDataGlobal.controlData.stackPosition])) = menuDataGlobal.currentItemIndex;
		menuDataGlobal.controlData.stackPosition++;
		menuDataGlobal.controlData.stack[menuDataGlobal.controlData.stackPosition] = menuNumber;
#if defined(PLATFORM_MD9600)
		if ((menuNumber != UI_VFO_MODE) && (menuNumber != UI_CHANNEL_MODE))
		{
			uiDataGlobal.sk2latched = false;
		}
#endif
		menuSystemPushMenuFirstRun();
	}
}

void menuSystemCallExitCallback(void)
{
	if (menuExit[menuDataGlobal.controlData.stackPosition].exitCallback != NULL)
	{
		menuExit[menuDataGlobal.controlData.stackPosition].exitCallback(menuExit[menuDataGlobal.controlData.stackPosition].data);
		menuExit[menuDataGlobal.controlData.stackPosition].exitCallback = NULL;
		menuExit[menuDataGlobal.controlData.stackPosition].data = NULL;
	}
}

void menuSystemPopPreviousMenu(void)
{
	keyboardReset();

	(*menuLastItemIndexOf(menuDataGlobal.controlData.stack[menuDataGlobal.controlData.stackPosition])) = menuDataGlobal.currentItemIndex;

	menuSystemCallExitCallback();

	// Clear stackPosition + 1 menu trace
	if (menuDataGlobal.controlData.stackPosition < 15)
	{
		menuDataGlobal.controlData.stack[menuDataGlobal.controlData.stackPosition + 1] = MENU_EMPTY;
	}

	// Avoid crashing if something goes wrong.
	if (menuDataGlobal.controlData.stackPosition > 0)
	{
		menuDataGlobal.controlData.stackPosition -= 1;
	}
	menuSystemPushMenuFirstRun();
}

void menuSystemPopAllAndDisplayRootMenu(void)
{
	keyboardReset();

	(*menuLastItemIndexOf(menuDataGlobal.controlData.stack[menuDataGlobal.controlData.stackPosition])) = menuDataGlobal.currentItemIndex;

	while (menuDataGlobal.controlData.stackPosition >= 1)
	{
		menuSystemCallExitCallback();
		menuDataGlobal.controlData.stackPosition--;
	}

	// MENU_EMPTY is equal to -1 (0xFFFFFFFF), hence the following works, even if it's an int32_t array
	memset(&menuDataGlobal.controlData.stack[1], MENU_EMPTY, sizeof(menuDataGlobal.controlData.stack) - sizeof(int));
	menuDataGlobal.controlData.stackPosition = 0;
	menuSystemPushMenuFirstRun();
}

void menuSystemPopAllAndDisplaySpecificRootMenu(int newRootMenu, bool resetKeyboard)
{
	if (resetKeyboard)
	{
		keyboardReset();
	}

	(*menuLastItemIndexOf(menuDataGlobal.controlData.stack[menuDataGlobal.controlData.stackPosition])) = menuDataGlobal.currentItemIndex;

	while (menuDataGlobal.controlData.stackPosition >= 1)
	{
		menuSystemCallExitCallback();
		menuDataGlobal.controlData.stackPosition--;
	}

	// MENU_EMPTY is equal to -1 (0xFFFFFFFF), hence the following works, even if it's an int32_t array
	memset(&menuDataGlobal.controlData.stack[1], MENU_EMPTY, sizeof(menuDataGlobal.controlData.stack) - sizeof(int));
	menuDataGlobal.controlData.stack[0] = newRootMenu;
	menuDataGlobal.controlData.stackPosition = 0;
	menuSystemPushMenuFirstRun();
}

void menuSystemSetCurrentMenu(int menuNumber)
{
	keyboardReset();
	menuDataGlobal.controlData.stack[menuDataGlobal.controlData.stackPosition] = menuNumber;
	menuSystemPushMenuFirstRun();
}

int menuSystemGetCurrentMenuNumber(void)
{
	return menuDataGlobal.controlData.stack[menuDataGlobal.controlData.stackPosition];
}

int menuSystemGetPreviousMenuNumber(void)
{
	if (menuDataGlobal.controlData.stackPosition >= 1)
	{
		return menuDataGlobal.controlData.stack[menuDataGlobal.controlData.stackPosition - 1];
	}

	return MENU_ANY;
}

int menuSystemGetPreviouslyPushedMenuNumber(bool keepIt)
{
	if (menuDataGlobal.controlData.stackPosition < 15)
	{
		int m = menuDataGlobal.controlData.stack[menuDataGlobal.controlData.stackPosition + 1];

		if (keepIt == false)
		{
			menuDataGlobal.controlData.stack[menuDataGlobal.controlData.stackPosition + 1] = MENU_EMPTY;
		}
		return m;
	}

	return MENU_EMPTY;
}

int menuSystemGetRootMenuNumber(void)
{
	return menuDataGlobal.controlData.stack[0];
}

static void menuSystemPreProcessEvent(uiEvent_t *ev)
{
#if defined(PLATFORM_GD77) || defined(PLATFORM_GD77S) || defined(PLATFORM_DM1801) || defined(PLATFORM_DM1801A) || defined(PLATFORM_RD5R)
	if (ev->hasEvent || ((uiDataGlobal.displayQSOState == QSO_DISPLAY_CALLER_DATA) && (nonVolatileSettings.backlightMode != BACKLIGHT_MODE_BUTTONS)))
	{
		if ((ev->events & SYNTHETIC_EVENT) == 0)
		{
			displayLightTrigger(true);
		}
	}
#else // ! MK22
	if (ev->hasEvent)
	{
		if ((!trxIsTransmitting) || (menuSystemGetCurrentMenuNumber() == MENU_CALIBRATION))
		{
			int currentMenu = menuSystemGetCurrentMenuNumber();

			if ((currentMenu != UI_CHANNEL_MODE) && (currentMenu != UI_VFO_MODE))
			{
				if ((currentMenu == MENU_NUMERICAL_ENTRY) && (trxGetMode() == RADIO_MODE_ANALOG))
				{
					switch(ev->keys.key)
					{
						case KEY_UP:
							ev->keys.key = KEY_RED;
							break;
					}
				}
				else
				{
					switch(ev->keys.key)
					{
#if defined(PLATFORM_MDUV380) || defined(PLATFORM_MD380) || defined(PLATFORM_MD9600)
						case KEY_ROTARY_INCREMENT:
							ev->keys.key = KEY_RIGHT;
							break;
						case KEY_ROTARY_DECREMENT:
							ev->keys.key = KEY_LEFT;
							break;
#endif
#if defined(PLATFORM_MD9600)
						case KEY_B:
							ev->keys.key = KEY_RIGHT;
							break;
						case KEY_C:
							ev->keys.key = KEY_LEFT;
							break;
						case KEY_A:
							ev->keys.key = KEY_RED;
							break;
#endif
						case KEY_FRONT_UP:
							ev->keys.key = KEY_UP;
							break;
						case KEY_FRONT_DOWN:
							ev->keys.key = KEY_DOWN;
							break;
					}
				}
			}
			else
			{
#if defined(PLATFORM_MD9600) || !defined(PLATFORM_RT84_DM1701) // This block is for MD9600, MDUV380 or MD380
				switch(ev->keys.key)
				{
#if ! (defined(PLATFORM_RT84_DM1701) || defined(PLATFORM_MD2017) || defined(PLATFORM_MD9600))
					case KEY_UP:
						ev->keys.key = KEY_LEFT;
						break;
					case KEY_DOWN:
						ev->keys.key = KEY_RIGHT;
						break;
#elif defined(PLATFORM_MD2017)
					// The two following events are possibly issued from the Trackball, check that and convert if needed
					case KEY_UP:
						// In Channel and VFO, KEY_UP has to be remapped to KEY_FONT_UP
						if (ev->keys.event == (KEY_MOD_UP | KEY_MOD_PRESS))
						{
							ev->keys.key = KEY_FRONT_UP;
						}
						break;
					case KEY_DOWN:
						// In Channel and VFO, KEY_DOWN has to be remapped to KEY_FONT_DOWN
						if (ev->keys.event == (KEY_MOD_UP | KEY_MOD_PRESS))
						{
							ev->keys.key = KEY_FRONT_DOWN;
						}
						break;
#endif
#if defined(PLATFORM_MD9600)
					case KEY_B:
						ev->keys.key = KEY_RIGHT;
						break;
					case KEY_C:
						ev->keys.key = KEY_LEFT;
						break;
					case KEY_A:
						ev->keys.key = KEY_RED;
						break;
					case KEY_ROTARY_INCREMENT:
						ev->keys.key = KEY_UP;
						break;
					case KEY_ROTARY_DECREMENT:
						ev->keys.key = KEY_DOWN;
						break;
					case KEY_FRONT_UP:
						if ((ev->keys.event & (KEY_MOD_DOWN | KEY_MOD_LONG)) == (KEY_MOD_DOWN | KEY_MOD_LONG))
						{
							ev->keys.key = KEY_UP;
						}
						else
						{
							ev->keys.key = KEY_RIGHT;
						}
						break;
					case KEY_FRONT_DOWN:
						if ((ev->keys.event & (KEY_MOD_DOWN | KEY_MOD_LONG)) == (KEY_MOD_DOWN | KEY_MOD_LONG))
						{
							ev->keys.key = KEY_DOWN;
						}
						else
						{
							ev->keys.key = KEY_LEFT;
						}
						break;
#endif
#if defined(PLATFORM_MD9600) || !defined(PLATFORM_RT84_DM1701)
				}
#endif
#endif
			}
		}

		if ((ev->events & SYNTHETIC_EVENT) == 0)
		{
			displayLightTrigger(true);
		}
	}
	else
	{
		if (((uiDataGlobal.displayQSOState == QSO_DISPLAY_CALLER_DATA) && (nonVolatileSettings.backlightMode != BACKLIGHT_MODE_BUTTONS)) )
		{
			displayLightTrigger(true);
		}
	}
#endif // ! MK22
}

static void menuSystemPostProcessEvent(uiEvent_t *ev)
{
	if (uiDataGlobal.displayQSOState == QSO_DISPLAY_CALLER_DATA)
	{
		uiDataGlobal.displayQSOState = QSO_DISPLAY_IDLE;
	}
}

void menuSystemCallCurrentMenuTick(uiEvent_t *ev)
{
	menuStatus_t status;

	menuSystemPreProcessEvent(ev);

	// Red out of a settings page with something changed: said afterwards, over the menu it went back to
	int page = menuSystemGetCurrentMenuNumber();
	int depth = menuDataGlobal.controlData.stackPosition;
	bool dropping = ((ev->events & KEY_EVENT) && KEYCHECK_SHORTUP(ev->keys, KEY_RED) && (menuDataGlobal.menuOptionsTimeout == 0) && menuPageIsChanged());

	if (menuDataGlobal.controlData.stack[menuDataGlobal.controlData.stackPosition] == MENU_EMPTY)
	{
		status = MENU_STATUS_SUCCESS;
		displayClearBuf();
		displayPrintCentered(((DISPLAY_SIZE_Y - FONT_SIZE_3_HEIGHT) >> 1), globalFailureMessage, FONT_SIZE_3);
		displayRender();
	}
	else
	{
		status = menuFunctions[menuDataGlobal.controlData.stack[menuDataGlobal.controlData.stackPosition]](ev, false);
	}

	if (dropping && (menuDataGlobal.controlData.stackPosition < depth))
	{
		menuPageTellDropped(page);
	}

	menuSystemPostProcessEvent(ev);

	if (ev->hasEvent)
	{
		menuSystemCheckForFirstEntryAudible(status);
	}
}

void displayLightTrigger(bool fromKeyEvent)
{
	// BACKLIGHT_MODE_MANUAL is handled in main.c
	if ((menuSystemGetCurrentMenuNumber() != UI_TX_SCREEN) &&
			(((nonVolatileSettings.backlightMode == BACKLIGHT_MODE_AUTO) || (nonVolatileSettings.backlightMode == BACKLIGHT_MODE_SQUELCH))
					|| ((nonVolatileSettings.backlightMode == BACKLIGHT_MODE_BUTTONS) && fromKeyEvent)))
	{
		menuDataGlobal.lightTimer = nonVolatileSettings.backLightTimeout * 1000;

		displayEnableBacklight(true, nonVolatileSettings.displayBacklightPercentageOff);
	}
}

// use -1 to force LED on all the time
void displayLightOverrideTimeout(int timeout)
{
	int prevTimer = menuDataGlobal.lightTimer;

	menuDataGlobal.lightTimer = timeout;

	if ((nonVolatileSettings.backlightMode == BACKLIGHT_MODE_AUTO) || (nonVolatileSettings.backlightMode == BACKLIGHT_MODE_SQUELCH))
	{
		// Backlight is OFF, or timeout override (-1) as just been set
		if ((displayIsBacklightLit() == false) || ((timeout == -1) && (prevTimer != -1)))
		{
			displayEnableBacklight(true,nonVolatileSettings.displayBacklightPercentageOff);
		}
	}
}

void menuSystemInit(time_t_custom UTCdateTimeInSecs)
{
	uiEvent_t ev = { .buttons = 0, .keys = NO_KEYCODE, .rotary = 0, .function = 0, .events = NO_EVENT, .hasEvent = false, .time = ticksGetMillis() };

	uiSetUTCDateTimeInSecs(UTCdateTimeInSecs);

	menuDataGlobal.lightTimer = -1;
	menuDataGlobal.controlData.stack[menuDataGlobal.controlData.stackPosition] = UI_SPLASH_SCREEN;// set the very first screen as the splash screen
	menuDataGlobal.currentItemIndex = 0;

	if ((nonVolatileSettings.backlightMode == BACKLIGHT_MODE_MANUAL) ||
			(nonVolatileSettings.backlightMode == BACKLIGHT_MODE_BUTTONS) ||
			(nonVolatileSettings.backlightMode == BACKLIGHT_MODE_SQUELCH))
	{
		if (nonVolatileSettings.displayBacklightPercentageOff > 0)
		{
			displayEnableBacklight(false, nonVolatileSettings.displayBacklightPercentageOff);
		}
	}
	else
	{
		displayLightTrigger(false);
	}

	menuFunctions[menuDataGlobal.controlData.stack[menuDataGlobal.controlData.stackPosition]](&ev, true);// Init and display this screen
}

void menuSystemLanguageHasChanged(void)
{
	// Force full update of menuChannelMode() on next call (if isFirstRun arg. is true)
	if (menuSystemGetRootMenuNumber() == UI_CHANNEL_MODE)
	{
		uiChannelModeColdStart();
	}
}

// The main menu: twelve groups, in the order of the keys of the live keypad
// (1-9, *, 0, #). Each screen is in one group only; the full old Options list
// is still there, under System. No menu number changed, so the QuickKeys saved
// before still open the same screens.
const menuItemNewData_t mainMenuItems[] =
{
	{ 282, MENU_GROUP_CHANNEL   },// grpChannel
	{   6, MENU_CONTACTS_MENU   },
	{ 275, MENU_GROUP_LOGS      },// aprsLog ("Kayitlar")
	{ 283, MENU_GROUP_TOOLS     },// grpTools
	{ 284, MENU_GROUP_APRS      },// grpAprs
	{ 285, MENU_GROUP_GPS       },// grpGps
	{ 173, MENU_SATELLITE       },
	{ 286, MENU_SOUND           },// grpSound
	{ 287, MENU_GROUP_DISPLAY   },// grpDisplay
	{ 288, MENU_GROUP_RADIO     },// grpRadio
	{ 289, MENU_GROUP_SYSTEM    },// grpSystem
	{ 297, UI_HELP              },// help (the user manual is in it)
};

static const menuItemNewData_t groupChannelItems[] =
{
	{   3, MENU_ZONE_LIST       },
	{  12, MENU_CHANNEL_DETAILS },
	{ 303, UI_REPEATERS         },// repeaters
	{ 277, UI_CHANNEL_ZONE      },// channelZone: new zone/channel, edit zones, call sign, password
};

static const menuItemNewData_t groupLogsItems[] =
{
	{   7, MENU_LAST_HEARD      },
	{ 290, UI_APRS_LOG          },// logBook: APRS, call, listening and Morse logs
};

static const menuItemNewData_t groupToolsItems[] =
{
	{   4, MENU_RSSI_SCREEN        },
	{ 291, UI_SELECTIVE_CALL_5TONE },// FM only (menuDisplayMenuList.c checks it)
	{ 292, UI_DMR_FINDER           },// DMR only
	{ 306, UI_DMR_SMS              },// dmrSms
	{ 293, UI_MORSE                },// FM only
	{ 294, UI_FOX_HUNT             },// FM only
	{ 298, UI_SSTV                 },// tunes the radio itself
};

static const menuItemNewData_t groupAprsItems[] =
{
	{ 290, UI_APRS_LOG          },// the stations, and from there (*) messages
	{ 301, UI_APRS_INBOX        },// aprsInbox
	{ 296, UI_APRS_AUTO         },// aprsAuto
	{ 302, UI_APRS_DIGI         },// aprsDigi
#if !defined(PLATFORM_GD77S)
	{ 257, MENU_APRS            },
#endif
};

static const menuItemNewData_t groupGpsItems[] =
{
#if defined(HAS_GPS)
	{ 195, MENU_GPS             },
#endif
	{ 150, MENU_RADIO_INFOS     },// the clock and the date are set there
	{ 299, UI_NET_REMINDER      },// netReminder
};

static const menuItemNewData_t groupDisplayItems[] =
{
	{  10, MENU_DISPLAY         },
	{  13, MENU_LANGUAGE        },
#if defined(HAS_COLOURS)
	{ 218, MENU_THEME           },
#endif
};

static const menuItemNewData_t groupRadioItems[] =
{
	{ 281, UI_AB_OPTIONS        },
	{ 295, UI_KEY_SHORTCUTS     },// keyShortcuts
	{   5, UI_BATTERY           },// battery
	{ 300, UI_SCAN_PRIORITY     },// scanPriority
	{ 191, MENU_RADIO           },
	{ 190, MENU_GENERAL         },
	{ 280, MENU_DIGITAL_MODES   },
	{ 305, UI_WIRESX            },// wiresx
	{ 304, UI_DMR_AES           },// dmrAes
};

static const menuItemNewData_t groupSystemItems[] =
{
	{ 150, MENU_RADIO_INFOS     },
	{   8, MENU_FIRMWARE_INFO   },
	{   9, MENU_OPTIONS         },// every settings page, as before
	{ 206, MENU_CALIBRATION     },// last: it can spoil the transmitter
};

#define MENU_GROUP_LIST(name, list) const menuItemsList_t name = { .numItems = (sizeof(list) / sizeof(list[0])), .items = list }
MENU_GROUP_LIST(menuDataGroupChannel, groupChannelItems);
MENU_GROUP_LIST(menuDataGroupLogs, groupLogsItems);
MENU_GROUP_LIST(menuDataGroupTools, groupToolsItems);
MENU_GROUP_LIST(menuDataGroupAprs, groupAprsItems);
MENU_GROUP_LIST(menuDataGroupGps, groupGpsItems);
MENU_GROUP_LIST(menuDataGroupDisplay, groupDisplayItems);
MENU_GROUP_LIST(menuDataGroupRadio, groupRadioItems);
MENU_GROUP_LIST(menuDataGroupSystem, groupSystemItems);

#define MENU_STRING_INDEX(field) ((__builtin_offsetof(stringsTable_t, field) - __builtin_offsetof(stringsTable_t, LANGUAGE_NAME)) / LANGUAGE_TEXTS_LENGTH)
_Static_assert(MENU_STRING_INDEX(grpChannel) == 282, "stringsTable_t.grpChannel is not string 282 - a menu would show the wrong label");
_Static_assert(MENU_STRING_INDEX(grpTools) == 283, "stringsTable_t.grpTools is not string 283 - a menu would show the wrong label");
_Static_assert(MENU_STRING_INDEX(grpAprs) == 284, "stringsTable_t.grpAprs is not string 284 - a menu would show the wrong label");
_Static_assert(MENU_STRING_INDEX(grpGps) == 285, "stringsTable_t.grpGps is not string 285 - a menu would show the wrong label");
_Static_assert(MENU_STRING_INDEX(grpSound) == 286, "stringsTable_t.grpSound is not string 286 - a menu would show the wrong label");
_Static_assert(MENU_STRING_INDEX(grpDisplay) == 287, "stringsTable_t.grpDisplay is not string 287 - a menu would show the wrong label");
_Static_assert(MENU_STRING_INDEX(grpRadio) == 288, "stringsTable_t.grpRadio is not string 288 - a menu would show the wrong label");
_Static_assert(MENU_STRING_INDEX(grpSystem) == 289, "stringsTable_t.grpSystem is not string 289 - a menu would show the wrong label");
_Static_assert(MENU_STRING_INDEX(logBook) == 290, "stringsTable_t.logBook is not string 290 - a menu would show the wrong label");
_Static_assert(MENU_STRING_INDEX(toolFiveTone) == 291, "stringsTable_t.toolFiveTone is not string 291 - a menu would show the wrong label");
_Static_assert(MENU_STRING_INDEX(toolDmrFinder) == 292, "stringsTable_t.toolDmrFinder is not string 292 - a menu would show the wrong label");
_Static_assert(MENU_STRING_INDEX(toolMorse) == 293, "stringsTable_t.toolMorse is not string 293 - a menu would show the wrong label");
_Static_assert(MENU_STRING_INDEX(toolFoxHunt) == 294, "stringsTable_t.toolFoxHunt is not string 294 - a menu would show the wrong label");
_Static_assert(MENU_STRING_INDEX(aprsLog) == 275, "stringsTable_t.aprsLog is not string 275");

// The title of a group's list: its name in the main menu
const char *menuSystemGroupTitle(int menu)
{
	for (size_t i = 0; i < (sizeof(mainMenuItems) / sizeof(mainMenuItems[0])); i++)
	{
		if (mainMenuItems[i].menuNum == menu)
		{
			return (currentLanguage->LANGUAGE_NAME + (mainMenuItems[i].stringOffset * LANGUAGE_TEXTS_LENGTH));
		}
	}
	return NULL;
}

_Static_assert(((__builtin_offsetof(stringsTable_t, p25Test) - __builtin_offsetof(stringsTable_t, LANGUAGE_NAME)) / LANGUAGE_TEXTS_LENGTH) == 279,
		"stringsTable_t.p25Test is not string 279 - the main menu would show the wrong label");

// Main menu entries name their label by its position in the language table, not
// by field, so a new string has to land exactly at the number its entry gives.
// Checked here rather than trusted, because a mismatch is silent: the menu would
// just show some other label.
_Static_assert(((__builtin_offsetof(stringsTable_t, userManual) - __builtin_offsetof(stringsTable_t, LANGUAGE_NAME)) / LANGUAGE_TEXTS_LENGTH) == 276,
		"stringsTable_t.userManual is not string 276 - the main menu would show the wrong label");
_Static_assert(((__builtin_offsetof(stringsTable_t, channelZone) - __builtin_offsetof(stringsTable_t, LANGUAGE_NAME)) / LANGUAGE_TEXTS_LENGTH) == 277,
		"stringsTable_t.channelZone is not string 277 - the main menu would show the wrong label");

const menuItemsList_t menuDataMainMenu =
{
	.numItems = (sizeof(mainMenuItems) / sizeof(mainMenuItems[0])),
	.items = mainMenuItems
};

static const menuItemNewData_t contactMenuItems[] =
{
	{ 15,  MENU_CONTACT_LIST      },
	{ 139, MENU_DTMF_CONTACT_LIST },
	{ 14,  MENU_CONTACT_NEW       },
	{ 278, UI_CHANNEL_ZONE        },// stringsTable_t.fiveToneContacts; the screen sees it was opened from here
};
_Static_assert(((__builtin_offsetof(stringsTable_t, fiveToneContacts) - __builtin_offsetof(stringsTable_t, LANGUAGE_NAME)) / LANGUAGE_TEXTS_LENGTH) == 278,
		"stringsTable_t.fiveToneContacts is not string 278 - the Contacts menu would show the wrong label");

const menuItemsList_t menuDataContact =
{
	.numItems = (sizeof(contactMenuItems) / sizeof(contactMenuItems[0])),
	.items = contactMenuItems
};

static const menuItemNewData_t optionsMenuItems[] =
{
	{ 190, MENU_GENERAL         },
	{ 191, MENU_RADIO           },
	{ 280, MENU_DIGITAL_MODES   },// stringsTable_t.digitalModes ("Dijital Modlar")
	{  10, MENU_DISPLAY         },
	{  11, MENU_SOUND           },
	{  13, MENU_LANGUAGE        },
	{ 206, MENU_CALIBRATION     },
#if defined(HAS_COLOURS)
	{ 218, MENU_THEME           },
#endif
#if !defined(PLATFORM_GD77S)
	{ 257, MENU_APRS            },
#endif
	{ 281, UI_AB_OPTIONS        },// stringsTable_t.abListen
	{ 295, UI_KEY_SHORTCUTS     },// stringsTable_t.keyShortcuts
	{   5, UI_BATTERY           },// battery
	{ 299, UI_NET_REMINDER      },// netReminder
	{ 300, UI_SCAN_PRIORITY     },// scanPriority
};
_Static_assert(((__builtin_offsetof(stringsTable_t, abListen) - __builtin_offsetof(stringsTable_t, LANGUAGE_NAME)) / LANGUAGE_TEXTS_LENGTH) == 281,
		"stringsTable_t.abListen is not string 281 - the Options menu would show the wrong label");
_Static_assert(MENU_STRING_INDEX(help) == 297, "stringsTable_t.help is not string 297 - a menu would show the wrong label");
_Static_assert(MENU_STRING_INDEX(battery) == 5, "stringsTable_t.battery is not string 5 - a menu would show the wrong label");
_Static_assert(MENU_STRING_INDEX(dmrAes) == 304, "stringsTable_t.dmrAes is not string 304 - a menu would show the wrong label");
_Static_assert(MENU_STRING_INDEX(wiresx) == 305, "stringsTable_t.wiresx is not string 305 - a menu would show the wrong label");
_Static_assert(MENU_STRING_INDEX(dmrSms) == 306, "stringsTable_t.dmrSms is not string 306 - a menu would show the wrong label");
_Static_assert(MENU_STRING_INDEX(repeaters) == 303, "stringsTable_t.repeaters is not string 303 - a menu would show the wrong label");
_Static_assert((MENU_STRING_INDEX(aprsInbox) == 301) && (MENU_STRING_INDEX(aprsDigi) == 302), "stringsTable_t: aprsInbox and aprsDigi are not strings 301 and 302 - a menu would show the wrong label");
_Static_assert(MENU_STRING_INDEX(scanPriority) == 300, "stringsTable_t.scanPriority is not string 300 - a menu would show the wrong label");
_Static_assert(MENU_STRING_INDEX(netReminder) == 299, "stringsTable_t.netReminder is not string 299 - a menu would show the wrong label");
_Static_assert(MENU_STRING_INDEX(toolSstv) == 298, "stringsTable_t.toolSstv is not string 298 - a menu would show the wrong label");
_Static_assert(MENU_STRING_INDEX(aprsAuto) == 296, "stringsTable_t.aprsAuto is not string 296 - a menu would show the wrong label");
_Static_assert(MENU_STRING_INDEX(keyShortcuts) == 295, "stringsTable_t.keyShortcuts is not string 295 - a menu would show the wrong label");

_Static_assert(((__builtin_offsetof(stringsTable_t, digitalModes) - __builtin_offsetof(stringsTable_t, LANGUAGE_NAME)) / LANGUAGE_TEXTS_LENGTH) == 280,
		"stringsTable_t.digitalModes is not string 280 - the Options menu would show the wrong label");
_Static_assert(MENU_DIGITAL_MODES < 32, "MENU_DIGITAL_MODES does not fit a quickkey");

const menuItemsList_t menuDataOptions =
{
	.numItems = (sizeof(optionsMenuItems) / sizeof(optionsMenuItems[0])),
	.items = optionsMenuItems
};

// The colour menus (TA8BMO), with the colour channel screen: every list that
// goes through menuDisplayTitle() and menuDisplayEntry() takes this look. Colours
// come from uiUtilityScreenColour(), so they show the same in inverse video, and
// "Screen: Classic" brings back the theme's own menu colours.
void menuDisplayTitle(const char *title)
{
	themeItem_t fgItem, bgItem;

	displayThemeGetForegroundAndBackgroundItems(&fgItem, &bgItem);

	if (uiUtilityNewScreen())
	{
		int menu = menuSystemGetCurrentMenuNumber();

		if (umSettingsMenu(menu))
		{
			umClear();
		}
		umTitle(umMenuTitle(menu, title));

		displayThemeApply(fgItem, bgItem);
		return;
	}

#if defined(HAS_COLOURS)
	displayThemeApply(THEME_ITEM_BG_MENU_NAME, THEME_ITEM_COLOUR_NONE);
	displayFillRect(0, 0, DISPLAY_SIZE_X, 14, false);
#endif

	displayThemeApply(THEME_ITEM_FG_DECORATION, THEME_ITEM_BG);
	displayDrawFastHLine(0, 13, DISPLAY_SIZE_X, true);

	displayThemeApply(THEME_ITEM_FG_MENU_NAME, THEME_ITEM_BG);
	displayPrintCore(0, 3, title, FONT_SIZE_2, TEXT_ALIGN_CENTER, false);

	displayThemeApply(fgItem, bgItem);
}

static int nsListTop = 0;
static int nsListSelRow = 0;
static int nsListMenu = -1;   // the menu these were worked out for, see nsListRow()
static int nsListCount = -1;

// The settings pages, where the selected row is a card and five rows are shown
// instead of seven.
#define NS_CARD_ROWS        SCR_SEL(5, 4)
// The bottom of a list says what Green and Red do: one row less. Always with something changed on a settings page
#define NS_FOOT             ((menuDataGlobal.menuOptionsSetQuickkey == 0) && (digModesKeyLabels() || nsPageChanged()))
#define NS_LIST_ROWS        (MENU_MAX_DISPLAYED_ENTRIES - (digModesKeyLabels() ? 1 : 0))
#define NS_CARD_ROWS_NOW    (NS_CARD_ROWS - ((digModesKeyLabels() || menuPageIsChanged()) ? 1 : 0))
#define NS_CARD_ROW_HEIGHT  SCR_SEL(18, 19)
#define NS_CARD_EXTRA       23 // what the card is taller than a row

static bool nsCardList(void)
{
	int menu = menuSystemGetCurrentMenuNumber();

	return ((nsListMenu == menu) && umSettingsMenu(menu));
}

static bool nsPageChanged(void)
{
	return (nsCardList() && menuPageIsChanged());
}

static void nsListFoot(void)
{
	bool changed = nsPageChanged();

	displaySetCyrillic(languageIsRussian()); // the language list draws its rows in their own letters
	umFoot((changed ? LANG7("Kaydet", "Save", "Guardar", "\321\356\365\360\340\355\350\362\374", "Speichern", "Enregistrer", "Salvar", "Zapisz", "Salva") :
					LANG7("Tamam", "OK", "OK", "OK", "OK", "OK", "OK", "OK", "OK")),
			(changed ? LANG7("Vazge\347", "Discard", "Descartar", "\316\362\354\345\355\340", "Verwerfen", "Annuler", "Descartar", "Odrzu\202", "Annulla") :
					LANG7("Geri", "Back", "Atr\341s", "\315\340\347\340\344", "Zur\374ck", "Retour", "Voltar", "Wstecz", "Indietro")));
}

// A thin scroll bar at the right edge, for lists longer than the screen. Only
// lists that keep menuDataGlobal.numItems get one; it is 0 in the screens that
// count their rows themselves (it is reset whenever a menu is entered).
static void menuDisplayScrollBar(void)
{
	const int16_t top = 16;
	const int rows = NS_LIST_ROWS;
	const int16_t h = (DISPLAY_SIZE_Y - top - ((rows < MENU_MAX_DISPLAYED_ENTRIES) ? 14 : 0));
	int n = menuDataGlobal.numItems;
	int idx = menuDataGlobal.currentItemIndex;
	int16_t th;
	uint16_t bg;
	uint16_t fg;

	if (n <= rows)
	{
		return;
	}

	idx = ((idx < 0) ? 0 : ((idx >= n) ? (n - 1) : idx));
	th = (int16_t) ((h * rows) / n);
	th = ((th < 8) ? 8 : th);

	displayThemeResetToDefault();
	displayGetForegroundAndBackgroundColours(&fg, &bg);
	displaySetForegroundAndBackgroundColours(uiUtilityScreenColour(0x1A2236U, 0xE0E4EAU), bg);
	displayFillRect(157, top, 2, h, false);
	displaySetForegroundAndBackgroundColours(uiUtilityScreenColour(0x4FD8FFU, 0x0068A0U), bg);
	displayFillRect(157, (top + (((h - th) * idx) / (n - 1))), 2, th, false);
}

// One row of a list on the colour menus. "Label:Value" rows (the settings
// lists, where optStart points just past the colon) get the value pushed to
// the right edge in its own colour; rows with a layout of their own - the APRS
// list, the logs - keep it, only recoloured. optStart < 0 rows are told apart
// by colour (the channels of a zone, for one), so they keep a colour of their own.
static void menuDisplayEntryColour(int loopOffset, int focusedItem, bool focused, const char *entryText, int32_t optStart)
{
	const int16_t y = menuEntryY(loopOffset);
	const int16_t textX = DISPLAY_X_POS_MENU_TEXT_OFFSET;
	char part[SCREEN_LINE_BUFFER_SIZE * 2];
	int len = (int) strlen(entryText);
	// Not in the contact details: the TG/ID number is typed into its row with a
	// cursor placed by character count from the start of the row (menuUpdateCursor),
	// which a value moved to the right edge would leave behind.
	bool split = ((optStart > 0) && (optStart < len) && (entryText[optStart - 1] == ':') &&
			(menuSystemGetCurrentMenuNumber() != MENU_CONTACT_DETAILS) && (menuSystemGetCurrentMenuNumber() != MENU_CONTACT_NEW));
	uint32_t labelColour, valueColour;

	if (focused)
	{
		// A list that draws its rows by itself (without menuGetMenuOffset()) got the count of the menu before it
		int count = ((nsListMenu == menuSystemGetCurrentMenuNumber()) ? nsListCount : menuDataGlobal.numItems);

		if (count > focusedItem)
		{
			umListCounter(focusedItem, count);
		}
	}

	if (nsCardList())
	{
		// The settings pages: label and value on their own, the selected one a card.
		const char *value = "";

		snprintf(part, sizeof(part), "%s", entryText);
		if ((optStart > 0) && (optStart <= len) && (entryText[optStart - 1] == ':'))
		{
			value = (entryText + optStart);
			part[(optStart < (int) sizeof(part)) ? (optStart - 1) : ((int) sizeof(part) - 1)] = 0;
		}
		umSettingRow(y, focused, part, value);
		if (focused && NS_FOOT)
		{
			nsListFoot();
		}
		displayThemeResetToDefault();
		return;
	}

	if (focused)
	{
		umBox(3, y, 151, MENU_ENTRY_HEIGHT, UM_CYAN, umMix(UM_CYAN, UM_BG, 3));
		umFill(3, (y + 2), 3, (MENU_ENTRY_HEIGHT - 4), UM_CYAN);
		labelColour = UM_WHITE;
		valueColour = UM_AMBER;
	}
	else
	{
		labelColour = ((optStart < 0) ? 0x7FD0FFU : UM_SOFT);
		valueColour = 0xFFB347U;
	}

	if (optStart > 0)
	{
		int labelLen = (split ? (optStart - 1) : optStart); // a split row loses its colon
		const char *value = (entryText + optStart);
		int16_t valueX = (int16_t) (textX + (optStart * 8));

		snprintf(part, (((labelLen + 1) < (int) sizeof(part)) ? (labelLen + 1) : (int) sizeof(part)), "%s", entryText);

		if (split && ((((labelLen + 1) + (int) strlen(value)) * 8) > (152 - textX))) // too long for the row: the value small, the label as it fits
		{
			umTextFit(textX, y, ((152 - textX) - 4 - umTextWidth(value, FONT_SIZE_1_BOLD)), part, labelColour);
			umRight(152, (y + 4), value, FONT_SIZE_1_BOLD, valueColour);
		}
		else
		{
			umText(textX, y, part, FONT_SIZE_3, labelColour);

			if (split)
			{
				valueX = (int16_t) (152 - ((int) strlen(value) * 8)); // at the right edge
			}

			umText(valueX, y, value, FONT_SIZE_3, valueColour);
		}
	}
	else
	{
		umText(textX, y, entryText, FONT_SIZE_3, labelColour);
	}

	if (focused)
	{
		menuDisplayScrollBar();
		if ((nsListMenu == menuSystemGetCurrentMenuNumber()) && NS_FOOT)
		{
			nsListFoot();
		}
	}
	else
	{
		umFill(6, (y + MENU_ENTRY_HEIGHT - 1), 148, 1, UM_LINE);
	}

	displayThemeResetToDefault();
}

// optStart:
//  - if less than 0, entryText will use fgOptItem colour
//  - if equal to 0, no coloured option will be handled
void menuDisplayEntry(int loopOffset, int focusedItem, const char *entryText, int32_t optStart, themeItem_t fgItem, themeItem_t fgOptItem, themeItem_t bgItem)
{
	bool focused = (focusedItem == menuDataGlobal.currentItemIndex);

	if (optStart > (int32_t) strlen(entryText)) // the label fills the row: no value in it, and nothing to read behind its end
	{
		optStart = 0;
	}

	if (uiUtilityNewScreen())
	{
		menuDisplayEntryColour(loopOffset, focusedItem, focused, entryText, optStart);
		return;
	}

	if (focused)
	{
		displayThemeApply(THEME_ITEM_BG_MENU_ITEM_SELECTED, bgItem);
		displayFillRoundRect(DISPLAY_X_POS_MENU_OFFSET, DISPLAY_Y_POS_MENU_ENTRY_HIGHLIGHT
#if defined(PLATFORM_RD5R)
				- 1 // Small V offset due to small font usage
#endif
				+ (loopOffset * MENU_ENTRY_HEIGHT), DISPLAY_SIZE_X - (DISPLAY_X_POS_MENU_OFFSET * 2), MENU_ENTRY_HEIGHT, 2, true);
	}

	displayThemeApply(fgItem, bgItem);

	if ((focused == false) && ((optStart < 0) || (optStart > 0)))
	{
		char buffer[SCREEN_LINE_BUFFER_SIZE * 2];

		snprintf(buffer, (((optStart > 0) && ((size_t) optStart < sizeof(buffer))) ? ((size_t) optStart + 1u) : sizeof(buffer)), "%s", entryText);

		if (optStart < 0)
		{
			displayThemeApply(fgOptItem, bgItem);
		}

		displayPrintCore(DISPLAY_X_POS_MENU_TEXT_OFFSET, DISPLAY_Y_POS_MENU_ENTRY_HIGHLIGHT + (loopOffset * MENU_ENTRY_HEIGHT), buffer, FONT_SIZE_3, TEXT_ALIGN_LEFT, focused);

		if (optStart > 0)
		{
			displayThemeApply(fgOptItem, bgItem);
			displayPrintCore(DISPLAY_X_POS_MENU_TEXT_OFFSET + (optStart * 8), DISPLAY_Y_POS_MENU_ENTRY_HIGHLIGHT + (loopOffset * MENU_ENTRY_HEIGHT), (entryText + optStart), FONT_SIZE_3, TEXT_ALIGN_LEFT, focused);
		}
	}
	else
	{
		displayPrintCore(DISPLAY_X_POS_MENU_TEXT_OFFSET, DISPLAY_Y_POS_MENU_ENTRY_HIGHLIGHT + (loopOffset * MENU_ENTRY_HEIGHT), entryText, FONT_SIZE_3, TEXT_ALIGN_LEFT, focused);
	}

	displayThemeResetToDefault();
}

// The colour menus scroll like an ordinary list: the rows stay put and the
// highlight moves, the list only moving on when it reaches the top or the
// bottom. The menus all draw "the selected item at loopOffset 0, its neighbours
// around it" - and use loopOffset 0 as the selected item for voice prompts and
// the quick key panel - so that is kept: loopOffset is only mapped to a row
// differently. The selected item sits on row nsListSelRow, and offset n on the
// row n further on, wrapping round the screen, so every row gets exactly one
// item and the rows hold nsListTop, nsListTop + 1, ... from the top down.
static int nsListRow(int loopOffset)
{
	return ((((nsListSelRow + loopOffset) % MENU_MAX_DISPLAYED_ENTRIES) + MENU_MAX_DISPLAYED_ENTRIES) % MENU_MAX_DISPLAYED_ENTRIES);
}

// Where a list row is drawn: what menuDisplayEntry() uses, for anything drawn
// on a row beside it.
int16_t menuEntryY(int loopOffset)
{
	if (uiUtilityNewScreen() && (nsListMenu == menuSystemGetCurrentMenuNumber()))
	{
		if (nsCardList())
		{
			int row = nsListRow(loopOffset);

			return (16 + (row * NS_CARD_ROW_HEIGHT) + ((row > nsListSelRow) ? NS_CARD_EXTRA : 0));
		}

		return (DISPLAY_Y_POS_MENU_ENTRY_HIGHLIGHT + ((nsListRow(loopOffset) + MENU_START_ITERATION_VALUE) * MENU_ENTRY_HEIGHT));
	}

	return (DISPLAY_Y_POS_MENU_ENTRY_HIGHLIGHT + (loopOffset * MENU_ENTRY_HEIGHT));
}

// Returns menu offset, -1 if the line is before the first menu item, -2 if the line is after the last menu item
int menuGetMenuOffset(int maxMenuItems, int loopOffset)
{
	if (uiUtilityNewScreen() && (maxMenuItems > 0))
	{
		int sel = menuDataGlobal.currentItemIndex;
		int menu = menuSystemGetCurrentMenuNumber();
		int rows = (umSettingsMenu(menu) ? NS_CARD_ROWS_NOW : NS_LIST_ROWS);
		int item;

		if ((menu != nsListMenu) || (maxMenuItems != nsListCount))
		{
			nsListMenu = menu;
			nsListCount = maxMenuItems;
			nsListTop = 0;
		}

		sel = ((sel < 0) ? 0 : ((sel >= maxMenuItems) ? (maxMenuItems - 1) : sel));

		if (sel < nsListTop)
		{
			nsListTop = sel;
		}
		else if (sel >= (nsListTop + rows))
		{
			nsListTop = ((sel - rows) + 1);
		}

		if (nsListTop > (maxMenuItems - rows))
		{
			nsListTop = (((maxMenuItems - rows) > 0) ? (maxMenuItems - rows) : 0);
		}

		nsListSelRow = (sel - nsListTop);
		item = (nsListTop + nsListRow(loopOffset));

		// A short list leaves rows empty at the bottom. "Before the first" makes
		// the callers skip the row and go on, where "after the last" would stop
		// the loop with rows still to draw.
		return (((item < maxMenuItems) && (nsListRow(loopOffset) < rows)) ? item : MENU_OFFSET_BEFORE_FIRST_ENTRY);
	}

	int offset = menuDataGlobal.currentItemIndex + loopOffset;
	int startOffset = 0;
	int iter = (loopOffset + (MENU_MAX_DISPLAYED_ENTRIES / 2) + ((MENU_MAX_DISPLAYED_ENTRIES & 0x01) ? 1 : 0));

	if (maxMenuItems < MENU_MAX_DISPLAYED_ENTRIES)
	{
		startOffset = (((MENU_MAX_DISPLAYED_ENTRIES - ((MENU_MAX_DISPLAYED_ENTRIES & 0x01) ? 0 : 1)) - maxMenuItems) / 2);

		if (iter <= startOffset)
		{
			return MENU_OFFSET_BEFORE_FIRST_ENTRY;
		}
		else if (iter > (startOffset + maxMenuItems))
		{
			return MENU_OFFSET_AFTER_LAST_ENTRY;
		}
	}

	if (offset < 0)
	{
		if ((maxMenuItems == 1) && (maxMenuItems < MENU_MAX_DISPLAYED_ENTRIES))
		{
			offset = MENU_MAX_DISPLAYED_ENTRIES - 1;
		}
		else
		{
			offset = maxMenuItems + offset;
		}
	}

	if (offset >= maxMenuItems)
	{
		offset = offset - maxMenuItems;
	}

	return offset;
}

/*
 * Returns 99 if key is unknown, or not numerical when digitsOnly is true
 */
#if defined(PLATFORM_MD9600)
#define NON_NUMERICAL_KEYS 7
#else
#define NON_NUMERICAL_KEYS 6
#endif
int menuGetKeypadKeyValue(uiEvent_t *ev, bool digitsOnly)
{
#if !defined(PLATFORM_GD77S)
	uint32_t keypadKeys[] =
	{
#if defined(PLATFORM_MDUV380) || defined(PLATFORM_MD380)
			KEY_0, KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_7, KEY_8, KEY_9,
			KEY_FRONT_UP, 0, KEY_FRONT_DOWN, 0 , KEY_STAR, KEY_HASH
#elif defined(PLATFORM_RT84_DM1701) || defined(PLATFORM_MD2017)
			KEY_0, KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_7, KEY_8, KEY_9,
			KEY_LEFT, KEY_FRONT_UP, KEY_FRONT_DOWN, KEY_RIGHT, KEY_STAR, KEY_HASH
#elif defined(PLATFORM_MD9600)
			KEY_0, KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_7, KEY_8, KEY_9,
			KEY_A, KEY_B, KEY_C, KEY_D, KEY_STAR, KEY_HASH, KEY_GREEN
#else // MK22, minus GD77S
			KEY_0, KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_7, KEY_8, KEY_9,
			KEY_LEFT, KEY_UP, KEY_DOWN, KEY_RIGHT, KEY_STAR, KEY_HASH
#endif
	};

	for (int i = 0; i < ((sizeof(keypadKeys) / sizeof(keypadKeys[0])) - (digitsOnly ? NON_NUMERICAL_KEYS : 0 )); i++)
	{
		if (
#if defined(PLATFORM_MDUV380) || defined(PLATFORM_MD380)
				(keypadKeys[i] != 0) &&
#endif
				KEYCHECK_PRESS(ev->keys, keypadKeys[i]))
		{
#if defined(PLATFORM_MDUV380) || defined(PLATFORM_MD380)
			if (BUTTONCHECK_DOWN(ev, BUTTON_SK1))
			{
				if (i == 10) // Simulate 'B'
				{
					return 11;
				}
				else if (i == 12) // Simulate 'D'
				{
					return 13;
				}

			}
#endif
			return i;
		}
	}
#endif // GD77S

	return 99;
}

void menuUpdateCursor(int pos, bool moved, bool render)
{
#if defined(PLATFORM_RD5R)
	const int MENU_CURSOR_Y = 35;
#elif defined(PLATFORM_MDUV380) || defined(PLATFORM_MD380) || defined(PLATFORM_RT84_DM1701) || defined(PLATFORM_MD2017)
#if defined(PLATFORM_VARIANT_DM1701)
	const int MENU_CURSOR_Y = 66;
#else
	const int MENU_CURSOR_Y = 78;
#endif
#else
	const int MENU_CURSOR_Y = 46;
#endif

	static uint32_t lastBlink = 0;
	static bool     blink = false;
	uint32_t        m = ticksGetMillis();

	if (moved)
	{
		blink = true;
	}

	if (moved || (m - lastBlink) > 500)
	{
		if (uiUtilityNewScreen())
		{
			// Under the text of the selected row, wherever in the list that is.
			bool card = nsCardList();
			int y = (menuEntryY(0) + (card ? 27 : 14));

			umFill(((pos * 8) + (card ? 10 : DISPLAY_X_POS_MENU_TEXT_OFFSET)), y, 8, 1,
					(blink ? UM_WHITE : umMix((card ? umMenuColour(menuSystemGetCurrentMenuNumber()) : UM_CYAN), UM_BG, 3)));
			blink = !blink;
			lastBlink = m;
			displayThemeResetToDefault();
			if (render)
			{
				displayRenderRows((y / 8), ((y / 8) + 1));
			}
			return;
		}

		displayDrawFastHLine(((pos * 8) + DISPLAY_X_POS_MENU_TEXT_OFFSET), MENU_CURSOR_Y, 8, blink);

		blink = !blink;
		lastBlink = m;

		if (render)
		{
			displayRenderRows(MENU_CURSOR_Y / 8, MENU_CURSOR_Y / 8 + 1);
		}
	}
}

void moveCursorLeftInString(char *str, int *pos, bool delete)
{
	int nLen = strlen(str);

	if (*pos > 0)
	{
		if (nLen == 16)
		{
			if (*pos != 15)
			{
				*pos -=1;
			}
		}
		else
		{
			*pos -=1;
		}

		announceChar(str[*pos]); // speak the new char or the char about to be backspaced out.

		if (delete)
		{
			for (int i = *pos; i <= nLen; i++)
			{
				str[i] = str[i + 1];
			}
		}
	}
}

void moveCursorRightInString(char *str, int *pos, int max, bool insert)
{
	int nLen = strlen(str);

	if (*pos < strlen(str))
	{
		if (insert)
		{
			if (nLen < max)
			{
				for (int i = nLen; i > *pos; i--)
				{
					str[i] = str[i - 1];
				}
				str[*pos] = ' ';
			}
		}

		if (*pos < max-1)
		{
			*pos += 1;
			announceChar(str[*pos]); // speak the new char or the char about to be backspaced out.
		}
	}
}

void menuSystemMenuIncrement(int32_t *currentItem, int32_t numItems)
{
	*currentItem = (*currentItem + 1) % numItems;
}

void menuSystemMenuDecrement(int32_t *currentItem, int32_t numItems)
{
	*currentItem = (*currentItem + numItems - 1) % numItems;
}

// For QuickKeys
void menuDisplaySettingOption(const char *entryText, const char *valueText)
{
#if ! defined(PLATFORM_RD5R)
	if (uiUtilityNewScreen())
	{
		// The same card, in the colour menus' blues: the setting on a band, its value below.
		const int16_t y0 = (DISPLAY_Y_POS_MENU_ENTRY_HIGHLIGHT - MENU_ENTRY_HEIGHT - 2);
		uint16_t card = uiUtilityScreenColour(0x14233FU, 0xD8E4F4U);
		uint16_t band = uiUtilityScreenColour(0x1F4F8FU, 0xCFE0F7U);

		displaySetForegroundAndBackgroundColours(card, card);
		displayFillRoundRect(2, y0, (DISPLAY_SIZE_X - 4), ((MENU_ENTRY_HEIGHT * 2) + 4), 3, false);
		displaySetForegroundAndBackgroundColours(band, band);
		displayFillRoundRect(2, y0, (DISPLAY_SIZE_X - 4), MENU_ENTRY_HEIGHT, 3, false);

		if (entryText)
		{
			displaySetForegroundAndBackgroundColours(uiUtilityScreenColour(0xFFFFFFU, 0x0B2A50U), band);
			displayPrintCore(0, (DISPLAY_Y_POS_MENU_START - MENU_ENTRY_HEIGHT + DISPLAY_V_OFFSET + 2), entryText, FONT_SIZE_2, TEXT_ALIGN_CENTER, false);
		}

		displaySetForegroundAndBackgroundColours(uiUtilityScreenColour(0xFFD84AU, 0x8A4A00U), card);
		displayPrintCore(0, (DISPLAY_Y_POS_MENU_START + DISPLAY_V_OFFSET), valueText, FONT_SIZE_3, TEXT_ALIGN_CENTER, false);

		displayThemeResetToDefault();
		return;
	}
#endif

	displayThemeApply(THEME_ITEM_FG_DECORATION, THEME_ITEM_BG);

#if defined(PLATFORM_RD5R)
	displayDrawRoundRect(2, DISPLAY_Y_POS_MENU_ENTRY_HIGHLIGHT - MENU_ENTRY_HEIGHT - 6, DISPLAY_SIZE_X - 4, (MENU_ENTRY_HEIGHT * 2) + 8, 2, true);
	displayFillRoundRect(2, DISPLAY_Y_POS_MENU_ENTRY_HIGHLIGHT - MENU_ENTRY_HEIGHT - 6, DISPLAY_SIZE_X - 4, MENU_ENTRY_HEIGHT + 3, 2, true);

	displayThemeApply(THEME_ITEM_FG_NOTIFICATION, THEME_ITEM_BG);
	if (entryText)
	{
		displayPrintCore(0, DISPLAY_Y_POS_MENU_START - MENU_ENTRY_HEIGHT - 4, entryText, FONT_SIZE_2, TEXT_ALIGN_CENTER, true);
	}
#else
	displayDrawRoundRect(2, DISPLAY_Y_POS_MENU_ENTRY_HIGHLIGHT - MENU_ENTRY_HEIGHT - 2, DISPLAY_SIZE_X - 4, (MENU_ENTRY_HEIGHT * 2) + 4, 2, true);
	displayFillRoundRect(2, DISPLAY_Y_POS_MENU_ENTRY_HIGHLIGHT - MENU_ENTRY_HEIGHT - 2, DISPLAY_SIZE_X - 4, MENU_ENTRY_HEIGHT, 2, true);

	displayThemeApply(THEME_ITEM_FG_NOTIFICATION, THEME_ITEM_BG);
	if (entryText)
	{
		displayPrintCore(0, DISPLAY_Y_POS_MENU_START - MENU_ENTRY_HEIGHT + DISPLAY_V_OFFSET + 2, entryText, FONT_SIZE_2, TEXT_ALIGN_CENTER, true);
	}
#endif

	displayPrintCore(0, DISPLAY_Y_POS_MENU_START + DISPLAY_V_OFFSET, valueText, FONT_SIZE_3, TEXT_ALIGN_CENTER, false);

	displayThemeResetToDefault();
}

// The games were removed to free flash. Their menu numbers are kept, so that no
// other one moves: the PTT lock in applicationMain.c relies on the order. Nothing
// leads to them any more; should anything ever do so, this goes straight back.
menuStatus_t menuGamesRemoved(uiEvent_t *event, bool isFirstRun)
{
	(void) event;

	if (isFirstRun)
	{
		menuSystemPopPreviousMenu();
	}

	return MENU_STATUS_SUCCESS;
}
