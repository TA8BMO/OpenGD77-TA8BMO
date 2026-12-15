/*
 * Copyright (C) 2019-2024 Roger Clark, VK3KYY / G4KYF
 *                         Daniel Caujolle-Bert, F1RMB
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
#include "functions/calibration.h"
#include "functions/trx.h"
#include "user_interface/menuSystem.h"
#include "user_interface/uiUtilities.h"
#include "user_interface/uiLocalisation.h"
#include "hardware/radioHardwareInterface.h"
#include <math.h>
#include <string.h>

#if defined(HAS_COLOURS) && !defined(PLATFORM_MD2017)
#define RSSI_COLOUR_SCREEN // see rsDraw()
static void rsReset(void);
#endif


#if defined(PLATFORM_MD2017)
#define SECONDARY_DISPLAY_OFFSET  50
#endif


static menuStatus_t menuRSSIExitCode = MENU_STATUS_SUCCESS;
//static calibrationRSSIMeter_t rssiCalibration; // UNUSED
static void updateScreen(bool forceRedraw, bool firstRun);
static void handleEvent(uiEvent_t *ev);
static void updateVoicePrompts(bool flushIt, bool spellIt);

static int dBm[RADIO_DEVICE_MAX] =
{
		0
#if defined(PLATFORM_MD2017)
		, 0
#endif
};

static uint8_t rawSignal[RADIO_DEVICE_MAX] =
{
		0
#if defined(PLATFORM_MD2017)
		, 0
#endif
};

static uint8_t rawNoise[RADIO_DEVICE_MAX] =
{
		0
#if defined(PLATFORM_MD2017)
		, 0
#endif
};

static bool displayRawValues = false;

static const int barX = 9;
DECLARE_SMETER_ARRAY(rssiMeterBar, (DISPLAY_SIZE_X - (barX - 1)));

menuStatus_t menuRSSIScreen(uiEvent_t *ev, bool isFirstRun)
{
	static uint32_t m = 0;

	if (isFirstRun)
	{
		//calibrationGetRSSIMeterParams(&rssiCalibration); // UNUSED
		menuDataGlobal.numItems = 0;
		displayClearBuf();
		menuDisplayTitle(currentLanguage->rssi);
		displayRenderRows(0, 2);

#if defined(RSSI_COLOUR_SCREEN)
		rsReset();
#endif
		updateScreen(true, true);
	}
	else
	{
		menuRSSIExitCode = MENU_STATUS_SUCCESS;
		if (ev->hasEvent)
		{
			handleEvent(ev);
		}

		if((ev->time - m) > RSSI_UPDATE_COUNTER_RELOAD)
		{
			m = ev->time;
			updateScreen(false, false);
		}
	}

	return menuRSSIExitCode;
}

// Returns S-Unit 0..9..10(S9+10dB)..15(S9+60)
static int32_t getSignalStrength(int dbm)
{
	for (int8_t i = 15; i >= 0; i--)
	{
		if (dbm >= DBM_LEVELS[i])
		{
			return i;
		}
	}

	return 0;
}

static void drawMeterGraticule(int16_t vOffset)
{
	// Draw S-Meter outer frame
	displayDrawRect((barX - 2), (vOffset - 2), (DISPLAY_SIZE_X - (barX - 2)), (8 + 4), true);
	// Clear the right V line of the frame
	displayDrawFastVLine((DISPLAY_SIZE_X - 1), (vOffset - 1), (8 + 2), false);
	// S9+xx H Dots
	for (int16_t i = ((barX - 2) + (rssiMeterBar[9] * 2) + 1); i < DISPLAY_SIZE_X; i += 4)
	{
		displayDrawFastHLine(i, (vOffset - 2), 2, false);
	}
	// +10..60dB
	displayFillRect(((barX - 2) + (rssiMeterBar[9] * 2) + 2), (vOffset + 8) + 2,
			(DISPLAY_SIZE_X - ((barX - 2) + (rssiMeterBar[9] * 2) + 2)), 2, false);

	// Draw S, Numbers and ticks
	displayPrintAt(1, vOffset, "S", FONT_SIZE_1_BOLD);

	int xPos;
	int currentMode = trxGetMode();

	for (uint8_t i = 0; i < 10; i++)
	{
		// Scale the bar graph so values S0 - S9 take 70% of the scale width, and signals above S9 take the last 30%
		// On DMR the max signal is S9+10, so teh entire bar can be the sale scale
		// ON FM signals above S9, the scale is compressed to 2/STRONG_SIGNAL_RESCALE
		if ((i <= 9) || (currentMode == RADIO_MODE_DIGITAL))
		{
			xPos = rssiMeterBar[i];
		}
		else
		{
			xPos = ((rssiMeterBar[i] - rssiMeterBar[9]) / STRONG_SIGNAL_RESCALE) + rssiMeterBar[9];
		}
		xPos *= 2;

		// V ticks
		displayDrawFastVLine(((barX - 2) + xPos), (vOffset + 8) + 2, ((i % 2) ? 3 : 1), ((i < 10) ? true : false));

		if ((i % 2) && (i < 10))
		{
			char buf[2];

			sprintf(buf, "%d", i);
			displayPrintAt(((((barX - 2) + xPos) - 2) - 1)/* FONT_2 H offset */, vOffset + 15
#if defined(PLATFORM_RD5R)
					-1
#endif
					, buf, FONT_SIZE_2);
		}
	}
}

