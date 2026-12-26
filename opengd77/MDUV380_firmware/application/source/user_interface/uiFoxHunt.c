/*
 * Copyright (C) 2026 TA8BMO
 *
 * Fox hunt (TA8BMO): long-press * on an FM channel or the VFO, or main menu > Tools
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
#include <math.h>
#include <string.h>
#include <stdio.h>
#include "user_interface/uiModern.h"
#include "functions/aprs.h"
#include "functions/codeplug.h"
#include "functions/sound.h"
#include "functions/trx.h"

// A single antenna gives no bearing by itself, so this does what a hunt on foot does: it stays on the fox's frequency and
// shows how the signal moves while a directional antenna, or the body behind the radio, is turned. The last 15 seconds
// are kept as a graph: after one slow turn its hump is the direction. The distance comes from the fox's power and the
// path loss, once for mixed terrain and once for a free path; it is rough.
// The radio is borrowed the way SSTV does it (aprsToolTune): no eco naps, no A/B hopping, no automatic APRS, and the
// channel comes back however the page is left. PTT is blocked here (MENU_TX_BLOCKED).

#define FH_SAMPLES    150
#define FH_SILENCE    (-120)          // nothing but noise below this
#define FH_UPDATE_MS  100U
#define FH_NONE       (-200)
#define FH_DIGITS     7               // 145.6125
#define FH_BAR_Y      SCR_SEL(50, 49)
#define FH_GUIDE_Y    SCR_SEL(62, 60)
#define FH_GRAPH_Y    SCR_SEL(79, 76)
#define FH_GRAPH_H    SCR_SEL(24, 20)
#define FH_DIST_Y     SCR_SEL(105, 98)

UM_CONST static const uint16_t FH_POWERS[] = { 1, 5, 10, 25, 50, 100, 200, 500, 1000, 2500, 5000 }; // hundredths of a watt

static int8_t  fhHistory[FH_SAMPLES]; // dBm, oldest first
static uint8_t fhCount = 0;
static uint8_t fhPower = 7;           // 5 W; kept, like the sound, until the radio is switched off
static bool    fhSound = false;
static uint32_t fhFreq = 0;
static int     fhPeak = FH_NONE;
static int     fhSlow = 0;            // sixteenths of a dBm
static int     fhTrend = 0;
static char    fhTyped[FH_DIGITS + 1];
static uint32_t fhLastUpdate = 0;
static uint32_t fhLastBeep = 0;

UM_CODE static void fhReset(void)
{
	fhCount = 0;
	fhPeak = FH_NONE;
	fhTrend = 0;
}

// Tenths of an S unit: 4 dB each up to S9, 10 dB each above, as on the signal page
UM_CODE static int fhLevel(int dbm)
{
	int l = ((dbm <= SMETER_S9) ? (((dbm - SMETER_S0) * 10) / 4) : (90 + (dbm - SMETER_S9)));

	return ((l < 0) ? 0 : ((l > 150) ? 150 : l));
}

UM_CODE static uint32_t fhLevelColour(int level)
{
	return ((level >= 90) ? UM_RED : ((level >= 60) ? UM_AMBER : UM_GREEN));
}

UM_CODE static void fhDistance(char *buf, size_t len, const char *before, float km)
{
	int m = (int) ((km * 1000.0f) + 0.5f);

	if (km >= 999.0f)
	{
		snprintf(buf, len, "%s999km", before);
	}
	else if (m >= 9950)
	{
		snprintf(buf, len, "%s%dkm", before, ((m + 500) / 1000));
	}
	else if (m >= 995)
	{
		snprintf(buf, len, "%s%d.%dkm", before, ((m + 50) / 1000), (((m + 50) % 1000) / 100));
	}
	else
	{
		m = ((m >= 100) ? (((m + 5) / 10) * 10) : m); // it is no more exact than that
		snprintf(buf, len, "%s%dm", before, ((m < 1) ? 1 : m));
	}
}

UM_CODE static void fhDrawDistance(int dbm)
{
	char buf[24];
	int p = FH_POWERS[fhPower];

	// The arrow keys change the power
	for (int i = 0; i < 3; i++)
	{
		umFill((4 - i), (FH_DIST_Y + i), ((2 * i) + 1), 1, UM_CYAN);
		umFill((4 - i), (FH_DIST_Y + 7 - i), ((2 * i) + 1), 1, UM_CYAN);
	}
	if (p < 100)
	{
		snprintf(buf, sizeof(buf), "%dmW", (p * 10));
	}
	else
	{
		snprintf(buf, sizeof(buf), "%dW", (p / 100));
	}
	umText(10, FH_DIST_Y, buf, FONT_SIZE_1, UM_CYAN);

	if (dbm <= FH_SILENCE)
	{
		umRight(156, FH_DIST_Y, UM_T("sinyal zay\223f", "signal weak", "se\361al d\351bil", "\361\353\340\341\373\351 \361\350\343\355\340\353", "Signal schwach",
				"signal faible", "sinal fraco", "s\210aby sygna\210", "segnale debole"), FONT_SIZE_1, UM_DIM);
	}
	else
	{
		float loss = ((10.0f * log10f((float) p * 10.0f)) - (float) dbm);
		float k = ((20.0f * log10f((float) fhFreq / 100000.0f)) + 32.45f);

		fhDistance(buf, sizeof(buf), "~", powf(10.0f, ((loss - k) / 30.0f))); // mixed terrain
		umText(46, FH_DIST_Y, buf, FONT_SIZE_1_BOLD, UM_AMBER);
		fhDistance(buf, sizeof(buf), UM_T("a\347\223k ", "open ", "libre ", "\356\362\352\360 ", "frei ", "libre ", "livre ", "pole ", "lib. "), powf(10.0f, ((loss - k) / 20.0f)));
		umRight(156, FH_DIST_Y, buf, FONT_SIZE_1, UM_GREY);
	}
}

UM_CODE static void fhDrawGuide(int dbm)
{
	const char *text;
	uint32_t c;
	char buf[12];
	int y = (FH_GUIDE_Y + 3);
	int shape;

	if (dbm <= FH_SILENCE)
	{
		text = UM_T("D\224NL\224YOR", "LISTENING", "ESCUCHA", "\317\316\310\321\312", "SUCHE", "\311COUTE", "ESCUTA", "NAS\207UCH", "ASCOLTO");
		c = UM_DIM;
		shape = 0;
	}
	else if (fhTrend > 0) // before the peak: while it still rises, every sample is the highest so far
	{
		text = UM_T("G\334\307LEN\224YOR", "RISING", "SUBIENDO", "\320\300\321\322\250\322", "STEIGT", "MONTE", "SUBINDO", "RO\214NIE", "SALE");
		c = UM_GREEN;
		shape = 1;
	}
	else if ((fhPeak - dbm) <= 2)
	{
		text = UM_T("TEPE!", "PEAK!", "PICO!", "\317\310\312!", "SPITZE!", "PIC!", "PICO!", "SZCZYT!", "PICCO!");
		c = UM_AMBER;
		shape = 2;
	}
	else if (fhTrend < 0)
	{
		text = UM_T("ZAYIFLIYOR", "FALLING", "BAJANDO", "\317\300\304\300\305\322", "F\304LLT", "DESCEND", "DESCENDO", "SPADA", "SCENDE");
		c = UM_RED;
		shape = -1;
	}
	else
	{
		text = UM_T("SAB\224T", "STEADY", "ESTABLE", "\320\316\302\315\316", "STABIL", "STABLE", "EST\301VEL", "STA\207Y", "STABILE");
		c = UM_CYAN;
		shape = 0;
	}

	umRound(2, FH_GUIDE_Y, 156, 14, umMix(c, UM_BG, 4));
	for (int i = 0; i < 8; i++)
	{
		int half = ((shape == 0) ? (((i == 3) || (i == 4)) ? 7 : -1) : ((shape == 2) ? 6 : ((shape > 0) ? i : (7 - i))));

		if (half >= 0)
		{
			umFill((13 - half), (y + i), ((2 * half) + 1), 1, c);
		}
	}
	umText(26, (FH_GUIDE_Y + 3), text, FONT_SIZE_2, c);
	if ((dbm > FH_SILENCE) && (fhPeak > dbm))
	{
		snprintf(buf, sizeof(buf), "%ddB", (dbm - fhPeak)); // under the peak
		umRight(153, (FH_GUIDE_Y + 3), buf, FONT_SIZE_1, UM_SOFT);
	}
}

UM_CODE static void fhDrawGraph(void)
{
	int low = 0;
	int high = FH_NONE;
	int span;

	umFill(4, FH_GRAPH_Y, 152, FH_GRAPH_H, UM_PANEL);
	umFill(4, (FH_GRAPH_Y + FH_GRAPH_H - 1), 152, 1, UM_LINE);
	for (int i = 0; i < fhCount; i++)
	{
		int v = ((fhHistory[i] < FH_SILENCE) ? FH_SILENCE : fhHistory[i]); // all noise is one flat line

		low = ((v < low) ? v : low);
		high = ((v > high) ? v : high);
	}
	// It scales itself to what was heard, so a turn of a few dB shows near the fox too
	span = (high - low);
	if (span < 16)
	{
		low -= ((low > (FH_SILENCE + 8)) ? ((16 - span) / 2) : 0);
		span = 16;
	}
	for (int i = 0; i < fhCount; i++)
	{
		int v = ((fhHistory[i] < FH_SILENCE) ? FH_SILENCE : fhHistory[i]);
		int h = (1 + (((v - low) * (FH_GRAPH_H - 4)) / span));

		umFill((5 + i), (FH_GRAPH_Y + FH_GRAPH_H - 1 - h), 1, h, ((((high - fhHistory[i]) <= 2) && (high > FH_SILENCE)) ? UM_AMBER : 0x2F8FB8U));
	}
}

UM_CODE static void fhDraw(int dbm)
{
	char buf[24];
	int level = fhLevel(dbm);
	int s = ((level < 100) ? (level / 10) : 9);
	uint32_t c = ((dbm <= FH_SILENCE) ? UM_DIM : fhLevelColour(level));
	int len;

	umHead((const char *) currentLanguage->toolFoxHunt, NULL);

	// The level, large, for a look at arm's length
	snprintf(buf, sizeof(buf), "%d", dbm);
	len = (int) strlen(buf);
	umText(2, 16, buf, FONT_SIZE_4, c);
	umText((4 + (len * 16)), 38, "dBm", FONT_SIZE_1, UM_GREY);
	if (level < 100)
	{
		snprintf(buf, sizeof(buf), "S%d", s);
	}
	else
	{
		snprintf(buf, sizeof(buf), "S9+%d", ((level - 90) / 10) * 10);
	}
	umRight(156, 18, buf, FONT_SIZE_2, c);
	snprintf(buf, sizeof(buf), "%u.%04u", (unsigned) (fhFreq / 100000U), (unsigned) ((fhFreq % 100000U) / 10U));
	umRight(156, 34, buf, FONT_SIZE_2, UM_CYAN);

	for (int i = 0; i < 15; i++)
	{
		int lit = (level - (i * 10));

		lit = ((lit < 0) ? 0 : ((lit > 9) ? 9 : lit));
		umFill((5 + (i * 10)), FH_BAR_Y, 9, 8, UM_LINE);
		if (lit > 0)
		{
			umFill((5 + (i * 10)), FH_BAR_Y, lit, 8, fhLevelColour(i * 10));
		}
	}
	if (fhPeak > FH_SILENCE)
	{
		umFill((4 + fhLevel(fhPeak)), (FH_BAR_Y - 1), 2, 10, UM_WHITE);
	}

	if (fhTyped[0] != 0)
	{
		int n = (int) strlen(fhTyped);

		// 145.6125 as it is typed; what is left out counts as zeros
		umBox(4, FH_GUIDE_Y, 152, (FH_DIST_Y + 7 - FH_GUIDE_Y), UM_AMBER, UM_PANEL);
		umCentre(80, (FH_GUIDE_Y + 5), UM_T("Frekans (MHz)", "Frequency (MHz)", "Frecuencia (MHz)", "\327\340\361\362\356\362\340 (\314\303\366)", "Frequenz (MHz)", "Fr\351quence (MHz)",
				"Frequ\352ncia (MHz)", "Cz\206stotl. (MHz)", "Frequenza (MHz)"), FONT_SIZE_1, UM_GREY);
		for (int i = 0; i < FH_DIGITS; i++)
		{
			int at = (i + ((i >= 3) ? 1 : 0));

			buf[at] = ((i < n) ? fhTyped[i] : '-');
		}
		buf[3] = '.';
		buf[FH_DIGITS + 1] = 0;
		umCentre(80, (FH_GUIDE_Y + 18), buf, FONT_SIZE_3, UM_WHITE);
		umFoot(UM_T("Tamam", "OK", "Aceptar", "OK", "OK", "OK", "OK", "OK", "OK"), UM_T("Sil", "Delete", "Borrar", "\323\344\340\353.", "L\366schen", "Effacer", "Apagar", "Usu\213", "Cancella"));
	}
	else
	{
		const char *sound = UM_T("*:Ses", "*:Sound", "*:Sonido", "*:\307\342\363\352", "*:Ton", "*:Son", "*:Som", "*:D\220wi\206k", "*:Suono");

		fhDrawGuide(dbm);
		fhDrawGraph();
		fhDrawDistance(dbm);
		umFoot(NULL, UM_T("\307\223k", "Exit", "Salir", "\302\373\365\356\344", "Ende", "Sortir", "Sair", "Wyj\215cie", "Esci"));
		umText(4, (DISPLAY_SIZE_Y - 10), sound, FONT_SIZE_1, (fhSound ? UM_GREEN : UM_SOFT));
		umText((4 + umTextWidth(sound, FONT_SIZE_1) + 8), (DISPLAY_SIZE_Y - 10), UM_T("#:S\223f\223rla", "#:Reset", "#:Borrar", "#:\321\341\360\356\361", "#:Neu", "#:Z\351ro", "#:Zerar", "#:Zeruj", "#:Azzera"),
				FONT_SIZE_1, UM_SOFT);
	}
	umEnd();
}

UM_CODE static void fhTune(uint32_t freq)
{
	bool wide = ((currentChannelData->chMode == RADIO_MODE_ANALOG) && (codeplugChannelGetFlag(currentChannelData, CHANNEL_FLAG_BW_25K) != 0));

	fhFreq = freq;
	aprsToolTune(freq);
	trxSetModeAndBandwidth(RADIO_MODE_ANALOG, wide); // aprsToolTune() is always wide
	fhReset();
}

UM_CODE static bool fhTake(void)
{
	uint32_t f = 0;
	int n = (int) strlen(fhTyped);

	for (int i = 0; i < FH_DIGITS; i++)
	{
		f = ((f * 10U) + (uint32_t) ((i < n) ? (fhTyped[i] - '0') : 0));
	}
	f *= 10U; // hundreds of hertz -> tens
	if (trxGetBandFromFrequency(f) == FREQUENCY_OUT_OF_BAND)
	{
		return false;
	}
	fhTyped[0] = 0;
	fhTune(f);
	return true;
}

UM_CODE static void fhSample(uint32_t now)
{
	int dbm = trxGetRSSIdBm(RADIO_DEVICE_PRIMARY);

	dbm = ((dbm < -128) ? -128 : ((dbm > 0) ? 0 : dbm));
	if (fhCount == 0)
	{
		fhSlow = (dbm * 16);
	}
	else if (fhCount == FH_SAMPLES)
	{
		memmove(fhHistory, (fhHistory + 1), (FH_SAMPLES - 1));
		fhCount--;
	}
	fhHistory[fhCount++] = (int8_t) dbm;
	fhPeak = ((dbm > fhPeak) ? dbm : fhPeak);
	fhTrend = (((dbm * 16) >= (fhSlow + 32)) ? 1 : (((dbm * 16) <= (fhSlow - 32)) ? -1 : 0));
	fhSlow += (((dbm * 16) - fhSlow) / 8);

	// Eyes off the screen: the nearer to the peak, the higher and the quicker. Measured from the peak and not in S units,
	// a turn is heard as well beside the fox as far from it
	if (fhSound && (dbm > FH_SILENCE) && (soundMelodyIsPlaying() == false))
	{
		int under = (((fhPeak - dbm) > 24) ? 24 : (fhPeak - dbm));

		if ((now - fhLastBeep) >= (uint32_t) (200 + (under * 30)))
		{
			static int16_t beep[4];

			beep[0] = (int16_t) (1800 - (under * 55));
			beep[1] = 50;
			beep[2] = -1;
			beep[3] = -1;
			fhLastBeep = now;
			soundSetMelody(beep);
		}
	}
}

UM_CODE static void fhExit(void *data)
{
	(void) data;
	aprsToolBack();
}

UM_CODE static void fhShow(void)
{
	fhDraw((fhCount != 0) ? fhHistory[fhCount - 1] : -128);
}

UM_CODE menuStatus_t menuFoxHunt(uiEvent_t *ev, bool isFirstRun)
{
	if (isFirstRun)
	{
		keypadAlphaEnable = false; // plain digits here
		fhTyped[0] = 0;
		menuSystemRegisterExitCallback(fhExit, NULL);
		fhTune(currentChannelData->rxFreq);
		fhLastUpdate = ev->time;
		fhShow();
		return MENU_STATUS_SUCCESS;
	}

	if ((ev->events & FUNCTION_EVENT) && (ev->function == FUNC_REDRAW))
	{
		fhShow();
		return MENU_STATUS_SUCCESS;
	}

	if (ev->events & KEY_EVENT)
	{
		size_t n = strlen(fhTyped);
		int turn = ((KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_INCREMENT) || KEYCHECK_SHORTUP(ev->keys, KEY_RIGHT)) ? 1 :
				((KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_DECREMENT) || KEYCHECK_SHORTUP(ev->keys, KEY_LEFT)) ? -1 : 0));
		bool done = true;

		if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
		{
			if (n == 0)
			{
				menuSystemPopPreviousMenu();
				return MENU_STATUS_SUCCESS;
			}
			fhTyped[n - 1] = 0;
		}
		else if (KEYCHECK_SHORTUP_NUMBER(ev->keys))
		{
			if ((n < FH_DIGITS) && ((n != 0) || (ev->keys.key != '0')))
			{
				fhTyped[n] = (char) ev->keys.key;
				fhTyped[n + 1] = 0;
				if (((n + 1) == FH_DIGITS) && (fhTake() == false))
				{
					soundSetMelody(MELODY_ERROR_BEEP);
				}
			}
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN) && (n != 0))
		{
			if (fhTake() == false)
			{
				soundSetMelody(MELODY_ERROR_BEEP);
			}
		}
		else if (n != 0)
		{
			done = false; // the rest waits until the frequency is in
		}
		else if (turn != 0)
		{
			uint32_t f = (fhFreq + (uint32_t) (turn * 500)); // 5 kHz

			if (trxGetBandFromFrequency(f) != FREQUENCY_OUT_OF_BAND)
			{
				fhTune(f);
			}
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_UP) || KEYCHECK_SHORTUP(ev->keys, KEY_FRONT_UP))
		{
			fhPower += ((fhPower < ((sizeof(FH_POWERS) / sizeof(FH_POWERS[0])) - 1U)) ? 1 : 0);
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_DOWN) || KEYCHECK_SHORTUP(ev->keys, KEY_FRONT_DOWN))
		{
			fhPower -= ((fhPower > 0) ? 1 : 0);
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_STAR))
		{
			fhSound = !fhSound;
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_HASH))
		{
			fhReset();
		}
		else
		{
			done = false;
		}
		if (done)
		{
			fhShow();
			return MENU_STATUS_SUCCESS;
		}
	}

	if ((ev->time - fhLastUpdate) >= FH_UPDATE_MS)
	{
		fhLastUpdate = ev->time;
		fhSample(ev->time);
		fhShow();
	}

	return MENU_STATUS_SUCCESS;
}
