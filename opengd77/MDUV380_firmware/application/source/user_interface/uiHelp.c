/*
 * Copyright (C) 2026 TA8BMO
 *
 * The introduction, the help and the quick panel (TA8BMO).
 *
 * The introduction is four short pages, shown once: on the first start of a radio with this firmware, new or updated. The
 * same pages stay in the main menu's Help, with the user manual.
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
#include "user_interface/uiHelp.h"
#include "user_interface/uiAbMode.h"
#include "user_interface/uiGlobals.h"
#include "user_interface/uiKeyShortcuts.h"
#include "user_interface/uiLocalisation.h"
#include "user_interface/uiModern.h"
#include "user_interface/uiUtilities.h"
#include "functions/aprsAuto.h"
#include "functions/codeplug.h"
#include "functions/p25RxTest.h"
#include "functions/settings.h"
#include "functions/sound.h"
#include "functions/ticks.h"
#include "functions/trx.h"
#include "functions/voicePrompts.h"
#include "hardware/EEPROM.h"
#include "io/keyboard.h"
#if defined(HAS_GPS)
#include "interfaces/gps.h"
#endif

#define HELP_ADDRESS   0x6180      // after automatic APRS (aprsAuto.c); the next one in use is the Morse log, 0x6400
#define HELP_MAGIC     0x31504C48u // "HLP1"
#define HELP_VERSION   2u          // raise it to show the introduction again

#define HELP_DARK_KEY  0x2A374CU
#define HELP_ROWS      5
#define HELP_SMALL     SCR_SEL(0, 1) // the 120 line screens (DM-1701)

enum { HELP_PAGE_KEYS = 0, HELP_PAGE_MODES, HELP_PAGE_SHORTCUTS, HELP_PAGE_APRS };
enum { HELP_ITEM_INTRO = 0, HELP_ITEM_SHORTCUTS, HELP_ITEM_MODES, HELP_ITEM_MANUAL, HELP_NUM_ITEMS };

typedef struct
{
	uint32_t magic;
	uint16_t version;
	uint16_t check;      // ~version
} helpRecord_t;

typedef struct
{
	const char *key;
	const char *text;
	uint32_t colour;     // of the key
	uint8_t what;        // helpTry_t: lit when it is tried here
} helpRow_t;

static const uint8_t HELP_PAGES[HELP_ITEM_MANUAL][4] =
{
	[HELP_ITEM_INTRO]     = { HELP_PAGE_KEYS, HELP_PAGE_MODES, HELP_PAGE_SHORTCUTS, HELP_PAGE_APRS },
	[HELP_ITEM_SHORTCUTS] = { HELP_PAGE_SHORTCUTS },
	[HELP_ITEM_MODES]     = { HELP_PAGE_MODES, HELP_PAGE_APRS },
};
static const uint8_t HELP_PAGE_COUNT[HELP_ITEM_MANUAL] = { 4, 1, 2 };

static bool helpDone = false;    // read to the end or skipped: a PTT in between shows it again at the next start
static bool helpIntro = false;   // opened by uiHelpTick(), not from the menu
static int helpOpen = -1;        // the item being read, -1: the list
static int helpAt = 0;           // its page

// The keys can be tried on the pages: what is pressed lights up, and nothing of the radio is changed
typedef enum
{
	HELP_TRY_NONE = 0, HELP_TRY_GREEN, HELP_TRY_RED, HELP_TRY_ARROWS, HELP_TRY_KNOB, HELP_TRY_SK1_1, HELP_TRY_SK1_2, HELP_TRY_SK2_STAR,
	HELP_TRY_SLOT                // + keysSlot_t
} helpTry_t;
#define HELP_TRY_KEYS  ((1u << HELP_TRY_GREEN) | (1u << HELP_TRY_RED) | (1u << HELP_TRY_ARROWS) | (1u << HELP_TRY_KNOB))
static uint32_t helpTried = 0;   // bits of helpTry_t, on this page
static int helpMode = -1;        // the modes page: the one SK2+* came to, -1: not tried

extern bool spiFlashInitHasFailed;

// ---------------------------------------------------------------------------
// Seen already?
// ---------------------------------------------------------------------------
static bool helpSeen(void)
{
	helpRecord_t r;

	return (EEPROM_Read(HELP_ADDRESS, (uint8_t *) &r, (int) sizeof(r)) && (r.magic == HELP_MAGIC) &&
			(r.check == (uint16_t) ~r.version) && (r.version >= HELP_VERSION));
}

static void helpLeft(void *data)
{
	if (helpIntro)
	{
		helpRecord_t r = { HELP_MAGIC, HELP_VERSION, (uint16_t) ~HELP_VERSION };

		helpIntro = false;
		if (helpDone == false)
		{
			return;
		}
		(void) EEPROM_Write(HELP_ADDRESS, (uint8_t *) &r, (int) sizeof(r));
	}
}

void uiHelpTick(void)
{
	static bool looked = false;
	int menu;

	if (looked)
	{
		return;
	}
	menu = menuSystemGetCurrentMenuNumber();
	if (((menu != UI_VFO_MODE) && (menu != UI_CHANNEL_MODE)) || trxTransmissionEnabled || trxIsTransmitting || uiDataGlobal.Scan.active ||
			keypadLocked || uiNotificationIsVisible() || (settingsUsbMode == USB_MODE_HOTSPOT))
	{
		return; // the start screen, the language or something else first
	}
	looked = true;
	if (spiFlashInitHasFailed || helpSeen())
	{
		return;
	}
	helpIntro = true;
	menuSystemPushNewMenu(UI_HELP);
}

// ---------------------------------------------------------------------------
// The pages
// ---------------------------------------------------------------------------
static const char *helpTitle(int page)
{
	switch (page)
	{
		case HELP_PAGE_KEYS:      return LANG7("Tu\226lar", "Keys", "Teclas", "\312\353\340\342\350\370\350", "Tasten", "Touches", "Teclas", "Klawisze", "Tasti");
		case HELP_PAGE_MODES:     return LANG7("Modlar", "Modes", "Modos", "\320\345\346\350\354\373", "Modi", "Modes", "Modos", "Tryby", "Modi");
		case HELP_PAGE_SHORTCUTS: return LANG7("K\223sayollar", "Shortcuts", "Atajos", "\312\353\340\342\350\370\350", "K\374rzel", "Raccourcis", "Atalhos", "Skr\363ty", "Scorciatoie");
		default:                  return LANG7("APRS ve GPS", "APRS and GPS", "APRS y GPS", "APRS \350 GPS", "APRS und GPS", "APRS et GPS", "APRS e GPS", "APRS i GPS", "APRS e GPS");
	}
}

// "Menu > entry" in the names the menus use, or the entry alone where both are too long
static void helpPath(char *buf, size_t len, const char *group, const char *entry)
{
	snprintf(buf, len, "%.15s > %.17s", group, entry);
	if (strlen(buf) > 21u)
	{
		snprintf(buf, len, "%.21s", entry);
	}
}

static int helpRows(int page, helpRow_t *row)
{
	static char path[2][36];
	int n = 0;

	switch (page)
	{
		case HELP_PAGE_KEYS:
			row[n++] = (helpRow_t) { LANG7("Ye\226il", "Green", "Verde", "\307\345\353\270\355\340\377", "Gr\374n", "Vert", "Verde", "Zielony", "Verde"), LANG7("Men\374, Tamam", "Menu, OK", "Men\372, OK", "\314\345\355\376, OK", "Men\374, OK", "Menu, OK", "Menu, OK", "Menu, OK", "Menu, OK"), UM_GREEN, HELP_TRY_GREEN };
			row[n++] = (helpRow_t) { LANG7("K\223rm\223z\223", "Red", "Rojo", "\312\360\340\361\355\340\377", "Rot", "Rouge", "Vermelho", "Czerwony", "Rosso"), LANG7("Geri", "Back", "Atr\341s", "\315\340\347\340\344", "Zur\374ck", "Retour", "Voltar", "Wstecz", "Indietro"), UM_RED, HELP_TRY_RED };
			row[n++] = (helpRow_t) { LANG7("Yukar\223/A\226a\230\223", "Up / Down", "Arriba/Abajo", "\302\342\345\360\365/\302\355\350\347", "Auf / Ab", "Haut / Bas", "Cima / Baixo", "G\363ra / D\363\210", "Su / Gi\371"), LANG7("Sat\223r se\347", "Pick a row", "Elegir fila", "\321\362\360\356\352\340", "Zeile", "Ligne", "Linha", "Wiersz", "Riga"), HELP_DARK_KEY, HELP_TRY_ARROWS };
			row[n++] = (helpRow_t) { LANG7("Kanal d\374\230mesi", "Channel knob", "Mando canal", "\320\363\367\352\340 \352\340\355\340\353\340", "Kanalknopf", "Bouton canal", "Bot\343o canal", "Pokr. kana\210u", "Manop. canali"), LANG7("De\230er se\347", "Set a value", "Valor", "\307\355\340\367\345\355\350\345", "Wert", "Valeur", "Valor", "Warto\215\202", "Valore"), HELP_DARK_KEY, HELP_TRY_KNOB };
			break;

		case HELP_PAGE_MODES: // the classic screen's: the other one draws them as labels
			row[n++] = (helpRow_t) { "FM DMR P25 YSF", "NXDN M17 D-STAR", 0 };
			row[n++] = (helpRow_t) { "SK2 + *", LANG7("sonraki mod", "next mode", "otro modo", "\361\353\345\344. \360\345\346\350\354", "n\344chster Modus", "mode suivant", "pr\363ximo modo", "nast. tryb", "prossimo modo"), 0 };
			row[n++] = (helpRow_t) { currentLanguage->channel_details, LANG7("Mod sat\223r\223", "Mode row", "L\355nea Modo", "\321\362\360\356\352\340 \360\345\346\350\354\340", "Zeile Modus", "Ligne Mode", "Linha Modo", "Wiersz trybu", "Riga Modo"), 0 };
			break;

		case HELP_PAGE_SHORTCUTS:
			for (int s = 0; (s < KEYS_NUM_SLOTS) && (n < HELP_ROWS); s++)
			{
				if (digModesKeyAction(s) != KEYS_ACT_STANDARD)
				{
					row[n++] = (helpRow_t) { keyShortcutsSlotLabel(s), keyShortcutsActionLabel(digModesKeyAction(s)), UM_AMBER, (uint8_t) (HELP_TRY_SLOT + s) };
				}
			}
			if (n < HELP_ROWS)
			{
				row[n++] = (helpRow_t) { "SK1+1", LANG7("Oto APRS", "Auto APRS", "APRS auto", "\300\342\362\356 APRS", "Auto-APRS", "APRS auto", "APRS auto", "Auto APRS", "APRS auto"), HELP_DARK_KEY, HELP_TRY_SK1_1 };
			}
			if (n < HELP_ROWS)
			{
				row[n++] = (helpRow_t) { "SK1+2", LANG7("Konum g\366nder", "Send position", "Enviar pos.", "\317\356\361\353. \352\356\356\360\344.", "Pos. senden", "Envoyer pos.", "Enviar pos.", "Wy\215lij poz.", "Invia pos."), HELP_DARK_KEY, HELP_TRY_SK1_2 };
			}
			if (n < HELP_ROWS)
			{
				row[n++] = (helpRow_t) { "SK2+*", LANG7("Sonraki mod", "Next mode", "Otro modo", "\321\353\345\344. \360\345\346\350\354", "N\344chst. Modus", "Mode suivant", "Pr\363ximo modo", "Nast. tryb", "Prossimo modo"), HELP_DARK_KEY, HELP_TRY_SK2_STAR };
			}
			break;

		default:
			helpPath(path[0], sizeof(path[0]), currentLanguage->grpGps, currentLanguage->gps);
			helpPath(path[1], sizeof(path[1]), currentLanguage->grpAprs, currentLanguage->aprsAuto);
			row[n++] = (helpRow_t) { LANG7("GPS a\347/kapa", "GPS on/off", "GPS s\355/no", "GPS \342\352\353/\342\373\352\353", "GPS ein/aus", "GPS on/off", "GPS lig/desl", "GPS w\210/wy\210", "GPS on/off"), path[0], UM_GREEN };
			row[n++] = (helpRow_t) { LANG7("Konumunu yay\223nla", "Share your position", "Enviar tu posici\363n", "\317\345\360\345\344\340\362\374 \352\356\356\360\344\350\355\340\362\373", "Position senden", "Envoyer sa position", "Enviar sua posi\347\343o", "Nadawaj pozycj\206", "Invia la posizione"), path[1], UM_CYAN };
			row[n++] = (helpRow_t) { LANG7("Hepsi burada", "All of it is here", "Todo est\341 aqu\355", "\302\361\270 \375\362\356 \347\344\345\361\374", "Alles steht hier", "Tout est ici", "Tudo est\341 aqui", "Wszystko jest tu", "Tutto qui"), currentLanguage->help, UM_AMBER };
			break;
	}
	return n;
}

static void helpKey(int x, int y, int w, const char *key, uint32_t colour)
{
	umRound(x, y, w, 13, colour);
	umCentre((x + (w / 2)), (y + 3), key, FONT_SIZE_1_BOLD, ((colour == HELP_DARK_KEY) ? UM_TEXT : UM_INK));
}

// A row whose key was tried is green
static bool helpLit(const helpRow_t *row)
{
	return ((row->what != HELP_TRY_NONE) && ((helpTried & (1u << row->what)) != 0u));
}

static void helpModesPage(void)
{
	static const char * const NAME[7] = { "FM", "DMR", "P25", "YSF", "NXDN", "M17", "D-STAR" };
	static const uint32_t COLOUR[7] = { UM_GREEN, 0x4AB0FFU, UM_AMBER, UM_PINK, UM_LILAC, UM_CYAN, 0xFF9F40U };
	const int y = (60 - (HELP_SMALL * 4));

	for (int i = 0; i < 7; i++)
	{
		int x = (5 + ((i % 4) * 38));
		int w = ((i == 6) ? 44 : 36);
		int top = (20 + ((i / 4) * 19) - (HELP_SMALL * 3));

		umBox(x, top, w, 15, COLOUR[i], ((i == helpMode) ? COLOUR[i] : umMix(COLOUR[i], UM_BG, 3)));
		umCentre((x + (w / 2)), (top + 4), NAME[i], FONT_SIZE_1_BOLD, ((i == helpMode) ? UM_INK : COLOUR[i]));
	}
	umFill(6, y, 148, 1, UM_LINE);
	umText(6, (y + 6), LANG7("Deneyin, mod de\230i\226ir:", "Try it, mode changes:", "Pruebe, cambia modo:", "\317\356\357\360\356\341\363\351\362\345 \361\354\345\355\350\362\374:", "Modus hier testen:", "Essayez ici :", "Teste, muda o modo:", "Wypr\363buj tutaj:", "Provi, cambia modo:"), FONT_SIZE_1, ((helpMode < 0) ? UM_AMBER : UM_GREEN));
	helpKey(6, (y + 17), 32, "SK2", ((helpMode < 0) ? HELP_DARK_KEY : UM_GREEN));
	umText(42, (y + 20), "+", FONT_SIZE_1, UM_GREY);
	helpKey(52, (y + 17), 18, "*", ((helpMode < 0) ? HELP_DARK_KEY : UM_GREEN));
	umText(76, (y + 20), LANG7("sonraki mod", "next mode", "otro modo", "\361\353\345\344. \360\345\346\350\354", "n\344chster Modus", "mode suivant", "pr\363ximo modo", "nast. tryb", "prossimo modo"), FONT_SIZE_1, UM_TEXT);
	umText(6, (y + 37), LANG7("ya da", "or in", "o en", "\350\353\350 \342", "oder in", "ou dans", "ou em", "lub w", "o in"), FONT_SIZE_1, UM_GREY);
	umText(54, (y + 37), currentLanguage->channel_details, FONT_SIZE_1, UM_SOFT);
}

static void helpDrawPage(void)
{
	int page = HELP_PAGES[helpOpen][helpAt];
	int count = HELP_PAGE_COUNT[helpOpen];
	bool last = (helpAt == (count - 1));
	helpRow_t row[HELP_ROWS];
	int rows = helpRows(page, row);
	char at[8];

	snprintf(at, sizeof(at), "%d/%d", (helpAt + 1), count);

	if (uiUtilityNewScreen() == false)
	{
		displayClearBuf();
		menuDisplayTitle(helpTitle(page));
		for (int i = 0; i < rows; i++)
		{
			displayPrintAt(4, (20 + (i * 20)), row[i].key, FONT_SIZE_1_BOLD);
			displayPrintAt(10, (29 + (i * 20)), row[i].text, FONT_SIZE_1);
		}
		displayRender();
	}
	else
	{
		umHead(helpTitle(page), ((count > 1) ? at : NULL));
		switch (page)
		{
			case HELP_PAGE_KEYS:
				umCentre(80, (18 - (HELP_SMALL * 3)), "TA8BMO All Mode", FONT_SIZE_3, UM_WHITE);
				umCentre(80, (36 - (HELP_SMALL * 5)), (((helpTried & HELP_TRY_KEYS) == HELP_TRY_KEYS) ? LANG7("Hepsi tamam!", "All done!", "Todo listo!", "\302\361\270 \343\356\362\356\342\356!", "Alles probiert!", "Tout est bon !", "Tudo pronto!", "Wszystko gotowe!", "Tutto fatto!") :
						LANG7("Tu\226lara bas\223p deneyin", "Press the keys to try", "Pruebe las teclas", "\315\340\346\354\350\362\345 \342\361\345 \352\355\356\357\352\350", "Tasten ausprobieren", "Essayez les touches", "Experimente as teclas", "Wypr\363buj klawisze", "Provi i tasti")), FONT_SIZE_1, (((helpTried & HELP_TRY_KEYS) == HELP_TRY_KEYS) ? UM_GREEN : UM_AMBER));
				for (int i = 0; i < rows; i++)
				{
					int y = ((HELP_SMALL ? 43 : 49) + (i * (HELP_SMALL ? 15 : 16)));

					helpKey(3, y, 82, row[i].key, ((helpLit(&row[i]) && (row[i].colour == HELP_DARK_KEY)) ? UM_GREEN : row[i].colour)); // Red stays red
					umText(90, (y + 3), row[i].text, FONT_SIZE_1, (helpLit(&row[i]) ? UM_GREEN : UM_TEXT));
				}
				break;

			case HELP_PAGE_MODES:
				helpModesPage();
				break;

			case HELP_PAGE_SHORTCUTS:
				for (int i = 0; i < rows; i++)
				{
					int y = ((HELP_SMALL ? 16 : 18) + (i * (HELP_SMALL ? 15 : 16)));

					helpKey(4, y, 70, row[i].key, (helpLit(&row[i]) ? UM_GREEN : row[i].colour));
					umText(78, (y + 3), row[i].text, FONT_SIZE_1, (helpLit(&row[i]) ? UM_GREEN : UM_TEXT));
				}
				umText(5, (HELP_SMALL ? 94 : 102), LANG7("Sar\223lar de\230i\226tirilebilir", "Yellow: you can change", "Amarillo: modificable", "\306\270\353\362\373\345 \354\356\346\355\356 \354\345\355\377\362\374", "Gelb: \344nderbar", "Jaune : modifiable", "Amarelo: pode mudar", "\221\363\210te mo\222na zmieni\202", "Giallo: modificabili"), FONT_SIZE_1, UM_AMBER);
				break;

			default:
				for (int i = 0; i < rows; i++)
				{
					static const uint8_t ICON[3] = { UM_ICON_SAT, UM_ICON_PIN, UM_ICON_BOOK };
					int h = (HELP_SMALL ? 28 : 29);
					int y = ((HELP_SMALL ? 15 : 17) + (i * (h + (HELP_SMALL ? 2 : 3))));

					umBox(3, y, 154, h, umMix(row[i].colour, UM_BG, 8), umMix(row[i].colour, UM_BG, 2));
					umIcon(ICON[i], 8, (y + 7), 1, row[i].colour);
					umText(29, (y + 5), row[i].key, FONT_SIZE_1_BOLD, UM_WHITE);
					umText(29, (y + 16), row[i].text, FONT_SIZE_1, UM_SOFT);
				}
				break;
		}
		const char *toTry = LANG7("Dene", "Try", "Probar", "\317\360\356\341\340", "Testen", "Essai", "Testar", "Pr\363ba", "Prova");
		bool keys = (page == HELP_PAGE_KEYS);

		umFoot(((keys && ((helpTried & (1u << HELP_TRY_GREEN)) == 0u)) ? toTry : (last ? (helpIntro ? LANG7("Ba\226la", "Start", "Empezar", "\315\340\367\340\362\374", "Los", "Commencer", "Come\347ar", "Start", "Inizia") : LANG7("Tamam", "OK", "OK", "OK", "OK", "OK", "OK", "OK", "OK")) :
				LANG7("\224leri", "Next", "Siguiente", "\304\340\353\345\345", "Weiter", "Suivant", "Pr\363ximo", "Dalej", "Avanti"))),
				((keys && ((helpTried & (1u << HELP_TRY_RED)) == 0u)) ? toTry : ((helpIntro && (helpAt == 0)) ? LANG7("Atla", "Skip", "Saltar", "\317\360\356\357\363\361\362\350\362\374", "Auslassen", "Passer", "Pular", "Pomi\213", "Salta") :
				LANG7("Geri", "Back", "Atr\341s", "\315\340\347\340\344", "Zur\374ck", "Retour", "Voltar", "Wstecz", "Indietro"))));
		umEnd();
	}

	voicePromptsInit();
	voicePromptsAppendString(helpTitle(page));
	for (int i = 0; i < rows; i++)
	{
		voicePromptsAppendPrompt(PROMPT_SILENCE);
		voicePromptsAppendString(row[i].key);
		voicePromptsAppendPrompt(PROMPT_SILENCE);
		voicePromptsAppendString(row[i].text);
	}
	promptsPlayNotAfterTx();
}

static const char *helpItem(int item)
{
	switch (item)
	{
		case HELP_ITEM_INTRO:     return LANG7("Tan\223t\223m", "Introduction", "Introducci\363n", "\307\355\340\352\356\354\361\362\342\356", "Einf\374hrung", "Pr\351sentation", "Introdu\347\343o", "Wprowadzenie", "Introduzione");
		case HELP_ITEM_SHORTCUTS: return LANG7("K\223sayollar", "Shortcuts", "Atajos", "\301\373\361\362\360. \352\353\340\342\350\370\350", "Tastenk\374rzel", "Raccourcis", "Atalhos", "Skr\363ty", "Scorciatoie");
		case HELP_ITEM_MODES:     return LANG7("Modlar ve APRS", "Modes and APRS", "Modos y APRS", "\320\345\346\350\354\373 \350 APRS", "Modi und APRS", "Modes et APRS", "Modos e APRS", "Tryby i APRS", "Modi e APRS");
		default:                  return currentLanguage->userManual;
	}
}

static void helpDrawList(bool isFirstRun)
{
	int sel = menuDataGlobal.currentItemIndex;

	if (uiUtilityNewScreen() == false)
	{
		displayClearBuf();
		menuDisplayTitle(currentLanguage->help);
		for (int i = MENU_START_ITERATION_VALUE; i <= MENU_END_ITERATION_VALUE; i++)
		{
			int item = menuGetMenuOffset(HELP_NUM_ITEMS, i);

			if (item == MENU_OFFSET_BEFORE_FIRST_ENTRY)
			{
				continue;
			}
			else if (item == MENU_OFFSET_AFTER_LAST_ENTRY)
			{
				break;
			}
			menuDisplayEntry(i, item, helpItem(item), 0, THEME_ITEM_FG_MENU_ITEM, THEME_ITEM_COLOUR_NONE, THEME_ITEM_BG);
		}
		displayRender();
	}
	else
	{
		static const uint8_t ICON[HELP_NUM_ITEMS] = { UM_ICON_RADIO, UM_ICON_GEAR, UM_ICON_WAVE, UM_ICON_BOOK };
		static const uint32_t COLOUR[HELP_NUM_ITEMS] = { UM_GREEN, UM_AMBER, UM_LILAC, UM_CYAN };
		const int step = (HELP_SMALL ? 22 : 24);

		umHead(currentLanguage->help, NULL);
		for (int i = 0; i < HELP_NUM_ITEMS; i++)
		{
			int y = ((HELP_SMALL ? 16 : 17) + (i * step));

			if (i == sel)
			{
				umBox(3, y, 154, (step - 1), COLOUR[i], umMix(COLOUR[i], UM_BG, 3));
			}
			umIcon(ICON[i], 8, (y + 4), 1, ((i == sel) ? COLOUR[i] : umMix(COLOUR[i], UM_BG, 9)));
			umTextFit(30, (y + 3), 124, helpItem(i), ((i == sel) ? UM_WHITE : UM_SOFT));
		}
		umFoot(LANG7("A\347", "Open", "Abrir", "\316\362\352\360\373\362\374", "\326ffnen", "Ouvrir", "Abrir", "Otw\363rz", "Apri"), LANG7("Geri", "Back", "Atr\341s", "\315\340\347\340\344", "Zur\374ck", "Retour", "Voltar", "Wstecz", "Indietro"));
		umEnd();
	}

	voicePromptsInit();
	if (isFirstRun)
	{
		voicePromptsAppendString(currentLanguage->help);
		voicePromptsAppendPrompt(PROMPT_SILENCE);
	}
	voicePromptsAppendString(helpItem(sel));
	promptsPlayNotAfterTx();
}

static void helpDraw(bool isFirstRun)
{
	if (helpOpen >= 0)
	{
		helpDrawPage();
	}
	else
	{
		helpDrawList(isFirstRun);
	}
}

// One of the keys on the page is tried: true the first time
static bool helpTry(uint32_t what)
{
	uint32_t was = helpTried;

	helpTried |= (1u << what);
	return (helpTried != was);
}

// A key or button to try on this page, that does nothing else here. True: the page changed
static bool helpTryEvent(uiEvent_t *ev, bool down, bool up)
{
	int page = HELP_PAGES[helpOpen][helpAt];

	if (page == HELP_PAGE_KEYS)
	{
		if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN))
		{
			return helpTry(HELP_TRY_GREEN);
		}
		if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
		{
			return helpTry(HELP_TRY_RED);
		}
		if (down || up)
		{
			return helpTry((KEYCHECK_PRESS(ev->keys, KEY_DOWN) || KEYCHECK_PRESS(ev->keys, KEY_UP)) ? HELP_TRY_ARROWS : HELP_TRY_KNOB);
		}
		return false;
	}
	if (KEYCHECK_SHORTUP(ev->keys, KEY_STAR) && BUTTONCHECK_DOWN(ev, BUTTON_SK2))
	{
		if (page == HELP_PAGE_MODES)
		{
			helpMode = ((helpMode + 1) % 7);
			return true;
		}
		return ((page == HELP_PAGE_SHORTCUTS) && helpTry(HELP_TRY_SK2_STAR));
	}
	if (page != HELP_PAGE_SHORTCUTS)
	{
		return false;
	}
	if (BUTTONCHECK_DOWN(ev, BUTTON_SK1) && (KEYCHECK_SHORTUP(ev->keys, KEY_1) || KEYCHECK_SHORTUP(ev->keys, KEY_2)))
	{
		return helpTry(KEYCHECK_SHORTUP(ev->keys, KEY_1) ? HELP_TRY_SK1_1 : HELP_TRY_SK1_2);
	}
	if ((ev->events & BUTTON_EVENT) == 0) // SK1 or SK2 let go after a combination has no SHORT_UP (buttons.c)
	{
		return false;
	}
	if (BUTTONCHECK_SHORTUP(ev, BUTTON_SK1))
	{
		return helpTry(HELP_TRY_SLOT + KEYS_SLOT_SK1_SHORT);
	}
	if (BUTTONCHECK_LONGDOWN(ev, BUTTON_SK1))
	{
		return helpTry(HELP_TRY_SLOT + KEYS_SLOT_SK1_LONG);
	}
	return (BUTTONCHECK_SHORTUP(ev, BUTTON_SK2) && helpTry(HELP_TRY_SLOT + KEYS_SLOT_SK2_SHORT));
}

static void helpTurn(int by)
{
	helpAt += by;
	helpTried = 0;
	helpMode = -1;
}

// The end of the pages, or Red on the first: back to the list, or out of the introduction
static bool helpClose(void)
{
	helpOpen = -1;
	helpAt = 0;
	if (helpIntro)
	{
		helpDone = true;
		menuSystemPopAllAndDisplayRootMenu(); // helpLeft() writes it down
		return true;
	}
	return false;
}

menuStatus_t menuHelp(uiEvent_t *ev, bool isFirstRun)
{
	bool down, up;

	if (isFirstRun)
	{
		menuSystemRegisterExitCallback(helpLeft, NULL);
		menuDataGlobal.numItems = HELP_NUM_ITEMS;
		if ((menuDataGlobal.currentItemIndex < 0) || (menuDataGlobal.currentItemIndex >= HELP_NUM_ITEMS))
		{
			menuDataGlobal.currentItemIndex = 0;
		}
		helpOpen = (helpIntro ? HELP_ITEM_INTRO : -1);
		helpAt = 0;
		helpTurn(0);
		helpDraw(true);
		return (MENU_STATUS_LIST_TYPE | MENU_STATUS_SUCCESS);
	}

	if (ev->hasEvent == false)
	{
		return MENU_STATUS_SUCCESS;
	}
	if ((ev->events & BUTTON_EVENT) && repeatVoicePromptOnSK1(ev))
	{
		return MENU_STATUS_SUCCESS;
	}
	if ((ev->events & FUNCTION_EVENT) && (ev->function == FUNC_REDRAW))
	{
		helpDraw(false);
		return MENU_STATUS_SUCCESS;
	}
	// The channel knob comes as Left/Right, or as itself on the DM-1701
	down = (KEYCHECK_PRESS(ev->keys, KEY_DOWN) || KEYCHECK_PRESS(ev->keys, KEY_RIGHT) || KEYCHECK_PRESS(ev->keys, KEY_ROTARY_INCREMENT));
	up = (KEYCHECK_PRESS(ev->keys, KEY_UP) || KEYCHECK_PRESS(ev->keys, KEY_LEFT) || KEYCHECK_PRESS(ev->keys, KEY_ROTARY_DECREMENT));

	if ((helpOpen >= 0) && helpTryEvent(ev, down, up))
	{
		helpDraw(false);
		return MENU_STATUS_SUCCESS;
	}
	if ((ev->events & KEY_EVENT) == 0)
	{
		return MENU_STATUS_SUCCESS;
	}

	if (helpOpen >= 0)
	{
		bool last = (helpAt == (HELP_PAGE_COUNT[helpOpen] - 1));

		if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN) && last)
		{
			if (helpClose())
			{
				return MENU_STATUS_SUCCESS;
			}
		}
		else if ((KEYCHECK_SHORTUP(ev->keys, KEY_GREEN) || down) && (last == false))
		{
			helpTurn(1);
		}
		else if ((KEYCHECK_SHORTUP(ev->keys, KEY_RED) || up) && (helpAt > 0))
		{
			helpTurn(-1);
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
		{
			if (helpClose())
			{
				return MENU_STATUS_SUCCESS;
			}
		}
		else
		{
			return MENU_STATUS_SUCCESS;
		}
		helpDraw(false);
		return MENU_STATUS_SUCCESS;
	}

	if (down)
	{
		menuSystemMenuIncrement(&menuDataGlobal.currentItemIndex, HELP_NUM_ITEMS);
	}
	else if (up)
	{
		menuSystemMenuDecrement(&menuDataGlobal.currentItemIndex, HELP_NUM_ITEMS);
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN))
	{
		if (menuDataGlobal.currentItemIndex == HELP_ITEM_MANUAL)
		{
			menuSystemPushNewMenu(UI_USER_MANUAL);
			return MENU_STATUS_SUCCESS;
		}
		helpOpen = menuDataGlobal.currentItemIndex;
		helpAt = 0;
		helpTurn(0);
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
	{
		menuSystemPopPreviousMenu();
		return MENU_STATUS_SUCCESS;
	}
	else
	{
		return MENU_STATUS_SUCCESS;
	}
	helpDraw(false);
	return (MENU_STATUS_LIST_TYPE | MENU_STATUS_SUCCESS);
}

// ---------------------------------------------------------------------------
// The quick panel: six things behind the keys 1 to 6
// ---------------------------------------------------------------------------
enum { PANEL_GPS = 0, PANEL_APRS, PANEL_POWER, PANEL_SCAN, PANEL_AB, PANEL_LOCK, PANEL_TILES };

static uint32_t panelDrawn;

static const char *panelName(int tile)
{
	switch (tile)
	{
		case PANEL_GPS:   return "GPS";
		case PANEL_APRS:  return "APRS";
		case PANEL_POWER: return LANG7("G\374\347", "Power", "Potencia", "\314\356\371\355\356\361\362\374", "Leistung", "Puiss.", "Pot\352ncia", "Moc", "Potenza");
		case PANEL_SCAN:  return LANG7("Tarama", "Scan", "Escaneo", "\321\352\340\355", "Suchlauf", "Balayage", "Varred.", "Skan", "Scans.");
		case PANEL_AB:    return "A/B";
		default:          return LANG7("Kilit", "Lock", "Bloqueo", "\301\353\356\352.", "Sperre", "Verrou", "Bloqueio", "Blokada", "Blocco");
	}
}

// What a tile shows; its colour, 0 when it is off
static uint32_t panelValue(int tile, char *buf, size_t len)
{
	const char *text = currentLanguage->off;
	uint32_t colour = 0;

	switch (tile)
	{
		case PANEL_GPS:
			if (nonVolatileSettings.gps == GPS_NOT_DETECTED)
			{
				text = currentLanguage->none;
			}
			else if (nonVolatileSettings.gps > GPS_MODE_OFF)
			{
				text = currentLanguage->on;
				colour = ((uiUtilityGpsState() == 3) ? UM_GREEN : UM_AMBER);
			}
			break;

		case PANEL_APRS:
			if (aprsAutoState() != APRS_AUTO_IS_OFF)
			{
				unsigned left = ((aprsAutoSecondsLeft() + 59u) / 60u);

				colour = UM_CYAN;
				if (aprsAutoWaitsForPosition())
				{
					text = LANG7("Konum?", "Pos.?", "Pos.?", "\312\356\356\360\344.?", "Pos.?", "Pos. ?", "Pos.?", "Poz.?", "Pos.?");
					colour = UM_AMBER;
				}
				else if (left == 0u)
				{
					text = currentLanguage->on;
				}
				else
				{
					snprintf(buf, len, "%u %s", ((left >= 60u) ? (left / 60u) : left), ((left >= 60u) ? LANG7("sa", "h", "h", "\367", "h", "h", "h", "h", "h") : LANG7("dk", "min", "min", "\354\350\355", "min", "min", "min", "min", "min")));
					return colour;
				}
			}
			break;

		case PANEL_POWER:
			snprintf(buf, len, "%s%s", getPowerLevel(trxGetPowerLevel()), getPowerLevelUnit(trxGetPowerLevel()));
			return 0xFF9F40U;

		case PANEL_SCAN:
			text = LANG7("Ba\226lat", "Start", "Iniciar", "\321\362\340\360\362", "Start", "D\351part", "Iniciar", "Start", "Avvia");
			break;

		case PANEL_AB:
			if (uiAbEnabled())
			{
				text = currentLanguage->on;
				colour = UM_GREEN;
			}
			break;

		default:
			break;
	}
	snprintf(buf, len, "%.8s", text);
	return colour;
}

static void panelDraw(void)
{
	const bool modern = uiUtilityNewScreen();
	const char *title = LANG7("H\223zl\223 panel", "Quick panel", "Panel r\341pido", "\301\373\361\362\360. \357\340\355\345\353\374", "Schnellpanel", "Panneau rapide", "Painel r\341pido", "Szybki panel", "Pannello rapido");
	char value[SCREEN_LINE_BUFFER_SIZE];

	if (modern)
	{
		umHead(title, NULL);
	}
	else
	{
		displayClearBuf();
		menuDisplayTitle(title);
	}

	for (int t = 0; t < PANEL_TILES; t++)
	{
		static const uint8_t ICON[PANEL_TILES] = { UM_ICON_SAT, UM_ICON_PIN, UM_ICON_WAVE, UM_ICON_RSSI, UM_ICON_AB, UM_ICON_GEAR };
		uint32_t colour = panelValue(t, value, sizeof(value));

		if (modern)
		{
			const int h = (HELP_SMALL ? 44 : 46);
			int x = (3 + ((t % 3) * 52));
			int y = ((HELP_SMALL ? 15 : 17) + ((t / 3) * (h + (HELP_SMALL ? 2 : 3))));
			uint32_t frame = ((colour != 0u) ? colour : 0x3A455AU);
			uint32_t dim = ((colour != 0u) ? colour : UM_GREY);
			char number[2] = { (char) ('1' + t), 0 };

			umBox(x, y, 50, h, frame, umMix(frame, UM_BG, 3));
			umText((x + 4), (y + 4), number, FONT_SIZE_1_BOLD, dim);
			umIcon(ICON[t], (x + 30), (y + 3), 1, dim);
			umCentre((x + 25), (y + 21), panelName(t), FONT_SIZE_1_BOLD, UM_WHITE);
			umCentre((x + 25), (y + 33), value, FONT_SIZE_1, dim);
		}
		else
		{
			char line[SCREEN_LINE_BUFFER_SIZE * 2];

			snprintf(line, sizeof(line), "%d %s: %s", (t + 1), panelName(t), value);
			line[20] = 0;
			displayPrintAt(0, (18 + (t * 16)), line, FONT_SIZE_3);
		}
	}

	if (modern)
	{
		umFoot(LANG7("1-6 de\230i\226tir", "1-6 change", "1-6 cambiar", "1-6 \354\345\355\377\362\374", "1-6 \344ndern", "1-6 changer", "1-6 mudar", "1-6 zmie\213", "1-6 cambia"),
				LANG7("Kapat", "Close", "Cerrar", "\307\340\352\360\373\362\374", "Schlie\337en", "Fermer", "Fechar", "Zamknij", "Chiudi"));
		umEnd();
	}
	else
	{
		displayRender();
	}
	panelDrawn = ticksGetMillis();
}

// The next power level, the lowest after the highest. The full power above them ("+W-") is left to the keys that have it.
static void panelPower(void)
{
	if (currentChannelData->libreDMR_Power != 0)
	{
		if (currentChannelData->libreDMR_Power < (MAX_POWER_SETTING_NUM - 1 + CODEPLUG_MIN_PER_CHANNEL_POWER))
		{
			currentChannelData->libreDMR_Power++;
		}
		else
		{
			currentChannelData->libreDMR_Power = CODEPLUG_MIN_PER_CHANNEL_POWER;
		}
		trxSetPowerFromLevel(currentChannelData->libreDMR_Power - 1);
	}
	else
	{
		settingsSet(nonVolatileSettings.txPowerLevel, ((nonVolatileSettings.txPowerLevel < (MAX_POWER_SETTING_NUM - 1)) ? (nonVolatileSettings.txPowerLevel + 1) : 0));
		trxSetPowerFromLevel(nonVolatileSettings.txPowerLevel);
	}
}

static void panelGps(void)
{
#if defined(HAS_GPS)
	if (nonVolatileSettings.gps == GPS_MODE_OFF)
	{
		gpsOn();
		settingsSet(nonVolatileSettings.gps, GPS_MODE_ON);
		return;
	}
	if (nonVolatileSettings.gps > GPS_MODE_OFF)
	{
#if defined(LOG_GPS_DATA)
		if (nonVolatileSettings.gps == GPS_MODE_ON_LOG)
		{
			gpsLoggingStop();
		}
#endif
		settingsSet(nonVolatileSettings.gps, GPS_MODE_OFF);
		gpsOff();
		return;
	}
#endif
	soundSetMelody(MELODY_ERROR_BEEP); // no GPS in this radio
}

// False: the panel has been left
static bool panelRun(int tile)
{
	int root = menuSystemGetRootMenuNumber();

	switch (tile)
	{
		case PANEL_GPS:
			panelGps();
			return true;

		case PANEL_APRS:
		{
			aprsAutoSettings_t s = *aprsAutoGet();

			s.on = ((s.on != 0u) ? 0u : 1u);
			(void) aprsAutoSet(&s);
			(void) aprsAutoSave();
			return true;
		}

		case PANEL_POWER:
			panelPower();
			return true;

		case PANEL_SCAN:
		{
			uiEvent_t start = { .buttons = BUTTON_NONE, .keys = NO_KEYCODE, .rotary = 0, .function = FUNC_START_SCANNING, .events = FUNCTION_EVENT,
					.hasEvent = true, .time = ticksGetMillis() };

			menuSystemPopAllAndDisplayRootMenu();
			if ((root == UI_VFO_MODE) || (root == UI_CHANNEL_MODE))
			{
				menuSystemCallCurrentMenuTick(&start);
			}
			return false;
		}

		case PANEL_AB:
		{
			uiAbSettings_t set;

			uiAbGetSettings(&set);
			set.enabled = ((set.enabled != 0) ? 0 : 1);
			uiAbSetSettings(&set);
			uiAbSave();
			return true;
		}

		default:
			(void) keyShortcutsRun(KEYS_ACT_KEY_LOCK, (root == UI_CHANNEL_MODE));
			return false;
	}
}

menuStatus_t menuQuickPanel(uiEvent_t *ev, bool isFirstRun)
{
	int key;

	if (isFirstRun)
	{
		uiAbGoSelected(); // the power is the selected side's
		menuDataGlobal.numItems = 0;
		panelDraw();
		return MENU_STATUS_SUCCESS;
	}

	if (ev->hasEvent == false)
	{
		if ((ticksGetMillis() - panelDrawn) >= 1000u)
		{
			panelDraw(); // the GPS and the time to the next position go on
		}
		return MENU_STATUS_SUCCESS;
	}
	if ((ev->events & FUNCTION_EVENT) && (ev->function == FUNC_REDRAW))
	{
		panelDraw();
		return MENU_STATUS_SUCCESS;
	}
	if ((ev->events & KEY_EVENT) == 0)
	{
		return MENU_STATUS_SUCCESS;
	}

	if (KEYCHECK_SHORTUP(ev->keys, KEY_RED) || KEYCHECK_SHORTUP(ev->keys, KEY_GREEN))
	{
		menuSystemPopPreviousMenu();
		return MENU_STATUS_SUCCESS;
	}
	key = (KEYCHECK_SHORTUP_NUMBER(ev->keys) ? (ev->keys.key - '1') : -1);
	if ((key >= 0) && (key < PANEL_TILES) && panelRun(key))
	{
		char value[SCREEN_LINE_BUFFER_SIZE];

		panelDraw();
		(void) panelValue(key, value, sizeof(value));
		voicePromptsInit();
		voicePromptsAppendString(panelName(key));
		voicePromptsAppendPrompt(PROMPT_SILENCE);
		voicePromptsAppendString(value);
		promptsPlayNotAfterTx();
	}
	return MENU_STATUS_SUCCESS;
}