#if defined(RSSI_COLOUR_SCREEN)
// ---------------------------------------------------------------------------
// The colour RSSI screen (TA8BMO), drawn when the new screen is chosen
// (uiUtilityNewScreen); the classic one above is kept for the classic screen.
//   23-54   dBm, 16x32, coloured by strength   S value, mode, frequency
//   56-67   S-meter, a segment per S unit (S1..S9, then +10..+60 dB), with a
//           marker at the peak
//   68-75   its scale
//   78-117  the last 30 seconds, a sample per update (every 200 ms)
//   120-127 peak and average since the screen was opened or # pressed, or the
//           raw values with *
// Levels are in tenths of an S unit - 4 dB per unit up to S9, then 10 dB - so
// a segment is 10 pixels and S9+60 is 150.
// Drawing in the foreground colour: displayFillRect(..., false), but the line,
// circle and triangle calls (..., true) - false draws them in the background.
// ---------------------------------------------------------------------------
#define RS_HISTORY       150
#define RS_BAR_X           5
#define RS_BAR_Y          58
#define RS_GRAPH_Y        78
#define RS_GRAPH_H        40
#define RS_FOOT_Y        120

static int8_t rsHistory[RS_HISTORY]; // dBm, oldest first
static uint8_t rsCount = 0;
static int rsPeak = -200;

static int rsLevel(int dbm)
{
	int l;

	if (dbm <= SMETER_S9)
	{
		l = (((dbm - SMETER_S0) * 10) / 4);
	}
	else
	{
		l = (90 + (dbm - SMETER_S9));
	}

	return CLAMP(l, 0, 150);
}

static void rsReset(void)
{
	rsCount = 0;
	rsPeak = -200;
}

static void rsAddSample(int dbm)
{
	if (rsCount == RS_HISTORY)
	{
		memmove(rsHistory, (rsHistory + 1), (RS_HISTORY - 1));
		rsCount--;
	}
	rsHistory[rsCount++] = (int8_t) CLAMP(dbm, -128, 0);

	if (dbm > rsPeak)
	{
		rsPeak = dbm;
	}
}

// Three quarters as bright, for a light background.
static uint32_t rsDarker(uint32_t c)
{
	return (((c >> 1) & 0x7F7F7FU) + ((c >> 2) & 0x3F3F3FU));
}

static void rsColour(uint32_t onDark, uint32_t onLight, uint16_t bg)
{
	displaySetForegroundAndBackgroundColours(uiUtilityScreenColour(onDark, onLight), bg);
}

// Green to yellow up to S9, orange to red above it.
static const uint32_t RS_SEGMENT_COLOURS[15] =
{
		0x2E8B3EU, 0x3E9A3AU, 0x52A736U, 0x68B432U, 0x80BF2EU, 0x9AC82CU, 0xB4CF2AU, 0xC8D428U, 0xD6D628U,
		0xF0B030U, 0xF39A30U, 0xF5842FU, 0xF06A2EU, 0xEA522CU, 0xE23A2AU
};

static int16_t rsGraphY(int level)
{
	return (RS_GRAPH_Y + RS_GRAPH_H - 2 - ((level * (RS_GRAPH_H - 4)) / 150));
}

