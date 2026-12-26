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
#include "user_interface/uiGlobals.h"
#include "user_interface/menuSystem.h"
#include "user_interface/uiUtilities.h"
#include "user_interface/uiLocalisation.h"

static void updateScreen(bool isFirstRun);
static void handleEvent(uiEvent_t *ev);
static void exitSplashScreen(void);

#if ! defined(PLATFORM_GD77S)
static bool validatePinCodeCallback(void);
static void pincodeAudioAlert(void);
#endif

const uint32_t SILENT_PROMPT_HOLD_DURATION_MILLISECONDS = 2000;
static uint32_t initialEventTime;

#if ! defined(PLATFORM_GD77S)
static bool pinHandled = false;
static int32_t pinCode;
#endif

#define HOLIDAY_SHOW_MS     8000U
#define HOLIDAY_SILENT_MS   4000U
#define HOLIDAY_LONGEST_MS  9500U // the song is over before this
#define HOLIDAY_FRAME_MS      80U
#define HOLIDAY_LIGHTS_MS   2000U // the tree's lights and the text come on
#define HOLIDAY_FLASH_MS     130U
#define HOLIDAY_CLOCK_SET 1735689600U // 1 January 2025: before it the clock was never set
#define HOLIDAY_BAND_Y      (DISPLAY_SIZE_Y - 39)

static bool holidayShown = false;
static uint32_t holidayDrawnAt;

// "We Wish You a Merry Christmas" (traditional), its first verse. A short rest parts the notes
#define NOTE_Q(f) (f), 270, 0, 30
#define NOTE_E(f) (f), 125, 0, 25
static const int16_t MELODY_CHRISTMAS[] = {
		NOTE_Q(587),
		NOTE_Q(784), NOTE_E(784), NOTE_E(880), NOTE_E(784), NOTE_E(740),
		NOTE_Q(659), NOTE_Q(659), NOTE_Q(659),
		NOTE_Q(880), NOTE_E(880), NOTE_E(988), NOTE_E(880), NOTE_E(784),
		NOTE_Q(740), NOTE_Q(587), NOTE_Q(587),
		NOTE_Q(988), NOTE_E(988), NOTE_E(1047), NOTE_E(988), NOTE_E(880),
		NOTE_Q(784), NOTE_Q(659), NOTE_E(587), NOTE_E(587),
		NOTE_Q(659), NOTE_Q(880), NOTE_Q(740),
		784, 600,
		-1, -1 };

// 25 December by the radio's own clock, in the time zone the screen shows
static bool holidayIsToday(void)
{
	time_t_custom now = getRtcTime_custom();
	struct tm day;

	if ((settingsHolidayScreen() == false) || (now < HOLIDAY_CLOCK_SET))
	{
		return false;
	}

	if (nonVolatileSettings.timezone & 0x80)
	{
		now += (((nonVolatileSettings.timezone & 0x7F) - SETTINGS_TIMEZONE_UTC) * (15 * 60));
	}

	gmtime_r_Custom(&now, &day);

	return ((day.tm_mon == 11) && (day.tm_mday == 25));
}

// Both colours the same: lines, triangles and pixels are drawn in the background's, rectangles and text in the foreground's.
// The glass turns the colours over when the screen is set to inverse (as it is from the start): undone here, as for SSTV pictures
static void holidayColour(uint32_t rgb)
{
	uint16_t c = displayConvertRGB888ToNative(rgb ^ (settingsIsOptionBitSet(BIT_INVERSE_VIDEO) ? 0xFFFFFFU : 0U));

	displaySetForegroundAndBackgroundColours(c, c);
}

static void holidayRect(int x, int y, int w, int h, uint32_t rgb)
{
	holidayColour(rgb);
	displayFillRect(x, y, w, h, false);
}

static void holidayText(int y, const char *text, uint32_t rgb)
{
	int x = (DISPLAY_SIZE_X - (int) (strlen(text) * 8)) / 2;

	holidayColour(0x000000);
	displayPrintCore(x + 1, y + 1, text, FONT_SIZE_3, TEXT_ALIGN_LEFT, false);
	holidayColour(rgb);
	displayPrintCore(x, y, text, FONT_SIZE_3, TEXT_ALIGN_LEFT, false);
}

