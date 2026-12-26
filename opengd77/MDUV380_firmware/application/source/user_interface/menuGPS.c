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
#include "interfaces/gps.h"
#include "usb/usb_com.h"

#if defined(HAS_GPS)

static void updateScreen(bool isFirstRun, bool forceRedraw);
static void handleEvent(uiEvent_t *ev);

#if defined(HAS_COLOURS) && !(defined(PLATFORM_MD9600) || defined(CPU_MK22FN512VLL12))
#define GPS_COLOUR_SCREEN // see gnsDraw()
static bool gnsActive(void);
#endif

#if defined(PLATFORM_MD9600) || defined(CPU_MK22FN512VLL12)
#define currentPageOnMD9600Is(p)  if (menuDataGlobal.currentItemIndex == (p))
#else
#define currentPageOnMD9600Is(p)
#endif

#define POLAR_GRAPHICS_X_OFFSET     0

#if defined(PLATFORM_MD9600) || defined(CPU_MK22FN512VLL12)
#define POLAR_GRAPHICS_Y_OFFSET    40
#define RSSI_X_OFFSET               0
#define RSSI_BARS_Y_POS            54
#define MAIDENHEAD_HDOP_Y_POS      48
#define NUM_BARS                   14
#define DOT_RADIUS                  1
#define MAIDENHEAD_HDOP_MARGIN      0

#define FONT_SIZE_2_HEIGHT          8

#define VALUES_FONT_SIZE            FONT_SIZE_3
#define VALUES_FONT_SIZE_SMALL      FONT_SIZE_2
#define UNITS_FONT_SIZE             FONT_SIZE_1
#define UNITS_Y_OFFSET              6

#define VALUES_FONT_WIDTH           8
#define VALUES_FONT_HEIGHT         16

#define DIRECTION_REGION_X_OFFSET   2
#define DIRECTION_REGION_H_OFFSET   5
#define CARDINALS_REGION_HEIGHT    (FONT_SIZE_2_HEIGHT - 1)

#define DIRECTION_SATS_X_POS       11
#define DIRECTION_SATS_Y_POS       34

#define DIRECTION_CARDINAL_OFFSET   8
#define DIRECTION_COURSE_X_POS     75
#define DIRECTION_COURSE_Y_POS     29

#define DIRECTION_ALT_X_POS        81
#define DIRECTION_ALT_Y_POS        34

#define DIRECTION_HDOP_X_POS       42
#define DIRECTION_HDOP_Y_POS       34

#define DIRECTION_HEADING_X_POS    28
#define DIRECTION_HEADING_Y_POS    39
#define DIRECTION_HEADING_RADIUS   24
#define TOP_ARROW_OFFSET           (DIRECTION_HEADING_RADIUS - 7)
#define BASE_ARROW_OFFSET         ((DIRECTION_HEADING_RADIUS >> 1) + 1)

#define DIRECTION_FIXTYPE_X_POS    25
#define DIRECTION_FIXTYPE_Y_POS    36

#define DIRECTION_SPEED_X_POS      65
#define DIRECTION_SPEED_Y_POS      47

#define MAX_RADIUS                 22

#define MAX_RSSI_Y_PIXELS          25

#else

#define POLAR_GRAPHICS_Y_OFFSET    72
#define RSSI_X_OFFSET               2
#define RSSI_BARS_Y_POS           120
#define MAIDENHEAD_HDOP_Y_POS      32
#define NUM_BARS                   17
#define DOT_RADIUS                  2
#define MAIDENHEAD_HDOP_MARGIN      8

#define VALUES_FONT_SIZE            FONT_SIZE_4
#define VALUES_FONT_SIZE_SMALL      FONT_SIZE_3
#define UNITS_FONT_SIZE             FONT_SIZE_2
#define UNITS_Y_OFFSET             18

#define VALUES_FONT_WIDTH          16
#define VALUES_FONT_HEIGHT         32

#define DIRECTION_REGION_X_OFFSET   6
#define DIRECTION_REGION_H_OFFSET  13
#define CARDINALS_REGION_HEIGHT     FONT_SIZE_3_HEIGHT

#define DIRECTION_SATS_X_POS      122
#define DIRECTION_SATS_Y_POS       30

#define DIRECTION_CARDINAL_OFFSET  10
#define DIRECTION_COURSE_X_POS     56
#define DIRECTION_COURSE_Y_POS     31

#define DIRECTION_ALT_X_POS        12
#define DIRECTION_ALT_Y_POS        71

#define DIRECTION_HDOP_X_POS      111
#define DIRECTION_HDOP_Y_POS       71

#define DIRECTION_HEADING_X_POS    27
#define DIRECTION_HEADING_Y_POS    39
#define DIRECTION_HEADING_RADIUS   25
#define TOP_ARROW_OFFSET           (DIRECTION_HEADING_RADIUS - 8)
#define BASE_ARROW_OFFSET          (DIRECTION_HEADING_RADIUS >> 1)

#define DIRECTION_FIXTYPE_X_POS    25
#define DIRECTION_FIXTYPE_Y_POS    36

#define DIRECTION_SPEED_X_POS      40
#define DIRECTION_SPEED_Y_POS      98

#define MAX_RADIUS                 44

#define MAX_RSSI_Y_PIXELS          59

#endif

typedef enum
{
	PAGE_COORDS = 0,
#if defined(PLATFORM_MD9600) || defined(CPU_MK22FN512VLL12)
	PAGE_RSSI,
#else
	PAGE_RSSI = 0,
#endif
	PAGE_POLAR,
	PAGE_DIRECTION, // MD9600: Sat/HDOP/Alt, MD-UV380 everything in that page
#if defined(PLATFORM_MD9600) || defined(CPU_MK22FN512VLL12)
	PAGE_DIRECTION_2, // Heading/Course
#endif
	PAGES_MAX
} Pages_t;

typedef enum
{
	FIELD_SATS_CLEAR   = (1 << 0),
	FIELD_SATS_ZERO    = (1 << 1),
	FIELD_COURSE_CLEAR = (1 << 2),
	FIELD_COURSE_ZERO  = (1 << 3),
	FIELD_ALT_CLEAR    = (1 << 4),
	FIELD_ALT_ZERO     = (1 << 5),
	FIELD_HDOP_CLEAR   = (1 << 6),
	FIELD_HDOP_ZERO    = (1 << 7),
	FIELD_SPEED_CLEAR  = (1 << 8),
	FIELD_SPEED_ZERO   = (1 << 9),
	FIELD_BACKGROUND   = (1 << 10),
	FIELD_ALL_CLEAR    = (FIELD_SATS_CLEAR | FIELD_COURSE_CLEAR | FIELD_ALT_CLEAR | FIELD_HDOP_CLEAR | FIELD_SPEED_CLEAR),
	FIELD_ALL_ZERO     = (FIELD_SATS_ZERO | FIELD_COURSE_ZERO | FIELD_ALT_ZERO | FIELD_HDOP_ZERO | FIELD_SPEED_ZERO)
} DirectionFieldsFlags_t;

typedef enum
{
	FIXTYPE_NONE  = (1 << 1),
	FIXTYPE_1D    = (1 << 2),
	FIXTYPE_2D    = (1 << 3),
	FIXTYPE_3D    = (1 << 4),
} DirectionFixtype_t;

static menuStatus_t menuZoneExitCode = MENU_STATUS_SUCCESS;
static uint8_t prevGPSState = 0xff;
static uint32_t updateTick = 0;
static uint16_t prevSatsInView = 0xFFFF;
static char directions[16][4];

menuStatus_t menuGPS(uiEvent_t *ev, bool isFirstRun)
{
	if (isFirstRun)
	{
		menuDataGlobal.numItems = PAGES_MAX;

		// Prepare directions from cardinals
		char *cardinals = (char *)currentLanguage->symbols;
		char *N = &cardinals[0];
		char *S = &cardinals[1];
		char *E = &cardinals[2];
		char *W = &cardinals[3];

		sprintf(directions[0], "%c", *N);
		sprintf(directions[1], "%c%c%c", *N, *N, *E);
		sprintf(directions[2], "%c%c", *N, *E);
		sprintf(directions[3], "%c%c%c", *E, *N, *E);
		sprintf(directions[4], "%c", *E);
		sprintf(directions[5], "%c%c%c", *E, *S, *E);
		sprintf(directions[6], "%c%c", *S, *E);
		sprintf(directions[7], "%c%c%c", *S, *S, *E);
		sprintf(directions[8], "%c", *S);
		sprintf(directions[9], "%c%c%c", *S, *S, *W);
		sprintf(directions[10], "%c%c", *S, *W);
		sprintf(directions[11], "%c%c%c", *W, *S, *W);
		sprintf(directions[12], "%c", *W);
		sprintf(directions[13], "%c%c%c", *W, *N, *W);
		sprintf(directions[14], "%c%c", *N, *W);
		sprintf(directions[15], "%c%c%c", *N, *N, *W);

		prevGPSState = 0xff;

		voicePromptsInit();
		voicePromptsAppendPrompt(PROMPT_SILENCE);
		voicePromptsAppendLanguageString(currentLanguage->gps);
		voicePromptsAppendLanguageString(currentLanguage->menu);
		voicePromptsAppendPrompt(PROMPT_SILENCE);

		updateScreen(true, false);

		return (MENU_STATUS_LIST_TYPE | MENU_STATUS_SUCCESS);
	}
	else
	{
		menuZoneExitCode = MENU_STATUS_SUCCESS;

		if (ev->hasEvent)
		{
			handleEvent(ev);
		}
		else
		{
			updateTick++;
			// Limits updateScreen() calling frequency rate to every second, if a new GPS info is available, GPS_STATUS_TIME_UPDATED excepted.
			// The functions called by updateScreen() are also filtering and limiting the screen redrawing, depending on the displayed page.
			if ((updateTick > 1000) &&
					(gpsData.Status & (GPS_STATUS_FIX_UPDATED | GPS_STATUS_FIXTYPE_UPDATED | GPS_STATUS_POSITION_UPDATED |
							GPS_STATUS_HDOP_UPDATED | GPS_STATUS_COURSE_UPDATED | GPS_STATUS_SPEED_UPDATED | GPS_STATUS_HEIGHT_UPDATED |
							GPS_STATUS_GPS_SATS_UPDATED | GPS_STATUS_BD_SATS_UPDATED)))
			{
				updateTick = 0;
				updateScreen(false, false);
			}
#if defined(GPS_COLOUR_SCREEN)
			else if ((updateTick > 1000) && gnsActive() && (menuDataGlobal.currentItemIndex == PAGE_COORDS) && (gpsData.Status & GPS_STATUS_TIME_UPDATED))
			{
				updateTick = 0;
				updateScreen(false, false); // the UTC clock on the colour page
			}
#endif
		}
	}
	return menuZoneExitCode;
}