static void rsDraw(bool forceRedraw)
{
	char buf[32];
	uint16_t fg, bg, pad;
	int dbm = dBm[RADIO_DEVICE_PRIMARY];
	int level = rsLevel(dbm);
	int32_t s = getSignalStrength(dbm);
	int len;

	displayThemeResetToDefault();
	displayGetForegroundAndBackgroundColours(&fg, &bg);
	displaySetForegroundAndBackgroundColours(bg, bg);
	displayFillRect(0, 22, DISPLAY_SIZE_X, (DISPLAY_SIZE_Y - 22), false);

	// dBm, big: red below S3, amber below S6, green from there.
	snprintf(buf, sizeof(buf), "%d", dbm);
	len = strlen(buf);
	rsColour(((level >= 60) ? 0x8FE36AU : ((level >= 30) ? 0xFFC857U : 0xFF6A5AU)),
			((level >= 60) ? 0x207A20U : ((level >= 30) ? 0x8A5A00U : 0xB01010U)), bg);
	displayPrintCore(3, 23, buf, FONT_SIZE_4, TEXT_ALIGN_LEFT, false);
	rsColour(0x9AA6BDU, 0x404858U, bg);
	displayPrintCore((3 + (len * 16) + 2), 46, "dBm", FONT_SIZE_1, TEXT_ALIGN_LEFT, false);

	// S value on a pad, the mode and the frequency under it.
	if (s <= 9)
	{
		snprintf(buf, sizeof(buf), "S%d", (int) s);
	}
	else
	{
		snprintf(buf, sizeof(buf), "S9+%d", (int) ((s - 9) * 10));
	}
	len = strlen(buf);
	pad = uiUtilityScreenColour(((s > 9) ? 0x5A2A10U : 0x1F4A2AU), ((s > 9) ? 0xF8DCC8U : 0xD8F0D0U));
	displaySetForegroundAndBackgroundColours(pad, pad);
	displayFillRoundRect(102, 23, 55, 12, 3, false);
	displaySetForegroundAndBackgroundColours(uiUtilityScreenColour(((s > 9) ? 0xFFB347U : 0x8FE36AU), ((s > 9) ? 0x803000U : 0x1A6A1AU)), pad);
	displayPrintCore((102 + ((55 - (len * 8)) / 2)), 25, buf, FONT_SIZE_2, TEXT_ALIGN_LEFT, false);

	rsColour(0x4FD8FFU, 0x0068A0U, bg);
	displayPrintCore(0, 38, ((trxGetMode() == RADIO_MODE_DIGITAL) ? "DMR" : "FM"), FONT_SIZE_1, TEXT_ALIGN_RIGHT, false);
	snprintf(buf, sizeof(buf), "%u.%04u", (unsigned) (currentChannelData->rxFreq / 100000), (unsigned) ((currentChannelData->rxFreq % 100000) / 10));
	rsColour(0xE8EEF6U, 0x202830U, bg);
	displayPrintCore(0, 47, buf, FONT_SIZE_1, TEXT_ALIGN_RIGHT, false);

	// S-meter: each segment lit as far as the level reaches into it.
	for (int i = 0; i < 15; i++)
	{
		int16_t x = (RS_BAR_X + (i * 10));
		int lit = CLAMP((level - (i * 10)), 0, 9);

		if (lit < 9)
		{
			rsColour(0x2A2F36U, 0xD8DCE0U, bg);
			displayFillRect((x + lit), RS_BAR_Y, (9 - lit), 8, false);
		}
		if (lit > 0)
		{
			rsColour(RS_SEGMENT_COLOURS[i], rsDarker(RS_SEGMENT_COLOURS[i]), bg);
			displayFillRect(x, RS_BAR_Y, lit, 8, false);
		}
	}
	if (rsPeak > -200)
	{
		rsColour(0xFFFFFFU, 0x101010U, bg);
		displayFillRect(CLAMP((RS_BAR_X + rsLevel(rsPeak) - 1), RS_BAR_X, (RS_BAR_X + 148)), (RS_BAR_Y - 2), 2, 12, false);
	}

	// Scale: S1, 3, 5, 7, 9 under their segments, then +20, +40, +60.
	for (int i = 0; i < 15; i += 2)
	{
		if (i <= 8)
		{
			snprintf(buf, sizeof(buf), "%d", (i + 1));
			rsColour(0x9AA6BDU, 0x404858U, bg);
		}
		else
		{
			snprintf(buf, sizeof(buf), "+%d", ((i - 8) * 10));
			rsColour(0xFF9A5AU, 0xA04000U, bg);
		}
		displayPrintCore((RS_BAR_X + (i * 10) + 4 - (strlen(buf) * 3)), 68, buf, FONT_SIZE_1, TEXT_ALIGN_LEFT, false);
	}

	// The last 30 seconds, newest on the right, gridlines at S3, S6 and S9.
	rsColour(0x151B22U, 0xF0F2F4U, bg);
	displayFillRect(4, RS_GRAPH_Y, 152, RS_GRAPH_H, false);
	rsColour(0x2A3440U, 0xB8C0C8U, bg);
	displayDrawRect(4, RS_GRAPH_Y, 152, RS_GRAPH_H, true);
	for (int l = 30; l <= 90; l += 30)
	{
		for (int16_t x = 6; x < 154; x += 3)
		{
			displayFillRect(x, rsGraphY(l), 1, 1, false);
		}
	}
	rsColour(0x5A6676U, 0x8890A0U, bg);
	displayPrintCore(6, (rsGraphY(90) - 8), "S9", FONT_SIZE_1, TEXT_ALIGN_LEFT, false);

	for (int i = 0; i < rsCount; i++)
	{
		int16_t x = (5 + (RS_HISTORY - rsCount) + i);
		int l1 = rsLevel(rsHistory[i]);
		int l0 = ((i > 0) ? rsLevel(rsHistory[i - 1]) : l1);
		uint32_t c = (((l0 > 90) || (l1 > 90)) ? 0xFF9A5AU : 0x8FE36AU);

		rsColour(c, rsDarker(rsDarker(c)), bg);
		displayDrawLine(((i > 0) ? (x - 1) : x), rsGraphY(l0), x, rsGraphY(l1), true);
	}

	// Footer.
	if (displayRawValues)
	{
		snprintf(buf, sizeof(buf), LANG7("Sinyal %u Gurultu %u", "Signal %u Noise %u", "Se\xF1""al %u Ruido %u", "\xD1\xE8\xE3\xED %u \xD8\xF3\xEC %u", "Signal %u Rausch %u", "Signal %u Bruit %u", "Sinal %u Ru\xED""do %u"),
				rawSignal[RADIO_DEVICE_PRIMARY], rawNoise[RADIO_DEVICE_PRIMARY]);
		rsColour(0x9AA6BDU, 0x404858U, bg);
		displayPrintCore(0, RS_FOOT_Y, buf, FONT_SIZE_1, TEXT_ALIGN_CENTER, false);
	}
	else
	{
		if (rsCount > 0)
		{
			int sum = 0;

			for (int i = 0; i < rsCount; i++)
			{
				sum += rsHistory[i];
			}

			snprintf(buf, sizeof(buf), "%s %d", LANG7("Tepe", "Peak", "Pico", "\xCF\xE8\xEA", "Max", "Pic", "Pico"), rsPeak);
			rsColour(0xFFB347U, 0x904A00U, bg);
			displayPrintCore(3, RS_FOOT_Y, buf, FONT_SIZE_1, TEXT_ALIGN_LEFT, false);

			snprintf(buf, sizeof(buf), "%s %d", LANG7("Ort", "Avg", "Med", "\xD1\xF0", "Mit", "Moy", "M\xE9""d"), (sum / rsCount));
			rsColour(0x9AA6BDU, 0x404858U, bg);
			displayPrintCore(0, RS_FOOT_Y, buf, FONT_SIZE_1, TEXT_ALIGN_CENTER, false);
		}
		rsColour(0x5A6676U, 0x8890A0U, bg);
		displayPrintCore(0, RS_FOOT_Y, LANG7("#=sifirla", "#=reset", "#=borrar", "#=\xF1\xE1\xF0\xEE\xF1", "#=Reset", "#=raz", "#=zerar"), FONT_SIZE_1, TEXT_ALIGN_RIGHT, false);
	}

	displayThemeResetToDefault();

	if (forceRedraw || uiNotificationIsVisible())
	{
		displayRender();
	}
	else
	{
		displayRenderRows((22 / 8), (DISPLAY_SIZE_Y / 8));
	}
}
#endif

