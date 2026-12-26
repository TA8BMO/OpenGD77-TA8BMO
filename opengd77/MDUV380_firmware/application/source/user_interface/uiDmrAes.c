/*
 * Copyright (C) 2026 TA8BMO
 *
 * Menu > Radio > DMR AES: the keys (dmrAes.c). Four of them, each with the number the radios tell each other and 64
 * hexadecimal digits, typed eight in a row: 0 to 9, and 1 to 6 held for A to F. A key once stored is not shown again, only
 * a check of six digits that is the same on two radios with the same key.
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
#include "user_interface/uiDmrAes.h"
#include "user_interface/uiPage.h"
#include "user_interface/uiGlobals.h"
#include "user_interface/uiUtilities.h"
#include "user_interface/uiLocalisation.h"
#include "functions/dmrAes.h"

#define KA_ROWS      8u
#define KA_ROW_BYTES (DMRAES_KEY_BYTES / KA_ROWS)
#define KA_ALL       0xFFu

enum { KA_ITEM_PLACE = 0, KA_ITEM_ID, KA_ITEM_ROW, KA_ITEM_CHECK = (KA_ITEM_ROW + KA_ROWS), KA_NUM_ITEMS };

// Not cleared at start-up: the screen fills it when it opens
__attribute__((section(".ccmnoload"))) static struct
{
	dmrAesSlot_t slot[DMRAES_SLOTS];
	uint8_t have[DMRAES_SLOTS];      // which rows of the key are there
	uint8_t typed[DMRAES_SLOTS];     // and which were typed just now: those are shown
	uint8_t at;
} ka;

static const char *kaTitle(void)
{
	return currentLanguage->dmrAes;
}

static const char *kaLabel(int item)
{
	static const char ROWS[KA_ROWS][6] = { "1-8", "9-16", "17-24", "25-32", "33-40", "41-48", "49-56", "57-64" };

	switch (item)
	{
		case KA_ITEM_PLACE: return LANG7("Anahtar", "Key", "Clave", "\312\353\376\367", "Schl\374ssel", "Cl\351", "Chave", "Klucz", "Chiave");
		case KA_ITEM_ID:    return LANG7("Numara", "Number", "N\372mero", "\315\356\354\345\360", "Nummer", "Num\351ro", "N\372mero", "Numer", "Numero");
		case KA_ITEM_CHECK: return LANG7("Kontrol", "Check", "Control", "\312\356\355\362\360\356\353\374", "Pr\374fwert", "Contr\364le", "Controle", "Kontrola", "Controllo");
		default:            return ROWS[item - KA_ITEM_ROW];
	}
}

static void kaValue(int item, char *buf, size_t len)
{
	const dmrAesSlot_t *s = &ka.slot[ka.at];
	const char *none = LANG7("Yok", "None", "No hay", "\315\345\362", "Keiner", "Aucune", "Nenhuma", "Brak", "Nessuna");

	if (item == KA_ITEM_PLACE)
	{
		snprintf(buf, len, "%u/%u", (ka.at + 1u), DMRAES_SLOTS);
	}
	else if ((item != KA_ITEM_CHECK) && (item == menuDataGlobal.currentItemIndex) && (uiPageTyped()[0] != 0))
	{
		snprintf(buf, len, "%s_", uiPageTyped());
	}
	else if (item == KA_ITEM_ID)
	{
		if (s->id == 0u)
		{
			snprintf(buf, len, "%s", none);
		}
		else
		{
			snprintf(buf, len, "%u", s->id);
		}
	}
	else if (item == KA_ITEM_CHECK)
	{
		if (ka.have[ka.at] == 0u)
		{
			snprintf(buf, len, "%s", none);
		}
		else if (ka.have[ka.at] != KA_ALL)
		{
			snprintf(buf, len, "%s", LANG7("Eksik", "Incomplete", "Incompleta", "\315\345\357\356\353\355\373\351", "Unvollst.", "Incompl\350te", "Incompleta", "Niepe\210ny", "Incompleta"));
		}
		else
		{
			snprintf(buf, len, "%06lX", (unsigned long) dmrAesCheck(s->key));
		}
	}
	else
	{
		uint8_t row = (uint8_t) (item - KA_ITEM_ROW);
		const uint8_t *k = &s->key[row * KA_ROW_BYTES];

		if (ka.typed[ka.at] & (1u << row))
		{
			snprintf(buf, len, "%02X%02X%02X%02X", k[0], k[1], k[2], k[3]);
		}
		else if (ka.have[ka.at] & (1u << row))
		{
			snprintf(buf, len, "********");
		}
		else
		{
			snprintf(buf, len, "%s", ((item == menuDataGlobal.currentItemIndex) ?
					LANG7("uzun 1-6=A-F", "hold 1-6=A-F", "mant.1-6=A-F", "\344\356\353. 1-6=A-F", "lang 1-6=A-F", "long 1-6=A-F", "long.1-6=A-F", "d\210. 1-6=A-F", "lungo1-6=A-F") : "--------"));
		}
	}
}

static void kaChange(int item, int direction)
{
	dmrAesSlot_t *s = &ka.slot[ka.at];

	if (item == KA_ITEM_PLACE)
	{
		ka.at = (uint8_t) ((ka.at + DMRAES_SLOTS + direction) % DMRAES_SLOTS);
	}
	else if (item == KA_ITEM_ID)
	{
		s->id = (uint8_t) (s->id + direction);    // 255 and 0 are neighbours
	}
}

static uint8_t kaDigits(int item)
{
	return ((item == KA_ITEM_ID) ? 3u : (((item >= KA_ITEM_ROW) && (item < KA_ITEM_CHECK)) ? (2u * KA_ROW_BYTES) : 0u));
}

static bool kaHex(int item)
{
	return ((item >= KA_ITEM_ROW) && (item < KA_ITEM_CHECK));
}

static bool kaTyped(int item, const char *text)
{
	dmrAesSlot_t *s = &ka.slot[ka.at];

	if (item == KA_ITEM_ID)
	{
		int n = atoi(text);

		if (n > 255)
		{
			return false;
		}
		s->id = (uint8_t) n;
		return true;
	}
	if ((kaHex(item) == false) || (strlen(text) != (2u * KA_ROW_BYTES)))
	{
		return false;
	}
	uint8_t row = (uint8_t) (item - KA_ITEM_ROW);
	uint32_t v = (uint32_t) strtoul(text, NULL, 16);

	for (uint8_t i = 0; i < KA_ROW_BYTES; i++)
	{
		s->key[(row * KA_ROW_BYTES) + i] = (uint8_t) (v >> (24u - (8u * i)));
	}
	ka.have[ka.at] |= (uint8_t) (1u << row);
	ka.typed[ka.at] |= (uint8_t) (1u << row);
	return true;
}

static bool kaChanged(void)
{
	bool changed = (memcmp(ka.slot, dmrAesSlots(), sizeof(ka.slot)) != 0);

	for (uint8_t i = 0; i < DMRAES_SLOTS; i++)
	{
		changed = (changed || (ka.typed[i] != 0u)); // a key of zeros too
	}
	return changed;
}

// Half a key, or two with one number, would only be found out on the air
static bool kaMayKeep(void)
{
	for (uint8_t i = 0; i < DMRAES_SLOTS; i++)
	{
		const char *why = NULL;

		if (ka.slot[i].id == 0u)
		{
			if (ka.typed[i] != 0u)
			{
				why = LANG7("Numara gerekli", "Number needed", "Falta el n\372mero", "\315\363\346\345\355 \355\356\354\345\360", "Nummer fehlt", "Num\351ro requis", "Falta o n\372mero", "Podaj numer", "Serve il numero");
			}
		}
		else if (ka.have[i] != KA_ALL)
		{
			why = LANG7("64 hane gerekli", "64 digits needed", "Faltan d\355gitos", "\315\363\346\355\356 64 \347\355\340\352\340", "64 Zeichen n\366tig", "64 chiffres requis", "Faltam d\355gitos", "Potrzeba 64 cyfr", "Servono 64 cifre");
		}
		else
		{
			for (uint8_t j = 0; j < i; j++)
			{
				if (ka.slot[j].id == ka.slot[i].id)
				{
					why = LANG7("Numara iki kez", "Number used twice", "N\372mero repetido", "\315\356\354\345\360 \344\342\340\346\344\373", "Nummer doppelt", "Num\351ro en double", "N\372mero repetido", "Numer dwa razy", "Numero doppio");
				}
			}
		}
		if (why != NULL)
		{
			char text[40];

			ka.at = i;
			snprintf(text, sizeof(text), "%s %u/%u\n%s", kaLabel(KA_ITEM_PLACE), (i + 1u), DMRAES_SLOTS, why);
			uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, 2500, text, true);
			return false;
		}
	}
	return true;
}

static void kaKeep(void)
{
	for (uint8_t i = 0; i < DMRAES_SLOTS; i++)
	{
		if (ka.slot[i].id == 0u)
		{
			memset(ka.slot[i].key, 0, sizeof(ka.slot[i].key));
		}
	}
	dmrAesPut(ka.slot);
	(void) dmrAesSave();
}

static const uiPage_t kaPage = { .count = KA_NUM_ITEMS, .title = kaTitle, .label = kaLabel, .value = kaValue, .change = kaChange, .digits = kaDigits,
		.typed = kaTyped, .changed = kaChanged, .keep = kaKeep, .hex = kaHex, .mayKeep = kaMayKeep };

menuStatus_t menuDmrAes(uiEvent_t *ev, bool isFirstRun)
{
	int from = (isFirstRun ? menuSystemGetPreviouslyPushedMenuNumber(false) : MENU_EMPTY);

	if (isFirstRun && (from != UI_LOCK_SCREEN) && (from != UI_PRIVATE_CALL)) // back from one of these: what was typed stays
	{
		memcpy(ka.slot, dmrAesSlots(), sizeof(ka.slot));
		for (uint8_t i = 0; i < DMRAES_SLOTS; i++)
		{
			ka.have[i] = ((ka.slot[i].id != 0u) ? KA_ALL : 0u);
			ka.typed[i] = 0;
		}
		ka.at = 0;
	}
	return uiPageRun(&kaPage, ev, isFirstRun);
}
