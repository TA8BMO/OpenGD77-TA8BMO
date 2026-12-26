/*
 * Copyright (C) 2026 TA8BMO
 *
 * Priority channel of the channel scan (TA8BMO, v2.1): which one it is and how often the scan looks at it.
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
#include <stdio.h>
#include <string.h>
#include "user_interface/uiAprsDigi.h"
#include "user_interface/uiGlobals.h"
#include "user_interface/uiUtilities.h"
#include "user_interface/uiLocalisation.h"
#include "functions/aprsDecode.h"
#include "functions/aprsInbox.h"
#include "functions/settings.h"
#include "functions/sound.h"
#include "functions/ticks.h"
#include "hardware/HX8353E.h"

#define LINE_CHARS   26        // of the small font
#define TEXT_LINES   5
#define ASK_MS       4000u     // the second # within this deletes

static int at;                     // the message chosen, 0: the newest
static bool open;
static bool asked;                 // # pressed once
static uint32_t askedAt;
static bool failed;
static int shownCount;
static uint32_t lookedAt;

static bool asking(void)
{
	return (asked && ((ticksGetMillis() - askedAt) < ASK_MS));
}

static void timeText(uint32_t utc, bool withDate, char *buf, size_t len)
{
	struct tm t;
	time_t_custom local;

	if (utc == 0u)
	{
		snprintf(buf, len, "%s", (withDate ? "--.-- --:--" : "--:--"));
		return;
	}
	local = utc + ((nonVolatileSettings.timezone & 0x80) ? (((nonVolatileSettings.timezone & 0x7F) - 64) * (15 * 60)) : 0);
	gmtime_r_Custom(&local, &t);
	if (withDate)
	{
		snprintf(buf, len, "%02u.%02u %02u:%02u", (unsigned) t.tm_mday, (unsigned) (t.tm_mon + 1), (unsigned) t.tm_hour, (unsigned) t.tm_min);
	}
	else
	{
		snprintf(buf, len, "%02u:%02u", (unsigned) t.tm_hour, (unsigned) t.tm_min);
	}
}

static bool isToday(uint32_t utc)
{
	return ((utc != 0u) && (((uint32_t) uiDataGlobal.dateTimeSecs - utc) < 72000u)); // under 20 hours: the time alone says it
}

static void drawList(int count)
{
	aprsInboxRecord_t r;
	char buf[SCREEN_LINE_BUFFER_SIZE];
	char when[14];
	const int rows = ((MENU_END_ITERATION_VALUE - MENU_START_ITERATION_VALUE) + 1);
	int top = ((at < rows) ? 0 : ((at - rows) + 1));

	menuDisplayTitle(currentLanguage->aprsInbox);
	if (count == 0)
	{
		displayPrintCentered(50, LANG7("Mesaj yok", "No messages", "Sin mensajes", "\315\345\362 \361\356\356\341\371\345\355\350\351", "Keine Nachr.", "Aucun message", "Sem mensagens", "Brak wiadomo\215ci", "Nessun messaggio"), FONT_SIZE_3);
		displayPrintCentered(76, LANG7("*: mesaj yaz", "*: write one", "*: escribir", "*: \355\340\357\350\361\340\362\374", "*: schreiben", "*: \351crire", "*: escrever", "*: napisz", "*: scrivi"), FONT_SIZE_1);
		return;
	}
	menuDataGlobal.currentItemIndex = at;    // what menuDisplayEntry() highlights
	menuDataGlobal.numItems = count;         // and counts
	for (int i = MENU_START_ITERATION_VALUE; i <= MENU_END_ITERATION_VALUE; i++)
	{
		int row = (top + (i - MENU_START_ITERATION_VALUE));

		if ((row >= count) || (aprsInboxRead(row, &r) == false))
		{
			break;
		}
		timeText(r.time, (isToday(r.time) == false), when, sizeof(when));
		snprintf(buf, sizeof(buf), "%s%.9s %.5s", ((r.unread != 0u) ? "* " : ""), r.from, when); // day and month, or the time
		menuDisplayEntry(i, row, buf, (int) (strlen(buf) - 5u), THEME_ITEM_FG_MENU_ITEM, THEME_ITEM_FG_OPTIONS_VALUE, THEME_ITEM_BG);
	}
}

static void drawMessage(int count)
{
	aprsInboxRecord_t r;
	char buf[SCREEN_LINE_BUFFER_SIZE + 12];
	char when[14];
	int len;

	snprintf(buf, sizeof(buf), "%s %d/%d", currentLanguage->aprsInbox, (at + 1), count);
	menuDisplayTitle(buf);
	if (aprsInboxRead(at, &r) == false)
	{
		return;
	}
	displayThemeApply(THEME_ITEM_FG_CHANNEL_NAME, THEME_ITEM_BG);
	displayPrintAt(4, 18, r.from, FONT_SIZE_3);
	displayThemeResetToDefault();
	timeText(r.time, true, when, sizeof(when));
	displayPrintAt(4, 35, when, FONT_SIZE_1);
	len = (int) strlen(r.text);
	for (int line = 0, from = 0; (line < TEXT_LINES) && (from < len); line++)
	{
		int n = (((len - from) > LINE_CHARS) ? LINE_CHARS : (len - from));

		// Between two words, as long as what is left still has room
		for (int k = n; ((from + n) < len) && (k > 0) && ((len - from - k) <= ((TEXT_LINES - line - 1) * LINE_CHARS)); k--)
		{
			if (r.text[from + k] == ' ')
			{
				n = k;
				break;
			}
		}
		snprintf(buf, sizeof(buf), "%.*s", n, &r.text[from]);
		displayPrintAt(2, (int16_t) (49 + (line * 10)), buf, FONT_SIZE_1);
		for (from += n; (from < len) && (r.text[from] == ' '); from++)
		{
		}
	}
	displayThemeApply(THEME_ITEM_FG_DECORATION, THEME_ITEM_BG);
	if (failed)
	{
		displayPrintAt(2, 109, LANG7("Olmad\223: USB kablosunu \347ek", "No: take the USB cable out", "No: quite el cable USB", "\315\345\362: \356\362\352\353\376\367\350\362\345 USB", "Nein: USB-Kabel ab", "Non : retirez l'USB", "N\343o: retire o cabo USB", "Nie: od\210\204cz kabel USB", "No: togli il cavo USB"), FONT_SIZE_1);
	}
	else if (asking())
	{
		displayPrintAt(2, 109, LANG7("Silmek i\347in yine #", "# again to delete", "# otra vez: borrar", "\305\371\345 # - \363\344\340\353\350\362\374", "Nochmal # l\366scht", "Encore # : effacer", "# de novo: apagar", "Jeszcze # usuwa", "Ancora # cancella"), FONT_SIZE_1);
	}
	else
	{
		displayPrintAt(2, 109, LANG7("*:yan\223tla #:sil K\223rm:geri", "*:reply #:delete Red:back", "*:resp. #:borrar Rojo:atr.", "*:\356\362\342\345\362 #:\363\344. \312\360:\355\340\347\340\344", "*:Antw. #:l\366sch. Rot:zur.", "*:r\351p. #:eff. Rouge:ret.", "*:resp. #:apagar Verm:volt", "*:odp. #:usu\213 Czerw:wst.", "*:risp. #:canc. Rosso:ind."), FONT_SIZE_1);
	}
	displayThemeResetToDefault();
}

static void draw(void)
{
	int count = aprsInboxCount();

	if (at >= count)
	{
		at = ((count > 0) ? (count - 1) : 0);
	}
	open = (open && (count > 0));
	displayClearBuf();
	if (open)
	{
		drawMessage(count);
	}
	else
	{
		drawList(count);
	}
	displayRender();
	shownCount = count;
	lookedAt = ticksGetMillis();
}

menuStatus_t menuAprsInbox(uiEvent_t *ev, bool isFirstRun)
{
	aprsInboxRecord_t r;

	if (isFirstRun)
	{
		int from = menuSystemGetPreviouslyPushedMenuNumber(false);

		if ((from != UI_APRS_SEND) && (from != UI_LOCK_SCREEN))
		{
			at = 0;
			open = false;
		}
		asked = false;
		failed = false;
		menuDataGlobal.numItems = 0;
		draw();
		return MENU_STATUS_SUCCESS;
	}

	if (ev->hasEvent && (ev->events & KEY_EVENT))
	{
		bool next = (KEYCHECK_PRESS(ev->keys, KEY_DOWN) || KEYCHECK_PRESS(ev->keys, KEY_RIGHT) || KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_INCREMENT));
		bool before = (KEYCHECK_PRESS(ev->keys, KEY_UP) || KEYCHECK_PRESS(ev->keys, KEY_LEFT) || KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_DECREMENT));
		bool hash = KEYCHECK_SHORTUP(ev->keys, KEY_HASH);

		if ((next || before || hash || KEYCHECK_SHORTUP(ev->keys, KEY_RED) || KEYCHECK_SHORTUP(ev->keys, KEY_GREEN) || KEYCHECK_SHORTUP(ev->keys, KEY_STAR)) == false)
		{
			return MENU_STATUS_SUCCESS;
		}
		failed = false;
		if (hash && open)
		{
			if (asking())
			{
				failed = (aprsInboxDelete(at) == false);
				asked = false;
				open = failed;
				soundSetMelody(failed ? MELODY_ERROR_BEEP : MELODY_ACK_BEEP);
			}
			else
			{
				asked = true;
				askedAt = ticksGetMillis();
			}
			draw();
			return MENU_STATUS_SUCCESS;
		}
		asked = false;
		if (next && ((at + 1) < aprsInboxCount()))
		{
			at++;
		}
		else if (before && (at > 0))
		{
			at--;
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN))
		{
			open = true;
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
		{
			if (open == false)
			{
				menuSystemPopPreviousMenu();
				return MENU_STATUS_SUCCESS;
			}
			open = false;
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_STAR))
		{
			if (aprsInboxRead(at, &r))
			{
				uiAPRSMessagePresetTo(r.from);
			}
			menuSystemPushNewMenu(UI_APRS_SEND);
			return MENU_STATUS_SUCCESS;
		}
		if (open)
		{
			(void) aprsInboxMarkRead(at);
		}
		draw();
		return MENU_STATUS_SUCCESS;
	}

	if (asked && (asking() == false))
	{
		asked = false;
		draw();
	}
	else if (((ticksGetMillis() - lookedAt) >= 500u) && (aprsInboxCount() != shownCount))
	{
		at += ((aprsInboxCount() > shownCount) ? (aprsInboxCount() - shownCount) : 0); // a new one is put on top: the one being read stays
		draw();
	}
	else if (ev->hasEvent && (ev->events & FUNCTION_EVENT) && (ev->function == FUNC_REDRAW))
	{
		draw();
	}
	return MENU_STATUS_SUCCESS;
}