static void updateScreen(bool forceRedraw, bool isFirstRun)
{
	char buffer[LOCATION_TEXT_BUFFER_SIZE];
	int barWidth;
	int rssi[RADIO_DEVICE_MAX];
	int16_t yValuePos, yBarPos;

	for(RadioDevice_t device = RADIO_DEVICE_PRIMARY; device < RADIO_DEVICE_MAX; device++)
	{
		rssi[device] = dBm[device] = trxGetRSSIdBm(device);
		rawSignal[device] = trxGetSignalRaw(device);
		rawNoise[device] = trxGetNoiseRaw(device);
	}

	if (isFirstRun && (nonVolatileSettings.audioPromptMode >= AUDIO_PROMPT_MODE_VOICE_THRESHOLD))
	{
		voicePromptsInit();
		voicePromptsAppendPrompt(PROMPT_SILENCE);
		voicePromptsAppendLanguageString(currentLanguage->rssi);
		voicePromptsAppendLanguageString(currentLanguage->menu);
		voicePromptsAppendPrompt(PROMPT_SILENCE);
		updateVoicePrompts(false, true);
	}

#if defined(RSSI_COLOUR_SCREEN)
	if (uiUtilityNewScreen())
	{
		if (forceRedraw == false)
		{
			rsAddSample(dBm[RADIO_DEVICE_PRIMARY]);
		}
		rsDraw(forceRedraw);
		return;
	}
#endif

	if (forceRedraw)
	{
		yBarPos = DISPLAY_Y_POS_RSSI_BAR;

		displayThemeApply(THEME_ITEM_FG_DECORATION, THEME_ITEM_BG);
		// Clear whole drawing region
		displayFillRect(0, 14, DISPLAY_SIZE_X, DISPLAY_SIZE_Y - 14, true);

		for(RadioDevice_t device = RADIO_DEVICE_PRIMARY; device < RADIO_DEVICE_MAX; device++)
		{
			drawMeterGraticule(yBarPos);
#if defined(PLATFORM_MD2017)
			yBarPos += SECONDARY_DISPLAY_OFFSET;
#endif
		}

		displayThemeResetToDefault();
	}
	else
	{
		yValuePos = DISPLAY_Y_POS_RSSI_VALUE;

		for(RadioDevice_t device = RADIO_DEVICE_PRIMARY; device < RADIO_DEVICE_MAX; device++)
		{
			// Clear dBm region value
			displayFillRect((displayRawValues ? 0 : ((DISPLAY_SIZE_X - (7 * 8)) >> 1)), yValuePos, (displayRawValues ? DISPLAY_SIZE_X : (7 * 8)), FONT_SIZE_3_HEIGHT, true);
#if defined(PLATFORM_MD2017)
			yValuePos += SECONDARY_DISPLAY_OFFSET;
#endif
		}
	}

	yValuePos = DISPLAY_Y_POS_RSSI_VALUE;
	yBarPos = DISPLAY_Y_POS_RSSI_BAR;

	for(RadioDevice_t device = RADIO_DEVICE_PRIMARY; device < RADIO_DEVICE_MAX; device++)
	{
		if (displayRawValues)
		{
			snprintf(buffer, LOCATION_TEXT_BUFFER_SIZE, "%d%s [%u %u]", dBm[device], "dBm", rawSignal[device], rawNoise[device]);
		}
		else
		{
			snprintf(buffer, SCREEN_LINE_BUFFER_SIZE, "%d%s", dBm[device], "dBm");
		}
		displayPrintCentered(yValuePos, buffer, FONT_SIZE_3);

#if 0 // DEBUG
		sprintf(buffer, "%d", currentRadioDevice->trxRxSignal);
		displayFillRect((DISPLAY_SIZE_X - (4 * 8)), yValuePos, (4 * 8), 8, true);
		ucPrintCore((DISPLAY_SIZE_X - ((strlen(buffer) + 1) * 8)), yValuePos, buffer, FONT_SIZE_2, TEXT_ALIGN_RIGHT, false);
#endif

		if ((rssi[device] > SMETER_S9) && (trxGetMode() == RADIO_MODE_ANALOG))
		{
			// In Analog mode, the max RSSI value from the hardware is over S9+60.
			// So scale this to fit in the last 30% of the display
			rssi[device] = ((rssi[device] - SMETER_S9) / STRONG_SIGNAL_RESCALE) + SMETER_S9;
		}
		// Scale the entire bar by 2.
		// Because above S9 the values are scaled to 1/5.
		// This can result in the signal below S9 being doubled in scale (depending on STRONG_SIGNAL_RESCALE)
		// Signals above S9 the scales is compressed to 2/STRONG_SIGNAL_RESCALE.
		rssi[device] = (rssi[device] - SMETER_S0) * 2;

		barWidth = ((rssi[device] * rssiMeterBarNumUnits) / rssiMeterBarDivider);
		barWidth = CLAMP((barWidth - 1), 0, (DISPLAY_SIZE_X - barX));

		if (barWidth)
		{
			displayThemeApply(THEME_ITEM_FG_RSSI_BAR, THEME_ITEM_BG);
			displayFillRect(barX, yBarPos, barWidth, 8, false);
			displayThemeResetToDefault();
		}

		// Clear the end of the bar area, if needed
		if (barWidth < (DISPLAY_SIZE_X - barX))
		{
			displayFillRect(barX + barWidth, yBarPos, (DISPLAY_SIZE_X - barX) - barWidth, 8, true);
		}

#if defined(HAS_COLOURS)
		if (rssi[device] > SMETER_S9)
		{
			int xPos;

			xPos = (rssiMeterBar[9] * 2);

			if (barWidth > xPos)
			{
				displayThemeApply(THEME_ITEM_FG_RSSI_BAR_S9P, THEME_ITEM_BG);
				displayFillRect((barX + xPos), yBarPos, (barWidth - xPos), 8, false);
				displayThemeResetToDefault();
			}
		}
#endif

#if defined(PLATFORM_MD2017)
		yValuePos += SECONDARY_DISPLAY_OFFSET;
		yBarPos += SECONDARY_DISPLAY_OFFSET;
#endif
	}

	if (forceRedraw || uiNotificationIsVisible())
	{
		displayRender();
	}
	else
	{
		int16_t yStartValuePos = DISPLAY_Y_POS_RSSI_VALUE;
		int16_t yStartBarPos = DISPLAY_Y_POS_RSSI_BAR;

		// Y end positions
		yValuePos = DISPLAY_Y_POS_RSSI_VALUE + FONT_SIZE_3_HEIGHT;
		yBarPos = DISPLAY_Y_POS_RSSI_BAR + 8;

#if defined(PLATFORM_RD5R)
#warning CHECK ME (end pos)
		displayRenderRows((DISPLAY_Y_POS_RSSI_VALUE / 8), (yValuePos / 8) + 1);
#else

		for(RadioDevice_t device = RADIO_DEVICE_PRIMARY; device < RADIO_DEVICE_MAX; device++)
		{
			displayRenderRows((yStartValuePos / 8), (yValuePos / 8) + 1);
			displayRenderRows((yStartBarPos / 8), (yBarPos / 8) + 1);

#if defined(PLATFORM_MD2017)
			yStartValuePos += SECONDARY_DISPLAY_OFFSET;
			yStartBarPos += SECONDARY_DISPLAY_OFFSET;
			yValuePos += SECONDARY_DISPLAY_OFFSET;
			yBarPos += SECONDARY_DISPLAY_OFFSET;
#endif
		}
#endif
	}
}

