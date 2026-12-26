/*
 * Copyright (C) 2026 TA8BMO
 *
 * DMR Finder (TA8BMO): long-press 0 on a DMR channel or the VFO, or main menu > Tools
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
#include <string.h>
#include <stdio.h>
#include "user_interface/menuSystem.h"
#include "user_interface/uiGlobals.h"
#include "user_interface/uiUtilities.h"
#include "user_interface/uiLocalisation.h"
#include "user_interface/uiAbMode.h"
#include "functions/codeplug.h"
#include "functions/p25RxTest.h"
#include "functions/settings.h"
#include "functions/sound.h"
#include "functions/ticks.h"
#include "functions/trx.h"
#include "functions/voicePrompts.h"
#include "hardware/HR-C6000.h"
#include "hardware/HX8353E.h"

// While it is open the radio hears every talkgroup, private call, timeslot and colour code on the frequency: the
// destination and CC/TS filters are switched off, and put back by the exit callback however the screen is left. They are
// changed in the live settings without marking them for saving, so nothing reaches the flash unless something else saves
// while it is open. The call being heard is at the top, the ones heard before under it. Green puts the selected one's
// talkgroup, timeslot and colour code on the channel. PTT is blocked here (it sits after MENU_GAMES).

#define DF_MAX     12
#define DF_ROWS    SCR_SEL(3, 2)
#define DF_ROW_Y   55
#define DF_ROW_H   20
#define DF_FOOT_Y  (DISPLAY_SIZE_Y - 10)

typedef struct
{
	uint32_t tgOrPc;  // with the PC flag in the top byte for a private call
	uint32_t lastMs;
	uint32_t src;     // the last caller's DMR ID, for their position in the Last Heard list
	uint16_t count;
	uint8_t  ts;      // 0 or 1
	uint8_t  cc;
	bool     hidden;
	bool     saved;   // as a channel, since it was heard
	char     who[17]; // the last caller, as the DMR ID database names them
} dfEntry_t;

static dfEntry_t dfList[DF_MAX];
static int dfCount = 0;
static uint32_t dfFreq = 0;           // the list was heard on
static int dfPinned = -1;             // the entry chosen with the keys, -1: the one heard last
static bool dfDetail = false;
static int8_t dfTs = -1;              // only this timeslot, -1 both
static uint32_t dfActiveTg = 0;
static uint32_t dfActiveSrc = 0;
static int dfActive = -1;             // its entry
static uint32_t dfLastDraw = 0;
static uint8_t dfSavedDestination = 0;
static uint8_t dfSavedCcTs = 0;
static bool dfFiltersOff = false;
static uint8_t dfLastCc = 0;
static uint32_t dfCcTime = 0;         // the colour code was last put back then

// Also from powerOffFinalStage(): switched off with the screen open, the radio kept the filters off for good
void uiDmrFinderRestoreFilters(void)
{
	if (dfFiltersOff)
	{
		HRC6000SetFinderTimeSlot(-1);
		HRC6000SetFinder(false);
		nonVolatileSettings.dmrDestinationFilter = dfSavedDestination;
		nonVolatileSettings.dmrCcTsFilter = dfSavedCcTs;
		trxSetDMRColourCode(currentChannelData->txColor); // the CC probe may have moved it
		dfFiltersOff = false;
	}
}

static void dfExitCallback(void *data)
{
	(void) data;
	uiDmrFinderRestoreFilters();
}

// Between calls the receiver is kept ready on the colour code heard last (the channel's own at first): a call on it is
// heard from its first frames. One on another code is still found, HRC6000PresetColorCode() lets go when it sees it.
// Left alone the receiver would hold an old code for 5 seconds, then have to find even the same one again
static void dfColourCodeTick(uint32_t now, bool callEnded)
{
	if ((dfActiveTg != 0) || trxTransmissionEnabled)
	{
		dfCcTime = now;
	}
	else if (callEnded || ((HRC6000CCIsHeld() == false) && (HRC6000DmrSeen() == false) && ((now - dfCcTime) > 1000U)))
	{
		trxSetDMRColourCode((dfCount != 0) ? dfLastCc : currentChannelData->txColor);
		HRC6000PresetColorCode();
		dfCcTime = now;
	}
}

static void dfClear(void)
{
	dfCount = 0;
	dfPinned = -1;
	dfActive = -1;
	dfActiveTg = 0;
	dfActiveSrc = 0;
	dfDetail = false;
	dfFreq = currentChannelData->rxFreq;
}

// The entries to show, most recently heard first
static int dfOrder(int order[DF_MAX])
{
	int n = 0;

	for (int i = 0; i < dfCount; i++)
	{
		int j = n;

		if (dfList[i].hidden || ((dfTs >= 0) && (dfList[i].ts != dfTs)))
		{
			continue;
		}
		while ((j > 0) && ((int32_t) (dfList[i].lastMs - dfList[order[j - 1]].lastMs) > 0))
		{
			order[j] = order[j - 1];
			j--;
		}
		order[j] = i;
		n++;
	}
	return n;
}

// Where the selected entry is in that order
static int dfSelected(const int order[DF_MAX], int n)
{
	for (int k = 0; k < n; k++)
	{
		if (order[k] == dfPinned)
		{
			return k;
		}
	}
	dfPinned = -1;
	return 0;
}

// Notes the call being heard, if there is one. True when a new call started.
static bool dfCollect(uint32_t now)
{
	uint32_t tg = HRC6000GetReceivedTgOrPcId();
	uint32_t src = HRC6000GetReceivedSrcId();
	dfEntry_t *e = NULL;
	bool newCall;
	uint8_t ts;

	if ((tg == 0) || (src == 0) || trxTransmissionEnabled)
	{
		dfActiveTg = 0;
		dfActiveSrc = 0;
		dfActive = -1;
		return false;
	}

	ts = (uint8_t) ((dmrMonitorCapturedTS >= 0) ? dmrMonitorCapturedTS : trxGetDMRTimeSlot());

	for (int i = 0; i < dfCount; i++)
	{
		if ((dfList[i].tgOrPc == tg) && (dfList[i].ts == ts))
		{
			e = &dfList[i];
			break;
		}
	}

	if (e == NULL)
	{
		if (dfCount < DF_MAX)
		{
			e = &dfList[dfCount++];
		}
		else
		{
			// Full: the one heard longest ago makes room, but not the one chosen with the keys
			for (int i = 0; i < DF_MAX; i++)
			{
				if ((i != dfPinned) && ((e == NULL) || ((int32_t) (dfList[i].lastMs - e->lastMs) < 0)))
				{
					e = &dfList[i];
				}
			}
		}
		memset(e, 0, sizeof(*e));
		e->tgOrPc = tg;
		e->ts = ts;
	}

	newCall = ((tg != dfActiveTg) || (src != dfActiveSrc));
	if (newCall)
	{
		e->count++;
	}

	// Looked up all through the call: the talker alias only arrives a moment
	// after the call starts. A name from the DMR ID database first, else the
	// talker alias, else the ID ("ID:..." is the database saying it does not know).
	{
		LinkItem_t *item = lastHeardFindInList(src);

		if ((item != NULL) && (item->contact[0] != 0) && (strncmp(item->contact, "ID:", 3) != 0))
		{
			snprintf(e->who, sizeof(e->who), "%s", item->contact);
		}
		else if ((item != NULL) && (item->talkerAlias[0] != 0))
		{
			snprintf(e->who, sizeof(e->who), "%s", item->talkerAlias);
		}
		else
		{
			snprintf(e->who, sizeof(e->who), "%u", (unsigned) src);
		}
	}

	e->lastMs = now;
	e->src = src;
	e->cc = trxGetDMRColourCode();
	dfLastCc = e->cc;
	dfActiveTg = tg;
	dfActiveSrc = src;
	dfActive = (int) (e - dfList);

	return newCall;
}

static bool dfIsPrivate(const dfEntry_t *e)
{
	return ((e->tgOrPc >> 24) == PC_CALL_FLAG);
}

// Who an answer goes to: a private call to this radio is answered to its caller
static uint32_t dfTarget(const dfEntry_t *e)
{
	uint32_t id = (e->tgOrPc & 0x00FFFFFFU);

	return ((dfIsPrivate(e) && (id == trxDMRID)) ? e->src : id);
}

static void dfName(const dfEntry_t *e, char *buf, size_t len)
{
	snprintf(buf, len, "%s %u", (dfIsPrivate(e) ? "PC" : "TG"), (unsigned) dfTarget(e));
}

static void dfAge(const dfEntry_t *e, char *buf, size_t len)
{
	uint32_t secs = ((ticksGetMillis() - e->lastMs) / 1000U);

	if (secs < 60U)
	{
		snprintf(buf, len, "%us", (unsigned) secs);
	}
	else if (secs < 6000U)
	{
		snprintf(buf, len, "%um", (unsigned) (secs / 60U));
	}
	else
	{
		snprintf(buf, len, "%uh", (unsigned) (secs / 3600U));
	}
}

static bool dfDistance(const dfEntry_t *e, char *buf, size_t len)
{
	LinkItem_t *item = lastHeardFindInList(e->src);

	return ((item != NULL) && uiAprsDistanceText(item->locationLat, item->locationLon, buf, len));
}

// ---------------------------------------------------------------------------
// Drawing: a colour for dark themes and one for light ones
// ---------------------------------------------------------------------------
static uint16_t dfBack;

static void dfBackPlain(void)
{
	uint16_t fg;

	displayThemeResetToDefault();
	displayGetForegroundAndBackgroundColours(&fg, &dfBack);
}

static void dfText(int x, int y, const char *text, ucFont_t font, uint32_t onDark, uint32_t onLight)
{
	displaySetForegroundAndBackgroundColours(uiUtilityScreenColour(onDark, onLight), dfBack);
	displayPrintCore((int16_t) x, (int16_t) y, text, font, TEXT_ALIGN_LEFT, false);
}

static void dfRight(int x, int y, const char *text, uint32_t onDark, uint32_t onLight)
{
	dfText((x - ((int) strlen(text) * 6)), y, text, FONT_SIZE_1, onDark, onLight);
}

static void dfCentre(int y, const char *text, ucFont_t font, uint32_t onDark, uint32_t onLight)
{
	displaySetForegroundAndBackgroundColours(uiUtilityScreenColour(onDark, onLight), dfBack);
	displayPrintCore(0, (int16_t) y, text, font, TEXT_ALIGN_CENTER, false);
}

// A filled card with a bar on its left; the texts after it are drawn on it
static void dfCard(int y, int h, uint32_t dark, uint32_t light, uint32_t barDark, uint32_t barLight)
{
	uint16_t bar = uiUtilityScreenColour(barDark, barLight);

	dfBack = uiUtilityScreenColour(dark, light);
	displaySetForegroundAndBackgroundColours(dfBack, dfBack);
	displayFillRoundRect(3, (int16_t) y, 154, (int16_t) h, 3, false);
	displaySetForegroundAndBackgroundColours(bar, dfBack);
	displayFillRect(3, (int16_t) (y + 2), 3, (int16_t) (h - 4), false);
}

static void dfFoot(const char *green, const char *red)
{
	int x = (DISPLAY_SIZE_X - 4 - ((int) strlen(red) * 6));

	dfBackPlain();
	if (green != NULL)
	{
		displaySetForegroundAndBackgroundColours(uiUtilityScreenColour(0x3BD16FU, 0x0E8A3AU), dfBack);
		displayFillCircle(7, (DF_FOOT_Y + 3), 3, false);
		dfText(14, DF_FOOT_Y, green, FONT_SIZE_1, 0xC8D2E6U, 0x203050U);
	}
	displaySetForegroundAndBackgroundColours(uiUtilityScreenColour(0xFF4A3DU, 0xC02018U), dfBack);
	displayFillCircle((int16_t) (x - 7), (DF_FOOT_Y + 3), 3, false);
	dfText(x, DF_FOOT_Y, red, FONT_SIZE_1, 0xC8D2E6U, 0x203050U);
}

static void dfDrawKey(int y, int w, const char *key, const char *what)
{
	dfBack = uiUtilityScreenColour(0x2A374CU, 0xB8C4D8U);
	displaySetForegroundAndBackgroundColours(dfBack, dfBack);
	displayFillRoundRect(5, (int16_t) y, (int16_t) w, 13, 3, false);
	dfText((5 + ((w - ((int) strlen(key) * 6)) / 2)), (y + 3), key, FONT_SIZE_1_BOLD, 0xFFFFFFU, 0x000000U);
	dfBackPlain();
	dfText((w + 11), (y + 3), what, FONT_SIZE_1, 0xE8EEF8U, 0x101828U);
}

static void dfTitle(void)
{
	menuDisplayTitle(LANG7("DMR BULUCU", "DMR FINDER", "BUSCADOR DMR", "\317\316\310\321\312 DMR", "DMR SUCHE", "CHERCHE DMR", "BUSCADOR DMR", "WYSZUK. DMR", "CERCA DMR"));
}

static void dfDrawEmpty(void)
{
	char buf[27];

	dfTitle();
	dfBackPlain();
	dfCentre(20, LANG7("Dinleniyor...", "Listening...", "Escuchando...", "\321\353\363\370\340\376...", "H\366re...", "\311coute...", "Ouvindo...", "Nas\210uch...", "Ascolto..."), FONT_SIZE_3, 0xFFFFFFU, 0x000000U);
	snprintf(buf, sizeof(buf), "%u.%04u %ddBm %s", (unsigned) (currentChannelData->rxFreq / 100000U), (unsigned) ((currentChannelData->rxFreq % 100000U) / 10U),
			trxGetRSSIdBm(RADIO_DEVICE_PRIMARY), ((dfTs < 0) ? "TS1+2" : ((dfTs == 0) ? "TS1" : "TS2")));
	dfCentre(40, buf, FONT_SIZE_1, 0x7FE3FFU, 0x0B4A70U);
	dfDrawKey(SCR_SEL(55, 52), 34, "*", LANG7("TS1 / TS2 / hepsi", "TS1 / TS2 / both", "TS1 / TS2 / ambos", "TS1 / TS2 / \356\341\340", "TS1 / TS2 / beide", "TS1 / TS2 / les 2", "TS1 / TS2 / ambos", "TS1 / TS2 / oba", "TS1 / TS2 / tutti"));
	dfDrawKey(SCR_SEL(72, 68), 34, "0", LANG7("Listeyi temizle", "Clear the list", "Borrar la lista", "\316\367\350\361\362\350\362\374 \361\357\350\361\356\352", "Liste leeren", "Vider la liste", "Limpar a lista", "Wyczy\215\202 list\206", "Svuota la lista"));
	if ((menuSystemGetRootMenuNumber() == UI_CHANNEL_MODE) && (uiAbSelectedIsVfo() == false))
	{
		char name[17];

		codeplugUtilConvertBufToString(currentChannelData->name, name, 16);
		dfDrawKey(SCR_SEL(89, 84), 52, LANG7("D\374\230me", "Knob", "Mando", "\320\363\367\352\340", "Knopf", "Bouton", "Bot\343o", "Ga\210ka", "Manopola"), name);
	}
	dfFoot(LANG7("Uzun: ayr\223nt\223", "Long: details", "Largo: detalle", "\304\356\353\343\356: \344\345\362\340\353\350", "Lang: Details", "Long: d\351tails", "Longo: detalhe", "D\210ugo: opcje", "Lungo: dettagli"),  LANG7("\307\223k", "Exit", "Salir", "\302\373\365\356\344", "Ende", "Sortir", "Sair", "Wyjd\220", "Esci"));
}

static void dfDrawList(const int order[DF_MAX], int n)
{
	char buf[27], right[27];
	bool live = ((dfActive >= 0) && (dfList[dfActive].hidden == false) && ((dfTs < 0) || (dfList[dfActive].ts == dfTs)));
	const dfEntry_t *e = &dfList[live ? dfActive : order[0]];
	int sel = dfSelected(order, n);
	int top = ((sel < DF_ROWS) ? 0 : ((sel - DF_ROWS) + 1));

	dfTitle();

	// The call being heard, or the last one
	if (live)
	{
		dfCard(15, 38, 0x0E3A20U, 0xC4F0D0U, 0x3BD16FU, 0x0E8A3AU);
	}
	else
	{
		dfCard(15, 38, 0x1A2236U, 0xDCE3EEU, 0x7C879BU, 0x7C879BU);
	}
	dfName(e, buf, sizeof(buf));
	dfText(10, 17, buf, FONT_SIZE_3, 0xFFFFFFU, 0x000000U);
	dfRight(154, 17, (live ? LANG7("Yay\223n", "On air", "En aire", "\335\364\350\360", "Aktiv", "Actif", "No ar", "Nadaje", "In onda") : LANG7("bitti", "ended", "fin", "\352\356\355\345\366", "Ende", "fini", "fim", "koniec", "fine")), 0x3BD16FU, 0x0E6A2EU);
	dfText(10, 34, e->who, FONT_SIZE_1, 0xE8EEF8U, 0x101828U);
	if (dfDistance(e, right, sizeof(right)) && ((strlen(right) + strlen(e->who)) < 23U))
	{
		dfRight(154, 34, right, 0xFFB347U, 0xA05A00U);
	}
	snprintf(buf, sizeof(buf), "TS%u CC%u", (unsigned) (e->ts + 1), (unsigned) e->cc);
	dfText(10, 44, buf, FONT_SIZE_1, 0xFFC857U, 0x8A4A00U);
	if (dfTs >= 0)
	{
		snprintf(right, sizeof(right), "%s TS%d", LANG7("yaln\223z", "only", "solo", "\362\356\353\374\352\356", "nur", "seul", "s\363", "tylko", "solo"), (dfTs + 1));
	}
	else
	{
		snprintf(right, sizeof(right), "%ddBm", trxGetRSSIdBm(RADIO_DEVICE_PRIMARY));
	}
	dfRight(154, 44, right, 0xC8D2E6U, 0x203050U);

	for (int r = 0; (r < DF_ROWS) && ((top + r) < n); r++)
	{
		int y = (DF_ROW_Y + (r * DF_ROW_H));

		e = &dfList[order[top + r]];
		if ((top + r) == sel)
		{
			dfCard(y, 19, 0x1F4F8FU, 0xA8C8F8U, 0x4FD8FFU, 0x0B2A60U);
		}
		else
		{
			dfBackPlain();
		}
		dfName(e, buf, sizeof(buf));
		dfText(9, (y + 1), buf, FONT_SIZE_2, 0xFFFFFFU, 0x000000U);
		snprintf(right, sizeof(right), "TS%u CC%u", (unsigned) (e->ts + 1), (unsigned) e->cc);
		dfRight(154, (y + 1), right, 0xFFC857U, 0x8A4A00U);
		dfText(9, (y + 10), e->who, FONT_SIZE_1, 0xC8D2E6U, 0x203050U);
		dfAge(e, right, sizeof(right));
		dfRight(154, (y + 10), right, 0xC8D2E6U, 0x404858U);
	}

	dfFoot(LANG7("Cevapla", "Answer", "Contestar", "\316\362\342\345\362\350\362\374", "Antworten", "R\351pondre", "Responder", "Odpowiedz", "Rispondi"), LANG7("\307\223k", "Exit", "Salir", "\302\373\365\356\344", "Ende", "Sortir", "Sair", "Wyjd\220", "Esci"));
	{
		// Where in the list
		snprintf(buf, sizeof(buf), "%d/%d", (sel + 1), n);
		dfText(74, DF_FOOT_Y, buf, FONT_SIZE_1, 0x9AA6BDU, 0x404858U);
	}
}

static void dfDrawDetail(const dfEntry_t *e)
{
	char buf[27], right[16], name[17];

	dfTitle();
	dfBackPlain();
	dfName(e, buf, sizeof(buf));
	dfText(6, 16, buf, FONT_SIZE_3, 0xFFFFFFU, 0x000000U);
	snprintf(right, sizeof(right), "TS%u CC%u", (unsigned) (e->ts + 1), (unsigned) e->cc);
	dfRight(154, 20, right, 0xFFC857U, 0x8A4A00U);

	name[0] = 0;
	if (contactIDLookup(dfTarget(e), (dfIsPrivate(e) ? CONTACT_CALLTYPE_PC : CONTACT_CALLTYPE_TG), name) == false)
	{
		snprintf(name, sizeof(name), "%s", LANG7("Ki\226ilerde yok", "Not in contacts", "No en contactos", "\315\345\362 \342 \352\356\355\362\340\352\362\340\365", "Nicht in Liste", "Pas en contacts", "N\343o em contatos", "Brak w kontakt.", "Non in rubrica"));
	}
	dfText(6, 33, name, FONT_SIZE_1, 0x7FE3FFU, 0x0B4A70U);
	dfText(6, 43, e->who, FONT_SIZE_1, 0xE8EEF8U, 0x101828U);
	if (dfDistance(e, right, sizeof(right)) && ((strlen(right) + strlen(e->who)) < 24U))
	{
		dfRight(154, 43, right, 0xFFB347U, 0xA05A00U);
	}
	dfAge(e, right, sizeof(right));
	snprintf(buf, sizeof(buf), "%ux %s", (unsigned) e->count, right);
	dfRight(154, 33, buf, 0x9AA6BDU, 0x404858U);

	dfDrawKey(SCR_SEL(57, 55), 16, "1", LANG7("Ki\226ilere ekle", "Add to contacts", "A\361adir a contactos", "\302 \352\356\355\362\340\352\362\373", "Zu Kontakten", "Ajouter aux contacts", "Por nos contatos", "Dodaj do kontakt\363w", "Aggiungi in rubrica"));
	dfDrawKey(SCR_SEL(75, 71), 16, "2", LANG7("Kanal olarak kaydet", "Save as a channel", "Guardar como canal", "\321\356\365\360\340\355\350\362\374 \352\340\355\340\353", "Als Kanal speichern", "Enregistrer un canal", "Salvar como canal", "Zapisz jako kana\210", "Salva come canale"));
	dfDrawKey(SCR_SEL(93, 87), 16, "3", LANG7("Listede gizle", "Hide in the list", "Ocultar en la lista", "\321\352\360\373\362\374 \342 \361\357\350\361\352\345", "In Liste verbergen", "Cacher de la liste", "Ocultar da lista", "Ukryj na li\215cie", "Nascondi in lista"));
	dfFoot(LANG7("Cevapla", "Answer", "Contestar", "\316\362\342\345\362\350\362\374", "Antworten", "R\351pondre", "Responder", "Odpowiedz", "Rispondi"), LANG7("Liste", "List", "Lista", "\321\357\350\361\356\352", "Liste", "Liste", "Lista", "Lista", "Lista"));
}

static void dfDraw(void)
{
	int order[DF_MAX];
	int n = dfOrder(order);

	displayClearBuf();
	if (n == 0)
	{
		dfDetail = false;
		dfDrawEmpty();
	}
	else if (dfDetail)
	{
		dfDrawDetail(&dfList[order[dfSelected(order, n)]]);
	}
	else
	{
		dfDrawList(order, n);
	}
	displayThemeResetToDefault();
	displayRender();
	dfLastDraw = ticksGetMillis();
}

// ---------------------------------------------------------------------------
// What the keys do
// ---------------------------------------------------------------------------
static void dfTell(const char *text, bool good)
{
	soundSetMelody(good ? MELODY_ACK_BEEP : MELODY_ERROR_BEEP);
	uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, 1500, text, true);
}

// The talkgroup (or private call), timeslot and colour code onto the channel. The channel's own come back when it is loaded again
static void dfAnswer(const dfEntry_t *e)
{
	char buf[40], name[16];

	dfName(e, name, sizeof(name));
	snprintf(buf, sizeof(buf), "%s\nTS%u CC%u %s", name, (unsigned) (e->ts + 1), (unsigned) e->cc, LANG7("haz\223r", "ready", "listo", "\343\356\362\356\342", "bereit", "pr\352t", "pronto", "gotowe", "pronto"));

	setOverrideTGorPC(dfTarget(e), dfIsPrivate(e));
	trxSetDMRTimeSlot(e->ts, true);
	tsSetManualOverride(((menuSystemGetRootMenuNumber() == UI_CHANNEL_MODE) ? CHANNEL_CHANNEL : (CHANNEL_VFO_A + nonVolatileSettings.currentVFONumber)), (e->ts + 1));
	currentChannelData->txColor = e->cc;     // the exit callback puts this one on the receiver
	if ((menuSystemGetRootMenuNumber() == UI_CHANNEL_MODE) && uiAbSelectedIsVfo())
	{
		uiAbVfoStore();                      // it is read from there again when the screen starts
	}

	announceItem(PROMPT_SEQUENCE_CONTACT_TG_OR_PC, PROMPT_THRESHOLD_3);
	menuSystemPopAllAndDisplayRootMenu();
	uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, 2000, buf, true);
}

static bool dfInContacts(const dfEntry_t *e)
{
	struct_codeplugContact_t c;

	return (codeplugContactIndexByTGorPC(dfTarget(e), (dfIsPrivate(e) ? CONTACT_CALLTYPE_PC : CONTACT_CALLTYPE_TG), &c, 0) >= 0);
}

// The number of its contact, a new one if there is none. 0: no room, or it could not be written
static int dfContact(const dfEntry_t *e)
{
	struct_codeplugContact_t c;
	char name[17];
	int index;

	if (dfIsPrivate(e) == false)
	{
		return uiChannelModeContactForTalkgroup(dfTarget(e), 0);
	}

	if (codeplugContactIndexByTGorPC(dfTarget(e), CONTACT_CALLTYPE_PC, &c, 0) >= 0)
	{
		return c.NOT_IN_CODEPLUGDATA_indexNumber;
	}

	index = codeplugContactGetFreeIndex();
	if (index < 1)
	{
		return 0;
	}
	memset(&c, 0, sizeof(c));
	if (dfTarget(e) == e->src)
	{
		snprintf(name, sizeof(name), "%s", e->who);
	}
	else
	{
		dfName(e, name, sizeof(name));
	}
	codeplugUtilConvertStringToBuf(name, c.name, sizeof(c.name));
	c.tgNumber = dfTarget(e);
	c.callType = CONTACT_CALLTYPE_PC;
	c.reserve1 = 0xFF;                       // no timeslot of its own
	return ((codeplugContactSaveDataForIndex(index, &c) != 0) ? index : 0);
}

// The first channel number not in use, 0: none is left
int uiChannelFreeIndex(void)
{
	for (int index = CODEPLUG_CHANNELS_MIN; index <= CODEPLUG_CHANNELS_MAX; index++)
	{
		if (codeplugAllChannelsIndexIsInUse(index) == false)
		{
			return index;
		}
	}
	return 0;
}

// Writes a new channel, into the zone in use too when that is a real one with room. Its number, 0: it could not be
int uiChannelStoreNew(struct_codeplugChannel_t *c)
{
	int index = uiChannelFreeIndex();

	if (index < 1)
	{
		return 0;
	}
	if (codeplugChannelSaveDataForIndex(index, c) == false)
	{
		return 0;
	}
	codeplugAllChannelsIndexSetUsed(index);

	if (currentZone.NOT_IN_CODEPLUGDATA_indexNumber == 0xDEADBEEF)
	{
		uiChannelInitializeCurrentZone();
	}
	if (CODEPLUG_ZONE_IS_ALLCHANNELS(currentZone))
	{
		currentZone.NOT_IN_CODEPLUGDATA_numChannelsInZone++;
		if (index > currentZone.NOT_IN_CODEPLUGDATA_highestIndex)
		{
			currentZone.NOT_IN_CODEPLUGDATA_highestIndex = index;
		}
	}
	else
	{
		(void) codeplugZoneAddChannelToZoneAndSave(index, &currentZone); // zone full: it is in All Channels
	}
	return index;
}

// A new channel on this frequency for the entry, in the zone in use when that is a real one with room
static bool dfSaveChannel(const dfEntry_t *e, char *name, size_t len)
{
	struct_codeplugChannel_t c = *currentChannelData;
	int contact = 0;

	if (uiChannelFreeIndex() > 0) // no contact for a channel that has no room
	{
		contact = dfContact(e);
	}
	if (contact < 1)
	{
		return false;
	}

	snprintf(name, len, "%s%u T%uC%u", (dfIsPrivate(e) ? "PC" : "TG"), (unsigned) dfTarget(e), (unsigned) (e->ts + 1), (unsigned) e->cc);
	codeplugChannelClearDigitalMode(&c);     // the finder opened on a P25 ... D-STAR channel: this one is DMR
	digModeVfoSetMode(&c, 0);                // the VFO's mark means nothing on a channel
	if (c.chMode == RADIO_MODE_ANALOG)
	{
		codeplugChannelSetFlag(&c, CHANNEL_FLAG_BW_25K, 0);
	}
	codeplugUtilConvertStringToBuf(name, c.name, 16);
	c.chMode = RADIO_MODE_DIGITAL;
	c.txColor = e->cc;
	c.contact = contact;
	codeplugChannelSetFlag(&c, CHANNEL_FLAG_TIMESLOT_TWO, e->ts);
	return (uiChannelStoreNew(&c) > 0);
}

static void dfDetailKey(int number, dfEntry_t *e)
{
	char buf[40], name[20];

	switch (number)
	{
		case 1:
			if (dfInContacts(e))
			{
				dfTell(LANG7("Zaten ki\226ilerde", "Already there", "Ya existe", "\323\346\345 \345\361\362\374", "Schon vorhanden", "Existe d\351j\340", "J\341 existe", "Ju\222 istnieje", "Gi\340 presente"), false);
			}
			else if (dfContact(e) > 0)
			{
				dfTell(LANG7("Ki\226ilere eklendi", "Contact added", "Contacto creado", "\312\356\355\362\340\352\362 \344\356\341\340\342\353\345\355", "Kontakt angelegt", "Contact ajout\351", "Contato criado", "Dodano kontakt", "Contatto aggiunto"), true);
			}
			else
			{
				dfTell(LANG7("Kaydedilemedi", "Not saved", "No guardado", "\315\345 \361\356\365\360\340\355\345\355\356", "Nicht gesichert", "Non enregistr\351", "N\343o salvo", "Nie zapisano", "Non salvato"), false);
			}
			break;

		case 2:
			if (e->saved)
			{
				dfTell(LANG7("Zaten kaydedildi", "Already saved", "Ya guardado", "\323\346\345 \361\356\365\360\340\355\345\355\356", "Schon gesichert", "D\351j\340 enregistr\351", "J\341 salvo", "Ju\222 zapisano", "Gi\340 salvato"), false);
			}
			else if (dfSaveChannel(e, name, sizeof(name)))
			{
				e->saved = true;
				snprintf(buf, sizeof(buf), "%s\n%.16s", LANG7("Kanal kaydedildi", "Channel saved", "Canal guardado", "\312\340\355\340\353 \361\356\365\360\340\355\270\355", "Kanal gesichert", "Canal enregistr\351", "Canal salvo", "Kana\210 zapisany", "Canale salvato"), name);
				dfTell(buf, true);
			}
			else
			{
				dfTell(LANG7("Kaydedilemedi", "Not saved", "No guardado", "\315\345 \361\356\365\360\340\355\345\355\356", "Nicht gesichert", "Non enregistr\351", "N\343o salvo", "Nie zapisano", "Non salvato"), false);
			}
			break;

		case 3:
			e->hidden = true;
			dfPinned = -1;
			dfDetail = false;
			break;

		default:
			break;
	}
}

static void dfStart(void)
{
	if (dfFreq != currentChannelData->rxFreq)
	{
		dfClear();
	}
	dfPinned = -1;
	dfDetail = false;
	dfActiveTg = 0;
	dfActiveSrc = 0;
	dfActive = -1;
}

menuStatus_t menuDMRFinder(uiEvent_t *ev, bool isFirstRun)
{
	bool redraw = false;

	if (isFirstRun)
	{
		p25ModeStop(); // a digital mode or ALL: the DMR receiver has to run. The channel or VFO brings it back
		if (dfFiltersOff == false)
		{
			dfSavedDestination = nonVolatileSettings.dmrDestinationFilter;
			dfSavedCcTs = nonVolatileSettings.dmrCcTsFilter;
			nonVolatileSettings.dmrDestinationFilter = DMR_DESTINATION_FILTER_NONE;
			nonVolatileSettings.dmrCcTsFilter = DMR_CCTS_FILTER_NONE;
			dfFiltersOff = true;
			HRC6000SetFinder(true);
		}

		dfTs = -1;
		HRC6000SetFinderTimeSlot(-1);
		dfStart();
		menuDataGlobal.numItems = 0;
		menuSystemRegisterExitCallback(dfExitCallback, NULL);
		dfDraw();
		return MENU_STATUS_SUCCESS;
	}

	{
		bool wasActive = (dfActiveTg != 0);

		redraw = dfCollect(ev->time);
		dfColourCodeTick(ev->time, (wasActive && (dfActiveTg == 0)));
		redraw = (redraw || (wasActive != (dfActiveTg != 0)));
	}

	if (ev->hasEvent && (ev->events & KEY_EVENT))
	{
		int order[DF_MAX];
		int n = dfOrder(order);
		int sel = dfSelected(order, n);
		int knob = ((KEYCHECK_SHORTUP(ev->keys, KEY_RIGHT) || KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_INCREMENT)) ? 1 :
				((KEYCHECK_SHORTUP(ev->keys, KEY_LEFT) || KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_DECREMENT)) ? -1 : 0));
		int move = (KEYCHECK_SHORTUP(ev->keys, KEY_DOWN) ? 1 : (KEYCHECK_SHORTUP(ev->keys, KEY_UP) ? -1 : 0));

		if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
		{
			if (dfDetail == false)
			{
				menuSystemPopPreviousMenu();
				return MENU_STATUS_SUCCESS;
			}
			dfDetail = false;
			redraw = true;
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN) && (n > 0))
		{
			dfAnswer(&dfList[order[sel]]);
			return MENU_STATUS_SUCCESS;
		}
		else if (KEYCHECK_LONGDOWN(ev->keys, KEY_GREEN) && (KEYCHECK_LONGDOWN_REPEAT(ev->keys, KEY_GREEN) == false) && (n > 0) && (dfDetail == false))
		{
			dfPinned = order[sel];           // a new call does not change what the page is about
			dfDetail = true;
			redraw = true;
		}
		else if (dfDetail)
		{
			if (KEYCHECK_SHORTUP_NUMBER(ev->keys))
			{
				dfDetailKey((ev->keys.key - '0'), &dfList[order[sel]]);
				redraw = true;
			}
		}
		else if (knob != 0)
		{
			if ((menuSystemGetRootMenuNumber() == UI_CHANNEL_MODE) && (uiAbSelectedIsVfo() == false))
			{
				if (uiChannelModeStepDmr(knob))
				{
					HRC6000SetFinder(true);  // ready on the new channel's colour code
					dfStart();
				}
				else
				{
					soundSetMelody(MELODY_ERROR_BEEP);
				}
				redraw = true;
			}
			else
			{
				move = knob;                 // the VFO: along the list
			}
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_STAR))
		{
			dfTs = (int8_t) ((dfTs == 1) ? -1 : (dfTs + 1));
			HRC6000SetFinderTimeSlot(dfTs);
			dfPinned = -1;
			redraw = true;
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_0))
		{
			dfClear();
			redraw = true;
		}

		if ((move != 0) && (dfDetail == false) && (n > 0))
		{
			dfPinned = order[(sel + n + move) % n];
			redraw = true;
		}
	}

	// Once a second as well, for the ages and the live line.
	if (redraw || ((ticksGetMillis() - dfLastDraw) > 1000U))
	{
		dfDraw();
	}

	return MENU_STATUS_SUCCESS;
}