static void holidayDraw(uint32_t t)
{
	static const uint16_t FLASHES[] = { 1000, 1500, 3200, 5000, 5500 }; // no more than two in a second
	static const uint8_t BOLTS[2][9][2] = { // six points, then the branch
			{ { 122, 0 }, { 114, 16 }, { 124, 19 }, { 113, 38 }, { 122, 41 }, { 114, 66 }, { 113, 38 }, { 130, 50 }, { 127, 60 } },
			{ { 34, 0 }, { 41, 14 }, { 31, 18 }, { 44, 36 }, { 35, 39 }, { 45, 62 }, { 44, 36 }, { 24, 47 }, { 27, 57 } } };
	static const uint8_t TREE[3][3] = { { 20, 42, 14 }, { 33, 59, 21 }, { 48, 76, 28 } };
	static const uint8_t LIGHTS[9][2] = { { 76, 36 }, { 85, 38 }, { 70, 52 }, { 81, 49 }, { 91, 54 }, { 63, 70 }, { 75, 66 }, { 87, 68 }, { 97, 70 } };
	static const uint32_t LIGHT_COLOURS[4] = { 0xFF3C3C, 0xFFD228, 0x46A0FF, 0xFF78DC };
	bool lit = (t >= HOLIDAY_LIGHTS_MS);
	int bolt = -1;

	for (int i = 0; i < 5; i++)
	{
		if ((t >= FLASHES[i]) && (t < (FLASHES[i] + HOLIDAY_FLASH_MS)))
		{
			bolt = ((i == 2) || (i == 4)) ? 1 : 0;
		}
	}

	for (int i = 0; i < 8; i++) // the sky
	{
		holidayRect(0, i * 12, DISPLAY_SIZE_X, 12, (bolt >= 0) ? (0x5F6EAAU + (i * 0x040403U)) : (0x04081EU + (i * 0x010204U)));
	}

	if (bolt >= 0)
	{
		for (int pass = 0; pass < 2; pass++)
		{
			holidayColour(pass ? 0xFFFFFF : 0xFFF08C);
			for (int i = 0; i < 8; i++)
			{
				if (i != 5) // the branch starts anew
				{
					const uint8_t *a = BOLTS[bolt][i], *b = BOLTS[bolt][i + 1];

					displayDrawLine(a[0], a[1], b[0], b[1], false);
					if (pass == 0)
					{
						displayDrawLine(a[0] - 1, a[1], b[0] - 1, b[1], false);
						displayDrawLine(a[0] + 1, a[1], b[0] + 1, b[1], false);
					}
				}
			}
		}
	}
	else
	{
		holidayColour(0x96A0BE);
		for (int i = 0; i < 16; i++) // stars
		{
			displaySetPixel(((i * 67) + 9) % DISPLAY_SIZE_X, ((i * 29) + 5) % 60, false);
		}
	}

	for (int x = 0; x < DISPLAY_SIZE_X; x += 2) // two hills
	{
		int left = 76 + (((x - 35) * (x - 35)) / 300), right = 80 + (((x - 135) * (x - 135)) / 300);
		int top = SAFE_MIN(left, right);

		holidayRect(x, top, 2, DISPLAY_SIZE_Y - top, (right <= left) ? ((bolt >= 0) ? 0xF0F6FF : 0xAFC0DE) : ((bolt >= 0) ? 0xE1EBFA : 0x96AACD));
	}

	holidayRect(77, 74, 7, 14, 0x5F3C1E); // the tree
	for (int i = 0; i < 3; i++)
	{
		holidayColour((bolt >= 0) ? 0x1E823C : 0x10602C);
		displayFillTriangle(80, TREE[i][0], 80 - TREE[i][2], TREE[i][1], 80 + TREE[i][2], TREE[i][1], false);
		holidayRect(80 - TREE[i][2], TREE[i][1], (2 * TREE[i][2]) + 1, 1, 0xE1EEFA);
	}
	holidayColour(lit ? 0xFFE13C : 0x786E3C);
	displayFillTriangle(72, 17, 88, 17, 80, 23, false);
	displayFillTriangle(80, 11, 75, 27, 80, 23, false);
	displayFillTriangle(80, 11, 85, 27, 80, 23, false);

	if (lit)
	{
		for (int i = 0; i < 9; i++)
		{
			holidayRect(LIGHTS[i][0], LIGHTS[i][1], 3, 3, LIGHT_COLOURS[(i + (t / 400U)) & 3U]);
		}
	}

	for (int i = 0; i < 40; i++) // snow
	{
		int size = ((i % 3) == 0) ? 2 : 1;

		holidayRect(((i * 73) + (i * i * 13)) % (DISPLAY_SIZE_X - 1), ((i * 47) + ((t * (14U + ((i % 3) * 6U))) / 1000U)) % (DISPLAY_SIZE_Y - 1), size, size, 0xFFFFFF);
	}

	if (lit)
	{
		char line1[SCREEN_LINE_BUFFER_SIZE];
		char line2[SCREEN_LINE_BUFFER_SIZE];
		uint8_t bootScreenType;

		codeplugGetBootScreenData(line1, line2, &bootScreenType);
		holidayRect(0, HOLIDAY_BAND_Y, DISPLAY_SIZE_X, DISPLAY_SIZE_Y - HOLIDAY_BAND_Y, 0x780C18);
		holidayRect(0, HOLIDAY_BAND_Y, DISPLAY_SIZE_X, 1, 0xFFD75A);
		holidayText(HOLIDAY_BAND_Y + 3, LANG7("Mutlu Noeller", "Merry Christmas", "Feliz Navidad", "\321 \320\356\346\344\345\361\362\342\356\354!", "Frohe Weihnachten", "Joyeux No\353l", "Feliz Natal", "Weso\210ych \214wi\204t", "Buon Natale"), 0xFFEB82);
		holidayText(HOLIDAY_BAND_Y + 21, (line1[0] ? line1 : line2), 0xFFFFFF);
	}

	displayThemeResetToDefault();
	displayRender();
}