static void handleEvent(uiEvent_t *ev)
{
	if ((ev->events & FUNCTION_EVENT) && (ev->function == FUNC_REDRAW))
	{
		updateScreen(true, false);
		return;
	}

	if (ev->events & BUTTON_EVENT)
	{
		bool wasPlaying = false;

		if (BUTTONCHECK_SHORTUP(ev, BUTTON_SK1) && (ev->keys.key == 0))
		{
			// Stop playback or update signal strength
			if ((wasPlaying = voicePromptsIsPlaying()) == false)
			{
				updateVoicePrompts(true, false);
			}
		}

		if (repeatVoicePromptOnSK1(ev))
		{
			if (wasPlaying && voicePromptsIsPlaying())
			{
				voicePromptsTerminate();
			}
			return;
		}
	}

	if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN) || KEYCHECK_SHORTUP(ev->keys, KEY_RED))
	{
		menuSystemPopPreviousMenu();
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_STAR))
	{
		displayRawValues = !displayRawValues;
		updateScreen(true, false);
	}
#if defined(RSSI_COLOUR_SCREEN)
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_HASH) && uiUtilityNewScreen())
	{
		rsReset(); // the peak, the average and the graph start again
		updateScreen(true, false);
	}
#endif
	else if (KEYCHECK_SHORTUP_NUMBER(ev->keys) && (BUTTONCHECK_DOWN(ev, BUTTON_SK2)))
	{
		saveQuickkeyMenuIndex(ev->keys.key, menuSystemGetCurrentMenuNumber(), 0, 0);
	}
}

static void updateVoicePrompts(bool flushIt, bool spellIt)
{
	if (nonVolatileSettings.audioPromptMode >= AUDIO_PROMPT_MODE_VOICE_THRESHOLD)
	{
		uint8_t S = getSignalStrength(dBm[RADIO_DEVICE_PRIMARY]);

		if (flushIt)
		{
			voicePromptsInit();
		}

		voicePromptsAppendPrompt(PROMPT_S);
		voicePromptsAppendPrompt(PROMPT_SILENCE);
		if (S > 9)
		{
			voicePromptsAppendPrompt(PROMPT_9);
			voicePromptsAppendPrompt(PROMPT_PLUS);
			voicePromptsAppendInteger(10 * ((S - 10) + 1));
		}
		else
		{
			voicePromptsAppendPrompt(PROMPT_0 + S);
		}

		if (spellIt)
		{
			promptsPlayNotAfterTx();
		}
	}
}