static int displayBars(gpsSatellitesData_t *satellitesArray, uint16_t satCount, bool numbersInBold, int dispPosition, float spacing, themeItem_t fgColour, themeItem_t bgColour)
{
	char buf[3];
#if ! defined(HAS_COLOURS)
	uint8_t numberFont = (numbersInBold ? FONT_SIZE_1_BOLD : FONT_SIZE_1);
#else
	uint8_t numberFont = FONT_SIZE_1;
#endif

	for (uint16_t i = 0; i < satCount; i++)
	{
		if (satellitesArray[i].RSSI > 0)
		{
			int xPos = RSSI_X_OFFSET + 2 + dispPosition * spacing;

			if (xPos > (DISPLAY_SIZE_X - spacing + 2))
			{
				break;
			}

			uint16_t sNumber = (satellitesArray[i].Number % 100); // limits to 2 last digits
			// Scale down (max @ 50dB), clipping higher
			int8_t rssi = SAFE_MIN(MAX_RSSI_Y_PIXELS, ((int8_t)((MAX_RSSI_Y_PIXELS * 0.020) * satellitesArray[i].RSSI)));

			displayThemeApply(THEME_ITEM_FG_GPS_NUMBER, THEME_ITEM_BG);
			sprintf(buf, "%d", (sNumber % 10));
			displayPrintAt(xPos + 1, RSSI_BARS_Y_POS, buf, numberFont);

			sprintf(buf, "%d", (sNumber / 10));
			displayPrintAt(xPos + 1, RSSI_BARS_Y_POS - 8, buf, numberFont);

			displayThemeApply(fgColour, bgColour);
			displayFillRect(xPos, RSSI_BARS_Y_POS - 12  - 2 - rssi, spacing - 2, rssi, false);
			displayThemeResetToDefault();

			dispPosition++;

			if (dispPosition > (NUM_BARS - 1))
			{
				return dispPosition;
			}
		}
	}

	return dispPosition;
}

static uint16_t getTotalNumberOfUsableSats(void)
{
	uint16_t n = 0;

	for (uint16_t i = 0; i < gpsData.SatsInViewGP; i++)
	{
		n += ((gpsData.GPSatellites[i].RSSI > 0) ? 1 : 0);
	}

	for (uint16_t i = 0; i < gpsData.SatsInViewBD; i++)
	{
		n += ((gpsData.BDSatellites[i].RSSI > 0) ? 1 : 0);
	}

	return n;
}

static void displayDirectionFixType(DirectionFixtype_t type)
{
	uint16_t fgColour, bgColour;

	displayGetForegroundAndBackgroundColours(&fgColour, &bgColour);
	displayThemeApply(THEME_ITEM_FG_DECORATION, THEME_ITEM_BG);

	displayFillCircle(DIRECTION_HEADING_X_POS, DIRECTION_HEADING_Y_POS, (DIRECTION_HEADING_RADIUS >> 2) + 1, ((type & FIXTYPE_NONE) != 0));

	if (type & (FIXTYPE_1D | FIXTYPE_2D | FIXTYPE_3D))
	{
		displayDrawCircle(DIRECTION_HEADING_X_POS, DIRECTION_HEADING_Y_POS, (DIRECTION_HEADING_RADIUS >> 2) + 1, true);
	}

	if (type & (FIXTYPE_2D | FIXTYPE_3D))
	{
		displayThemeResetToDefault();
		displayPrintAt(DIRECTION_FIXTYPE_X_POS, DIRECTION_FIXTYPE_Y_POS, ((type & FIXTYPE_2D) ? "2" : "3"), FONT_SIZE_2);
	}

	displaySetForegroundAndBackgroundColours(fgColour, bgColour);
}

