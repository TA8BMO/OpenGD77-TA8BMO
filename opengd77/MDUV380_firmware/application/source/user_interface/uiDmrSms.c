/*
 * Copyright (C) 2026 TA8BMO
 *
 * DMR text messages (TA8BMO, v2.1).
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
#include <stdlib.h>
#include <string.h>
#include "functions/aprsInbox.h"
#include "functions/codeplug.h"
#include "functions/dmrSms.h"
#include "functions/settings.h"
#include "functions/sound.h"
#include "functions/ticks.h"
#include "functions/trx.h"
#include "hardware/HX8353E.h"
#include "io/buttons.h"
#include "user_interface/uiAprsDigi.h"
#include "user_interface/uiGlobals.h"
#include "user_interface/uiLocalisation.h"
#include "user_interface/uiModern.h"
#include "user_interface/uiUtilities.h"

// The DMR text messages (dmrSms.c does the sending and receiving): the ones kept, one to read, one to write and how far it is,
// and the window over the channel's screen when one comes in.

#define TO_DIGITS    8
#define LOOK_MS      250u
#define ASK_MS       4000u             // the second # within this deletes
#define WINDOW_MS    60000u            // then the channel's screen is itself again: automatic APRS and the like wait for that
#define KEY_COLOUR   0x2A374CU
#define ROWS         4
#define ROW_H        SCR_SEL(25, 23)
#define FOOT_Y       (DISPLAY_SIZE_Y - 13)

// ---------------------------------------------------------------------------------------------------------------- drawing

static void envelope(int x, int y, int zoom, uint32_t c, uint32_t inside)
{
	umFill(x, y, (15 * zoom), (11 * zoom), c);
	umFill((x + zoom), (y + zoom), (13 * zoom), (9 * zoom), inside);
	for (int k = 1; k < 8; k++)
	{
		int down = ((k < 7) ? k : 6);

		umFill((x + (k * zoom)), (y + (down * zoom)), zoom, zoom, c);
		umFill((x + ((14 - k) * zoom)), (y + (down * zoom)), zoom, zoom, c);
	}
}

// A key as it looks on the radio; where it ends
static int keyCap(int x, int y, const char *key, uint32_t c)
{
	int w = (umTextWidth(key, FONT_SIZE_1_BOLD) + 4);

	umRound(x, y, w, 11, c);
	umText((x + 2), (y + 2), key, FONT_SIZE_1_BOLD, ((c == KEY_COLOUR) ? UM_TEXT : UM_INK));
	return (x + w);
}

static int keyWith(int x, int y, const char *key, uint32_t c, const char *what, uint32_t ink)
{
	x = (keyCap(x, y, key, c) + 3);
	umText(x, (y + 2), what, FONT_SIZE_1, ink);
	return (x + umTextWidth(what, FONT_SIZE_1));
}

// Broken between two words, as long as what is left still has room. Where it ends, for the cursor
static void paragraph(const char *text, int x, int y, int chars, int lines, int step, uint32_t c, int *endX, int *endY)
{
	char buf[27];
	int len = (int) strlen(text);

	*endX = x;
	*endY = y;
	for (int line = 0, from = 0; (line < lines) && (from < len); line++)
	{
		int n = (((len - from) > chars) ? chars : (len - from));

		for (int k = n; ((from + n) < len) && (k > 0) && ((len - from - k) <= ((lines - line - 1) * chars)); k--)
		{
			if (text[from + k] == ' ')
			{
				n = k;
				break;
			}
		}
		snprintf(buf, sizeof(buf), "%.*s", n, &text[from]);
		umText(x, (y + (line * step)), buf, FONT_SIZE_1, c);
		*endX = (x + (n * 6));
		*endY = (y + (line * step));
		for (from += n; (from < len) && (text[from] == ' ') && ((from + 1) < len); from++)
		{
		}
	}
}

// The name from the contacts, or from the DMR ID list, or the number itself
static void nameOf(uint32_t id, bool isGroup, char *buf, size_t len)
{
	char name[SCREEN_LINE_BUFFER_SIZE];
	dmrIdDataStruct_t found;

	if (contactIDLookup(id, (isGroup ? CONTACT_CALLTYPE_TG : CONTACT_CALLTYPE_PC), name))
	{
		snprintf(buf, len, "%s", name);
	}
	else if ((isGroup == false) && dmrIDLookup(id, &found))
	{
		snprintf(buf, len, "%s", found.text);
	}
	else
	{
		snprintf(buf, len, (isGroup ? "TG %u" : "%u"), (unsigned) id);
	}
}

static void timeText(uint32_t utc, char *buf, size_t len, bool all)
{
	struct tm t;
	time_t_custom local;

	if (utc == 0u)
	{
		snprintf(buf, len, "--:--");
		return;
	}
	local = utc + ((nonVolatileSettings.timezone & 0x80) ? (((nonVolatileSettings.timezone & 0x7F) - 64) * (15 * 60)) : 0);
	gmtime_r_Custom(&local, &t);
	if (all)
	{
		snprintf(buf, len, "%02u.%02u.%04u", (unsigned) t.tm_mday, (unsigned) (t.tm_mon + 1), (unsigned) (t.tm_year + 1900));
	}
	else if (((uint32_t) uiDataGlobal.dateTimeSecs - utc) < 72000u) // under 20 hours: the time alone says it
	{
		snprintf(buf, len, "%02u:%02u", (unsigned) t.tm_hour, (unsigned) t.tm_min);
	}
	else
	{
		snprintf(buf, len, "%02u.%02u", (unsigned) t.tm_mday, (unsigned) (t.tm_mon + 1));
	}
}

static uint32_t groupOf(const aprsInboxRecord_t *r)
{
	return (((uint32_t) r->group[0] << 16) | ((uint32_t) r->group[1] << 8) | r->group[2]);
}

// ----------------------------------------------------------------------------------------------------------- the ones kept

static int at;                         // the message chosen, 0: the newest
static bool open;
static bool openNewest;                // from the window: as soon as it is written
static bool asked;                     // # pressed once
static bool failed;
static uint32_t askedAt;
static int shownCount;
static uint32_t lookedAt;

static void drawEmpty(void)
{
	umHead(currentLanguage->dmrSms, NULL);
	envelope(57, SCR_SEL(19, 17), 3, UM_CYAN, umMix(UM_CYAN, UM_BG, 3));
	umCentre(80, SCR_SEL(57, 53), LANG7("Mesaj yok", "No messages", "Sin mensajes", "\315\345\362 \361\356\356\341\371\345\355\350\351", "Keine Nachr.", "Aucun message", "Sem mensagens", "Brak wiadomo\215ci", "Nessun messaggio"), FONT_SIZE_3, UM_WHITE);
	(void) keyWith(8, SCR_SEL(78, 73), "*", KEY_COLOUR, LANG7("Yeni mesaj yaz", "Write a new one", "Escribir uno", "\315\340\357\350\361\340\362\374 \355\356\342\356\345", "Neue schreiben", "\311crire un message", "Escrever uma", "Napisz now\204", "Scrivine uno"), UM_TEXT);
	{
		bool on = (settingsIsOptionBitSet(BIT_DMR_SMS_NO_ANSWER) == false);
		const char *say = (on ? currentLanguage->on : currentLanguage->off);

		(void) keyWith(8, SCR_SEL(96, 89), "SK2", KEY_COLOUR, LANG7("Otomatik onay", "Auto reply", "Acuse autom.", "\300\342\362\356\356\362\342\345\362", "Autom. Antwort", "Accus\351 auto", "Resposta", "Auto odpow.", "Conferma aut."), UM_TEXT);
		(void) keyCap((152 - umTextWidth(say, FONT_SIZE_1_BOLD)), SCR_SEL(96, 89), say, (on ? UM_GREEN : UM_AMBER));
	}
	umFoot(NULL, LANG7("\307\223k", "Exit", "Salir", "\302\373\365\356\344", "Ende", "Quitter", "Sair", "Wyjd\220", "Esci"));
}

static void drawRow(int y, const aprsInboxRecord_t *r, bool chosen)
{
	char buf[27];
	char when[14];
	bool isNew = (r->unread != 0u);

	if (chosen)
	{
		umBox(3, y, 154, (ROW_H - 1), UM_CYAN, umMix(UM_CYAN, UM_BG, 4));
		umFill(3, (y + 3), 3, (ROW_H - 7), UM_CYAN);
	}
	else
	{
		umFill(8, (y + ROW_H - 1), 144, 1, UM_LINE);
	}
	if (isNew)
	{
		umDot(12, (y + 6), 2, UM_GREEN);
	}
	nameOf((uint32_t) atoi(r->from), false, buf, sizeof(buf));
	buf[(groupOf(r) != 0u) ? 9 : 16] = 0;
	if ((groupOf(r) != 0u) && (strchr(buf, ' ') != NULL))
	{
		*strchr(buf, ' ') = 0;         // the callsign, and the group beside it
	}
	umText(18, (y + 3), buf, FONT_SIZE_1_BOLD, ((chosen || isNew) ? UM_WHITE : UM_SOFT));
	if (groupOf(r) != 0u)
	{
		int x = (18 + umTextWidth(buf, FONT_SIZE_1_BOLD) + 4);

		snprintf(buf, sizeof(buf), "TG%u", (unsigned) groupOf(r));
		buf[(119 - x) / 6] = 0;
		umText(x, (y + 3), buf, FONT_SIZE_1, UM_LILAC);
	}
	timeText(r->time, when, sizeof(when), false);
	umRight(153, (y + 3), when, FONT_SIZE_1, (isNew ? UM_AMBER : UM_GREY));
	snprintf(buf, sizeof(buf), "%.20s%s", r->text, ((strlen(r->text) > 20u) ? ".." : ""));
	umText(18, (y + SCR_SEL(13, 12)), buf, FONT_SIZE_1, (chosen ? umMix(UM_CYAN, UM_WHITE, 6) : UM_GREY));
}

static void drawList(int count)
{
	aprsInboxRecord_t r;
	char buf[20];
	int top = ((at < ROWS) ? 0 : ((at - ROWS) + 1));
	int fresh = aprsInboxUnread();

	if (fresh > 0)
	{
		snprintf(buf, sizeof(buf), "%d %s", fresh, LANG7("yeni", "new", "nuevos", "\355\356\342\373\365", "neu", "nouv.", "novas", "nowe", "nuovi"));
	}
	else
	{
		snprintf(buf, sizeof(buf), "%d/%d", (at + 1), count);
	}
	umHead(currentLanguage->dmrSms, buf);
	for (int i = 0; (i < ROWS) && ((top + i) < count) && aprsInboxRead((top + i), &r); i++)
	{
		drawRow((15 + (i * ROW_H)), &r, ((top + i) == at));
	}
	{
		const char *read = LANG7("Oku", "Read", "Leer", "\327\350\362\340\362\374", "Lesen", "Lire", "Ler", "Czytaj", "Leggi");
		const char *out = LANG7("\307\223k", "Exit", "Salir", "\302\373\365\356\344", "Ende", "Quitter", "Sair", "Wyjd\220", "Esci");
		const char *write = LANG7("Yaz", "Write", "Escrib.", "\317\350\361\340\362\374", "Neu", "\311crire", "Escrev.", "Pisz", "Scrivi");
		int left = (14 + umTextWidth(read, FONT_SIZE_1));
		int right = (144 - umTextWidth(out, FONT_SIZE_1));

		umFoot(read, out);
		(void) keyWith(((left + right - (13 + umTextWidth(write, FONT_SIZE_1))) / 2), (FOOT_Y + 1), "*", UM_AMBER, write, UM_SOFT);
	}
}

static bool asking(void)
{
	return (asked && ((ticksGetMillis() - askedAt) < ASK_MS));
}

static void drawMessage(int count)
{
	aprsInboxRecord_t r;
	char buf[27];
	char letter[2] = "?";
	int x, y;
	bool toGroup;

	snprintf(buf, sizeof(buf), "%d/%d", (at + 1), count);
	umHead(LANG7("Mesaj", "Message", "Mensaje", "\321\356\356\341\371\345\355\350\345", "Nachricht", "Message", "Mensagem", "Wiadomo\215\202", "Messaggio"), buf);
	if (aprsInboxRead(at, &r) == false)
	{
		return;
	}
	toGroup = (groupOf(&r) != 0u);
	umBox(3, 15, 154, SCR_SEL(25, 23), UM_CYAN, umMix(UM_CYAN, UM_BG, 3));
	nameOf((uint32_t) atoi(r.from), false, buf, sizeof(buf));
	buf[21] = 0;
	umText(30, 18, buf, FONT_SIZE_1_BOLD, UM_WHITE);
	letter[0] = ((strrchr(buf, ' ') != NULL) ? strrchr(buf, ' ')[1] : ((buf[0] > '9') ? buf[0] : '#'));
	umDot(16, SCR_SEL(27, 26), 9, umMix(UM_CYAN, UM_BG, 8));
	umCentre(17, SCR_SEL(23, 22), letter, FONT_SIZE_2, UM_WHITE);
	umText(30, SCR_SEL(29, 28), r.from, FONT_SIZE_1, umMix(UM_CYAN, UM_WHITE, 8));
	timeText(r.time, buf, sizeof(buf), false);
	umRight(153, SCR_SEL(29, 28), buf, FONT_SIZE_1, UM_AMBER);

	for (int k = 0; k < 4; k++)        // the bubble's point, towards who says it
	{
		umFill(12, (SCR_SEL(42, 39) + k), (2 + (k * 2)), 1, umMix(UM_BAND, UM_PANEL, 14));
	}
	umRound(5, SCR_SEL(46, 41), 150, SCR_SEL(54, 48), umMix(UM_BAND, UM_PANEL, 14));
	paragraph(r.text, 11, SCR_SEL(49, 43), 23, 5, SCR_SEL(10, 9), UM_TEXT, &x, &y);

	y = SCR_SEL(104, 95);
	if (failed)
	{
		umText(6, y, LANG7("Olmad\223: USB kablosunu \347ek", "No: the USB cable is in", "No: quite el cable USB", "\315\345\362: \356\362\352\353\376\367\350\362\345 USB", "Nein: USB-Kabel ab", "Non : retirez l'USB", "N\343o: retire o cabo USB", "Nie: od\210\204cz kabel USB", "No: togli il cavo USB"), FONT_SIZE_1, UM_AMBER);
	}
	else if (asking())
	{
		umText(6, y, LANG7("Silmek i\347in yine #", "# again to delete", "# otra vez: borrar", "\305\371\270 # - \363\344\340\353\350\362\374", "Nochmal # l\366scht", "Encore # : effacer", "# de novo: apagar", "Jeszcze # usuwa", "Ancora # cancella"), FONT_SIZE_1, UM_AMBER);
	}
	else
	{
		timeText(r.time, buf, sizeof(buf), true);
		umText(6, y, buf, FONT_SIZE_1, UM_GREY);
		if (toGroup)
		{
			snprintf(buf, sizeof(buf), "TG %u", (unsigned) groupOf(&r));
		}
		else
		{
			snprintf(buf, sizeof(buf), "%s", LANG7("Sana \366zel", "To you", "Para ti", "\302\340\354", "An dich", "Pour vous", "Para voc\352", "Do ciebie", "Per te"));
		}
		umRight(154, y, buf, FONT_SIZE_1, (toGroup ? UM_LILAC : UM_CYAN));
	}
	umFoot(NULL, LANG7("Geri", "Back", "Atr\341s", "\315\340\347\340\344", "Zur.", "Retour", "Volta", "Wr\363\202", "Ind."));
	x = keyWith(5, (FOOT_Y + 1), "*", UM_AMBER, LANG7("Cevapla", "Reply", "Resp.", "\316\362\342\345\362", "Antw.", "R\351p.", "Resp.", "Odpow.", "Risp."), UM_SOFT);
	(void) keyWith((x + 6), (FOOT_Y + 1), "#", KEY_COLOUR, LANG7("Sil", "Delete", "Borrar", "\323\344\340\353.", "L\366sch.", "Effac.", "Apagar", "Usu\213", "Canc."), UM_SOFT);
}

static void drawBox(void)
{
	int count = aprsInboxCount();

	if (at >= count)
	{
		at = ((count > 0) ? (count - 1) : 0);
	}
	open = (open && (count > 0));
	if (count == 0)
	{
		drawEmpty();
	}
	else if (open)
	{
		drawMessage(count);
	}
	else
	{
		drawList(count);
	}
	umEnd();
	shownCount = count;
	lookedAt = ticksGetMillis();
}

static bool boxKeys(uiEvent_t *ev)
{
	aprsInboxRecord_t r;
	bool next = (KEYCHECK_PRESS(ev->keys, KEY_DOWN) || KEYCHECK_PRESS(ev->keys, KEY_RIGHT) || KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_INCREMENT));
	bool before = (KEYCHECK_PRESS(ev->keys, KEY_UP) || KEYCHECK_PRESS(ev->keys, KEY_LEFT) || KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_DECREMENT));
	bool again = asking();

	if (KEYCHECK_SHORTUP(ev->keys, KEY_HASH))
	{
		failed = false;
		asked = false;
		if (open && again)
		{
			failed = (aprsInboxDelete(at) == false);
			open = failed;
			soundSetMelody(failed ? MELODY_ERROR_BEEP : MELODY_ACK_BEEP);
		}
		else if (open)
		{
			asked = true;
			askedAt = ticksGetMillis();
		}
		return true;
	}
	if (next || before)
	{
		at += ((next && ((at + 1) < aprsInboxCount())) ? 1 : ((before && (at > 0)) ? -1 : 0));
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
			return false;
		}
		open = false;
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_STAR))
	{
		if (aprsInboxRead(at, &r))
		{
			uiDmrSmsPresetTo(((groupOf(&r) != 0u) ? groupOf(&r) : (uint32_t) atoi(r.from)), (groupOf(&r) != 0u));
		}
		menuSystemPushNewMenu(UI_DMR_SMS_WRITE);
		return false;
	}
	else
	{
		return false;
	}
	asked = false;
	failed = false;
	openNewest = false;
	if (open)
	{
		(void) aprsInboxMarkRead(at);
	}
	return true;
}

static menuStatus_t box(uiEvent_t *ev, bool isFirstRun)
{
	if (isFirstRun)
	{
		int from = menuSystemGetPreviouslyPushedMenuNumber(false);

		if ((from != UI_DMR_SMS_WRITE) && (from != UI_TX_SCREEN) && (from != UI_LOCK_SCREEN))
		{
			at = 0;
			open = false;
		}
		asked = false;
		failed = false;
		menuDataGlobal.numItems = 0;
		drawBox();
		return MENU_STATUS_SUCCESS;
	}

	if (ev->hasEvent && (ev->events & KEY_EVENT))
	{
		if (boxKeys(ev))
		{
			drawBox();
		}
	}
	else if ((open == false) && BUTTONCHECK_SHORTUP(ev, BUTTON_SK2))
	{
		bool on = settingsIsOptionBitSet(BIT_DMR_SMS_NO_ANSWER);
		char note[40];

		settingsSetOptionBit(BIT_DMR_SMS_NO_ANSWER, (on == false));
		snprintf(note, sizeof(note), "%s\n%s", LANG7("Otomatik onay", "Auto reply", "Acuse autom.", "\300\342\362\356\356\362\342\345\362", "Autom. Antwort", "Accus\351 auto", "Resposta", "Auto odpow.", "Conferma aut."), (on ? currentLanguage->on : currentLanguage->off));
		drawBox();
		uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, 1500, note, true);
	}
	else if (openNewest && (aprsInboxIsWriting() == false) && (aprsInboxCount() > 0))
	{
		openNewest = false;
		at = 0;
		open = true;
		(void) aprsInboxMarkRead(0);
		drawBox();
	}
	else if (asked && (asking() == false))
	{
		asked = false;
		drawBox();
	}
	else if (((ticksGetMillis() - lookedAt) >= 500u) && (aprsInboxCount() != shownCount))
	{
		at += ((open && (aprsInboxCount() > shownCount)) ? (aprsInboxCount() - shownCount) : 0); // a new one is put on top: the one being read stays
		drawBox();
	}
	else if (ev->hasEvent && (ev->events & FUNCTION_EVENT) && (ev->function == FUNC_REDRAW))
	{
		drawBox();
	}
	return MENU_STATUS_SUCCESS;
}

menuStatus_t menuDmrSms(uiEvent_t *ev, bool isFirstRun)
{
	menuStatus_t status;

	aprsInboxChoose(true);
	status = box(ev, isFirstRun);
	aprsInboxChoose(false);            // everybody else asks about the APRS ones
	return status;
}

// ------------------------------------------------------------------------------------------------------- one that has come

static struct
{
	uint32_t from;
	uint32_t group;
	uint32_t time;
	uint32_t since;
	uint8_t more;                      // others since the window opened
	char text[39];                     // as much of it as the window has room for
} fresh;

static void drawWindow(void)
{
	char buf[27];
	int x, y;

	umBox(6, SCR_SEL(30, 26), 148, 66, UM_CYAN, 0x0A0F1CU);
	umFill(7, SCR_SEL(31, 27), 146, 14, UM_BAND);
	envelope(11, SCR_SEL(33, 29), 1, UM_CYAN, UM_BAND);
	snprintf(buf, sizeof(buf), ((fresh.more != 0u) ? "%s (%u)" : "%s"), LANG7("YEN\224 SMS", "NEW SMS", "SMS NUEVO", "\315\316\302\316\305 SMS", "NEUE SMS", "SMS RE\307U", "NOVO SMS", "NOWY SMS", "NUOVO SMS"), (unsigned) (fresh.more + 1u));
	umText(31, SCR_SEL(34, 30), buf, FONT_SIZE_1_BOLD, UM_CYAN);
	timeText(fresh.time, buf, sizeof(buf), false);
	umRight(149, SCR_SEL(34, 30), buf, FONT_SIZE_1, UM_GREY);
	nameOf(fresh.from, false, buf, sizeof(buf));
	x = 22;                            // letters there is room for
	if (fresh.group != 0u)
	{
		char tag[14];

		snprintf(tag, sizeof(tag), "TG%u", (unsigned) fresh.group);
		umRight(149, SCR_SEL(49, 45), tag, FONT_SIZE_1, UM_LILAC);
		x -= ((int) strlen(tag) + 1);
	}
	buf[x] = 0;
	umText(12, SCR_SEL(49, 45), buf, FONT_SIZE_1_BOLD, UM_WHITE);
	paragraph(fresh.text, 12, SCR_SEL(60, 56), 23, 2, 10, UM_SOFT, &x, &y);
	umDot(16, SCR_SEL(87, 83), 3, UM_GREEN);
	umText(23, SCR_SEL(84, 80), LANG7("Oku", "Read", "Leer", "\327\350\362\340\362\374", "Lesen", "Lire", "Ler", "Czytaj", "Leggi"), FONT_SIZE_1, UM_TEXT);
	{
		const char *later = LANG7("Sonra", "Later", "Luego", "\317\356\347\346\345", "Sp\344ter", "Plus tard", "Depois", "P\363\220niej", "Dopo");

		umRight(148, SCR_SEL(84, 80), later, FONT_SIZE_1, UM_TEXT);
		umDot((148 - umTextWidth(later, FONT_SIZE_1) - 7), SCR_SEL(87, 83), 3, UM_RED);
	}
	umEnd();
}

void uiDmrSmsArrived(uint32_t from, const char *text, uint32_t toGroup)
{
	int menu = menuSystemGetCurrentMenuNumber();

	if ((menu == UI_DMR_SMS_NEW) || (((menu == UI_CHANNEL_MODE) || (menu == UI_VFO_MODE)) && (trxTransmissionEnabled == false) && (uiDataGlobal.Scan.active == false) &&
			(keypadLocked == false) && (uiDataGlobal.FreqEnter.index == 0) && (uiDataGlobal.displayChannelSettings == false)))
	{
		fresh.more = ((menu == UI_DMR_SMS_NEW) ? (uint8_t) (fresh.more + 1u) : 0u);
		fresh.from = from;
		fresh.group = toGroup;
		fresh.time = ((uiDataGlobal.dateTimeSecs >= 1577836800u) ? (uint32_t) uiDataGlobal.dateTimeSecs : 0u); // 2020: the clock is set
		fresh.since = ticksGetMillis();
		snprintf(fresh.text, sizeof(fresh.text), "%.36s%s", text, ((strlen(text) > 36u) ? ".." : "")); // room to break it between words
		if (menu == UI_DMR_SMS_NEW)
		{
			drawWindow();
		}
		else
		{
			menuSystemPushNewMenu(UI_DMR_SMS_NEW);
		}
	}
	else
	{
		char note[24];

		snprintf(note, sizeof(note), "DMR SMS\n%u", (unsigned) from);
		uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, 4000, note, true);
	}
}

menuStatus_t menuDmrSmsNew(uiEvent_t *ev, bool isFirstRun)
{
	if (isFirstRun)
	{
		// Back from the answer the radio gave by itself: still there. From one's own call: not any more
		if ((menuSystemGetPreviouslyPushedMenuNumber(false) == UI_TX_SCREEN) && (dmrSmsTxIsOn() == false))
		{
			menuSystemPopPreviousMenu();
			return MENU_STATUS_SUCCESS;
		}
		drawWindow();
		return MENU_STATUS_SUCCESS;
	}
	if (ev->hasEvent && (ev->events & KEY_EVENT))
	{
		if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN))
		{
			menuSystemPopPreviousMenu();
			openNewest = true;
			menuSystemPushNewMenu(UI_DMR_SMS);
			return MENU_STATUS_SUCCESS;
		}
		if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
		{
			menuSystemPopPreviousMenu();
			return MENU_STATUS_SUCCESS;
		}
	}
	if ((ticksGetMillis() - fresh.since) >= WINDOW_MS)
	{
		menuSystemPopPreviousMenu();
	}
	else if (ev->hasEvent && (ev->events & FUNCTION_EVENT) && (ev->function == FUNC_REDRAW))
	{
		drawWindow();
	}
	return MENU_STATUS_SUCCESS;
}

// ----------------------------------------------------------------------------------------------------------- one to write

static char to[TO_DIGITS + 1];
static bool group;
static char text[DMR_SMS_TEXT + 1];
static bool inText;
static uint32_t heardId;               // the one of the last heard list that is in "to", 0: none of them
static dmrSmsState_t shown;            // the page says how far it is; DMR_SMS_NOTHING: the page to write on
static bool shownWaits;

void uiDmrSmsPresetTo(uint32_t id, bool isGroup)
{
	snprintf(to, sizeof(to), "%u", (unsigned) (id & 0xFFFFFFu));
	group = isGroup;
	inText = true;
	heardId = 0u;
}

static void setInText(bool yes)
{
	inText = yes;
	keypadAlphaEnable = (yes && (shown == DMR_SMS_NOTHING)); // letters, or the digits of the number
}

static void drawWrite(char preview)
{
	char buf[27];
	char all[DMR_SMS_TEXT + 2];
	const char *kind = (group ? LANG7("GRUP", "GROUP", "GRUPO", "\303\320\323\317\317\300", "GRUPPE", "GROUPE", "GRUPO", "GRUPA", "GRUPPO") : LANG7("K\224\225\224", "PERSON", "PERSONA", "\313\310\327\315\316\305", "PERSON", "PERSONNE", "PESSOA", "OSOBA", "PERSONA"));
	uint32_t c = (group ? UM_LILAC : UM_CYAN);
	uint32_t id = (uint32_t) atoi(to);
	int len, x, y;

	snprintf(buf, sizeof(buf), "%d/%d", (int) strlen(text), DMR_SMS_TEXT);
	umHead(LANG7("Yeni mesaj", "New message", "Nuevo", "\315\356\342\356\345", "Neu", "Nouveau", "Nova", "Nowa", "Nuovo"), buf);

	// To whom
	umBox(3, 15, 154, SCR_SEL(25, 22), (inText ? umMix(c, UM_BG, 6) : c), umMix(c, UM_BG, (inText ? 2 : 4)));
	umText(8, 18, LANG7("Kime", "To", "Para", "\312\356\354\363", "An", "\300", "Para", "Do", "A"), FONT_SIZE_1, UM_GREY);
	(void) keyCap((149 - umTextWidth(kind, FONT_SIZE_1_BOLD)), 17, kind, c);
	y = SCR_SEL(29, 27);
	umText(8, y, to, FONT_SIZE_1_BOLD, UM_WHITE);
	x = (8 + umTextWidth(to, FONT_SIZE_1_BOLD));
	if (inText == false)
	{
		umFill((x + 1), y, 5, 8, UM_AMBER);
		x += 6;
	}
	if (id != 0u)
	{
		nameOf(id, group, buf, sizeof(buf));
		if (strcmp(buf, to) != 0)
		{
			buf[(153 - (x + 5)) / 6] = 0;
			umText((x + 5), y, buf, FONT_SIZE_1, umMix(c, UM_WHITE, 8));
		}
	}

	// What
	umBox(3, SCR_SEL(42, 39), 154, SCR_SEL(57, 51), (inText ? UM_CYAN : UM_LINE), UM_PANEL);
	snprintf(all, sizeof(all), "%s", text);
	len = (int) strlen(all);
	if (inText && (preview != 0) && (len < DMR_SMS_TEXT))
	{
		all[len++] = preview;
		all[len] = 0;
	}
	y = SCR_SEL(46, 42);
	if (len == 0)
	{
		umText((inText ? 16 : 8), y, LANG7("Mesaj\223n\223 yaz...", "Your message...", "Su mensaje...", "\302\340\370 \362\345\352\361\362...", "Ihre Nachricht...", "Votre message...", "Sua mensagem...", "Twoja wiadomo\215\202...", "Il tuo messaggio..."), FONT_SIZE_1, UM_DIM);
		x = 8;
	}
	else
	{
		paragraph(all, 8, y, 24, 5, SCR_SEL(10, 9), UM_TEXT, &x, &y);
	}
	if (inText && (preview == 0) && (x < 150))
	{
		umFill((x + 1), y, 5, 8, UM_AMBER);
	}

	y = SCR_SEL(102, 93);
	if (inText)
	{
		(void) keyWith(3, y, "SK1", KEY_COLOUR, LANG7("Haz\223r metin", "Ready texts", "Frases", "\303\356\362\356\342\373\345", "Textvorlagen", "Textes pr\352ts", "Frases", "Gotowe", "Frasi"), UM_GREY);
		umFill(112, (y + 4), 42, 4, UM_LINE);
		umFill(112, (y + 4), ((42 * len) / DMR_SMS_TEXT), 4, ((len < 85) ? UM_GREEN : UM_AMBER));
	}
	else
	{
		x = keyWith(3, y, "SK1", KEY_COLOUR, LANG7("Son duyulan", "Last heard", "O\355dos", "\321\353\373\370\340\353\350", "Geh\366rt", "Entendus", "Ouvidos", "S\210yszani", "Sentiti"), UM_GREY);
		(void) keyWith((x + 6), y, "SK2", KEY_COLOUR, (group ? LANG7("Ki\226i", "Person", "Persona", "\313\350\367\355\356\345", "Person", "Personne", "Pessoa", "Osoba", "Persona") : LANG7("Grup", "Group", "Grupo", "\303\360\363\357\357\340", "Gruppe", "Groupe", "Grupo", "Grupa", "Gruppo")), UM_GREY);
	}
	umFoot(LANG7("G\366nder", "Send", "Enviar", "\316\362\357\360\340\342\350\362\374", "Senden", "Envoyer", "Enviar", "Wy\215lij", "Invia"), LANG7("Sil", "Delete", "Borrar", "\323\344\340\353\350\362\374", "L\366schen", "Effacer", "Apagar", "Usu\213", "Cancella"));
	umEnd();
}

// The page of one on its way: a sign, what it is, and to whom
static void drawSign(uint32_t c, const char *what, const char *line, uint32_t lineColour, const char *more)
{
	int y = SCR_SEL(40, 36);

	umHead(currentLanguage->dmrSms, NULL);
	umDot(80, y, SCR_SEL(19, 17), umMix(c, UM_BG, 4));
	umDot(80, y, SCR_SEL(16, 14), umMix(c, UM_BG, 7));
	umCentre(80, SCR_SEL(63, 57), what, FONT_SIZE_3, UM_WHITE);
	umCentre(80, SCR_SEL(81, 75), line, FONT_SIZE_1, lineColour);
	if (more != NULL)
	{
		umCentre(80, SCR_SEL(95, 88), more, FONT_SIZE_1, UM_GREY);
	}
}

static void drawBar(int percent)
{
	umFill(20, 96, 120, 5, UM_LINE);
	umFill(20, 96, ((120 * percent) / 100), 5, UM_AMBER);
}

static void whom(char *buf, size_t len)
{
	nameOf((uint32_t) atoi(to), group, buf, len);
}

void uiDmrSmsSending(bool all)
{
	int percent = dmrSmsProgress();
	char buf[25];

	if (percent < 0)
	{
		return;
	}
	if (all)
	{
		whom(buf, sizeof(buf));
		drawSign(UM_AMBER, LANG7("G\366nderiliyor", "Sending", "Enviando", "\316\362\357\360\340\342\352\340", "Wird gesendet", "Envoi", "Enviando", "Wysy\210anie", "Invio"), buf, UM_AMBER, NULL);
		envelope(73, SCR_SEL(35, 31), 1, UM_WHITE, umMix(UM_AMBER, UM_BG, 7));
		umFoot(NULL, NULL);
	}
	drawBar(percent);
	if (all)
	{
		umEnd();
	}
	else
	{
		displayThemeResetToDefault();
		displayRenderRows(12, 13);     // the bar alone: a burst goes out every 60 ms
	}
}

static void drawState(void)
{
	char buf[25];
	int y = SCR_SEL(40, 36);

	whom(buf, sizeof(buf));
	shownWaits = dmrSmsWaitsForAnswer();
	if ((shown == DMR_SMS_WAITS) || (shown == DMR_SMS_SENDS))
	{
		drawSign(UM_AMBER, LANG7("Bekliyor", "Waiting", "Esperando", "\316\346\350\344\340\355\350\345", "Wartet", "En attente", "Aguardando", "Czeka", "In attesa"), buf, UM_AMBER, LANG7("Bo\226 kanal bekleniyor", "For a free channel", "El canal libre", "\321\342\356\341\356\344\355\373\351 \352\340\355\340\353", "Auf freien Kanal", "Le canal libre", "O canal livre", "Na wolny kana\210", "Il canale libero"));
		envelope(73, (y - 5), 1, UM_WHITE, umMix(UM_AMBER, UM_BG, 7));
		umFoot(NULL, LANG7("Vazge\347", "Cancel", "Cancelar", "\316\362\354\345\355\340", "Abbrechen", "Annuler", "Cancelar", "Anuluj", "Annulla"));
	}
	else if (shown == DMR_SMS_FAILED)
	{
		drawSign(UM_RED, LANG7("G\366nderilemedi", "Not sent", "No enviado", "\315\345 \356\362\357\360\340\342\353\345\355\356", "Nicht gesendet", "Non envoy\351", "N\343o enviado", "Nie wys\210ano", "Non inviato"), buf, UM_AMBER, LANG7("Mesaj\223n silinmedi", "Your message is kept", "El mensaje sigue ah\355", "\322\345\352\361\362 \361\356\365\360\340\355\270\355", "Der Text bleibt", "Le texte est gard\351", "O texto foi mantido", "Tekst zachowany", "Il testo resta"));
		umCentre(81, (y - 7), "!", FONT_SIZE_3, UM_WHITE);
		umFoot(LANG7("Tekrar", "Again", "Otra vez", "\305\371\270 \360\340\347", "Nochmal", "Encore", "De novo", "Pon\363w", "Ancora"), LANG7("\307\223k", "Exit", "Salir", "\302\373\365\356\344", "Ende", "Quitter", "Sair", "Wyjd\220", "Esci"));
	}
	else if ((shown == DMR_SMS_SENT) && (group == false))
	{
		drawSign(UM_AMBER, LANG7("G\366nderildi", "Sent", "Enviado", "\316\362\357\360\340\342\353\345\355\356", "Gesendet", "Envoy\351", "Enviado", "Wys\210ano", "Inviato"), (shownWaits ? LANG7("Onay bekleniyor", "Waiting for the reply", "Esperando el acuse", "\306\344\270\354 \356\362\342\345\362\340", "Warte auf Antwort", "Attente de l'accus\351", "Aguardando resposta", "Czekam na odpowied\220", "Attendo la conferma") : LANG7("Hen\374z onay yok", "No reply yet", "A\372n sin acuse", "\316\362\342\345\362\340 \357\356\352\340 \355\345\362", "Noch keine Antwort", "Pas encore d'accus\351", "Ainda sem resposta", "Brak odpowiedzi", "Ancora nessuna conferma")), UM_AMBER, LANG7("Mesaj\223n silinmedi", "Your message is kept", "El mensaje sigue ah\355", "\322\345\352\361\362 \361\356\365\360\340\355\270\355", "Der Text bleibt", "Le texte est gard\351", "O texto foi mantido", "Tekst zachowany", "Il testo resta"));
		umCentre(81, (y - 7), (shownWaits ? "?" : "!"), FONT_SIZE_3, UM_WHITE);
		umFoot(LANG7("Tekrar", "Again", "Otra vez", "\305\371\270 \360\340\347", "Nochmal", "Encore", "De novo", "Pon\363w", "Ancora"), LANG7("\307\223k", "Exit", "Salir", "\302\373\365\356\344", "Ende", "Quitter", "Sair", "Wyjd\220", "Esci"));
	}
	else                               // a group never says so: sent is all there is to know
	{
		drawSign(UM_GREEN, (group ? LANG7("G\366nderildi", "Sent", "Enviado", "\316\362\357\360\340\342\353\345\355\356", "Gesendet", "Envoy\351", "Enviado", "Wys\210ano", "Inviato") : LANG7("\224letildi", "Delivered", "Entregado", "\304\356\361\362\340\342\353\345\355\356", "Zugestellt", "Remis", "Entregue", "Dostarczono", "Consegnato")), buf, UM_GREEN, (group ? NULL : LANG7("Kar\226\223 telsiz ald\223", "The other radio has it", "La otra radio lo tiene", "\317\356\353\363\367\345\355\356 \360\340\366\350\345\351", "Das Funkger\344t hat sie", "L'autre radio l'a", "O outro r\341dio recebeu", "Radio odebra\210o", "L'altra radio l'ha")));
		for (int k = 0; k < 11; k++)
		{
			if (k < 5)
			{
				umFill((71 + k), (y + k), 3, 3, UM_WHITE);
			}
			umFill((75 + k), ((y + 4) - k), 3, 3, UM_WHITE);
		}
		umFoot(LANG7("Yeni", "New one", "Nuevo", "\315\356\342\356\345", "Neue", "Nouveau", "Nova", "Nowa", "Nuovo"), LANG7("\307\223k", "Exit", "Salir", "\302\373\365\356\344", "Ende", "Quitter", "Sair", "Wyjd\220", "Esci"));
	}
	umEnd();
}

static void drawPage(char preview)
{
	shown = dmrSmsState();
	setInText(inText);
	if (shown == DMR_SMS_NOTHING)
	{
		drawWrite(preview);
	}
	else
	{
		drawState();
	}
	lookedAt = ticksGetMillis();
}

// SK1 on the number: the stations heard, the last one first
static bool nextHeard(void)
{
	LinkItem_t *item = lastHeardFindInList(heardId);

	item = (((heardId != 0u) && (item != NULL)) ? item->next : LinkHead);
	for (int i = 0; (i < 64) && (item != NULL); i++, item = item->next)
	{
		if ((item->id != 0u) && (item->id <= 0xFFFFFFu) && (item->id != trxDMRID))
		{
			snprintf(to, sizeof(to), "%u", (unsigned) item->id);
			heardId = item->id;
			group = false;
			return true;
		}
	}
	heardId = 0u;                      // from the first one again
	return false;
}

static void send(void)
{
	uint32_t id = (uint32_t) atoi(to);
	const char *why = NULL;

	if ((id == 0u) || (id > 0xFFFFFFu) || (text[0] == 0))
	{
		soundSetMelody(MELODY_NACK_BEEP);
		return;
	}
	switch (dmrSmsSend(id, group, text))
	{
		case DMR_SMS_OK:
			return;
		case DMR_SMS_NOT_DMR:
			why = LANG7("\326nce bir DMR\nkanal\223 se\347", "Choose a DMR\nchannel first", "Elija antes un\ncanal DMR", "\321\355\340\367\340\353\340 \342\373\341\345\360\350\362\345\n\352\340\355\340\353 DMR", "Erst einen DMR-\nKanal w\344hlen", "Choisir d'abord\nun canal DMR", "Escolha antes um\ncanal DMR", "Najpierw wybierz\nkana\210 DMR", "Prima scegli un\ncanale DMR");
			break;
		case DMR_SMS_RX_ONLY:
			why = LANG7("Bu kanalda\ng\366nderme kapal\223", "No transmitting\non this channel", "No se transmite\nen este canal", "\315\340 \375\362\356\354 \352\340\355\340\353\345\n\357\345\360\345\344\340\367\350 \355\345\362", "Kein Senden auf\ndiesem Kanal", "Pas d'\351mission\nsur ce canal", "Sem transmiss\343o\nneste canal", "Na tym kanale\nbez nadawania", "Su questo canale\nnon si trasmette");
			break;
		case DMR_SMS_ENCRYPTED:
			why = LANG7("\225ifreli kanal: SMS\n\226ifresiz giderdi", "Encrypted channel:\nan SMS would not be", "Canal cifrado:\nel SMS ir\355a claro", "\330\350\364\360. \352\340\355\340\353: SMS\n\363\370\353\356 \341\373 \356\362\352\360\373\362\356", "Kanal verschl\374ss.:\nSMS w\344re offen", "Canal chiffr\351 : le\nSMS serait clair", "Canal cifrado: o\nSMS iria aberto", "Kana\210 szyfrowany:\nSMS nie by\210by", "Canale cifrato:\nSMS in chiaro");
			break;
		case DMR_SMS_CABLE:
			why = LANG7("USB kablosunu\n\347\223kar", "Take the USB\ncable out", "Quite el\ncable USB", "\316\362\352\353\376\367\350\362\345\n\352\340\341\345\353\374 USB", "USB-Kabel\nabziehen", "Retirez le\nc\342ble USB", "Retire o\ncabo USB", "Od\210\204cz kabel\nUSB", "Togli il\ncavo USB");
			break;
		default:
			why = LANG7("\326nceki mesaj\ngidiyor", "The last one is\nstill being sent", "El anterior a\372n\nse env\355a", "\305\371\270 \350\344\270\362\n\357\360\345\346\355\345\345", "Die letzte wird\nnoch gesendet", "Le pr\351c\351dent\npart encore", "O anterior ainda\nest\341 saindo", "Poprzednia jeszcze\nsi\206 wysy\210a", "Il precedente\n\350 in invio");
			break;
	}
	uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, 2500, why, true);
	soundSetMelody(MELODY_NACK_BEEP);
}

static void leavePage(void)
{
	keypadAlphaEnable = false;
	menuSystemPopPreviousMenu();
}

// Keys while the page says how far it is. False: it has been left
static bool stateKeys(uiEvent_t *ev)
{
	bool over = (shown >= DMR_SMS_SENT);
	bool done = ((shown == DMR_SMS_DELIVERED) || ((shown == DMR_SMS_SENT) && group));

	if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN) && over)
	{
		dmrSmsStateSeen();
		if (done)
		{
			text[0] = 0;               // another one, to the same
			inText = true;
		}
		else
		{
			send();
		}
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
	{
		if (over == false)
		{
			dmrSmsCancel();
			return true;
		}
		if (done)
		{
			text[0] = 0;
		}
		dmrSmsStateSeen();
		leavePage();
		return false;
	}
	return true;
}

// Keys and buttons while it is written. False: nothing to draw
static bool writeKeys(uiEvent_t *ev)
{
	size_t n = strlen(inText ? text : to);

	if (KEYCHECK_LONGDOWN(ev->keys, KEY_RED) && (KEYCHECK_LONGDOWN_REPEAT(ev->keys, KEY_RED) == false))
	{
		text[0] = 0;
		to[0] = 0;
		heardId = 0u;
		setInText(false);
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_UP) || KEYCHECK_SHORTUP(ev->keys, KEY_DOWN))
	{
		setInText(inText == false);
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
	{
		if (n != 0u)
		{
			(inText ? text : to)[n - 1u] = 0;
			heardId = (inText ? heardId : 0u);
		}
		else if ((text[0] == 0) && (to[0] == 0))
		{
			leavePage();
			return false;
		}
		else
		{
			setInText(inText == false); // what is left of the other goes first
		}
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN))
	{
		send();
		return (dmrSmsState() != DMR_SMS_NOTHING); // else what stands in its way is on the screen
	}
	else if (BUTTONCHECK_SHORTUP(ev, BUTTON_SK1))
	{
		const char *ready = (inText ? uiAprsReadyText(text) : NULL);

		if (ready != NULL)
		{
			snprintf(text, sizeof(text), "%s", ready);
		}
		else if (inText || (nextHeard() == false))
		{
			soundSetMelody(MELODY_NACK_BEEP);
		}
	}
	else if (BUTTONCHECK_SHORTUP(ev, BUTTON_SK2))
	{
		group = (group == false);
	}
	else if (inText)
	{
		if ((ev->keys.key < ' ') || (ev->keys.key >= 127))
		{
			return false;
		}
		if ((ev->keys.event & KEY_MOD_PREVIEW) != 0)
		{
			drawPage((char) ev->keys.key);
			return false;
		}
		if ((ev->keys.event & KEY_MOD_PRESS) == 0)
		{
			return false;
		}
		if (n < DMR_SMS_TEXT)
		{
			text[n] = (char) ev->keys.key;
			text[n + 1u] = 0;
		}
	}
	else if (KEYCHECK_SHORTUP_NUMBER(ev->keys))
	{
		if (n < TO_DIGITS)
		{
			to[n] = (char) ev->keys.key;
			to[n + 1u] = 0;
			heardId = 0u;
		}
	}
	else
	{
		return false;
	}
	return true;
}

menuStatus_t menuDmrSmsWrite(uiEvent_t *ev, bool isFirstRun)
{
	if (isFirstRun)
	{
		int from = menuSystemGetPreviouslyPushedMenuNumber(false);

		if ((from != UI_TX_SCREEN) && (from != UI_LOCK_SCREEN))
		{
			dmrSmsStateSeen();
		}
		inText = (inText && (to[0] != 0));
		drawPage(0);
		return (MENU_STATUS_INPUT_TYPE | MENU_STATUS_SUCCESS);
	}

	if (ev->hasEvent)
	{
		if ((shown != DMR_SMS_NOTHING) ? stateKeys(ev) : writeKeys(ev))
		{
			drawPage(0);
		}
	}
	else if (((ticksGetMillis() - lookedAt) >= LOOK_MS) && ((dmrSmsState() != shown) || ((shown == DMR_SMS_SENT) && (dmrSmsWaitsForAnswer() != shownWaits))))
	{
		drawPage(0);
	}
	return MENU_STATUS_SUCCESS;
}