// ---------------------------------------------------------------------------
// Fox hunt (ARDF) helper.
//
// A single antenna cannot give a bearing electronically, so this does what a
// real hunt does: monitor one frequency and show a fast signal meter with a
// peak hold. The operator sweeps a directional antenna (or uses body shielding)
// and reads the direction off the peak.
//
// It also estimates the transmitter distance from a typed TX power using the
// path-loss equation. That is a rough figure - terrain and obstacles dominate -
// so both a "typical terrain" and a "free space" (best case) value are shown.
// ---------------------------------------------------------------------------
// Settings the operator can page through with UP/DOWN and edit in place.
#define FOX_SET_FREQ   0
#define FOX_SET_POWER  1
#define FOX_SET_SOUND  2
#define FOX_SET_COUNT  3

static uint32_t foxSavedRxFreq = 0;
static uint32_t foxSavedTxFreq = 0;
static uint32_t foxFreq = 0;
static int      foxPowerW = 5;
static int      foxPeakDbm = -200;
static uint8_t  foxSetting = FOX_SET_FREQ;
static char     foxEntryBuf[8];
static uint8_t  foxEntryLen = 0;
static bool     foxSoundOn = false;
static int      foxSmoothDbm = -200; // slow average, used for the rising/falling arrow
static int      foxTrend = 0;        // +1 getting stronger, -1 weaker, 0 steady
static uint32_t foxLastUpdate = 0;
static uint32_t foxLastBeep = 0;

static void foxDistanceString(char *buf, int len, int dbm)
{
	if ((foxPowerW <= 0) || (dbm <= -125))
	{
		snprintf(buf, len, LANG7("%dW: sinyal zayif", "%dW: signal weak", "%dW: se\xF1""al d\xE9""bil", "%dW: \xF1\xEB\xE0\xE1\xFB\xE9 \xF1\xE8\xE3\xED\xE0\xEB", "%dW: Signal schwach", "%dW: signal faible", "%dW: sinal fraco"), foxPowerW);
		return;
	}

	float txDbm    = 10.0f * log10f((float) foxPowerW * 1000.0f); // W -> dBm
	float pathLoss = txDbm - (float) dbm;
	float fMHz     = (float) foxFreq / 100000.0f;
	float k        = (20.0f * log10f(fMHz)) + 32.45f;

	float dTyp  = powf(10.0f, (pathLoss - k) / 30.0f); // n=3, mixed terrain
	float dFree = powf(10.0f, (pathLoss - k) / 20.0f); // n=2, free space

	if (dTyp > 999.0f)
	{
		dTyp = 999.0f;
	}
	if (dFree > 999.0f)
	{
		dFree = 999.0f;
	}

	snprintf(buf, len, LANG7("%dW ~%dkm (ac %d)", "%dW ~%dkm (open %d)", "%dW ~%dkm (lib. %d)", "%dW ~%d\xEA\xEC (\xEE\xF2\xEA\xF0 %d)", "%dW ~%dkm (frei %d)", "%dW ~%dkm (lib. %d)", "%dW ~%dkm (liv. %d)"), foxPowerW, (int)(dTyp + 0.5f), (int)(dFree + 0.5f));
}