static void displayDirectionInfoBackground(DirectionFieldsFlags_t flags)
{
	//
	// Full background redrawing
	//
	if (flags & FIELD_BACKGROUND)
	{
		// Clear background
		displayFillRect(0, 16, DISPLAY_SIZE_X, (DISPLAY_SIZE_Y - 16), true);

		displayThemeApply(THEME_ITEM_FG_DECORATION, THEME_ITEM_BG);

		currentPageOnMD9600Is(PAGE_DIRECTION)
		{
			// Sats in view
#if defined(PLATFORM_MD9600) || defined(CPU_MK22FN512VLL12)
			displayPrintAt(DIRECTION_SATS_X_POS - 3, (DIRECTION_SATS_Y_POS - 7), currentLanguage->satellite_short, FONT_SIZE_1);
			displayDrawFastHLine((DIRECTION_SATS_X_POS - 7), (DIRECTION_SATS_Y_POS - 9), 5, true);
			displayDrawFastVLine((DIRECTION_SATS_X_POS - 7), (DIRECTION_SATS_Y_POS - 8), FONT_SIZE_3_HEIGHT + 6, true);
			displayDrawFastHLine((DIRECTION_SATS_X_POS - 7), ((DIRECTION_SATS_Y_POS - 8) + FONT_SIZE_3_HEIGHT + 6), ((2 * 8) + 7), true);
			displayDrawFastVLine(((DIRECTION_SATS_X_POS - 7) + ((2 * 8) + 7)), ((DIRECTION_SATS_Y_POS - 4) + (FONT_SIZE_3_HEIGHT - 1)), 4, true);
#else
			displayPrintAt(DIRECTION_SATS_X_POS, (DIRECTION_SATS_Y_POS - 3), currentLanguage->satellite_short, FONT_SIZE_2);
			displayDrawFastHLine((DIRECTION_SATS_X_POS - 6), (DIRECTION_SATS_Y_POS - 5), 5, true);
			displayDrawFastVLine((DIRECTION_SATS_X_POS - 6), (DIRECTION_SATS_Y_POS - 4), FONT_SIZE_4_HEIGHT, true);
			displayDrawFastHLine((DIRECTION_SATS_X_POS - 6), ((DIRECTION_SATS_Y_POS - 4) + FONT_SIZE_4_HEIGHT), ((2 * 16) + 7), true);
			displayDrawFastVLine(((DIRECTION_SATS_X_POS - 6) + ((2 * 16) + 7)), ((DIRECTION_SATS_Y_POS - 4) + (FONT_SIZE_4_HEIGHT - 4)), 5, true);
#endif

			// Altitude
#if defined(PLATFORM_MD9600) || defined(CPU_MK22FN512VLL12)
			displayPrintAt(DIRECTION_ALT_X_POS - 3, (DIRECTION_ALT_Y_POS - 7), currentLanguage->altitude, FONT_SIZE_1);
			displayPrintAt((DIRECTION_ALT_X_POS + (4 * 8) + 2), (DIRECTION_ALT_Y_POS + 6), "m", FONT_SIZE_1);
			displayDrawFastHLine((DIRECTION_ALT_X_POS - 7), (DIRECTION_ALT_Y_POS - 9), 5, true);
			displayDrawFastVLine((DIRECTION_ALT_X_POS - 7), (DIRECTION_ALT_Y_POS - 8), FONT_SIZE_3_HEIGHT + 6, true);
			displayDrawFastHLine((DIRECTION_ALT_X_POS - 7), ((DIRECTION_ALT_Y_POS - 8) + FONT_SIZE_3_HEIGHT + 6), ((4 * 8) + 7 + 8), true);
			displayDrawFastVLine(((DIRECTION_ALT_X_POS - 7) + ((4 * 8) + 7) + 8), ((DIRECTION_ALT_Y_POS - 4) + (FONT_SIZE_3_HEIGHT - 1)), 4, true);
#else
			displayPrintAt(DIRECTION_ALT_X_POS, (DIRECTION_ALT_Y_POS - 3), currentLanguage->altitude, FONT_SIZE_2);
			displayPrintAt((DIRECTION_ALT_X_POS + (4 * 16) + 2), (DIRECTION_ALT_Y_POS + 18), "m", FONT_SIZE_2);
			displayDrawFastHLine((DIRECTION_ALT_X_POS - 6), (DIRECTION_ALT_Y_POS - 5), 5, true);
			displayDrawFastVLine((DIRECTION_ALT_X_POS - 6), (DIRECTION_ALT_Y_POS - 4), FONT_SIZE_4_HEIGHT, true);
			displayDrawFastHLine((DIRECTION_ALT_X_POS - 6), ((DIRECTION_ALT_Y_POS - 4) + FONT_SIZE_4_HEIGHT), ((4 * 16) + 7 + 10), true);
			displayDrawFastVLine(((DIRECTION_ALT_X_POS - 6) + ((4 * 16) + 7) + 10), ((DIRECTION_ALT_Y_POS - 4) + (FONT_SIZE_4_HEIGHT - 4)), 5, true);
#endif

			// HDOP
#if defined(PLATFORM_MD9600) || defined(CPU_MK22FN512VLL12)
			displayPrintAt(DIRECTION_HDOP_X_POS - 3, (DIRECTION_HDOP_Y_POS - 7), "HDOP", FONT_SIZE_1);
			displayPrintAt((DIRECTION_HDOP_X_POS + (2 * 8) + 2), (DIRECTION_HDOP_Y_POS + 6), "m", FONT_SIZE_1);
			displayDrawFastHLine((DIRECTION_HDOP_X_POS - 7), (DIRECTION_HDOP_Y_POS - 9), 5, true);
			displayDrawFastVLine((DIRECTION_HDOP_X_POS - 7), (DIRECTION_HDOP_Y_POS - 8), FONT_SIZE_3_HEIGHT + 6, true);
			displayDrawFastHLine((DIRECTION_HDOP_X_POS - 7), ((DIRECTION_HDOP_Y_POS - 8) + FONT_SIZE_3_HEIGHT + 6), ((2 * 8) + 7 + 8), true);
			displayDrawFastVLine(((DIRECTION_HDOP_X_POS - 7) + ((2 * 8) + 7) + 8), ((DIRECTION_HDOP_Y_POS - 4) + (FONT_SIZE_3_HEIGHT - 1)), 4, true);
#else
			displayPrintAt(DIRECTION_HDOP_X_POS, (DIRECTION_HDOP_Y_POS - 3), "HDOP", FONT_SIZE_2);
			displayPrintAt((DIRECTION_HDOP_X_POS + (2 * 16) + 2), (DIRECTION_HDOP_Y_POS + 18), "m", FONT_SIZE_2);
			displayDrawFastHLine((DIRECTION_HDOP_X_POS - 6), (DIRECTION_HDOP_Y_POS - 5), 5, true);
			displayDrawFastVLine((DIRECTION_HDOP_X_POS - 6), (DIRECTION_HDOP_Y_POS - 4), FONT_SIZE_4_HEIGHT, true);
			displayDrawFastHLine((DIRECTION_HDOP_X_POS - 6), ((DIRECTION_HDOP_Y_POS - 4) + FONT_SIZE_4_HEIGHT), ((2 * 16) + 7 + 10), true);
			displayDrawFastVLine(((DIRECTION_HDOP_X_POS - 6) + ((2 * 16) + 7) + 10), ((DIRECTION_HDOP_Y_POS - 4) + (FONT_SIZE_4_HEIGHT - 4)), 5, true);
#endif

		}

		currentPageOnMD9600Is(PAGE_DIRECTION_2)
		{
			// Course
			char deg[2] = { 176, 0 };
#if defined(PLATFORM_MD9600) || defined(CPU_MK22FN512VLL12)
			displayPrintAt((DIRECTION_COURSE_X_POS + (3 * 8)), (DIRECTION_COURSE_Y_POS + 1), deg, FONT_SIZE_1);
			displayFillRect(((DIRECTION_COURSE_X_POS + 12) - 12 - 5), (DIRECTION_COURSE_Y_POS - 6), 4, 2, false);
			displayFillRect(((DIRECTION_COURSE_X_POS + 12) + 12 + 1), (DIRECTION_COURSE_Y_POS - 6), 4, 2, false);
			displayDrawFastVLine((DIRECTION_COURSE_X_POS - 7), (((DIRECTION_COURSE_Y_POS - 3) + FONT_SIZE_3_HEIGHT + 2) - 4), 4, true);
			displayDrawFastHLine((DIRECTION_COURSE_X_POS - 6), ((DIRECTION_COURSE_Y_POS - 3) + FONT_SIZE_3_HEIGHT + 1), ((3 * 8) + 7 + 7), true);
			displayDrawFastVLine(((DIRECTION_COURSE_X_POS - 1) + ((3 * 8) + 7 + 2)), (DIRECTION_COURSE_Y_POS - 8), (FONT_SIZE_3_HEIGHT + 7), true);
			displayDrawFastHLine(((DIRECTION_COURSE_X_POS - 1) + ((3 * 8) + 7 + 2) - 4), (DIRECTION_COURSE_Y_POS - 9), 5, true);
#else
			displayPrintAt((DIRECTION_COURSE_X_POS + (3 * 16) + 1), (DIRECTION_COURSE_Y_POS + 5), deg, FONT_SIZE_2);
			displayFillRect(((DIRECTION_COURSE_X_POS + 24) - 12 - 8), (DIRECTION_COURSE_Y_POS - 4), 7, 2, false);
			displayFillRect(((DIRECTION_COURSE_X_POS + 24) + 12 + 1), (DIRECTION_COURSE_Y_POS - 4), 7, 2, false);
			displayDrawFastVLine((DIRECTION_COURSE_X_POS - 2),  (((DIRECTION_COURSE_Y_POS - 5) + FONT_SIZE_4_HEIGHT) - 4), 5, true);
			displayDrawFastHLine((DIRECTION_COURSE_X_POS - 1), ((DIRECTION_COURSE_Y_POS - 5) + FONT_SIZE_4_HEIGHT), ((3 * 16) + 7 + 2), true);
			displayDrawFastVLine(((DIRECTION_COURSE_X_POS - 1) + ((3 * 16) + 7 + 2)), (DIRECTION_COURSE_Y_POS - 5), (FONT_SIZE_4_HEIGHT + 1), true);
			displayDrawFastHLine(((DIRECTION_COURSE_X_POS - 1) + ((3 * 16) + 7 + 2) - 4), (DIRECTION_COURSE_Y_POS - 6), 5, true);
#endif
			// Heading
			{

				for (int16_t i = 0; i < 360; i += 15)
				{
					int16_t x1 = (int16_t)(DIRECTION_HEADING_X_POS + (DIRECTION_HEADING_RADIUS) * cos((double)(i * DEG_TO_RAD)));
					int16_t y1 = (int16_t)(DIRECTION_HEADING_Y_POS + (DIRECTION_HEADING_RADIUS) * sin((double)(i * DEG_TO_RAD)));

					int16_t x2 = (int16_t)(DIRECTION_HEADING_X_POS + (DIRECTION_HEADING_RADIUS - ((i % 45) ? 2 : 4)) * cos((double)(i * DEG_TO_RAD)));
					int16_t y2 = (int16_t)(DIRECTION_HEADING_Y_POS + (DIRECTION_HEADING_RADIUS - ((i % 45) ? 2 : 4)) * sin((double)(i * DEG_TO_RAD)));

					if (i == 270)
					{
						displayThemeApply(THEME_ITEM_FG_GPS_COLOUR, THEME_ITEM_BG);
						displayDrawLine((x1 - 1), y1, (x2 - 1), y2, true);
					}

					displayDrawLine(x1, y1, x2, y2, true);

					if (i == 270)
					{
						displayDrawLine((x1 + 1), y1, (x2 + 1), y2, true);
						displayThemeApply(THEME_ITEM_FG_DECORATION, THEME_ITEM_BG);
					}
				}

				displayDrawCircle(DIRECTION_HEADING_X_POS, DIRECTION_HEADING_Y_POS, DIRECTION_HEADING_RADIUS, true);
				displayDirectionFixType(FIXTYPE_NONE);
			}


			// Speed
			displayPrintAt((DIRECTION_SPEED_X_POS + (3 * VALUES_FONT_WIDTH) + 2), (DIRECTION_SPEED_Y_POS + UNITS_Y_OFFSET), "km/h", UNITS_FONT_SIZE);
		}

		displayThemeResetToDefault();
	}

	//
	// Region clearing
	//
	currentPageOnMD9600Is(PAGE_DIRECTION)
	{
		if (flags & (FIELD_SATS_CLEAR | FIELD_SATS_ZERO))
		{
			displayFillRect(DIRECTION_SATS_X_POS, (DIRECTION_SATS_Y_POS + DIRECTION_REGION_X_OFFSET), (2 * VALUES_FONT_WIDTH), (VALUES_FONT_HEIGHT - DIRECTION_REGION_H_OFFSET), true);
		}

		if (flags & (FIELD_ALT_CLEAR | FIELD_ALT_ZERO))
		{
			displayFillRect(DIRECTION_ALT_X_POS, (DIRECTION_ALT_Y_POS + DIRECTION_REGION_X_OFFSET), (4 * VALUES_FONT_WIDTH), (VALUES_FONT_HEIGHT - DIRECTION_REGION_H_OFFSET), true);
		}

		if (flags & (FIELD_HDOP_CLEAR | FIELD_HDOP_ZERO))
		{
			displayFillRect(DIRECTION_HDOP_X_POS, (DIRECTION_HDOP_Y_POS + DIRECTION_REGION_X_OFFSET), (2 * VALUES_FONT_WIDTH), (VALUES_FONT_HEIGHT - DIRECTION_REGION_H_OFFSET), true);
		}
	}

	currentPageOnMD9600Is(PAGE_DIRECTION_2)
	{
		if (flags & (FIELD_COURSE_CLEAR | FIELD_COURSE_ZERO))
		{
			displayFillRect(((DIRECTION_COURSE_X_POS + ((VALUES_FONT_WIDTH * 3) >> 1)) - 12), (DIRECTION_COURSE_Y_POS - DIRECTION_CARDINAL_OFFSET), (3 * 8), CARDINALS_REGION_HEIGHT, true);
			displayFillRect(DIRECTION_COURSE_X_POS, (DIRECTION_COURSE_Y_POS + DIRECTION_REGION_X_OFFSET), (3 * VALUES_FONT_WIDTH), (VALUES_FONT_HEIGHT - DIRECTION_REGION_H_OFFSET), true);
			displayFillCircle(DIRECTION_HEADING_X_POS, DIRECTION_HEADING_Y_POS, (DIRECTION_HEADING_RADIUS - 6), false);
			displayDirectionFixType(FIXTYPE_NONE);
		}

		if (flags & (FIELD_SPEED_CLEAR | FIELD_SPEED_ZERO))
		{
			displayFillRect(DIRECTION_SPEED_X_POS, (DIRECTION_SPEED_Y_POS + DIRECTION_REGION_X_OFFSET), (3 * VALUES_FONT_WIDTH), (VALUES_FONT_HEIGHT - DIRECTION_REGION_H_OFFSET), true);
		}
	}

	//
	// Zeroing values
	//
	currentPageOnMD9600Is(PAGE_DIRECTION)
	{
		if (flags & FIELD_SATS_ZERO)
		{
			displayPrintAt(DIRECTION_SATS_X_POS, DIRECTION_SATS_Y_POS, "--", VALUES_FONT_SIZE);
		}

		if (flags & FIELD_ALT_ZERO)
		{
			displayPrintAt(DIRECTION_ALT_X_POS, DIRECTION_ALT_Y_POS, "----", VALUES_FONT_SIZE);
		}

		if (flags & FIELD_HDOP_ZERO)
		{
			displayPrintAt(DIRECTION_HDOP_X_POS, DIRECTION_HDOP_Y_POS, "--", VALUES_FONT_SIZE);
		}
	}

	currentPageOnMD9600Is(PAGE_DIRECTION_2)
	{
		if (flags & FIELD_COURSE_ZERO)
		{
			displayPrintAt(((DIRECTION_COURSE_X_POS + ((VALUES_FONT_WIDTH * 3) >> 1)) - 12), (DIRECTION_COURSE_Y_POS - DIRECTION_CARDINAL_OFFSET), "---", VALUES_FONT_SIZE_SMALL);
			displayPrintAt(DIRECTION_COURSE_X_POS, DIRECTION_COURSE_Y_POS, "---", VALUES_FONT_SIZE);
		}

		if (flags & FIELD_SPEED_ZERO)
		{
			displayPrintAt(DIRECTION_SPEED_X_POS, DIRECTION_SPEED_Y_POS, "---", VALUES_FONT_SIZE);
		}
	}
}

static void displayDirectionCourseZeroing(void)
{
	DirectionFixtype_t ft = FIXTYPE_1D;

	if (gpsData.Status & (GPS_STATUS_2D_FIX | GPS_STATUS_3D_FIX))
	{
		ft &= ~FIXTYPE_1D;
		ft |= ((gpsData.Status & GPS_STATUS_2D_FIX) ? FIXTYPE_2D : FIXTYPE_3D);
	}

	displayDirectionInfoBackground(FIELD_COURSE_ZERO);
	displayDirectionFixType(ft);
}

