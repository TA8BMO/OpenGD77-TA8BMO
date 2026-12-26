/*
 * Copyright (C) 2026 TA8BMO
 *
 * Automatic APRS (TA8BMO, v2.1): its settings, main menu > APRS > Automatic APRS. The sending is in functions/aprsAuto.c.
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
#include <stdio.h>
#include "user_interface/uiAprsAuto.h"
#include "user_interface/uiDaily.h"
#include "user_interface/uiGlobals.h"
#include "user_interface/uiUtilities.h"
#include "user_interface/uiLocalisation.h"
#include "functions/aprsAuto.h"
#include "functions/aprsCall.h"
#include "functions/codeplug.h"
#include "functions/settings.h"
#include "functions/sound.h"
#include "functions/ticks.h"
#include "functions/trx.h"
#include "functions/voicePrompts.h"

#define AUTO_LINE_CHARS   19       // a menu row in the classic style: what is past it is cut off
#define AUTO_FREQ_DIGITS  7u       // 144.8000
#define AUTO_FREQ_STEP    1250u    // the knob: 12.5 kHz

enum
{
	AUTO_ITEM_ON = 0,
	AUTO_ITEM_FREQ,
	AUTO_ITEM_INTERVAL,
	AUTO_ITEM_FREQ_BUSY,
	AUTO_ITEM_CHAN_BUSY,
	AUTO_ITEM_MAX_WAIT,
	AUTO_ITEM_POSITION,
	AUTO_ITEM_PROFILE,
	AUTO_ITEM_POWER,
	AUTO_ITEM_NEXT,        // these two only tell
	AUTO_ITEM_LAST,
	AUTO_NUM_ITEMS
};

static aprsAutoSettings_t autoEdit;                  // changed here, kept by Green
static char autoTyped[AUTO_FREQ_DIGITS + 1u];        // the frequency's digits so far
static uint32_t autoDrawn;

static const char *autoLabel(int item)
{
	switch (item)
	{
		case AUTO_ITEM_ON:        return "APRS";
		case AUTO_ITEM_FREQ:      return LANG7("Frekans", "Freq.", "Frec.", "\327\340\361\362\356\362\340", "Frequenz", "Fr\351q.", "Freq.", "Cz\206st.", "Freq.");
		case AUTO_ITEM_INTERVAL:  return LANG7("Aral\223k", "Every", "Cada", "\317\345\360\350\356\344", "Alle", "Chaque", "Cada", "Co", "Ogni");
		case AUTO_ITEM_FREQ_BUSY: return LANG7("Frk dolu", "Frq busy", "Frec ocup.", "\327\340\361\362.\347\340\355.", "Frq belegt", "Fr\351q occ.", "Freq ocup.", "Cz.zaj\206ta", "Freq occ.");
		case AUTO_ITEM_CHAN_BUSY: return LANG7("Kanal dolu", "Ch. busy", "Canal ocup", "\312\340\355.\347\340\355\377\362", "Kan.belegt", "Canal occ.", "Canal ocup", "Kan.zaj\206ty", "Can. occ.");
		case AUTO_ITEM_MAX_WAIT:  return LANG7("En \347ok", "Max wait", "M\341x.", "\314\340\352\361.", "Max.", "Max.", "M\341x.", "Maks.", "Max");
		case AUTO_ITEM_POSITION:  return LANG7("Konum", "Position", "Posici\363n", "\314\345\361\362\356", "Position", "Position", "Posi\347\343o", "Pozycja", "Posiz.");
		case AUTO_ITEM_PROFILE:   return LANG7("Profil", "Profile", "Perfil", "\317\360\356\364\350\353\374", "Profil", "Profil", "Perfil", "Profil", "Profilo");
		case AUTO_ITEM_POWER:     return LANG7("G\374\347", "Power", "Potencia", "\314\356\371\355.", "Leistung", "Puiss.", "Pot\352ncia", "Moc", "Potenza");
		case AUTO_ITEM_NEXT:      return LANG7("S\223radaki", "Next", "Pr\363ximo", "\321\353\345\344.", "N\344chste", "Proch.", "Pr\363ximo", "Nast.", "Prossimo");
		default:                  return LANG7("Son", "Last", "\332ltimo", "\317\356\361\353.", "Letzte", "Dernier", "\332ltimo", "Ostatnia", "Ultimo");
	}
}

static const char *autoBusyText(uint8_t what)
{
	return ((what == APRS_AUTO_WAIT) ? LANG7("Bekle", "Wait", "Esperar", "\306\344\340\362\374", "Warten", "Attendre", "Esperar", "Czekaj", "Attendi") :
			((what == APRS_AUTO_SKIP) ? LANG7("Atla", "Skip", "Saltar", "\317\360\356\357\363\361\352", "Auslassen", "Passer", "Pular", "Pomi\213", "Salta") :
			LANG7("G\366nder", "Send", "Enviar", "\321\353\340\362\374", "Senden", "Envoyer", "Enviar", "Nadaj", "Invia")));
}

static void autoValue(int item, char *buf, size_t len)
{
	const char *text = "";

	switch (item)
	{
		case AUTO_ITEM_ON:
			text = ((autoEdit.on != 0u) ? currentLanguage->on : currentLanguage->off);
			break;

		case AUTO_ITEM_FREQ:
			if (autoTyped[0] != 0)
			{
				snprintf(buf, len, "%.3s%s%s_", autoTyped, ((strlen(autoTyped) > 3u) ? "." : ""), ((strlen(autoTyped) > 3u) ? &autoTyped[3] : ""));
			}
			else
			{
				snprintf(buf, len, "%u.%04u", (unsigned) (autoEdit.freq / 100000u), (unsigned) ((autoEdit.freq % 100000u) / 10u));
			}
			return;

		case AUTO_ITEM_INTERVAL:
		{
			unsigned m = aprsAutoIntervalMinutes(autoEdit.interval);

			snprintf(buf, len, "%u %s", ((m >= 60u) ? (m / 60u) : m), ((m >= 60u) ? LANG7("sa", "h", "h", "\367", "h", "h", "h", "h", "h") : LANG7("dk", "min", "min", "\354\350\355", "min", "min", "min", "min", "min")));
			return;
		}

		case AUTO_ITEM_FREQ_BUSY:
			text = autoBusyText(autoEdit.freqBusy);
			break;

		case AUTO_ITEM_CHAN_BUSY:
			text = autoBusyText(autoEdit.chanBusy);
			break;

		case AUTO_ITEM_MAX_WAIT:
		{
			unsigned s = aprsAutoWaitSeconds(autoEdit.maxWait);

			snprintf(buf, len, "%u %s", ((s >= 60u) ? (s / 60u) : s), ((s >= 60u) ? LANG7("dk", "min", "min", "\354\350\355", "min", "min", "min", "min", "min") : LANG7("sn", "s", "s", "\361", "s", "s", "s", "s", "s")));
			return;
		}

		case AUTO_ITEM_POSITION:
			text = ((autoEdit.position == APRS_AUTO_POS_GPS) ? "GPS" : ((autoEdit.position == APRS_AUTO_POS_FIXED) ?
					LANG7("Sabit", "Fixed", "Fija", "\324\350\352\361.", "Fest", "Fixe", "Fixa", "Sta\210a", "Fissa") :
					LANG7("GPS/sabit", "GPS/fixed", "GPS/fija", "GPS/\364\350\352\361.", "GPS/fest", "GPS/fixe", "GPS/fixa", "GPS/sta\210a", "GPS/fissa")));
			break;

		case AUTO_ITEM_PROFILE:
			if (autoEdit.profile != 0u)
			{
				codeplugAPRS_Config_t config;

				if (codeplugAPRSGetDataForIndex(autoEdit.profile, &config))
				{
					char name[sizeof(config.name) + 1u];

					codeplugUtilConvertBufToString(config.name, name, sizeof(config.name)); // it is filled up with 0xFF
					snprintf(buf, len, "%s", name);
					return;
				}
			}
			text = LANG7("Haz\223r", "Built-in", "Interno", "\302\361\362\360\356\345\355.", "Intern", "Interne", "Interno", "Wbudow.", "Interno");
			break;

		case AUTO_ITEM_POWER:
			if (autoEdit.power != 0u)
			{
				snprintf(buf, len, "%s%s", getPowerLevel(autoEdit.power - 1u), getPowerLevelUnit(autoEdit.power - 1u));
				return;
			}
			text = LANG7("Telsiz", "Radio", "Radio", "\320\340\366\350\377", "Ger\344t", "Radio", "R\341dio", "Radio", "Radio");
			break;

		case AUTO_ITEM_NEXT:
		{
			unsigned left = aprsAutoSecondsLeft();

			if (aprsAutoGet()->on == 0u)
			{
				text = "--";
			}
			else if (left >= 3600u)
			{
				snprintf(buf, len, "%u:%02u %s", (left / 3600u), ((left / 60u) % 60u), LANG7("sa", "h", "h", "\367", "h", "h", "h", "h", "h"));
				return;
			}
			else if (left != 0u)
			{
				snprintf(buf, len, "%u:%02u", (left / 60u), (left % 60u));
				return;
			}
			else if (aprsAutoWaitsForPosition())
			{
				text = LANG7("Konum yok", "No pos.", "Sin pos.", "\315\345\362 \352\356\356\360\344.", "Keine Pos.", "Pas de pos", "Sem pos.", "Brak poz.", "No pos.");
			}
			else
			{
				text = LANG7("Bekliyor", "Waiting", "Espera", "\316\346\350\344\340\355\350\345", "Wartet", "Attente", "Espera", "Czeka", "Attesa");
			}
			break;
		}

		default:
			switch (aprsAutoLast())
			{
				case APRS_AUTO_LAST_SENT:
					if (uiDataGlobal.dateTimeSecs >= 1577836800u) // the clock is set (2020 or later): at what time
					{
						uint32_t t = (uiDailyLocalSecs() - aprsAutoSentSecondsAgo());

						snprintf(buf, len, "%s %02u:%02u", LANG7("Gitti", "Sent", "OK", "\316\362\357\360.", "OK", "OK", "OK", "OK", "OK"), (unsigned) ((t / 3600u) % 24u), (unsigned) ((t / 60u) % 60u));
						return;
					}
					text = LANG7("G\366nderildi", "Sent", "Enviado", "\317\356\361\353\340\355\356", "Gesendet", "Envoy\351", "Enviado", "Wys\210ana", "Inviato");
					break;
				case APRS_AUTO_LAST_BUSY:    text = LANG7("Me\226gul", "Busy", "Ocupado", "\307\340\355\377\362\356", "Belegt", "Occup\351", "Ocupado", "Zaj\206te", "Occupato"); break;
				case APRS_AUTO_LAST_CABLE:   text = LANG7("Kablo", "Cable", "Cable", "\312\340\341\345\353\374", "Kabel", "C\342ble", "Cabo", "Kabel", "Cavo"); break;
				case APRS_AUTO_LAST_HOTSPOT: text = "Hotspot"; break;
				case APRS_AUTO_LAST_REFUSED: // no callsign, or a frequency it may not send on
					codeplugGetRadioName(buf);
					aprsCallCut(buf);
					text = (aprsCallIsOne(buf) ? LANG7("Olmad\223", "Refused", "No v\341lido", "\307\340\357\360\345\362", "Unzul\344ssig", "Refus\351", "Inv\341lido", "Odmowa", "Rifiutato") :
							LANG7("\307a\230r\223 ad\223?", "Callsign?", "Indicat.?", "\317\356\347\373\342\355\356\351?", "Rufz.?", "Indicatif?", "Indicat.?", "Znak?", "Nominat.?"));
					break;
				default:                     text = "--"; break;
			}
			break;
	}
	snprintf(buf, len, "%s", text);
}

static void autoDraw(bool isFirstRun, bool speak)
{
	char label[SCREEN_LINE_BUFFER_SIZE];
	char value[SCREEN_LINE_BUFFER_SIZE];
	char buf[SCREEN_LINE_BUFFER_SIZE * 2];

	menuPageSetChanged((autoTyped[0] != 0) || (memcmp(&autoEdit, aprsAutoGet(), sizeof(autoEdit)) != 0));
	displayClearBuf();
	menuDisplayTitle(currentLanguage->aprsAuto);

	for (int i = MENU_START_ITERATION_VALUE; i <= MENU_END_ITERATION_VALUE; i++)
	{
		int item = menuGetMenuOffset(AUTO_NUM_ITEMS, i);
		int room;

		if (item == MENU_OFFSET_BEFORE_FIRST_ENTRY)
		{
			continue;
		}
		else if (item == MENU_OFFSET_AFTER_LAST_ENTRY)
		{
			break;
		}

		autoValue(item, value, sizeof(value));
		snprintf(label, sizeof(label), "%s", autoLabel(item));
		// The classic rows cut off what does not fit: the label is shortened rather than the value
		room = (AUTO_LINE_CHARS - 1 - (int) strlen(value));
		if ((uiUtilityNewScreen() == false) && (room >= 3) && ((int) strlen(label) > room))
		{
			label[room - 1] = '.';
			label[room] = 0;
		}
		snprintf(buf, sizeof(buf), "%s:%s", label, value);

		if ((i == 0) && speak)
		{
			if (isFirstRun == false)
			{
				voicePromptsInit();
			}
			voicePromptsAppendString(autoLabel(item));
			voicePromptsAppendPrompt(PROMPT_SILENCE);
			voicePromptsAppendString(value);
			promptsPlayNotAfterTx();
		}

		menuDisplayEntry(i, item, buf, (strlen(label) + 1), THEME_ITEM_FG_MENU_ITEM, THEME_ITEM_FG_OPTIONS_VALUE, THEME_ITEM_BG);
	}

	displayRender();
	autoDrawn = ticksGetMillis();
}

static bool autoFreqOk(uint32_t freq)
{
	return ((trxGetBandFromFrequency(freq) != FREQUENCY_OUT_OF_BAND) && trxCheckFrequencyInAmateurBand(freq));
}

// The digits typed become the frequency, zeros for the ones left out. False: the radio may not send there
static bool autoTypedDone(void)
{
	uint32_t freq = 0;

	if (autoTyped[0] == 0)
	{
		return true;
	}
	for (uint8_t i = 0, end = 0; i < AUTO_FREQ_DIGITS; i++)
	{
		end |= (autoTyped[i] == 0);
		freq = (freq * 10u) + ((end != 0u) ? 0u : (uint32_t) (autoTyped[i] - '0'));
	}
	freq *= 10u;                                     // 100 Hz to 10 Hz units
	memset(autoTyped, 0, sizeof(autoTyped));
	if (autoFreqOk(freq) == false)
	{
		soundSetMelody(MELODY_ERROR_BEEP);
		return false;
	}
	autoEdit.freq = freq;
	return true;
}

static uint8_t autoStep(uint8_t v, int direction, uint8_t count)
{
	return (uint8_t) ((v + count + direction) % count);
}

static void autoChange(int item, int direction)
{
	switch (item)
	{
		case AUTO_ITEM_ON:
			autoEdit.on = ((direction > 0) ? 1u : 0u);
			break;
		case AUTO_ITEM_FREQ:
			if (autoTyped[0] != 0)
			{
				if (direction < 0)
				{
					autoTyped[strlen(autoTyped) - 1u] = 0;
				}
			}
			else
			{
				uint32_t freq = (((autoEdit.freq / AUTO_FREQ_STEP) * AUTO_FREQ_STEP) + ((direction > 0) ? AUTO_FREQ_STEP : 0u));

				if ((direction < 0) && (freq == autoEdit.freq))
				{
					freq -= AUTO_FREQ_STEP;
				}
				if (autoFreqOk(freq))
				{
					autoEdit.freq = freq;
				}
			}
			break;
		case AUTO_ITEM_INTERVAL:
			autoEdit.interval = autoStep(autoEdit.interval, direction, APRS_AUTO_INTERVALS);
			break;
		case AUTO_ITEM_FREQ_BUSY:
			autoEdit.freqBusy = autoStep(autoEdit.freqBusy, direction, (APRS_AUTO_SEND + 1u));
			break;
		case AUTO_ITEM_CHAN_BUSY:
			autoEdit.chanBusy = autoStep(autoEdit.chanBusy, direction, (APRS_AUTO_SKIP + 1u));
			break;
		case AUTO_ITEM_MAX_WAIT:
			autoEdit.maxWait = autoStep(autoEdit.maxWait, direction, APRS_AUTO_WAITS);
			break;
		case AUTO_ITEM_POSITION:
			autoEdit.position = autoStep(autoEdit.position, direction, APRS_AUTO_POSITIONS);
			break;
		case AUTO_ITEM_PROFILE:
		{
			int count = codeplugAPRSConfigGetCount();

			count = ((count > (int) APRS_AUTO_PROFILES) ? (int) APRS_AUTO_PROFILES : ((count < 0) ? 0 : count));
			if (autoEdit.profile > count)
			{
				autoEdit.profile = 0;
			}
			autoEdit.profile = autoStep(autoEdit.profile, direction, (uint8_t) (count + 1));
			break;
		}
		case AUTO_ITEM_POWER:
			autoEdit.power = autoStep(autoEdit.power, direction, (APRS_AUTO_POWERS + 1u));
			break;
		default:
			break;
	}
}

menuStatus_t menuAprsAuto(uiEvent_t *ev, bool isFirstRun)
{
	menuStatus_t status = MENU_STATUS_SUCCESS;
	int item = menuDataGlobal.currentItemIndex;

	if (isFirstRun)
	{
		autoEdit = *aprsAutoGet();
		memset(autoTyped, 0, sizeof(autoTyped));
		menuDataGlobal.numItems = AUTO_NUM_ITEMS;
		menuDataGlobal.menuOptionsSetQuickkey = 0;
		menuDataGlobal.menuOptionsTimeout = 0;
		voicePromptsInit();
		autoDraw(true, true);
		return (MENU_STATUS_LIST_TYPE | MENU_STATUS_SUCCESS);
	}

	if (ev->hasEvent == false)
	{
		if ((item >= AUTO_ITEM_NEXT) && ((ticksGetMillis() - autoDrawn) >= 1000u))
		{
			autoDraw(false, false);          // the time left goes on
		}
		return status;
	}

	if ((ev->events & BUTTON_EVENT) && repeatVoicePromptOnSK1(ev))
	{
		return status;
	}

	if ((ev->events & FUNCTION_EVENT) && (ev->function == FUNC_REDRAW))
	{
		autoDraw(false, false);
		return status;
	}

	if ((ev->events & KEY_EVENT) == 0)
	{
		return status;
	}

	if (KEYCHECK_PRESS(ev->keys, KEY_DOWN))
	{
		(void) autoTypedDone();
		menuSystemMenuIncrement(&menuDataGlobal.currentItemIndex, AUTO_NUM_ITEMS);
		status |= MENU_STATUS_LIST_TYPE;
	}
	else if (KEYCHECK_PRESS(ev->keys, KEY_UP))
	{
		(void) autoTypedDone();
		menuSystemMenuDecrement(&menuDataGlobal.currentItemIndex, AUTO_NUM_ITEMS);
		status |= MENU_STATUS_LIST_TYPE;
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN))
	{
		if (autoTypedDone())
		{
			(void) aprsAutoSet(&autoEdit);
			(void) aprsAutoSave();           // written only when something changed
			menuSystemPopAllAndDisplayRootMenu();
			return status;
		}
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
	{
		if (autoTyped[0] == 0)
		{
			menuSystemPopPreviousMenu();     // nothing kept
			return status;
		}
		memset(autoTyped, 0, sizeof(autoTyped));
	}
	else if (KEYCHECK_PRESS(ev->keys, KEY_RIGHT)
#if defined(PLATFORM_RT84_DM1701) || defined(PLATFORM_MD2017)
			|| KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_INCREMENT)
#endif
	)
	{
		autoChange(item, 1);
	}
	else if (KEYCHECK_PRESS(ev->keys, KEY_LEFT)
#if defined(PLATFORM_RT84_DM1701) || defined(PLATFORM_MD2017)
			|| KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_DECREMENT)
#endif
	)
	{
		autoChange(item, -1);
	}
	else if (KEYCHECK_SHORTUP_NUMBER(ev->keys) && (item == AUTO_ITEM_FREQ))
	{
		size_t n = strlen(autoTyped);

		autoTyped[n] = (char) ev->keys.key;
		autoTyped[n + 1u] = 0;
		if ((n + 1u) >= AUTO_FREQ_DIGITS)
		{
			(void) autoTypedDone();
		}
	}
	else
	{
		return status;
	}

	autoDraw(false, true);
	return status;
}