static void foxDrawScreen(int dbm)
{
	char buf[32];
	int32_t s = getSignalStrength(dbm);

	displayClearBuf();
	displayThemeResetToDefault();

	snprintf(buf, sizeof(buf), "%u.%04u", (unsigned)(foxFreq / 100000), (unsigned)((foxFreq % 100000) / 10));
	displayPrintCentered(0, buf, FONT_SIZE_3);

	// Signal bar across the full S range (S0 .. S9+60).
	{
		int w = (int)((s * (DISPLAY_SIZE_X - 8)) / 15);

		displayFillRect(4, 18, (DISPLAY_SIZE_X - 8), 10, true); // clear
		if (w > 0)
		{
			displayFillRect(4, 18, w, 10, false);               // level
		}
	}

	if (s <= 9)
	{
		snprintf(buf, sizeof(buf), "%ddBm S%d  T:%d", dbm, (int) s, foxPeakDbm);
	}
	else
	{
		snprintf(buf, sizeof(buf), "%ddBm S9+%d T:%d", dbm, (int)((s - 9) * 10), foxPeakDbm);
	}
	displayPrintCentered(31, buf, FONT_SIZE_1);

	// Turn-guide: follow the arrow while rotating the antenna to reach the peak.
	{
		const int cx = 18;
		const int ty = 44;
		const char *txt;

		if ((dbm > -120) && ((foxPeakDbm - dbm) <= 2))
		{
			txt = LANG7("TEPE!", "PEAK!", "PICO!", "\xCF\xC8\xCA!", "SPITZE!", "PIC!", "PICO!");
			displayFillRect((cx - 8), (ty + 4), 16, 9, false);                          // solid = on the peak
		}
		else if (foxTrend > 0)
		{
			txt = LANG7("GUCLENIYOR", "RISING", "SUBIENDO", "\xD0\xC0\xD1\xD2\xA8\xD2", "STEIGT", "MONTE", "SUBINDO");
			displayFillTriangle(cx, ty, (cx - 9), (ty + 14), (cx + 9), (ty + 14), false); // up
		}
		else if (foxTrend < 0)
		{
			txt = LANG7("ZAYIFLIYOR", "FALLING", "BAJANDO", "\xCF\xC0\xC4\xC0\xC5\xD2", "F\xC4LLT", "DESCEND", "DESCENDO");
			displayFillTriangle(cx, (ty + 14), (cx - 9), ty, (cx + 9), ty, false);        // down
		}
		else
		{
			txt = LANG7("SABIT", "STEADY", "ESTABLE", "\xD0\xCE\xC2\xCD\xCE", "STABIL", "STABLE", "EST\xC1VEL");
			displayFillRect((cx - 9), (ty + 6), 18, 3, false);
		}
		displayPrintAt(36, (ty + 3), txt, FONT_SIZE_2);
	}

	foxDistanceString(buf, sizeof(buf), dbm);
	displayPrintCentered(64, buf, FONT_SIZE_1);

	// The setting currently being edited (UP/DOWN pages through them).
	switch (foxSetting)
	{
		case FOX_SET_FREQ:
			if (foxEntryLen > 0)
			{
				snprintf(buf, sizeof(buf), LANG7(">Frek %s_ kHz", ">Freq %s_ kHz", ">Frec %s_ kHz", ">\xD7\xE0\xF1\xF2 %s_ \xEA\xC3\xF6", ">Freq %s_ kHz", ">Fr\xE9q %s_ kHz", ">Freq %s_ kHz"), foxEntryBuf);
			}
			else
			{
				snprintf(buf, sizeof(buf), LANG7(">Frek %u kHz", ">Freq %u kHz", ">Frec %u kHz", ">\xD7\xE0\xF1\xF2 %u \xEA\xC3\xF6", ">Freq %u kHz", ">Fr\xE9q %u kHz", ">Freq %u kHz"), (unsigned)(foxFreq / 100));
			}
			break;

		case FOX_SET_POWER:
			if (foxEntryLen > 0)
			{
				snprintf(buf, sizeof(buf), LANG7(">Guc %s_ W", ">Power %s_ W", ">Pot. %s_ W", ">\xCC\xEE\xF9\xED %s_ \xC2\xF2", ">Leist %s_ W", ">Puiss %s_ W", ">Pot. %s_ W"), foxEntryBuf);
			}
			else
			{
				snprintf(buf, sizeof(buf), LANG7(">Guc %d W", ">Power %d W", ">Pot. %d W", ">\xCC\xEE\xF9\xED %d \xC2\xF2", ">Leist %d W", ">Puiss %d W", ">Pot. %d W"), foxPowerW);
			}
			break;

		default:
			snprintf(buf, sizeof(buf), LANG7(">Ses %s", ">Sound %s", ">Sonido %s", ">\xC7\xE2\xF3\xEA %s", ">Ton %s", ">Son %s", ">Som %s"), (foxSoundOn ? LANG7("Acik", "On", "S\xED", "\xC2\xEA\xEB", "An", "Oui", "Lig.") : LANG7("Kapali", "Off", "No", "\xC2\xFB\xEA\xEB", "Aus", "Non", "Desl.")));
			break;
	}
	displayPrintCentered(80, buf, FONT_SIZE_2);

	displayPrintCentered(97, LANG7("YUK/ASA=Ayar  0-9=Yaz", "UP/DN=Select 0-9=Type", "ARR/AB=Ajuste 0-9=Teclear", "\xC2\xC2/\xC2\xCD=\xC2\xFB\xE1\xEE\xF0 0-9=\xC2\xE2\xEE\xE4", "H/R=Auswahl 0-9=Eingabe", "HAUT/BAS=Choix 0-9=Saisie", "CIMA/BAIXO=Ajus. 0-9=Dig."), FONT_SIZE_1);
	displayPrintCentered(109, LANG7("YESIL=OK #=Tepe R=Cik", "GREEN=OK #=Peak R=Exit", "VERDE=OK #=Pico R=Salir", "\xC7\xC5\xCB=OK #=\xCF\xE8\xEA \xCA=\xC2\xFB\xF5\xEE\xE4", "GR\xDCN=OK #=Spitze R=Ende", "VERT=OK #=Pic R=Sortir", "VERDE=OK #=Pico R=Sair"), FONT_SIZE_1);

	displayRender();
}

static void foxApplyEntry(void)
{
	int value = 0;

	// The sound guide is a toggle, not a typed value.
	if (foxSetting == FOX_SET_SOUND)
	{
		foxSoundOn = !foxSoundOn;
		return;
	}

	if (foxEntryLen == 0)
	{
		return;
	}

	for (int i = 0; i < foxEntryLen; i++)
	{
		value = (value * 10) + (foxEntryBuf[i] - '0');
	}

	if (foxSetting == FOX_SET_FREQ)
	{
		uint32_t f = (uint32_t) value * 100U; // typed in kHz -> 10 Hz units

		if ((f >= 13000000U) && (f <= 47000000U)) // 130 - 470 MHz
		{
			foxFreq = f;
			trxSetFrequency(foxFreq, foxFreq, DMR_MODE_AUTO);
			foxPeakDbm = -200;
			foxSmoothDbm = -200;
		}
		else
		{
			soundSetMelody(MELODY_NACK_BEEP);
		}
	}
	else // FOX_SET_POWER
	{
		if ((value > 0) && (value <= 1000))
		{
			foxPowerW = value;
		}
		else
		{
			soundSetMelody(MELODY_NACK_BEEP);
		}
	}

	foxEntryLen = 0;
	foxEntryBuf[0] = 0;
}