static bool displayDirectionInfo(bool isFirstRun, bool forceRedraw)
{
	char buffer[SCREEN_LINE_BUFFER_SIZE];

	if (gpsData.Status & GPS_STATUS_HAS_FIX)
	{
		uint16_t inViewAndUsableSats = getTotalNumberOfUsableSats();

		if (isFirstRun || forceRedraw || (prevSatsInView != inViewAndUsableSats) ||
				(gpsData.Status & (GPS_STATUS_FIX_UPDATED | GPS_STATUS_COURSE_UPDATED |
						GPS_STATUS_SPEED_UPDATED | GPS_STATUS_HDOP_UPDATED | GPS_STATUS_FIXTYPE_UPDATED | GPS_STATUS_HEIGHT_UPDATED)))
		{
			// Draw the background
			if (isFirstRun || forceRedraw)
			{
				displayDirectionInfoBackground(FIELD_BACKGROUND);
			}

			// Update, only clear screen regions
			if (((isFirstRun || forceRedraw) == false) &&
					((gpsData.Status & (GPS_STATUS_FIX_UPDATED | GPS_STATUS_COURSE_UPDATED |
							GPS_STATUS_SPEED_UPDATED | GPS_STATUS_HDOP_UPDATED | GPS_STATUS_FIXTYPE_UPDATED | GPS_STATUS_HEIGHT_UPDATED))))
			{
				DirectionFieldsFlags_t f = 0;

				if (gpsData.Status & GPS_STATUS_COURSE_UPDATED)
				{
					f |= FIELD_COURSE_CLEAR;
				}

				if (gpsData.Status & GPS_STATUS_SPEED_UPDATED)
				{
					f |= FIELD_SPEED_CLEAR;
				}

				if (gpsData.Status & GPS_STATUS_HDOP_UPDATED)
				{
					f |= FIELD_HDOP_CLEAR;
				}

				if (gpsData.Status & GPS_STATUS_HEIGHT_UPDATED)
				{
					f |= FIELD_ALT_CLEAR;
				}

				displayDirectionInfoBackground(f);
			}

			if (isFirstRun || forceRedraw || (prevSatsInView != inViewAndUsableSats))
			{
				currentPageOnMD9600Is(PAGE_DIRECTION)
				{
					displayDirectionInfoBackground(FIELD_SATS_CLEAR);
					snprintf(buffer, SCREEN_LINE_BUFFER_SIZE, "%2u", inViewAndUsableSats);
					displayPrintAt(DIRECTION_SATS_X_POS, DIRECTION_SATS_Y_POS, buffer, VALUES_FONT_SIZE);
				}
			}

			currentPageOnMD9600Is(PAGE_DIRECTION_2)
			{
				if (isFirstRun || forceRedraw || (gpsData.Status & (GPS_STATUS_FIX_UPDATED | GPS_STATUS_FIXTYPE_UPDATED | GPS_STATUS_COURSE_UPDATED)))
				{
					DirectionFixtype_t ft = FIXTYPE_1D;

					if (gpsData.Status & (GPS_STATUS_2D_FIX | GPS_STATUS_3D_FIX))
					{
						ft &= ~FIXTYPE_1D;
						ft |= ((gpsData.Status & GPS_STATUS_2D_FIX) ? FIXTYPE_2D : FIXTYPE_3D);
					}

					displayDirectionFixType(ft);
				}

				if (isFirstRun || forceRedraw || (gpsData.Status & GPS_STATUS_COURSE_UPDATED))
				{
					int dir = (int)(((gpsData.CourseInHundredthDeg * 1E-2) + 11.25f) / 22.5f);

					if (gpsData.SpeedInHundredthKn > GPS_SPEED_THRESHOLD_MIN)
					{
						int16_t x1, x2, x3, y1, y2, y3;

						snprintf(buffer, SCREEN_LINE_BUFFER_SIZE, "%s", directions[dir % 16]);
						displayPrintAt(((DIRECTION_COURSE_X_POS + ((VALUES_FONT_WIDTH * 3) >> 1)) - ((strlen(buffer) * 8) >> 1)), (DIRECTION_COURSE_Y_POS - DIRECTION_CARDINAL_OFFSET), buffer, VALUES_FONT_SIZE_SMALL);

						snprintf(buffer, SCREEN_LINE_BUFFER_SIZE, "%03u", (uint16_t)(gpsData.CourseInHundredthDeg * 1E-2));
						displayPrintAt(DIRECTION_COURSE_X_POS, DIRECTION_COURSE_Y_POS, buffer, VALUES_FONT_SIZE);

						displayThemeApply(THEME_ITEM_FG_GPS_COLOUR, THEME_ITEM_BG);

						// Needle
						float needle = ((gpsData.CourseInHundredthDeg * 1E-2) - 90.0);

						if (needle > 360.0)
						{
							needle -= 360.0;
						}

						needle *= DEG_TO_RAD;

						x1 = (int16_t)(DIRECTION_HEADING_X_POS + 1 + TOP_ARROW_OFFSET * cos(needle));
						y1 = (int16_t)(DIRECTION_HEADING_Y_POS + 1 + TOP_ARROW_OFFSET * sin(needle));

						x2 = (int16_t)(DIRECTION_HEADING_X_POS + 1 + BASE_ARROW_OFFSET * cos(needle + (30 * DEG_TO_RAD)));
						y2 = (int16_t)(DIRECTION_HEADING_Y_POS + 1 + BASE_ARROW_OFFSET * sin(needle + (30 * DEG_TO_RAD)));

						x3 = (int16_t)(DIRECTION_HEADING_X_POS + 1 + BASE_ARROW_OFFSET * cos(needle - (30 * DEG_TO_RAD)));
						y3 = (int16_t)(DIRECTION_HEADING_Y_POS + 1 + BASE_ARROW_OFFSET * sin(needle - (30 * DEG_TO_RAD)));

						displayFillTriangle(x1, y1, x2, y2, x3, y3, true);
						displayThemeResetToDefault();
					}
					else
					{
						displayDirectionCourseZeroing();
					}
				}

				if (isFirstRun || forceRedraw || (gpsData.Status & GPS_STATUS_SPEED_UPDATED))
				{
					uint16_t speed = (uint16_t)((gpsData.SpeedInHundredthKn * 1E-2) * KMPH_PER_KNOT);

					// Speed < 1km/h and Course is not not updated => display zero course
					if ((speed == 0) && ((isFirstRun || forceRedraw) == false) && ((gpsData.Status & GPS_STATUS_COURSE_UPDATED) == 0))
					{
						displayDirectionCourseZeroing();
					}

					snprintf(buffer, SCREEN_LINE_BUFFER_SIZE, "%03u", speed);
					displayPrintAt(DIRECTION_SPEED_X_POS, DIRECTION_SPEED_Y_POS, buffer, VALUES_FONT_SIZE);
				}
			}

			currentPageOnMD9600Is(PAGE_DIRECTION)
			{
				if (isFirstRun || forceRedraw || (gpsData.Status & GPS_STATUS_HDOP_UPDATED))
				{
					if (gpsData.AccuracyInCm < 100)
					{
						snprintf(buffer, SCREEN_LINE_BUFFER_SIZE, "%s", "<1");
					}
					else
					{
						snprintf(buffer, SCREEN_LINE_BUFFER_SIZE, "%2u", SAFE_MIN((gpsData.AccuracyInCm / 100), 99));
					}

					displayPrintAt(DIRECTION_HDOP_X_POS, DIRECTION_HDOP_Y_POS, buffer, VALUES_FONT_SIZE);
				}
			}

			if (isFirstRun || forceRedraw || (gpsData.Status & GPS_STATUS_HEIGHT_UPDATED))
			{
				currentPageOnMD9600Is(PAGE_DIRECTION)
				{
					snprintf(buffer, SCREEN_LINE_BUFFER_SIZE, "%4d", gpsData.HeightInM);
					displayPrintAt(DIRECTION_ALT_X_POS, DIRECTION_ALT_Y_POS, buffer, VALUES_FONT_SIZE);
				}
			}

			return true;
		}
	}
	else
	{
		//                               |--> fix got lost
		if (isFirstRun || forceRedraw || (gpsData.Status & GPS_STATUS_FIX_UPDATED))
		{
			displayDirectionInfoBackground((FIELD_BACKGROUND | FIELD_ALL_ZERO));
			return true;
		}
	}

	return false;
}

static bool displayRSSI(bool isFirstRun, bool forceRedraw)
{
	float spacing = 9.0;
	int dispPosition = 0;

	if (isFirstRun || forceRedraw || (gpsData.Status & (GPS_STATUS_GPS_SATS_UPDATED | GPS_STATUS_BD_SATS_UPDATED)))
	{
		// Update, only clear screen regions
		if (((isFirstRun || forceRedraw) == false) && (gpsData.Status & (GPS_STATUS_GPS_SATS_UPDATED | GPS_STATUS_BD_SATS_UPDATED)))
		{
			// Bars.
			displayFillRect(0, (RSSI_BARS_Y_POS - 12 - 2 - MAX_RSSI_Y_PIXELS), DISPLAY_SIZE_X, MAX_RSSI_Y_PIXELS, true);
			// Numbers
			displayFillRect(0, (RSSI_BARS_Y_POS - 8), DISPLAY_SIZE_X, (8 * 2), true);
		}

		if (isFirstRun || forceRedraw)
		{
			for(int i = 0; i < NUM_BARS; i++)
			{
				int xPos = 2 + (i * spacing);

				displayFillRect(RSSI_X_OFFSET + xPos, RSSI_BARS_Y_POS - 12 - 2, spacing - 2, 2, false);
			}
		}

		if ((gpsData.SatsInViewGP + gpsData.SatsInViewBD) > 0)
		{
			dispPosition = displayBars(gpsData.GPSatellites, gpsData.SatsInViewGP, false, dispPosition, spacing, THEME_ITEM_FG_GPS_COLOUR, THEME_ITEM_BG);
			displayBars(gpsData.BDSatellites, gpsData.SatsInViewBD, true, dispPosition, spacing, THEME_ITEM_FG_BD_COLOUR, THEME_ITEM_BG);
		}

		return true;
	}

	return false;
}

static void displaySatellitesPolar(gpsSatellitesData_t *satellitesArray, bool circle)
{
	float az, elFactor, s, c;
	int x, y;

	for (int i = 0; ((i < 32) && (satellitesArray[i].Number != 0)); i++)
	{
		if (satellitesArray[i].RSSI > 0)
		{
			az = (M_PI * satellitesArray[i].Az) / 180.0;

			if (satellitesArray[i].El <= 0)
			{
				elFactor = 0;// put in the middle of the screen if there is no real elevation data
			}
			else
			{
				elFactor = (1 - (fabs(satellitesArray[i].El) / 90)) * MAX_RADIUS;
			}

			s = sin(az);
			c = cos(az);
			x = POLAR_GRAPHICS_X_OFFSET + (DISPLAY_SIZE_X / 2) + (s * elFactor);
			y = POLAR_GRAPHICS_Y_OFFSET - (c * elFactor);
#if ! defined(HAS_COLOURS)
			if (circle)
			{
				displayFillCircle(x, y, (DOT_RADIUS + 1), false);
				displayDrawCircle(x, y, (DOT_RADIUS + 1), true);
			}
			else
#endif
			{
				displayFillCircle(x, y, (DOT_RADIUS + 1), true);
			}
		}
	}
}

