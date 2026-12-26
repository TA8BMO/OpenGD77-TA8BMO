/*
 * Copyright (C) 2026 TA8BMO
 *
 * The repeaters nearby (TA8BMO, v2.1).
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
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "user_interface/uiGlobals.h"
#include "user_interface/uiUtilities.h"
#include "user_interface/uiLocalisation.h"
#include "user_interface/uiModern.h"
#include "user_interface/menuSystem.h"
#include "functions/codeplug.h"
#include "functions/p25RxTest.h"
#include "functions/rptList.h"
#include "functions/settings.h"
#include "functions/sound.h"
#include "functions/ticks.h"
#include "functions/trx.h"
#include "hardware/HX8353E.h"

// The repeaters of the list the Web CPS wrote, the nearest first. Green puts the chosen one in the VFO, * makes a channel
// of it, # shows one kind only.

#define NEAR_MAX     40
#define ROWS         4
#define LOOK_MS      5000u      // the own position is looked at that often
#define MOVED        0.003      // degrees: put in order again

static rptNear_t near[NEAR_MAX];
static int nearCount, listed;
static int at;
static rptFilter_t filter = RPT_ALL;
static bool placed;                        // the radio knows where it is
static double placeLat, placeLon;
static uint32_t lookedAt;
static int savedIndex;                     // the record made a channel of last, -1: none
static int notice;                         // the number of the channel made, NOTICE_*
enum { NOTICE_NONE = 0, NOTICE_FAILED = -1, NOTICE_AGAIN = -2, NOTICE_BAND = -3, NOTICE_DMR = -4 };

static void look(void)
{
	double lat, lon;
	int keep = ((at < nearCount) ? near[at].index : -1);

	lookedAt = ticksGetMillis();
	if (uiAprsOwnPosition(&lat, &lon) == false)
	{
		return;                            // the last one known is still good
	}
	placed = true;
	placeLat = lat;
	placeLon = lon;
	nearCount = rptListNearest(lat, lon, filter, near, NEAR_MAX);
	at = 0;
	for (int i = 0; i < nearCount; i++)
	{
		if (near[i].index == keep)
		{
			at = i;                    // the one chosen stays chosen
		}
	}
}

static void toneText(uint16_t tone, char prefix, char *buf, size_t len)
{
	if ((tone == 0u) || (tone == CODEPLUG_CSS_TONE_NONE))
	{
		buf[0] = 0;
	}
	else if ((tone & CSS_TYPE_DCS) != 0u)
	{
		snprintf(buf, len, "%cD%03X%c ", prefix, (unsigned) (tone & 0x0FFFu), (((tone & CSS_TYPE_DCS_INVERTED) != 0u) ? 'I' : 'N'));
	}
	else
	{
		snprintf(buf, len, "%c%u.%u ", prefix, (unsigned) (tone / 10u), (unsigned) (tone % 10u));
	}
}

static void freqText(uint32_t f, char *buf, size_t len)
{
	if ((f % 10u) != 0u)
	{
		snprintf(buf, len, "%u.%05u", (unsigned) (f / 100000u), (unsigned) (f % 100000u));
	}
	else
	{
		snprintf(buf, len, "%u.%04u", (unsigned) (f / 100000u), (unsigned) ((f % 100000u) / 10u));
	}
}

static void drawChosen(const rptRecord_t *r)
{
	static const char *const modes[7] = { "FM", "DMR", "P25", "YSF", "NXDN", "M17", "D-STAR" };
	char buf[SCREEN_LINE_BUFFER_SIZE + 8];
	char freq[12], other[14], where[18], t[9], x[9];
	int32_t shift = ((int32_t) r->tx - (int32_t) r->rx);
	uint32_t by = (uint32_t) ((shift < 0) ? -shift : shift);

	freqText(r->rx, freq, sizeof(freq));
	other[0] = 0;
	if (by >= 10000000u)                       // the other band
	{
		snprintf(other, sizeof(other), " T%u.%03u", (unsigned) (r->tx / 100000u), (unsigned) ((r->tx % 100000u) / 100u));
	}
	else if (by != 0u)
	{
		snprintf(other, sizeof(other), " %c%u.%03u", ((shift < 0) ? '-' : '+'), (unsigned) (by / 100000u), (unsigned) ((by % 100000u) / 100u));
	}
	snprintf(buf, sizeof(buf), "%s%s %s", freq, other, modes[r->mode]);
	displayPrintAt(2, 84, buf, FONT_SIZE_1);

	buf[0] = 0;
	if (r->mode == 0u)
	{
		toneText(r->txTone, 'T', t, sizeof(t));
		toneText(r->rxTone, 'R', x, sizeof(x));
		snprintf(buf, sizeof(buf), "%s%s", t, x);
	}
	else if (r->code != RPT_NO_CODE)
	{
		if (r->mode == 2u)
		{
			snprintf(buf, sizeof(buf), "NAC %03X", (unsigned) (r->code & 0xFFFu));
		}
		else
		{
			snprintf(buf, sizeof(buf), "%s %u", ((r->mode == 1u) ? "CC" : "RAN"), (unsigned) r->code);
		}
	}
	displayPrintAt(2, SCR_SEL(94, 93), buf, FONT_SIZE_1);
	if (uiAprsDistanceText(((double) r->lat / 100000.0), ((double) r->lon / 100000.0), where, sizeof(where)))
	{
		displayPrintAt((int16_t) (DISPLAY_SIZE_X - 2 - ((int) strlen(where) * 6)), SCR_SEL(94, 93), where, FONT_SIZE_1);
	}
}

static void drawHints(void)
{
	char buf[SCREEN_LINE_BUFFER_SIZE + 12];

	displayThemeApply(THEME_ITEM_FG_DECORATION, THEME_ITEM_BG);
	if (nearCount > 0)
	{
		switch (notice)
		{
			case NOTICE_NONE:
				snprintf(buf, sizeof(buf), "%s", LANG7("*: kanal olarak kaydet", "*: save as a channel", "*: guardar como canal", "*: \361\356\365\360\340\355\350\362\374 \352\340\355\340\353", "*: als Kanal sichern", "*: cr\351er un canal", "*: salvar como canal", "*: zapisz jako kana\210", "*: salva come canale"));
				break;
			case NOTICE_FAILED:
				snprintf(buf, sizeof(buf), "%s", LANG7("Kaydedilemedi", "Not saved", "No guardado", "\315\345 \361\356\365\360\340\355\345\355\356", "Nicht gesichert", "Non enregistr\351", "N\343o salvo", "Nie zapisano", "Non salvato"));
				break;
			case NOTICE_AGAIN:
				snprintf(buf, sizeof(buf), "%s", LANG7("Zaten kaydedildi", "Already saved", "Ya guardado", "\323\346\345 \361\356\365\360\340\355\345\355\356", "Schon gesichert", "D\351j\340 enregistr\351", "J\341 salvo", "Ju\222 zapisano", "Gi\340 salvato"));
				break;
			case NOTICE_BAND:
				snprintf(buf, sizeof(buf), "%s", LANG7("Bu telsizde o bant yok", "Not a band of this radio", "Banda no disponible", "\315\345\362 \342 \364\363\355\352\366\350\377\365", "Band nicht vorhanden", "Bande non disponible", "Banda n\343o dispon\355vel", "Brak tego pasma", "Banda non disponibile"));
				break;
			case NOTICE_DMR:
				snprintf(buf, sizeof(buf), "%s", LANG7("Dijital modlar kapal\223", "No digital modes", "Sin modos digitales", "\326\350\364\360. \340\345\346\350\354\373 \342\373\352\353.", "Keine Digitalmodi", "Pas de num\351rique", "Sem modos digitais", "Brak tryb\363w cyfr.", "Nessun modo digit."));
				break;
			default:
				snprintf(buf, sizeof(buf), "%s: %d", LANG7("Kaydedildi, kanal", "Saved, channel", "Guardado, canal", "\321\356\365\360\340\355\345\355\356, \352\340\355\340\353", "Gesichert, Kanal", "Enregistr\351, canal", "Salvo, canal", "Zapisano, kana\210", "Salvato, canale"), notice);
				break;
		}
		displayPrintAt(2, SCR_SEL(107, 102), buf, FONT_SIZE_1);
	}
	snprintf(buf, sizeof(buf), "#: %s%s", ((filter == RPT_FM) ? "FM" : ((filter == RPT_DMR) ? "DMR" : ((filter == RPT_ALL) ?
			LANG7("hepsi", "all", "todos", "\342\361\345", "alle", "tous", "todos", "wszystkie", "tutti") :
			LANG7("dijital", "digital", "digital", "\366\350\364\360.", "digital", "num\351r.", "digital", "cyfrowe", "digitali")))),
			((nearCount > 0) ? LANG7("  Ye\226il: ayarla", "  Green: tune", "  Verde: usar", "  \307\345\353.: \342\373\341\360\340\362\374", "  Gr\374n: w\344hlen", "  Vert : r\351gler", "  Verde: usar", "  Ziel.: ustaw", "  Verde: usa") : ""));
	displayPrintAt(2, SCR_SEL(117, 111), buf, FONT_SIZE_1);
	displayThemeResetToDefault();
}

static void distanceShort(const rptRecord_t *r, char *buf, size_t len)
{
	char where[18];
	char *space;

	// "12.4km KD", "2450km KD": the distance alone
	if (uiAprsDistanceText(((double) r->lat / 100000.0), ((double) r->lon / 100000.0), where, sizeof(where)) == false)
	{
		buf[0] = 0;
		return;
	}
	space = strchr(where, ' ');
	if (space != NULL)
	{
		*space = 0;
	}
	snprintf(buf, len, "%s", where);
}

// At the right end of a row, where the name leaves room (the chosen one's is below as well)
static void drawDistance(int row, const rptRecord_t *r, int nameLength, bool chosen)
{
	const int right = (DISPLAY_SIZE_X - 9);
	char km[12];
	int x;

	distanceShort(r, km, sizeof(km));
	x = (right - ((int) strlen(km) * 6));
	if (x < (DISPLAY_X_POS_MENU_TEXT_OFFSET + (nameLength * 8) + 4))
	{
		return;
	}
	if (uiUtilityNewScreen())
	{
		umText(x, (menuEntryY(row) + 5), km, FONT_SIZE_1, UM_AMBER);
	}
	else
	{
		displayThemeApply((chosen ? THEME_ITEM_FG_MENU_ITEM : THEME_ITEM_FG_OPTIONS_VALUE), THEME_ITEM_BG);
		displayPrintCore((int16_t) x, (int16_t) (DISPLAY_Y_POS_MENU_ENTRY_HIGHLIGHT + (row * MENU_ENTRY_HEIGHT) + 5), km, FONT_SIZE_1, TEXT_ALIGN_LEFT, chosen);
		displayThemeResetToDefault();
	}
}

static void draw(void)
{
	rptRecord_t r;
	char buf[SCREEN_LINE_BUFFER_SIZE], name[17];
	int top = ((at < ROWS) ? 0 : ((at - ROWS) + 1));

	displayClearBuf();
	menuDisplayTitle(currentLanguage->repeaters);
	if ((listed == 0) || (placed == false))
	{
		displayPrintCentered(40, ((listed == 0) ? LANG7("Liste yok", "No list", "Sin lista", "\315\345\362 \361\357\350\361\352\340", "Keine Liste", "Pas de liste", "Sem lista", "Brak listy", "Nessuna lista") :
				LANG7("Konum yok", "No position", "Sin posici\363n", "\315\345\362 \357\356\347\350\366\350\350", "Keine Position", "Pas de position", "Sem posi\347\343o", "Brak pozycji", "Nessuna posiz.")), FONT_SIZE_3);
		displayPrintCentered(66, ((listed == 0) ? LANG7("R\366le listeni telsize", "Write a repeater list", "Escriba una lista de", "\307\340\357\350\370\350\362\345 \361\357\350\361\356\352", "Relaisliste mit dem", "\311crivez une liste de", "Grave uma lista de", "Wgraj list\206 przemien-", "Scrivi una lista di") :
				LANG7("GPS'i a\347 ya da gir:", "Turn on GPS or enter it:", "Active GPS o escriba:", "\302\352\353\376\367\350\362\345 GPS \350\353\350:", "GPS an oder eingeben:", "Activez GPS ou entrez :", "Ligue GPS ou digite:", "W\210\204cz GPS lub wpisz:", "Attiva GPS o scrivi:")), FONT_SIZE_1);
		displayPrintCentered(78, ((listed == 0) ? LANG7("Web CPS ile y\374kle", "with the Web CPS", "repetidores: Web CPS", "\360\345\357\350\362\345\360\356\342: Web CPS", "Web CPS schreiben", "relais : Web CPS", "repetidores: Web CPS", "nik\363w z Web CPS", "ripetitori: Web CPS") :
				currentLanguage->radio_info), FONT_SIZE_1);
		displayRender();
		return;
	}
	if (nearCount == 0)
	{
		displayPrintCentered(50, LANG7("R\366le yok", "No repeater", "Sin repetidor", "\315\345\362 \360\345\357\350\362\345\360\356\342", "Kein Relais", "Aucun relais", "Sem repetidor", "Brak przemien.", "Nessun ripet."), FONT_SIZE_3);
	}
	menuDataGlobal.currentItemIndex = at;      // what menuDisplayEntry() highlights
	menuDataGlobal.numItems = nearCount;       // and counts
	for (int i = 0; (i < ROWS) && ((top + i) < nearCount); i++)
	{
		if (rptListRead(near[top + i].index, &r) == false)
		{
			break;
		}
		memcpy(name, r.name, 16);
		name[16] = 0;
		snprintf(buf, sizeof(buf), "%s", name);
		menuDisplayEntry((MENU_START_ITERATION_VALUE + i), (top + i), buf, 0, THEME_ITEM_FG_MENU_ITEM, THEME_ITEM_FG_OPTIONS_VALUE, THEME_ITEM_BG);
		drawDistance((MENU_START_ITERATION_VALUE + i), &r, (int) strlen(name), ((top + i) == at));
		if ((top + i) == at)
		{
			drawChosen(&r);
		}
	}
	drawHints();
	displayRender();
}

static bool canTune(const rptRecord_t *r)
{
	return ((trxGetBandFromFrequency(r->rx) != FREQUENCY_OUT_OF_BAND) && (trxGetBandFromFrequency(r->tx) != FREQUENCY_OUT_OF_BAND) &&
			((r->mode == 0u) || (uiDataGlobal.dmrDisabled == false)));
}

static void fill(struct_codeplugChannel_t *c, const rptRecord_t *r)
{
	c->rxFreq = r->rx;
	c->txFreq = r->tx;
	c->chMode = ((r->mode == 0u) ? RADIO_MODE_ANALOG : RADIO_MODE_DIGITAL);
	c->rxTone = (((r->mode == 0u) && (r->rxTone != 0u)) ? r->rxTone : CODEPLUG_CSS_TONE_NONE);
	c->txTone = (((r->mode == 0u) && (r->txTone != 0u)) ? r->txTone : CODEPLUG_CSS_TONE_NONE);
	if ((r->mode == 0u) && ((r->flags & RPT_WIDE_KNOWN) != 0u))
	{
		codeplugChannelSetFlag(c, CHANNEL_FLAG_BW_25K, (((r->flags & RPT_WIDE) != 0u) ? 1 : 0));
	}
	if (r->mode == 1u)
	{
		if (r->code <= 15u)
		{
			c->txColor = (uint8_t) r->code;
		}
		codeplugChannelSetFlag(c, CHANNEL_FLAG_FORCE_DMO, 0);
	}
}

static void tune(const rptRecord_t *r)
{
	struct_codeplugChannel_t *vfo = &settingsVFOChannel[nonVolatileSettings.currentVFONumber];

	fill(vfo, r);
	digModeVfoSetMode(vfo, ((r->mode >= 2u) ? r->mode : 0u));
	rptListDstarChosen(r);
	settingsSetVFODirty();
	soundSetMelody(MELODY_ACK_BEEP);
	menuSystemPopAllAndDisplaySpecificRootMenu(UI_VFO_MODE, true);
}

static int makeChannel(const rptRecord_t *r)
{
	struct_codeplugChannel_t c;
	char name[17];

	memset(&c, 0, sizeof(c));
	memcpy(name, r->name, 16);
	name[16] = 0;
	codeplugUtilConvertStringToBuf(name, c.name, 16);
	c.txColor = 1;
	c.flag4 = (((r->mode == 0u) && ((r->flags & RPT_WIDE_KNOWN) == 0u)) ? CODEPLUG_CHANNEL_FLAG4_BW_25K : 0);
	c.NOT_IN_CODEPLUG_CALCULATED_DISTANCE_X10 = -1;
	fill(&c, r);
	if (r->mode == 1u)
	{
		const struct_codeplugChannel_t *vfo = &settingsVFOChannel[nonVolatileSettings.currentVFONumber];

		c.contact = vfo->contact;              // something to talk to: what the VFO has
		c.rxGroupList = vfo->rxGroupList;
	}
	if (r->mode >= 2u)
	{
		digModeChannelEncode(&c, r->mode);
		if ((r->mode == 2u) && (r->code != RPT_NO_CODE))
		{
			c.rxSignaling = (uint8_t) r->code;       // P25 NAC
			c.artsInterval = (uint8_t) (r->code >> 8);
		}
		if ((r->mode == 4u) && (r->code <= 63u))
		{
			c.encrypt = (uint8_t) r->code;           // NXDN RAN
		}
		if ((r->mode == 6u) && (((r->flags >> RPT_MODULE_SHIFT) & RPT_MODULE_MASK) != 0u))
		{
			c.rxSignaling = (uint8_t) ((c.rxSignaling & 0x1Fu) | ((((r->flags >> RPT_MODULE_SHIFT) & RPT_MODULE_MASK) - 1u) << 5));
		}
	}
	return uiChannelStoreNew(&c);
}

menuStatus_t menuRepeaters(uiEvent_t *ev, bool isFirstRun)
{
	rptRecord_t r;

	if (isFirstRun)
	{
		if (menuSystemGetPreviouslyPushedMenuNumber(false) != UI_LOCK_SCREEN)
		{
			at = nearCount = 0;
			placed = false;
			savedIndex = -1;
			notice = NOTICE_NONE;
			listed = rptListOpen();
			look();
		}
		menuDataGlobal.numItems = 0;
		draw();
		return MENU_STATUS_SUCCESS;
	}

	if (ev->hasEvent && (ev->events & KEY_EVENT))
	{
		if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
		{
			menuSystemPopPreviousMenu();
			return MENU_STATUS_SUCCESS;
		}
		if ((KEYCHECK_PRESS(ev->keys, KEY_DOWN) || KEYCHECK_PRESS(ev->keys, KEY_RIGHT) || KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_INCREMENT)) && ((at + 1) < nearCount))
		{
			at++;
		}
		else if ((KEYCHECK_PRESS(ev->keys, KEY_UP) || KEYCHECK_PRESS(ev->keys, KEY_LEFT) || KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_DECREMENT)) && (at > 0))
		{
			at--;
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_HASH) && placed && (listed > 0))
		{
			filter = (rptFilter_t) ((filter + 1) % RPT_FILTERS);
			nearCount = rptListNearest(placeLat, placeLon, filter, near, NEAR_MAX);
			at = 0;
		}
		else if ((KEYCHECK_SHORTUP(ev->keys, KEY_GREEN) || KEYCHECK_SHORTUP(ev->keys, KEY_STAR)) && (at < nearCount) && rptListRead(near[at].index, &r))
		{
			if (canTune(&r) == false)
			{
				notice = (((r.mode != 0u) && uiDataGlobal.dmrDisabled) ? NOTICE_DMR : NOTICE_BAND);
			}
			else if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN))
			{
				tune(&r);
				return MENU_STATUS_SUCCESS;
			}
			else if (savedIndex == near[at].index)
			{
				notice = NOTICE_AGAIN;
			}
			else
			{
				notice = makeChannel(&r);
				if (notice > 0)
				{
					savedIndex = near[at].index;
				}
				else
				{
					notice = NOTICE_FAILED;
				}
			}
			soundSetMelody((notice > 0) ? MELODY_ACK_BEEP : MELODY_ERROR_BEEP);
			draw();
			return MENU_STATUS_SUCCESS;
		}
		else
		{
			return MENU_STATUS_SUCCESS;
		}
		notice = NOTICE_NONE;
		draw();
		return MENU_STATUS_SUCCESS;
	}

	if (((ticksGetMillis() - lookedAt) >= LOOK_MS) && (listed > 0))
	{
		double lat, lon;

		lookedAt = ticksGetMillis();
		if (uiAprsOwnPosition(&lat, &lon) && ((placed == false) || (fabs(lat - placeLat) > MOVED) || (fabs(lon - placeLon) > MOVED)))
		{
			look();
			draw();
		}
	}
	else if (ev->hasEvent && (ev->events & FUNCTION_EVENT) && (ev->function == FUNC_REDRAW))
	{
		draw();
	}
	return MENU_STATUS_SUCCESS;
}
