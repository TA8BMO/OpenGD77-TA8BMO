/*
 * Copyright (C) 2026 TA8BMO
 *
 * The page of the priority channel scan (TA8BMO, v2.1). Its data: functions/scanPriority.c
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
#include "user_interface/uiScanPriority.h"
#include "user_interface/uiPage.h"
#include "user_interface/uiGlobals.h"
#include "user_interface/uiUtilities.h"
#include "user_interface/uiLocalisation.h"
#include "user_interface/uiAbMode.h"
#include "functions/codeplug.h"
#include "functions/scanPriority.h"
#include "functions/settings.h"

enum { SP_ITEM_CHANNEL = 0, SP_ITEM_NEAREST, SP_ITEM_EVERY, SP_ITEM_TALK, SP_ITEM_ROAM, SP_ITEM_FOUND, SP_NUM_ITEMS };

static scanPrioritySettings_t spEdit;
static int spFound, spFoundX10; // the channel nearest to the radio when the page was opened

static const char *spTitle(void)
{
	return currentLanguage->scanPriority;
}

static const char *spLabel(int item)
{
	switch (item)
	{
		case SP_ITEM_CHANNEL: return LANG7("Kanal", "Channel", "Canal", "\312\340\355\340\353", "Kanal", "Canal", "Canal", "Kana\210", "Canale");
		case SP_ITEM_NEAREST: return LANG7("En yak\223n", "Nearest", "Cercano", "\301\353\350\346\340\351\370.", "N\344chster", "Proche", "Pr\363ximo", "Najbli\222szy", "Vicino");
		case SP_ITEM_ROAM:    return LANG7("Otom. ge\347i\226", "Roaming", "Roaming", "\320\356\363\354\350\355\343", "Roaming", "Itin\351rance", "Roaming", "Roaming", "Roaming");
		case SP_ITEM_FOUND:   return LANG7("Bulunan", "Found", "Hallado", "\315\340\351\344\345\355", "Gefunden", "Trouv\351", "Achado", "Znaleziony", "Trovato");
		case SP_ITEM_EVERY:   return LANG7("Aral\223k", "Every", "Cada", "\312\340\346\344\373\345", "Alle", "Chaque", "A cada", "Co", "Ogni");
		default:              return LANG7("Konu\226urken", "In a talk", "Con voz", "\317\360\350 \360\347\343.", "Im Gespr.", "En QSO", "Em QSO", "W rozm.", "In QSO");
	}
}

static void spValue(int item, char *buf, size_t len)
{
	switch (item)
	{
		case SP_ITEM_CHANNEL:
			if (uiPageTyped()[0] != 0)
			{
				snprintf(buf, len, "%s_", uiPageTyped());
			}
			else if ((spEdit.channel == 0u) || (codeplugAllChannelsIndexIsInUse(spEdit.channel) == false))
			{
				snprintf(buf, len, "%s", ((spEdit.channel == 0u) ? currentLanguage->off : "?"));
			}
			else
			{
				struct_codeplugChannel_t c;
				char name[17];

				codeplugChannelGetDataForIndex(spEdit.channel, &c);
				codeplugUtilConvertBufToString(c.name, name, 16);
				snprintf(buf, len, "%.11s", name);
			}
			break;
		case SP_ITEM_NEAREST:
		case SP_ITEM_ROAM:
			snprintf(buf, len, "%s", ((((item == SP_ITEM_ROAM) ? spEdit.roam : spEdit.nearest) != 0u) ? currentLanguage->on : currentLanguage->off));
			break;
		case SP_ITEM_FOUND: // to be read only: whether the two above have what they need
			if (nonVolatileSettings.locationLat == SETTINGS_UNITIALISED_LOCATION_LAT)
			{
				snprintf(buf, len, "%s", LANG7("Konum yok", "No pos.", "Sin pos.", "\315\345\362 \357\356\347.", "Keine Pos.", "Sans pos.", "Sem pos.", "Brak poz.", "No pos."));
			}
			else if (spFound == 0)
			{
				snprintf(buf, len, "%s", currentLanguage->none);
			}
			else
			{
				struct_codeplugChannel_t c;
				char name[17];

				codeplugChannelGetDataForIndex(spFound, &c);
				codeplugUtilConvertBufToString(c.name, name, 16);
				snprintf(buf, len, "%.6s %dkm", name, ((spFoundX10 + 5) / 10));
			}
			break;
		case SP_ITEM_EVERY:
			snprintf(buf, len, "%u %s", scanPrioritySeconds(spEdit.every), LANG7("sn", "s", "s", "\361", "s", "s", "s", "s", "s"));
			break;
		default:
			snprintf(buf, len, "%s", ((spEdit.inTalk != 0u) ? LANG7("Bak (FM)", "Look (FM)", "Mirar (FM)", "\304\340 (FM)", "Ja (FM)", "Oui (FM)", "Sim (FM)", "Tak (FM)", "S\354 (FM)") : currentLanguage->no));
			break;
	}
}

static void spChange(int item, int direction)
{
	if (item == SP_ITEM_CHANNEL)
	{
		int c = spEdit.channel;

		// From off to the channel in use first
		if ((c == 0) && (direction > 0) && (menuSystemGetRootMenuNumber() == UI_CHANNEL_MODE) && (uiAbSelectedIsVfo() == false) &&
				codeplugAllChannelsIndexIsInUse(uiDataGlobal.currentSelectedChannelNumber))
		{
			spEdit.channel = (uint16_t) uiDataGlobal.currentSelectedChannelNumber;
			return;
		}
		for (int i = 0; i <= 1024; i++)
		{
			c = ((c + 1025 + direction) % 1025);
			if ((c == 0) || codeplugAllChannelsIndexIsInUse(c))
			{
				break;
			}
		}
		spEdit.channel = (uint16_t) c;
	}
	else if (item == SP_ITEM_EVERY)
	{
		int e = (spEdit.every + direction);

		spEdit.every = (uint8_t) ((e < 0) ? 0 : ((e >= SCAN_PRIORITY_EVERY) ? (SCAN_PRIORITY_EVERY - 1) : e));
	}
	else if (item == SP_ITEM_NEAREST)
	{
		spEdit.nearest = ((direction > 0) ? 1u : 0u);
	}
	else if (item == SP_ITEM_ROAM)
	{
		spEdit.roam = ((direction > 0) ? 1u : 0u);
	}
	else if (item == SP_ITEM_TALK)
	{
		spEdit.inTalk = ((direction > 0) ? 1u : 0u);
	}
}

static uint8_t spDigits(int item)
{
	return ((item == SP_ITEM_CHANNEL) ? 4u : 0u);
}

static bool spTyped(int item, const char *text)
{
	int n = atoi(text);

	(void) item;
	if ((n < 0) || (n > 1024) || ((n != 0) && (codeplugAllChannelsIndexIsInUse(n) == false)))
	{
		return false;
	}
	spEdit.channel = (uint16_t) n;
	return true;
}

static bool spChanged(void)
{
	return (memcmp(&spEdit, scanPriorityGet(), sizeof(spEdit)) != 0);
}

static void spKeep(void)
{
	(void) scanPrioritySet(&spEdit);
	(void) scanPrioritySave();
}

static const uiPage_t spPage = { SP_NUM_ITEMS, spTitle, spLabel, spValue, spChange, spDigits, spTyped, spChanged, spKeep, 0 };

menuStatus_t menuScanPriority(uiEvent_t *ev, bool isFirstRun)
{
	if (isFirstRun)
	{
		spEdit = *scanPriorityGet();
		if (menuSystemGetRootMenuNumber() != UI_CHANNEL_MODE)
		{
			uiChannelInitializeCurrentZone(); // opened from the VFO
		}
		spFound = uiChannelModeNearest(&spFoundX10);
	}
	return uiPageRun(&spPage, ev, isFirstRun);
}