static bool displayPolar(bool isFirstRun, bool forceRedraw)
{
	if (isFirstRun || forceRedraw || (gpsData.Status & (GPS_STATUS_GPS_SATS_UPDATED | GPS_STATUS_BD_SATS_UPDATED)))
	{
		displayThemeApply(THEME_ITEM_FG_POLAR_DRAWING, THEME_ITEM_BG);

		// Update, only clear screen region
		if (((isFirstRun || forceRedraw) == false) && (gpsData.Status & (GPS_STATUS_GPS_SATS_UPDATED | GPS_STATUS_BD_SATS_UPDATED)))
		{
			displayFillCircle(POLAR_GRAPHICS_X_OFFSET + (DISPLAY_SIZE_X / 2), POLAR_GRAPHICS_Y_OFFSET, MAX_RADIUS, false);
		}

		displayDrawCircle(POLAR_GRAPHICS_X_OFFSET + (DISPLAY_SIZE_X / 2), POLAR_GRAPHICS_Y_OFFSET, MAX_RADIUS, true);
		displayDrawCircle(POLAR_GRAPHICS_X_OFFSET + (DISPLAY_SIZE_X / 2), POLAR_GRAPHICS_Y_OFFSET, (MAX_RADIUS / 3 ) * 2, true);
		displayDrawCircle(POLAR_GRAPHICS_X_OFFSET + (DISPLAY_SIZE_X / 2), POLAR_GRAPHICS_Y_OFFSET, (MAX_RADIUS / 3 ), true);

		displayDrawFastVLine(POLAR_GRAPHICS_X_OFFSET + (DISPLAY_SIZE_X / 2),
				(POLAR_GRAPHICS_Y_OFFSET) - (MAX_RADIUS + 4), (MAX_RADIUS + 4) * 2, true);
		displayDrawFastHLine((POLAR_GRAPHICS_X_OFFSET + (DISPLAY_SIZE_X / 2)) - (MAX_RADIUS + 4),
				(POLAR_GRAPHICS_Y_OFFSET), (MAX_RADIUS + 4) * 2, true);

		if ((gpsData.SatsInViewGP + gpsData.SatsInViewBD) > 0)
		{
			displayThemeApply(THEME_ITEM_FG_GPS_COLOUR, THEME_ITEM_BG);
			displaySatellitesPolar(gpsData.GPSatellites, false);
			displayThemeApply(THEME_ITEM_FG_BD_COLOUR, THEME_ITEM_BG);
			displaySatellitesPolar(gpsData.BDSatellites, true);
		}

		displayThemeResetToDefault();

		return true;
	}

	return false;
}

static bool displayCoords(bool isFirstRun, bool forceRedraw)
{
	char buffer[LOCATION_TEXT_BUFFER_SIZE]; // larger screen is available on MD-UV380 and friends

	if (gpsData.Status & GPS_STATUS_HAS_FIX)
	{
		if (isFirstRun || forceRedraw || (gpsData.Status & (GPS_STATUS_FIX_UPDATED | GPS_STATUS_POSITION_UPDATED | GPS_STATUS_HDOP_UPDATED | GPS_STATUS_HEIGHT_UPDATED)))
		{
			char maidenheadBuf[7];
			char *p;

			// Update, only clear screen regions
			if (((isFirstRun || forceRedraw) == false) && (gpsData.Status & (GPS_STATUS_FIX_UPDATED | GPS_STATUS_POSITION_UPDATED | GPS_STATUS_HDOP_UPDATED | GPS_STATUS_HEIGHT_UPDATED)))
			{
				displayFillRect(0, 16, DISPLAY_SIZE_X, FONT_SIZE_3_HEIGHT, true);
#if defined(PLATFORM_MD9600) || defined(CPU_MK22FN512VLL12)
				displayFillRect(0, 32, DISPLAY_SIZE_X, FONT_SIZE_3_HEIGHT, true);
#endif
				displayFillRect(0, MAIDENHEAD_HDOP_Y_POS, DISPLAY_SIZE_X, FONT_SIZE_3_HEIGHT, true);
			}

			buildLocationAndMaidenheadStrings(buffer, maidenheadBuf, true);

			p = strchr(buffer, ' ');

			*p = 0; // split locations Lat/Lon parts

#if defined(PLATFORM_MD9600) || defined(CPU_MK22FN512VLL12)
			// Lat: Centered
			displayPrintAt(((DISPLAY_SIZE_X - (8 * 8)) >> 1), 16, buffer, FONT_SIZE_3);

			// Lon: Centered
			displayPrintAt(((DISPLAY_SIZE_X - (9 * 8)) >> 1), 32, (p + 1), FONT_SIZE_3);
#else
			// Lat: Left
			displayPrintAt(5, 16, buffer, FONT_SIZE_3);

			// Lon: Right
			displayPrintAt((DISPLAY_SIZE_X - ((9 * 8) + 5)), 16, (p + 1), FONT_SIZE_3);
#endif

			displayPrintAt(MAIDENHEAD_HDOP_MARGIN, MAIDENHEAD_HDOP_Y_POS, maidenheadBuf, FONT_SIZE_3);

			if (gpsData.AccuracyInCm < 100)
			{
				snprintf(buffer, SCREEN_LINE_BUFFER_SIZE, "%s", "+/-<1m");
			}
			else
			{
				snprintf(buffer, SCREEN_LINE_BUFFER_SIZE, "+/-%dm", (gpsData.AccuracyInCm / 100));
			}

			displayPrintAt((DISPLAY_SIZE_X - ((strlen(buffer) * 8) + MAIDENHEAD_HDOP_MARGIN)), MAIDENHEAD_HDOP_Y_POS, buffer, FONT_SIZE_3);

			return true;
		}
	}

	return false;
}

#if defined(GPS_COLOUR_SCREEN)
// ---------------------------------------------------------------------------
// The colour GPS pages (TA8BMO), drawn when the new screen is chosen
// (uiUtilityNewScreen); the classic pages above are kept for the classic screen.
// Each page is redrawn whole under the 21 pixel title whenever there is new GPS
// data, which the GPS sends about once a second.
//   1: fix type, satellites used and UTC time / latitude, longitude / locator
//      and accuracy / signal bars, GPS blue and BeiDou orange, with numbers
//   2: sky view, elevation rings at 30 and 60 degrees, GPS as dots and BeiDou
//      as squares, coloured by signal
//   3: compass with the course needle / course and speed, big / altitude,
//      accuracy, satellites and fix type
// Drawing in the foreground colour: displayFillRect(..., false), but the line,
// circle and triangle calls (..., true) - false draws them in the background.
// ---------------------------------------------------------------------------
#define GNS_TOP          21
#define GNS_BAR_BASE    SCR_SEL(109, 101)
#define GNS_BAR_MAX      SCR_SEL(30, 20)
#define GNS_SKY_X        80
#define GNS_SKY_Y        SCR_SEL(76, 71)
#define GNS_SKY_R        SCR_SEL(44, 38)
#define GNS_CMP_X        38
#define GNS_CMP_Y        SCR_SEL(60, 58)
#define GNS_CMP_R        32

static uint16_t gnsBg;

static bool gnsActive(void)
{
	return uiUtilityNewScreen();
}

static void gnsColour(uint32_t onDark, uint32_t onLight)
{
	displaySetForegroundAndBackgroundColours(uiUtilityScreenColour(onDark, onLight), gnsBg);
}

static void gnsPrint(int16_t x, int16_t y, const char *text, ucFont_t font, ucTextAlign_t align, uint32_t onDark, uint32_t onLight)
{
	gnsColour(onDark, onLight);
	displayPrintCore(x, y, text, font, align, false);
}

// Text centred on a rounded pad; charWidth is the font's.
static void gnsPad(int16_t x, int16_t y, int16_t w, int16_t h, const char *text, ucFont_t font, int16_t charWidth, int16_t textY,
		uint32_t padDark, uint32_t padLight, uint32_t textDark, uint32_t textLight)
{
	uint16_t pad = uiUtilityScreenColour(padDark, padLight);

	displaySetForegroundAndBackgroundColours(pad, pad);
	displayFillRoundRect(x, y, w, h, 3, false);
	displaySetForegroundAndBackgroundColours(uiUtilityScreenColour(textDark, textLight), pad);
	displayPrintCore((x + ((w - ((int16_t) strlen(text) * charWidth)) / 2)), textY, text, font, TEXT_ALIGN_LEFT, false);
}

// Green, amber or red: a satellite's signal (dB-Hz).
static uint16_t gnsSignalColour(int8_t rssi)
{
	return ((rssi >= 30) ? uiUtilityScreenColour(0x8FE36AU, 0x207A20U) :
			((rssi >= 20) ? uiUtilityScreenColour(0xFFC857U, 0x8A5A00U) : uiUtilityScreenColour(0xFF6A5AU, 0xB01010U)));
}

// Green, amber or red: the position accuracy, under 5 m, under 20 m, worse.
static uint16_t gnsAccuracyColour(void)
{
	return ((gpsData.AccuracyInCm < 500) ? uiUtilityScreenColour(0x8FE36AU, 0x207A20U) :
			((gpsData.AccuracyInCm < 2000) ? uiUtilityScreenColour(0xFFC857U, 0x8A5A00U) : uiUtilityScreenColour(0xFF6A5AU, 0xB01010U)));
}

static void gnsAccuracyText(char *buf, size_t len)
{
	if (gpsData.AccuracyInCm < 100)
	{
		snprintf(buf, len, "%s", "+/-<1m");
	}
	else
	{
		snprintf(buf, len, "+/-%um", SAFE_MIN((gpsData.AccuracyInCm / 100), 99));
	}
}

static const char *gnsFixText(void)
{
	if ((gpsData.Status & GPS_STATUS_HAS_FIX) == 0)
	{
		return LANG7("YOK", "NO", "NO", "\xCD\xC5\xD2", "KEIN", "NON", "N\xC3O", "NIE", "NO");
	}

	return ((gpsData.Status & GPS_STATUS_3D_FIX) ? "3D" : ((gpsData.Status & GPS_STATUS_2D_FIX) ? "2D" : "FIX"));
}

// Page 1 bars: one per satellite heard, GPS first, as many as fit.
static int gnsBars(gpsSatellitesData_t *sats, uint16_t count, int pos, bool beiDou)
{
	char buf[2];

	for (uint16_t i = 0; ((i < count) && (pos < NUM_BARS)); i++)
	{
		if (sats[i].RSSI > 0)
		{
			int16_t x = (4 + (pos * 9));
			int16_t h = SAFE_MIN(GNS_BAR_MAX, ((sats[i].RSSI * GNS_BAR_MAX) / 50));
			uint16_t n = (sats[i].Number % 100);
			bool weak = (sats[i].RSSI < 20);

			if (beiDou)
			{
				gnsColour((weak ? 0x7A4A20U : 0xFF9A3AU), (weak ? 0xE0B890U : 0xB05000U));
			}
			else
			{
				gnsColour((weak ? 0x2A5A80U : 0x3FA9F5U), (weak ? 0x98C0E0U : 0x0A5A9AU));
			}
			displayFillRect(x, (GNS_BAR_BASE - h), 7, h, false);

			buf[1] = 0;
			buf[0] = (char) ('0' + (n / 10));
			gnsPrint((x + 1), SCR_SEL(112, 104), buf, FONT_SIZE_1, TEXT_ALIGN_LEFT, 0x9AA6BDU, 0x404858U);
			buf[0] = (char) ('0' + (n % 10));
			gnsPrint((x + 1), SCR_SEL(120, 112), buf, FONT_SIZE_1, TEXT_ALIGN_LEFT, 0x9AA6BDU, 0x404858U);

			pos++;
		}
	}

	return pos;
}