menuStatus_t menuFoxHunt(uiEvent_t *ev, bool isFirstRun)
{
	if (isFirstRun)
	{
		keypadAlphaEnable = false; // plain digits on this screen

		foxSavedRxFreq = currentChannelData->rxFreq;
		foxSavedTxFreq = currentChannelData->txFreq;
		foxFreq = currentChannelData->rxFreq;
		foxPeakDbm = -200;
		foxSmoothDbm = -200;
		foxTrend = 0;
		foxSetting = FOX_SET_FREQ;
		foxEntryLen = 0;
		foxEntryBuf[0] = 0;
		foxLastUpdate = 0;
		foxLastBeep = 0;

		trxSetFrequency(foxFreq, foxFreq, DMR_MODE_AUTO);
		foxDrawScreen(trxGetRSSIdBm(RADIO_DEVICE_PRIMARY));
		return MENU_STATUS_SUCCESS;
	}

	if (ev->hasEvent)
	{
		// RED: discard a half-typed value, otherwise restore the radio and leave.
		if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
		{
			if (foxEntryLen > 0)
			{
				foxEntryLen = 0;
				foxEntryBuf[0] = 0;
				foxDrawScreen(trxGetRSSIdBm(RADIO_DEVICE_PRIMARY));
			}
			else
			{
				trxSetFrequency(foxSavedRxFreq, foxSavedTxFreq, DMR_MODE_AUTO);
				menuSystemPopPreviousMenu();
			}
			return MENU_STATUS_SUCCESS;
		}

		// UP / DOWN: page through the settings the keypad edits.
		if (KEYCHECK_SHORTUP(ev->keys, KEY_FRONT_UP) || KEYCHECK_SHORTUP(ev->keys, KEY_UP) ||
				KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_INCREMENT))
		{
			foxSetting = (uint8_t)((foxSetting + 1) % FOX_SET_COUNT);
			foxEntryLen = 0;
			foxEntryBuf[0] = 0;
			foxDrawScreen(trxGetRSSIdBm(RADIO_DEVICE_PRIMARY));
			return MENU_STATUS_SUCCESS;
		}
		if (KEYCHECK_SHORTUP(ev->keys, KEY_FRONT_DOWN) || KEYCHECK_SHORTUP(ev->keys, KEY_DOWN) ||
				KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_DECREMENT))
		{
			foxSetting = (uint8_t)((foxSetting == 0) ? (FOX_SET_COUNT - 1) : (foxSetting - 1));
			foxEntryLen = 0;
			foxEntryBuf[0] = 0;
			foxDrawScreen(trxGetRSSIdBm(RADIO_DEVICE_PRIMARY));
			return MENU_STATUS_SUCCESS;
		}

		// GREEN: apply the typed value, or toggle the audio guide.
		if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN))
		{
			foxApplyEntry();
			foxDrawScreen(trxGetRSSIdBm(RADIO_DEVICE_PRIMARY));
			return MENU_STATUS_SUCCESS;
		}

		// HASH: clear the peak hold.
		if (KEYCHECK_SHORTUP(ev->keys, KEY_HASH))
		{
			foxPeakDbm = -200;
			foxDrawScreen(trxGetRSSIdBm(RADIO_DEVICE_PRIMARY));
			return MENU_STATUS_SUCCESS;
		}

		// Digits go into whichever setting is selected.
		if (KEYCHECK_SHORTUP_NUMBER(ev->keys) && (foxSetting != FOX_SET_SOUND))
		{
			if (foxEntryLen < (sizeof(foxEntryBuf) - 1))
			{
				foxEntryBuf[foxEntryLen++] = (char) ev->keys.key;
				foxEntryBuf[foxEntryLen] = 0;
			}
			foxDrawScreen(trxGetRSSIdBm(RADIO_DEVICE_PRIMARY));
			return MENU_STATUS_SUCCESS;
		}
	}

	// Live meter - fast, so sweeping the antenna shows the peak clearly.
	if ((ev->time - foxLastUpdate) > 100)
	{
		int dbm = trxGetRSSIdBm(RADIO_DEVICE_PRIMARY);

		foxLastUpdate = ev->time;

		if (foxSmoothDbm < -190)
		{
			foxSmoothDbm = dbm;
		}

		// Compare against the slow average -> "keep turning" / "turn back".
		if (dbm >= (foxSmoothDbm + 2))
		{
			foxTrend = 1;
		}
		else if (dbm <= (foxSmoothDbm - 2))
		{
			foxTrend = -1;
		}
		else
		{
			foxTrend = 0;
		}
		foxSmoothDbm = (((foxSmoothDbm * 7) + dbm) / 8);

		if (dbm > foxPeakDbm)
		{
			foxPeakDbm = dbm;
		}

		// Audio guide: a blip whose pitch rises with the signal (eyes-free hunting).
		if (foxSoundOn && ((ev->time - foxLastBeep) > 300) && (dbm > -120))
		{
			static int16_t foxBeep[4];
			int32_t sv = getSignalStrength(dbm);

			foxLastBeep = ev->time;
			foxBeep[0] = (int16_t)(400 + ((sv * 1600) / 15));
			foxBeep[1] = 60;
			foxBeep[2] = -1;
			foxBeep[3] = -1;
			soundSetMelody(foxBeep);
		}

		foxDrawScreen(dbm);
	}

	return MENU_STATUS_SUCCESS;
}