menuStatus_t uiSplashScreen(uiEvent_t *ev, bool isFirstRun)
{
	uint8_t melodyBuf[512];

	if (isFirstRun)
	{
#if ! defined(PLATFORM_GD77S)
		if (pinHandled)
		{
			pinHandled = false;
			keyboardReset();
		}
		else
		{
			int pinLength = codeplugGetPasswordPin(&pinCode);

			if (pinLength != 0)
			{
				snprintf(uiDataGlobal.MessageBox.message, MESSAGEBOX_MESSAGE_LEN_MAX, "%s", currentLanguage->pin_code);
				uiDataGlobal.MessageBox.type = MESSAGEBOX_TYPE_PIN_CODE;
				uiDataGlobal.MessageBox.pinLength = pinLength;
				uiDataGlobal.MessageBox.validatorCallback = validatePinCodeCallback;
				menuSystemPushNewMenu(UI_MESSAGE_BOX);

				(void)addTimerCallback(pincodeAudioAlert, 500, UI_MESSAGE_BOX, false); // Need to delay playing this for a while, because otherwise it may get played before the volume is turned up enough to hear it.
				return MENU_STATUS_SUCCESS;
			}
		}
#endif

		initialEventTime = ev->time;
		holidayShown = false;

#if defined(PLATFORM_GD77S)
		// Don't play boot melody when the 77S is already speaking, otherwise if will mute the speech halfway
		if (voicePromptsIsPlaying() == false)
#endif
		{
			if (codeplugGetOpenGD77CustomData(CODEPLUG_CUSTOM_DATA_TYPE_BEEP, melodyBuf))
			{
				if ((melodyBuf[0] == 0) && (melodyBuf[1] == 0)) // Zero length boot melody
				{
					char line1[(SCREEN_LINE_BUFFER_SIZE * 2) + 1];
					char line2[SCREEN_LINE_BUFFER_SIZE];
					uint8_t bootScreenType;

					// Load TA text even if Splash screen is not shown
					codeplugGetBootScreenData(line1, line2, &bootScreenType);
					strcat(line1, line2);
					HRC6000SetTalkerAlias(line1);

					exitSplashScreen();

					return MENU_STATUS_SUCCESS;
				}
				else
				{
					holidayShown = holidayIsToday();
					if (holidayShown == false)
					{
						soundCreateSong(melodyBuf);
						soundSetMelody(melody_generic);
					}
				}
			}
			else
			{
				holidayShown = holidayIsToday();
				if (holidayShown == false)
				{
					soundSetMelody(MELODY_POWER_ON);
				}
			}

			if (holidayShown && (nonVolatileSettings.audioPromptMode != AUDIO_PROMPT_MODE_SILENT))
			{
				soundSetMelody(MELODY_CHRISTMAS);
			}
		}

		updateScreen(isFirstRun);
	}
	else
	{
		handleEvent(ev);
	}

	return MENU_STATUS_SUCCESS;
}

static void updateScreen(bool isFirstRun)
{
	char line1[(SCREEN_LINE_BUFFER_SIZE * 2) + 1];
	char line2[SCREEN_LINE_BUFFER_SIZE];
	uint8_t bootScreenType;
	bool customDataHasImage = false;

	codeplugGetBootScreenData(line1, line2, &bootScreenType);

	if (holidayShown)
	{
		if (isFirstRun)
		{
			strcat(line1, line2);
			HRC6000SetTalkerAlias(line1);
			holidayDrawnAt = initialEventTime;
			holidayDraw(0U);
		}
		return;
	}

	displayThemeApply(THEME_ITEM_FG_SPLASHSCREEN, THEME_ITEM_BG_SPLASHSCREEN);

	if (bootScreenType == 0)
	{
#if defined (PLATFORM_MDUV380) || defined(PLATFORM_MD380) || defined(PLATFORM_RT84_DM1701) || defined(PLATFORM_MD2017)
		uint8_t *dataBuf = (uint8_t *)displayGetScreenBuffer();

		displayClearBuf();

		customDataHasImage = codeplugGetOpenGD77CustomData(CODEPLUG_CUSTOM_DATA_TYPE_IMAGE, dataBuf);
		if (customDataHasImage)
		{
			displayConvertGD77ImageData(dataBuf);
		}
#else
		customDataHasImage = codeplugGetOpenGD77CustomData(CODEPLUG_CUSTOM_DATA_TYPE_IMAGE, (uint8_t *)displayGetScreenBuffer());
#endif
	}

	if (!customDataHasImage)
	{
		displayClearBuf();

		displayPrintCentered(8, "OpenGD77", FONT_SIZE_3);
		displayPrintCentered((DISPLAY_SIZE_Y / 4) * 2, line1, FONT_SIZE_3);
		displayPrintCentered((DISPLAY_SIZE_Y / 4) * 3, line2, FONT_SIZE_3);
	}

	displayThemeResetToDefault();

	if (isFirstRun)
	{
		// Set Talker alias now, concatenate the two lines.
		strcat(line1, line2);
		HRC6000SetTalkerAlias(line1);
	}

	displayRender();
}