static void gnsDrawCoords(void)
{
	char buf[LOCATION_TEXT_BUFFER_SIZE];
	bool fix = ((gpsData.Status & GPS_STATUS_HAS_FIX) != 0);
	bool threeD = (fix && (gpsData.Status & GPS_STATUS_3D_FIX));
	int pos;

	// Fix type, satellites, UTC time.
	gnsPad(3, 23, 26, 10, gnsFixText(), FONT_SIZE_1, 6, 24,
			(fix ? (threeD ? 0x1F4A2AU : 0x4A3410U) : 0x5A1A1AU), (fix ? (threeD ? 0xD8F0D0U : 0xF8E6C0U) : 0xF8D4D4U),
			(fix ? (threeD ? 0x8FE36AU : 0xFFC857U) : 0xFF9A8AU), (fix ? (threeD ? 0x1A6A1AU : 0x7A4A00U) : 0xA01010U));
	snprintf(buf, sizeof(buf), "%u %s", getTotalNumberOfUsableSats(), LANG7("uydu", "sats", "sat.", "\xF1\xEF", "Sat.", "sats", "sat.", "sat.", "sat."));
	gnsPrint(33, 24, buf, FONT_SIZE_1, TEXT_ALIGN_LEFT, 0x9AA6BDU, 0x404858U);
	if (gpsData.Status & GPS_STATUS_HAS_TIME)
	{
		uint32_t t = (gpsData.Time % 86400U);

		snprintf(buf, sizeof(buf), "%02u:%02u:%02uZ", (unsigned) (t / 3600U), (unsigned) ((t / 60U) % 60U), (unsigned) (t % 60U));
		gnsPrint(0, 24, buf, FONT_SIZE_1, TEXT_ALIGN_RIGHT, 0x4FD8FFU, 0x0068A0U);
	}

	if (fix)
	{
		char maidenheadBuf[7];
		char *p;

		buildLocationAndMaidenheadStrings(buf, maidenheadBuf, true);
		p = strchr(buf, ' ');
		if (p != NULL)
		{
			*p = 0; // latitude on the left, longitude on the right
			gnsPrint(0, 37, (p + 1), FONT_SIZE_3, TEXT_ALIGN_RIGHT, 0xFFFFFFU, 0x101010U);
		}
		gnsPrint(4, 37, buf, FONT_SIZE_3, TEXT_ALIGN_LEFT, 0xFFFFFFU, 0x101010U);

		gnsPad(3, 54, 58, 15, maidenheadBuf, FONT_SIZE_3, 8, 54, 0x4A3410U, 0xF8E6C0U, 0xFFC857U, 0x7A4A00U);

		gnsAccuracyText(buf, sizeof(buf));
		displaySetForegroundAndBackgroundColours(gnsAccuracyColour(), gnsBg);
		displayPrintCore(0, 54, buf, FONT_SIZE_3, TEXT_ALIGN_RIGHT, false);
	}
	else
	{
		gnsPrint(0, 45, currentLanguage->gps_acquiring, FONT_SIZE_3, TEXT_ALIGN_CENTER, 0xFFC857U, 0x7A4A00U);
	}

	// Legend, then the bars.
	gnsColour(0x3FA9F5U, 0x0A5A9AU);
	displayFillRect(4, 73, 5, 5, false);
	gnsPrint(11, 72, "GPS", FONT_SIZE_1, TEXT_ALIGN_LEFT, 0x3FA9F5U, 0x0A5A9AU);
	gnsColour(0xFF9A3AU, 0xB05000U);
	displayFillRect(36, 73, 5, 5, false);
	gnsPrint(43, 72, "BDS", FONT_SIZE_1, TEXT_ALIGN_LEFT, 0xFF9A3AU, 0xB05000U);

	gnsColour(0x2A3440U, 0xB8C0C8U);
	displayFillRect(3, (GNS_BAR_BASE + 1), (DISPLAY_SIZE_X - 6), 1, false);

	pos = gnsBars(gpsData.GPSatellites, gpsData.SatsInViewGP, 0, false);
	gnsBars(gpsData.BDSatellites, gpsData.SatsInViewBD, pos, true);
}

static void gnsDottedCircle(int16_t cx, int16_t cy, int16_t r)
{
	for (int a = 0; a < 360; a += 8)
	{
		displayFillRect((int16_t) (cx + (r * cosf(a * DEG_TO_RAD))), (int16_t) (cy + (r * sinf(a * DEG_TO_RAD))), 1, 1, false);
	}
}

static void gnsSkySats(gpsSatellitesData_t *sats, bool beiDou)
{
	for (int i = 0; ((i < (int) GPS_STORAGE_MAX) && (sats[i].Number != 0)); i++)
	{
		if (sats[i].RSSI > 0)
		{
			float az = ((M_PI * sats[i].Az) / 180.0f);
			float r = ((sats[i].El <= 0) ? 0.0f : ((1.0f - (fabsf((float) sats[i].El) / 90.0f)) * GNS_SKY_R)); // no elevation: the middle
			int16_t x = (int16_t) (GNS_SKY_X + (sinf(az) * r));
			int16_t y = (int16_t) (GNS_SKY_Y - (cosf(az) * r));

			displaySetForegroundAndBackgroundColours(gnsSignalColour(sats[i].RSSI), gnsBg);
			if (beiDou)
			{
				displayFillRect((x - 3), (y - 3), 6, 6, false);
			}
			else
			{
				displayFillCircle(x, y, 3, true);
			}
		}
	}
}

static void gnsDrawSky(void)
{
	char buf[12];
	const char *cardinals = (const char *) currentLanguage->symbols; // N, S, E, W

	snprintf(buf, sizeof(buf), "GPS %u", gpsData.SatsInViewGP);
	gnsPrint(3, 23, buf, FONT_SIZE_1, TEXT_ALIGN_LEFT, 0x3FA9F5U, 0x0A5A9AU);
	snprintf(buf, sizeof(buf), "BDS %u", gpsData.SatsInViewBD);
	gnsPrint(0, 23, buf, FONT_SIZE_1, TEXT_ALIGN_RIGHT, 0xFF9A3AU, 0xB05000U);

	gnsColour(0x121A24U, 0xEEF2F6U);
	displayFillCircle(GNS_SKY_X, GNS_SKY_Y, GNS_SKY_R, true);
	gnsColour(0x24384EU, 0xB8C4D0U);
	gnsDottedCircle(GNS_SKY_X, GNS_SKY_Y, ((GNS_SKY_R * 2) / 3));
	gnsDottedCircle(GNS_SKY_X, GNS_SKY_Y, (GNS_SKY_R / 3));
	displayDrawFastVLine(GNS_SKY_X, (GNS_SKY_Y - GNS_SKY_R), (GNS_SKY_R * 2), true);
	displayDrawFastHLine((GNS_SKY_X - GNS_SKY_R), GNS_SKY_Y, (GNS_SKY_R * 2), true);
	gnsColour(0x2F4A66U, 0x8898A8U);
	displayDrawCircle(GNS_SKY_X, GNS_SKY_Y, GNS_SKY_R, true);

	buf[1] = 0;
	buf[0] = cardinals[0];
	gnsPrint((GNS_SKY_X - 2), (GNS_SKY_Y - GNS_SKY_R + 3), buf, FONT_SIZE_1, TEXT_ALIGN_LEFT, 0xFF6A5AU, 0xB01010U);
	buf[0] = cardinals[1];
	gnsPrint((GNS_SKY_X - 2), (GNS_SKY_Y + GNS_SKY_R - 10), buf, FONT_SIZE_1, TEXT_ALIGN_LEFT, 0x9AA6BDU, 0x404858U);
	buf[0] = cardinals[2];
	gnsPrint((GNS_SKY_X + GNS_SKY_R - 8), (GNS_SKY_Y - 9), buf, FONT_SIZE_1, TEXT_ALIGN_LEFT, 0x9AA6BDU, 0x404858U);
	buf[0] = cardinals[3];
	gnsPrint((GNS_SKY_X - GNS_SKY_R + 3), (GNS_SKY_Y - 9), buf, FONT_SIZE_1, TEXT_ALIGN_LEFT, 0x9AA6BDU, 0x404858U);

	gnsSkySats(gpsData.GPSatellites, false);
	gnsSkySats(gpsData.BDSatellites, true);

	// Legend: the shapes on the left, the signal colours on the right.
	gnsColour(0x9AA6BDU, 0x404858U);
	displayFillCircle(6, SCR_SEL(123, 115), 2, true);
	displayFillRect(32, SCR_SEL(121, 113), 5, 5, false);
	gnsPrint(11, SCR_SEL(120, 112), "GPS", FONT_SIZE_1, TEXT_ALIGN_LEFT, 0x9AA6BDU, 0x404858U);
	gnsPrint(39, SCR_SEL(120, 112), "BDS", FONT_SIZE_1, TEXT_ALIGN_LEFT, 0x9AA6BDU, 0x404858U);
	gnsPrint(0, SCR_SEL(120, 112), LANG7("zay\223f", "weak", "d\xE9""bil", "\xF1\xEB\xE0\xE1", "schw.", "bas", "fraco", "s\210aby", "debole"), FONT_SIZE_1, TEXT_ALIGN_RIGHT, 0xFF6A5AU, 0xB01010U);
	gnsPrint(98, SCR_SEL(120, 112), LANG7("iyi", "good", "bien", "\xF5\xEE\xF0", "gut", "bon", "bom", "dobry", "buono"), FONT_SIZE_1, TEXT_ALIGN_LEFT, 0x8FE36AU, 0x207A20U);
}

static void gnsTile(int16_t x, int16_t w, const char *label, const char *value, uint16_t valueColour)
{
	uint16_t pad = uiUtilityScreenColour(0x1A2230U, 0xE4E8EEU);

	displaySetForegroundAndBackgroundColours(pad, pad);
	displayFillRoundRect(x, SCR_SEL(104, 96), w, 23, 3, false);
	displaySetForegroundAndBackgroundColours(uiUtilityScreenColour(0x9AA6BDU, 0x404858U), pad);
	displayPrintCore((x + 3), SCR_SEL(106, 98), label, FONT_SIZE_1, TEXT_ALIGN_LEFT, false);
	displaySetForegroundAndBackgroundColours(valueColour, pad);
	displayPrintCore((x + 3), SCR_SEL(116, 108), value, FONT_SIZE_2, TEXT_ALIGN_LEFT, false);
}

