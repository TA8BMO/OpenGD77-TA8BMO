/*
 * Copyright (C) 2026 TA8BMO
 *
 * The new look of the menus and of the older screens (TA8BMO).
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
#ifndef _OPENGD77_UIMODERN_H_
#define _OPENGD77_UIMODERN_H_

#include "user_interface/uiGlobals.h"
#include "functions/satellite.h"
#include "user_interface/menuSystem.h"
#include "user_interface/uiLocalisation.h"
#include "user_interface/uiUtilities.h"

// Code and texts go to the flash after the DMR codec: the room before it is used up.
// (Code needs a section name of its own, apart from the constants.)
// TA8BMO All Mode release number, shown on the Firmware and Credits pages.
#define TA8BMO_RELEASE "v2.1"

#define UM_CODE  __attribute__((section(".hiconst.um")))
#define UM_CONST __attribute__((section(".hiconst")))
#define UM_STR(s) ({ static const char umS_[] __attribute__((section(".hiconst.umstr"))) = s; umS_; })
// All seven menu languages use the same translated label.
#if defined(LANGUAGE_BUILD_SINGLE)
#define UM_T(tr, en, es, ru, de, fr, pt, pl, it) UM_STR(LANG7C(tr, en, es, ru, de, fr, pt, pl, it))
#else
#define UM_T(tr, en, es, ru, de, fr, pt, pl, it) LANG7(UM_STR(tr), en, es, ru, de, fr, pt, pl, it)
#endif

// Colours, as they show on a dark screen. On a light theme every one of them is
// turned over in lightness, hue kept (see umColour()), so one colour is enough.
#define UM_BG     0x05080DU
#define UM_BAND   0x14233FU
#define UM_PANEL  0x0B1424U
#define UM_LINE   0x1A2236U
#define UM_WHITE  0xFFFFFFU
#define UM_TEXT   0xE8EEF8U
#define UM_SOFT   0xC8D2E6U
#define UM_GREY   0x9AA6BDU
#define UM_DIM    0x7C879BU
#define UM_INK    0x06090FU // on a coloured field
#define UM_CYAN   0x4FD8FFU
#define UM_AMBER  0xFFC857U
#define UM_GREEN  0x3BD16FU
#define UM_RED    0xFF4A3DU
#define UM_PINK   0xFF7FB0U
#define UM_LILAC  0xC9A7FFU

enum
{
	UM_ICON_ZONE, UM_ICON_PERSON, UM_ICON_CHANNEL, UM_ICON_RSSI, UM_ICON_CHIP, UM_ICON_GEAR, UM_ICON_CLOCK, UM_ICON_RADIO,
	UM_ICON_SAT, UM_ICON_PIN, UM_ICON_LOG, UM_ICON_BOOK, UM_ICON_PLUS, UM_ICON_WAVE, UM_ICON_SCREEN, UM_ICON_SOUND,
	UM_ICON_LANGUAGE, UM_ICON_CALIBRATION, UM_ICON_PALETTE, UM_ICON_AB,
	UM_NUM_ICONS
};

// The password screen at switch-on
enum { UM_PIN_TYPING, UM_PIN_WRONG, UM_PIN_OK, UM_PIN_WAIT };
enum { UM_PIN_SHOW_ALL = -2, UM_PIN_SHOW_NONE = -1 }; // or the number of the one digit to show

bool umKeypadOn(const menuItemsList_t *list);
int umKeypadListIndex(const menuItemsList_t *list, int tile);
int umKeypadStep(const menuItemsList_t *list, int index, int dir);
int umKeypadKeyIndex(const menuItemsList_t *list, char key);
void umKeypad(const menuItemsList_t *list, int selected);

typedef struct
{
	const char *digits;
	int  length;    // typed so far
	int  places;    // asked for
	int  state;     // UM_PIN_...
	int  triesLeft;
	int  waitSecs;
	bool showLast;  // the digit typed last, for a moment
} umPin_t;

// Drawing
uint32_t umOnLight(uint32_t c);    // the same colour for a light screen
void umColour(uint32_t c);
uint32_t umMix(uint32_t a, uint32_t b, int k); // k sixteenths of a, the rest b
void umFill(int x, int y, int w, int h, uint32_t c);
void umRound(int x, int y, int w, int h, uint32_t c);
void umBox(int x, int y, int w, int h, uint32_t frame, uint32_t inside);
void umDot(int x, int y, int r, uint32_t c);
void umRing(int x, int y, int r, uint32_t c);
void umLine(int x0, int y0, int x1, int y1, uint32_t c);
int umTextWidth(const char *s, ucFont_t font);
void umText(int x, int y, const char *s, ucFont_t font, uint32_t c);
void umCentre(int cx, int y, const char *s, ucFont_t font, uint32_t c);
void umRight(int x, int y, const char *s, ucFont_t font, uint32_t c);
void umTextFit(int x, int y, int width, const char *s, uint32_t c); // FONT_SIZE_3, or the small bold one where that is too wide
void umCentreFit(int cx, int y, int width, const char *s, uint32_t c);
void umIcon(int id, int x, int y, int zoom, uint32_t c);
void umUpper(char *dst, size_t len, const char *src);
void umClear(void);
void umTitle(const char *title); // the title band alone, the text as it is given
void umHead(const char *title, const char *right); // clears the screen too; the title is put in capitals
void umHeadColour(const char *title, uint32_t c);
void umFoot(const char *green, const char *red);
void umPageDots(int page, int pages);
void umPadlock(int cx, int y, uint32_t c, bool open);
void umSmallLock(int cx, int y, int s, uint32_t c, uint32_t inside, bool open);
void umBattery(int x, int y);
void umEnd(void); // the theme's colours back, and all of it on to the display

// Menus
bool umSettingsMenu(int menu); // the settings pages, where the selected row is a card
uint32_t umMenuColour(int menu);
const char *umMenuTitle(int menu, const char *title);
void umListCounter(int item, int count);
void umMenuList(const char *title, const menuItemsList_t *list, int selected);
void umSettingRow(int y, bool focused, const char *label, const char *value);

// Messages and the password
void umMessage(uint32_t c, const char *sign, const char *text); // up to 3 lines, apart by \n
void umWarning(uint32_t c, const char *sign, const char *title, const char *line);
void umPinBoxes(int y, const char *digits, int length, int places, int shown, bool cursor, uint32_t c);
void umPinScreen(const umPin_t *pin);

// Satellites (uiModernScreens.c)
void umSatNoData(void);
void umSatNoPass(const satelliteData_t *sat); // or NULL
void umSatPredicting(int done, int total);
void umSatListStart(int passes);
void umSatListRow(int row, satelliteData_t *sat, int passNumber, bool visible);
void umSatPolar(satelliteData_t *sat, const satelliteResults_t *now);
void umSatPolarMeter(void);
void umSatWork(const satelliteData_t *sat, const satelliteResults_t *now, int frequencyIndex);
void umSatWorkMeter(void);
void umSatPass(satelliteData_t *sat);
void umSatTx(const satelliteData_t *sat, const satelliteResults_t *now, uint32_t frequency, uint32_t secs);

// The other screens (uiModernScreens.c)
void umInfoGraph(const int32_t *hist, int n, bool fill);
void umInfoPage(int page, const char *typed, bool raw, bool blink);
void umHeardList(const LinkItem_t *item, int index, int count, bool details);
void umFirmwareBuild(const char *built, const char *version, bool genuineCpu, int signature, int revision, int package, int flashSize);
void umFirmwareCredits(int page, const char * const *team, int teamSize);
void umLockScreen(bool locked, bool keys, bool ptt);
void umPowerOff(void);
void umNumberEntry(const char *title, const char *digits, const char *name, bool cursor);
void umSelectiveCall(const uint8_t *digits, int typed, bool sending);
void umMorse(const char *text, const char *live, int wpm, bool sending);
void umMenuPin(int step, const char *digits, int length, int places);
void umConfirm(const char *title, const char *name, const char *line1, const char *line2, const char *note, bool yes);

#endif