static void handleEvent(uiEvent_t *ev)
{
	if ((ev->events & FUNCTION_EVENT) && (ev->function == FUNC_REDRAW))
	{
		updateScreen(false);
		return;
	}

	if (holidayShown)
	{
		uint32_t t = (ev->time - initialEventTime);
		bool leave = (ev->events != NO_EVENT);

#if ! defined(PLATFORM_MD9600)
		// SK1 is still held down from the safe power on
		if ((ev->events == BUTTON_EVENT) && settingsIsOptionBitSet(BIT_SAFE_POWER_ON))
		{
			uint8_t others = (ev->buttons & ~(BUTTON_SK1_SHORT_UP | BUTTON_SK1_LONG_DOWN | BUTTON_SK1_EXTRA_LONG_DOWN));

			leave = ((others != BUTTON_SK1) && (others != 0));
		}
#endif
		if (nonVolatileSettings.audioPromptMode == AUDIO_PROMPT_MODE_SILENT)
		{
			leave = leave || (t >= HOLIDAY_SILENT_MS);
		}
		else
		{
			leave = leave || (t >= HOLIDAY_LONGEST_MS) || ((t >= HOLIDAY_SHOW_MS) && (melody_play == NULL));
		}

		if (leave)
		{
			if (melody_play != NULL)
			{
				soundStopMelody();
			}
			holidayShown = false;
			exitSplashScreen();
		}
		else if ((ev->time - holidayDrawnAt) >= HOLIDAY_FRAME_MS)
		{
			holidayDrawnAt = ev->time;
			holidayDraw(t);
		}
		return;
	}

	if (nonVolatileSettings.audioPromptMode != AUDIO_PROMPT_MODE_SILENT)
	{
		if ((melody_play == NULL) || (ev->events != NO_EVENT))
		{
#if ! defined(PLATFORM_MD9600)
			uint8_t filteredSK1Button = (ev->buttons & ~(BUTTON_SK1_SHORT_UP | BUTTON_SK1_LONG_DOWN | BUTTON_SK1_EXTRA_LONG_DOWN));

			// If Safe Pwr-On is enabled, ignore SK1 button events
			if ((melody_play != NULL) &&
					((ev->events == BUTTON_EVENT) && settingsIsOptionBitSet(BIT_SAFE_POWER_ON) &&
							(filteredSK1Button == BUTTON_SK1 || filteredSK1Button == 0)))
			{
				return;
			}
#endif
			// Any button or key event, stop the melody then leave
			if (melody_play != NULL)
			{
				soundStopMelody();
			}

			exitSplashScreen();
		}
	}
	else
	{
		if ((ev->events != NO_EVENT) || ((ev->time - initialEventTime) > SILENT_PROMPT_HOLD_DURATION_MILLISECONDS))
		{
			exitSplashScreen();
		}
	}
}

static void exitSplashScreen(void)
{
	menuSystemSetCurrentMenu(nonVolatileSettings.initialMenuNumber);
}

#if ! defined(PLATFORM_GD77S)
static bool validatePinCodeCallback(void)
{
	if (uiDataGlobal.MessageBox.keyPressed == KEY_GREEN)
	{
		if (freqEnterRead(0, uiDataGlobal.MessageBox.pinLength, false) == pinCode)
		{
			pinHandled = true;
			return true;
		}
	}
	else if (uiDataGlobal.MessageBox.keyPressed == KEY_RED)
	{
		freqEnterReset();
	}

	return false;
}

static void pincodeAudioAlert(void)
{
	if (nonVolatileSettings.audioPromptMode >= AUDIO_PROMPT_MODE_VOICE_THRESHOLD)
	{
		voicePromptsInit();
		voicePromptsAppendLanguageString(currentLanguage->pin_code);
		voicePromptsPlay();
	}
	else
	{
		soundSetMelody(MELODY_ACK_BEEP);
	}
}

#endif