static void gnsDrawDirection(void)
{
	char buf[SCREEN_LINE_BUFFER_SIZE];
	char deg[2] = { 176, 0 };
	const char *cardinals = (const char *) currentLanguage->symbols; // N, S, E, W
	bool fix = ((gpsData.Status & GPS_STATUS_HAS_FIX) != 0);
	bool moving = (fix && (gpsData.SpeedInHundredthKn > GPS_SPEED_THRESHOLD_MIN));
	float course = (gpsData.CourseInHundredthDeg * 1E-2f);
	uint16_t grey = uiUtilityScreenColour(0x9AA6BDU, 0x404858U);

	// Compass: ticks every 15 degrees, north in red, the letters inside.
	gnsColour(0x121A24U, 0xEEF2F6U);
	displayFillCircle(GNS_CMP_X, GNS_CMP_Y, GNS_CMP_R, true);
	for (int a = 0; a < 360; a += 15)
	{
		float r = ((a - 90) * DEG_TO_RAD);
		int16_t len = ((a % 90) ? 2 : 5);

		if (a == 0)
		{
			gnsColour(0xFF6A5AU, 0xB01010U);
		}
		else
		{
			gnsColour(0x5A7090U, 0x8898A8U);
		}
		displayDrawLine((int16_t) (GNS_CMP_X + (GNS_CMP_R * cosf(r))), (int16_t) (GNS_CMP_Y + (GNS_CMP_R * sinf(r))),
				(int16_t) (GNS_CMP_X + ((GNS_CMP_R - len) * cosf(r))), (int16_t) (GNS_CMP_Y + ((GNS_CMP_R - len) * sinf(r))), true);
	}
	gnsColour(0x2F4A66U, 0x8898A8U);
	displayDrawCircle(GNS_CMP_X, GNS_CMP_Y, GNS_CMP_R, true);

	buf[1] = 0;
	buf[0] = cardinals[0];
	gnsPrint((GNS_CMP_X - 2), (GNS_CMP_Y - GNS_CMP_R + 7), buf, FONT_SIZE_1, TEXT_ALIGN_LEFT, 0xFF6A5AU, 0xB01010U);
	buf[0] = cardinals[1];
	gnsPrint((GNS_CMP_X - 2), (GNS_CMP_Y + GNS_CMP_R - 14), buf, FONT_SIZE_1, TEXT_ALIGN_LEFT, 0x9AA6BDU, 0x404858U);
	buf[0] = cardinals[2];
	gnsPrint((GNS_CMP_X + GNS_CMP_R - 13), (GNS_CMP_Y - 3), buf, FONT_SIZE_1, TEXT_ALIGN_LEFT, 0x9AA6BDU, 0x404858U);
	buf[0] = cardinals[3];
	gnsPrint((GNS_CMP_X - GNS_CMP_R + 8), (GNS_CMP_Y - 3), buf, FONT_SIZE_1, TEXT_ALIGN_LEFT, 0x9AA6BDU, 0x404858U);

	// Course needle, only when moving: the GPS course means nothing standing still.
	if (moving)
	{
		float n = ((course - 90.0f) * DEG_TO_RAD);
		float b = (150.0f * DEG_TO_RAD);

		gnsColour(0xFF9A3AU, 0xB05000U);
		displayFillTriangle((int16_t) (GNS_CMP_X + ((GNS_CMP_R - 9) * cosf(n))), (int16_t) (GNS_CMP_Y + ((GNS_CMP_R - 9) * sinf(n))),
				(int16_t) (GNS_CMP_X + (9 * cosf(n + b))), (int16_t) (GNS_CMP_Y + (9 * sinf(n + b))),
				(int16_t) (GNS_CMP_X + (9 * cosf(n - b))), (int16_t) (GNS_CMP_Y + (9 * sinf(n - b))), true);
	}
	if (fix)
	{
		gnsColour(0x8FE36AU, 0x207A20U);
	}
	else
	{
		gnsColour(0xFF6A5AU, 0xB01010U);
	}
	displayFillCircle(GNS_CMP_X, GNS_CMP_Y, 3, true);

	// Course and speed, big.
	gnsPrint(78, 22, LANG7("ROTA", "COURSE", "RUMBO", "\xCA\xD3\xD0\xD1", "KURS", "CAP", "RUMO", "KURS", "ROTTA"), FONT_SIZE_1, TEXT_ALIGN_LEFT, 0x9AA6BDU, 0x404858U);
	if (moving)
	{
		gnsPrint(0, 22, directions[((int) ((course + 11.25f) / 22.5f)) % 16], FONT_SIZE_2, TEXT_ALIGN_RIGHT, 0x4FD8FFU, 0x0068A0U);
		snprintf(buf, sizeof(buf), "%03u", (unsigned) course);
	}
	else
	{
		snprintf(buf, sizeof(buf), "%s", "---");
	}
	gnsPrint(78, 31, buf, FONT_SIZE_4, TEXT_ALIGN_LEFT, 0xFFFFFFU, 0x101010U);
	gnsPrint(128, 31, deg, FONT_SIZE_2, TEXT_ALIGN_LEFT, 0x9AA6BDU, 0x404858U);

	gnsPrint(78, SCR_SEL(63, 58), LANG7("HIZ", "SPEED", "VELOC.", "\xD1\xCA\xCE\xD0", "TEMPO", "VITES.", "VELOC.", "PR\205DKO\214\201", "VELOCIT\300"), FONT_SIZE_1, TEXT_ALIGN_LEFT, 0x9AA6BDU, 0x404858U);
	if (fix)
	{
		snprintf(buf, sizeof(buf), "%03u", (unsigned) ((gpsData.SpeedInHundredthKn * 1E-2) * KMPH_PER_KNOT));
	}
	else
	{
		snprintf(buf, sizeof(buf), "%s", "---");
	}
	gnsPrint(78, SCR_SEL(70, 64), buf, FONT_SIZE_4, TEXT_ALIGN_LEFT, 0xFFB347U, 0x904A00U);
	gnsPrint(128, SCR_SEL(92, 86), "km/h", FONT_SIZE_1, TEXT_ALIGN_LEFT, 0x9AA6BDU, 0x404858U);

	// Altitude, accuracy, satellites and fix type.
	if (fix)
	{
		snprintf(buf, sizeof(buf), "%dm", gpsData.HeightInM);
		gnsTile(3, 49, currentLanguage->altitude, buf, uiUtilityScreenColour(0xC9A7FFU, 0x6A3AAAU));
		gnsAccuracyText(buf, sizeof(buf));
		gnsTile(55, 49, LANG7("Do\230ruluk", "Accuracy", "Precis.", "\xD2\xEE\xF7\xED.", "Genau", "Pr\xE9""cis.", "Precis.", "Dok\210adno\215\202", "Precisione"), buf, gnsAccuracyColour());
	}
	else
	{
		gnsTile(3, 49, currentLanguage->altitude, "--", grey);
		gnsTile(55, 49, LANG7("Do\230ruluk", "Accuracy", "Precis.", "\xD2\xEE\xF7\xED.", "Genau", "Pr\xE9""cis.", "Precis.", "Dok\210adno\215\202", "Precisione"), "--", grey);
	}

	snprintf(buf, sizeof(buf), "%u %s", getTotalNumberOfUsableSats(), (fix ? gnsFixText() : "--"));
	gnsTile(107, 50, currentLanguage->satellite_short, buf, uiUtilityScreenColour(0x4FD8FFU, 0x0068A0U));
}

// Returns true when it drew, as the classic pages do.
static bool gnsDraw(bool isFirstRun, bool forceRedraw)
{
	uint16_t fg;

	if ((isFirstRun || forceRedraw ||
			(gpsData.Status & (GPS_STATUS_FIX_UPDATED | GPS_STATUS_FIXTYPE_UPDATED | GPS_STATUS_POSITION_UPDATED | GPS_STATUS_TIME_UPDATED |
					GPS_STATUS_HDOP_UPDATED | GPS_STATUS_COURSE_UPDATED | GPS_STATUS_SPEED_UPDATED | GPS_STATUS_HEIGHT_UPDATED |
					GPS_STATUS_GPS_SATS_UPDATED | GPS_STATUS_BD_SATS_UPDATED))) == false)
	{
		return false;
	}

	displayThemeResetToDefault();
	displayGetForegroundAndBackgroundColours(&fg, &gnsBg);
	displaySetForegroundAndBackgroundColours(gnsBg, gnsBg);
	displayFillRect(0, GNS_TOP, DISPLAY_SIZE_X, (DISPLAY_SIZE_Y - GNS_TOP), false);

	switch (menuDataGlobal.currentItemIndex)
	{
		case PAGE_COORDS:
			gnsDrawCoords();
			break;
		case PAGE_POLAR:
			gnsDrawSky();
			break;
		case PAGE_DIRECTION:
			gnsDrawDirection();
			break;
		default:
			break;
	}

	displayThemeResetToDefault();

	return true;
}
#endif

static bool displayGPSData(bool isFirstRun, bool forceRedraw)
{
	char buffer[SCREEN_LINE_BUFFER_SIZE];
	bool res = false;

	if (nonVolatileSettings.gps > GPS_MODE_OFF)
	{
#if defined(GPS_COLOUR_SCREEN)
		if (gnsActive())
		{
			res = gnsDraw(isFirstRun, forceRedraw);
		}
		else
#endif
		switch(menuDataGlobal.currentItemIndex)
		{
			case PAGE_COORDS: // with PAGE_RSSI on MD-UV380
				res = displayCoords(isFirstRun, forceRedraw);
#if !(defined(PLATFORM_MD9600) || defined(CPU_MK22FN512VLL12))
				res |= displayRSSI(isFirstRun, forceRedraw);
#endif
				break;

#if defined(PLATFORM_MD9600) || defined(CPU_MK22FN512VLL12)
			case PAGE_RSSI:
				res = displayRSSI(isFirstRun, forceRedraw);
				break;
#endif

			case PAGE_POLAR:
				res = displayPolar(isFirstRun, forceRedraw);
				break;

			case PAGE_DIRECTION:
#if defined(PLATFORM_MD9600) || defined(CPU_MK22FN512VLL12)
			case PAGE_DIRECTION_2:
#endif
				res = displayDirectionInfo(isFirstRun, forceRedraw);
				break;

			case PAGES_MAX:
				break;
		}

		//
		// Update the Voice Prompts
		//
		if (gpsData.Status & GPS_STATUS_HAS_FIX)
		{
			bool vpIsPlaying = voicePromptsIsPlaying();
			uint16_t inViewAndUsableSats = getTotalNumberOfUsableSats();

			if (((isFirstRun || vpIsPlaying) == false) &&
					((prevSatsInView != inViewAndUsableSats) || (gpsData.Status & (GPS_STATUS_FIX_UPDATED | GPS_STATUS_POSITION_UPDATED | GPS_STATUS_HEIGHT_UPDATED))))
			{
				prevSatsInView = inViewAndUsableSats;

				if (gpsData.Status & GPS_STATUS_FIX_UPDATED)
				{
					if (nonVolatileSettings.audioPromptMode >= AUDIO_PROMPT_MODE_VOICE_THRESHOLD)
					{
						voicePromptsInitWithOverride();
					}
					else
					{
						soundSetMelody(MELODY_ACK_BEEP);
					}
				}
				else
				{
					voicePromptsInit();
				}

				if (!vpIsPlaying)
				{
					if (gpsData.Status & GPS_STATUS_HAS_POSITION)
					{
						char locationBuffer[LOCATION_TEXT_BUFFER_SIZE];
						char maidenheadBuf[7];

						buildLocationAndMaidenheadStrings(locationBuffer, maidenheadBuf, true);

						voicePromptsAppendLanguageString(currentLanguage->location);
						voicePromptsAppendString(locationBuffer);
						voicePromptsAppendPrompt(PROMPT_SILENCE);
						voicePromptsAppendPrompt(PROMPT_SILENCE);
						voicePromptsAppendPrompt(PROMPT_SILENCE);
						voicePromptsAppendString(maidenheadBuf);
					}

					if (prevSatsInView != 0xFFFF)
					{
						voicePromptsAppendLanguageString(currentLanguage->satellite);
						voicePromptsAppendInteger(prevSatsInView);
					}

					if (gpsData.Status & GPS_STATUS_HAS_HEIGHT)
					{
						voicePromptsAppendLanguageString(currentLanguage->altitude);
						voicePromptsAppendInteger(gpsData.HeightInM);
					}
				}
			}
		}
		else
		{
			//                               |--> fix got lost
			if (isFirstRun || forceRedraw || (gpsData.Status & GPS_STATUS_FIX_UPDATED))
			{
				prevSatsInView = 0xFFFF;

#if defined(PLATFORM_MD9600) || defined(CPU_MK22FN512VLL12)
				if (menuDataGlobal.currentItemIndex < PAGE_RSSI)   // Do not display anything on RSSI, Polar and Direction* screens
#else
				if (menuDataGlobal.currentItemIndex < PAGE_POLAR)  // Do not display anything on Polar and Direction* screens
#endif
#if defined(GPS_COLOUR_SCREEN)
				if (gnsActive() == false) // the colour pages show it themselves
#endif
				{
					// Update, only clear screen regions
					if (((isFirstRun || forceRedraw) == false) && (gpsData.Status & (GPS_STATUS_FIX_UPDATED)))
					{
						displayFillRect(0, 16, DISPLAY_SIZE_X, FONT_SIZE_3_HEIGHT, true);
#if defined(PLATFORM_MD9600) || defined(CPU_MK22FN512VLL12)
						displayFillRect(0, 32, DISPLAY_SIZE_X, FONT_SIZE_3_HEIGHT, true);
#endif
						displayFillRect(0, MAIDENHEAD_HDOP_Y_POS, DISPLAY_SIZE_X, FONT_SIZE_3_HEIGHT, true);
					}

					snprintf(buffer, SCREEN_LINE_BUFFER_SIZE, "%s", currentLanguage->gps_acquiring);
					displayPrintCentered(16, buffer, FONT_SIZE_3);
				}

				if (!isFirstRun)
				{
					if (gpsData.Status & GPS_STATUS_FIX_UPDATED)
					{
						if (nonVolatileSettings.audioPromptMode >= AUDIO_PROMPT_MODE_VOICE_THRESHOLD)
						{
							voicePromptsInitWithOverride();
						}
						else
						{
							soundSetMelody(MELODY_NACK_BEEP);
						}
					}
					else
					{
						voicePromptsInit();
					}
				}

				voicePromptsAppendLanguageString(currentLanguage->gps_acquiring);

				res = true;
			}

		}
	}
	else
	{
		if (isFirstRun || forceRedraw || (prevGPSState != nonVolatileSettings.gps))
		{
			if ((isFirstRun || forceRedraw) == false) // only clear if the GPS power status has changed
			{
				displayFillRect(0, (((DISPLAY_SIZE_Y - FONT_SIZE_3_HEIGHT) >> 1) + (FONT_SIZE_3_HEIGHT >> 1)), DISPLAY_SIZE_X, FONT_SIZE_3_HEIGHT, true);
#if defined(GPS_COLOUR_SCREEN)
				if (gnsActive())
				{
					displayFillRect(0, GNS_TOP, DISPLAY_SIZE_X, (DISPLAY_SIZE_Y - GNS_TOP), true); // a colour page fills the screen
				}
#endif
			}

			if (nonVolatileSettings.gps == GPS_MODE_OFF)
			{
				snprintf(buffer, SCREEN_LINE_BUFFER_SIZE, "%s %s", currentLanguage->gps, currentLanguage->off);
				displayThemeApply(THEME_ITEM_FG_WARNING_NOTIFICATION, THEME_ITEM_BG);
				displayPrintCentered(((DISPLAY_SIZE_Y - FONT_SIZE_3_HEIGHT) >> 1) + (FONT_SIZE_3_HEIGHT >> 1), buffer, FONT_SIZE_3);
				displayThemeResetToDefault();
				displayPrintCentered((((DISPLAY_SIZE_Y - FONT_SIZE_3_HEIGHT) >> 1) + (FONT_SIZE_3_HEIGHT >> 1) + 22), LANG7("A\347mak i\347in ye\226il tu\226", "Green turns it on", "Verde lo enciende", "\307\345\353\270\355\340\377 \342\352\353\376\367\340\345\362", "Gr\374n schaltet ein", "Vert pour activer", "Verde liga", "Zielony w\210\204cza", "Verde lo accende"), FONT_SIZE_1);

				if (forceRedraw == false)
				{
					voicePromptsAppendLanguageString(currentLanguage->gps);
					voicePromptsAppendLanguageString(currentLanguage->off);
				}
			}
			else
			{
				snprintf(buffer, SCREEN_LINE_BUFFER_SIZE, "%s", LANG7("GPS yok", "No GPS", "Sin GPS", "\315\345\362 GPS", "Kein GPS", "Pas de GPS", "Sem GPS", "Brak GPS", "Nessun GPS"));
				displayThemeApply(THEME_ITEM_FG_ERROR_NOTIFICATION, THEME_ITEM_BG);
				displayPrintCentered(((DISPLAY_SIZE_Y - FONT_SIZE_3_HEIGHT) >> 1) + (FONT_SIZE_3_HEIGHT >> 1), buffer, FONT_SIZE_3);
				displayThemeResetToDefault();

				if (forceRedraw == false)
				{
					voicePromptsAppendLanguageString(currentLanguage->no);
					voicePromptsAppendLanguageString(currentLanguage->gps);
				}
			}

			res = true;
		}
	}

	// First run
	if ((isFirstRun || (gpsData.Status & GPS_STATUS_FIX_UPDATED)) && (voicePromptsIsPlaying() == false))
	{
		promptsPlayNotAfterTx();
	}

	return res;
}

static void updateScreen(bool isFirstRun, bool forceRedraw)
{
	bool res;

	if (isFirstRun || forceRedraw)
	{
		char buffer[SCREEN_LINE_BUFFER_SIZE];

		displayClearBuf();
		menuDisplayTitle(currentLanguage->gps);

		snprintf(buffer, SCREEN_LINE_BUFFER_SIZE, "%d/%d", (menuDataGlobal.currentItemIndex + 1), PAGES_MAX);
		displayThemeApply(THEME_ITEM_FG_MENU_NAME, THEME_ITEM_BG);
		displayPrintCore(0, 3, buffer, FONT_SIZE_1, TEXT_ALIGN_RIGHT, false);
		displayThemeResetToDefault();
	}

	res = displayGPSData(isFirstRun, forceRedraw);

	if (isFirstRun || forceRedraw || res)
	{
		displayRender();
	}

	// GPS power mode (Off/On/NMEA) has changed, display update is now done, store the new state.
	if (prevGPSState != nonVolatileSettings.gps)
	{
		prevGPSState = nonVolatileSettings.gps;
	}

	// Clear all the *_UPDATED flags.
	gpsData.Status &= ~(GPS_STATUS_FIX_UPDATED | GPS_STATUS_FIXTYPE_UPDATED | GPS_STATUS_POSITION_UPDATED | GPS_STATUS_TIME_UPDATED |
			GPS_STATUS_HDOP_UPDATED | GPS_STATUS_COURSE_UPDATED | GPS_STATUS_SPEED_UPDATED | GPS_STATUS_HEIGHT_UPDATED |
			GPS_STATUS_GPS_SATS_UPDATED | GPS_STATUS_BD_SATS_UPDATED);
}

static void handleEvent(uiEvent_t *ev)
{
	bool isDirty = false;

	if (ev->events & BUTTON_EVENT)
	{
		if (repeatVoicePromptOnSK1(ev))
		{
			return;
		}
	}

	if (ev->events & FUNCTION_EVENT)
	{
		if (ev->function == FUNC_REDRAW)
		{
			isDirty = true;
			goto eventHanderExit;
		}
		else if (QUICKKEY_TYPE(ev->function) == QUICKKEY_MENU)
		{
			menuDataGlobal.currentItemIndex = QUICKKEY_ENTRYID(ev->function);
			isDirty = true;
			goto eventHanderExit;
		}
	}

	if (KEYCHECK_SHORTUP(ev->keys, KEY_UP))
	{
		if (menuDataGlobal.currentItemIndex > PAGE_COORDS)
		{
			menuDataGlobal.currentItemIndex--;
			isDirty = true;
		}
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_DOWN))
	{
		if (menuDataGlobal.currentItemIndex < (PAGES_MAX - 1))
		{
			menuDataGlobal.currentItemIndex++;
			isDirty = true;
		}
	}
	else if ((KEYCHECK_SHORTUP(ev->keys, KEY_GREEN) && (BUTTONCHECK_DOWN(ev, BUTTON_SK2) || (nonVolatileSettings.gps == GPS_MODE_OFF)))
#if defined(PLATFORM_MD9600) || defined(CPU_MK22FN512VLL12)
			// Let the operator to set the GPS power status to GPS_MODE_ON only, on longpress GREEN (A/B mic button also).
			|| (KEYCHECK_LONGDOWN(ev->keys, KEY_GREEN) && (nonVolatileSettings.gps > GPS_NOT_DETECTED) && (nonVolatileSettings.gps < GPS_MODE_ON))
#endif
	)
	{
		gpsOnUsingQuickKey(true);
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_RED) && BUTTONCHECK_DOWN(ev, BUTTON_SK2))
	{
		gpsOnUsingQuickKey(false);
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
	{
		menuSystemPopPreviousMenu();
	}
	else if (KEYCHECK_SHORTUP_NUMBER(ev->keys) && (BUTTONCHECK_DOWN(ev, BUTTON_SK2)))
	{
		saveQuickkeyMenuIndex(ev->keys.key, menuSystemGetCurrentMenuNumber(), menuDataGlobal.currentItemIndex, 0);
	}

	eventHanderExit:

	if (isDirty)
	{
		updateScreen(false, true);
	}
}
#endif
