/*
 * Copyright (C) 2026 TA8BMO
 *
 * The battery page and the net reminder (TA8BMO, v2.1). Their data: functions/batteryTime.c and functions/netReminder.c.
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
#include "user_interface/uiDaily.h"
#include "user_interface/uiGlobals.h"
#include "user_interface/uiUtilities.h"
#include "user_interface/uiLocalisation.h"
#include "user_interface/uiAbMode.h"
#include "functions/aprsAuto.h"
#include "functions/batteryTime.h"
#include "functions/codeplug.h"
#include "functions/netReminder.h"
#include "functions/settings.h"
#include "functions/sound.h"
#include "functions/ticks.h"
#include "functions/voicePrompts.h"

#define DAILY_LINE_CHARS   19       // a menu row in the classic style: what is past it is cut off
#define DAILY_TICK_MS      1000u
#define NET_SHOW_MS        10000u
#define BATTERY_SHOW_MS    6000u
#define NET_MINUTE_STEP    5

enum { BATTERY_ITEM_WARN = 0, BATTERY_ITEM_STRETCH, BATTERY_ITEM_LEFT /* these two only tell */, BATTERY_ITEM_NOW, BATTERY_NUM_ITEMS };
enum { NET_ITEM_WHICH = 0, NET_ITEM_ON, NET_ITEM_DAY, NET_ITEM_TIME, NET_ITEM_CHANNEL, NET_ITEM_BEFORE, NET_ITEM_GO, NET_ITEM_CLOCK /* only tells */, NET_NUM_ITEMS };

static const int16_t MELODY_NET[] = { 880, 150, 1175, 150, 1568, 250, 880, 150, 1175, 150, 1568, 400, -1, -1 };

static batteryTimeSettings_t batteryEdit;
static netReminder_t netEdit[NET_REMINDERS];
static uint8_t netWhich;
static char netTyped[5];             // the time's digits so far, or the channel's
static uint32_t dailyDrawn;

// The clock of the main screen (uiChannelMode.c, clockText()): the time zone's, or UTC when that is chosen
uint32_t uiDailyLocalSecs(void)
{
	return (uint32_t) (getRtcTime_custom() + ((nonVolatileSettings.timezone & 0x80) ? (((nonVolatileSettings.timezone & 0x7F) - 64) * (15 * 60)) : 0));
}

void uiDailyTimeLeftText(char *buf, size_t len)
{
	int m = batteryTimeMinutesLeft();

	if (m < 0)
	{
		snprintf(buf, len, "--");
	}
	else if (m >= 120)
	{
		snprintf(buf, len, "~%d %s", ((m + 30) / 60), LANG7("sa", "h", "h", "\367", "h", "h", "h", "h", "h"));
	}
	else
	{
		snprintf(buf, len, "~%d %s", ((m / 10) * 10), LANG7("dk", "min", "min", "\354\350\355", "min", "min", "min", "min", "min"));
	}
}

static const char *netDayText(uint8_t day)
{
	switch (day)
	{
		case 0:  return LANG7("Her g\374n", "Every day", "Cada d\355a", "\305\346\345\344\355\345\342\355\356", "T\344glich", "Chaque j.", "Todo dia", "Codz.", "Ogni g.");
		case 1:  return LANG7("Pazartesi", "Monday", "Lunes", "\317\355", "Montag", "Lundi", "Segunda", "Pon.", "Luned\354");
		case 2:  return LANG7("Sal\223", "Tuesday", "Martes", "\302\362", "Dienstag", "Mardi", "Ter\347a", "Wt.", "Marted\354");
		case 3:  return LANG7("\307ar\226amba", "Wednesday", "Mi\351rcoles", "\321\360", "Mittwoch", "Mercredi", "Quarta", "\215r.", "Mercoled\354");
		case 4:  return LANG7("Per\226embe", "Thursday", "Jueves", "\327\362", "Donnerst.", "Jeudi", "Quinta", "Czw.", "Gioved\354");
		case 5:  return LANG7("Cuma", "Friday", "Viernes", "\317\362", "Freitag", "Vendredi", "Sexta", "Pt.", "Venerd\354");
		case 6:  return LANG7("Cumartesi", "Saturday", "S\341bado", "\321\341", "Samstag", "Samedi", "S\341bado", "Sob.", "Sabato");
		default: return LANG7("Pazar", "Sunday", "Domingo", "\302\361", "Sonntag", "Dimanche", "Domingo", "Niedz.", "Domenica");
	}
}

static void netChannelText(uint16_t channel, char *buf, size_t len)
{
	struct_codeplugChannel_t c;
	char name[17];

	if ((channel == 0u) || (codeplugAllChannelsIndexIsInUse(channel) == false))
	{
		snprintf(buf, len, "%s", ((channel == 0u) ? currentLanguage->none : "?"));
		return;
	}
	codeplugChannelGetDataForIndex(channel, &c);
	codeplugUtilConvertBufToString(c.name, name, 16);
	snprintf(buf, len, "%.11s", name);
}

static const char *batteryLabel(int item)
{
	switch (item)
	{
		case BATTERY_ITEM_WARN:    return LANG7("Uyar\223", "Warn at", "Aviso", "\321\350\343\355\340\353", "Warnung", "Alerte", "Aviso", "Alarm", "Avviso");
		case BATTERY_ITEM_STRETCH: return LANG7("APRS seyrek", "Less APRS", "Menos APRS", "\320\345\346\345 APRS", "Wenig. APRS", "Moins APRS", "Menos APRS", "Mniej APRS", "Meno APRS");
		case BATTERY_ITEM_LEFT:    return LANG7("Kalan", "Left", "Queda", "\316\361\362\340\353\356\361\374", "Rest", "Reste", "Resta", "Zosta\210o", "Resta");
		default:                   return LANG7("\225imdi", "Now", "Ahora", "\321\345\351\367\340\361", "Jetzt", "Actuel", "Agora", "Teraz", "Ora");
	}
}

static void batteryValue(int item, char *buf, size_t len)
{
	int v, mv;

	switch (item)
	{
		case BATTERY_ITEM_WARN:
			if (batteryEdit.warnAt != 0u)
			{
				snprintf(buf, len, "%u%%", batteryEdit.warnAt);
				return;
			}
			snprintf(buf, len, "%s", currentLanguage->off);
			break;
		case BATTERY_ITEM_STRETCH:
			snprintf(buf, len, "%s", ((batteryEdit.stretch != 0u) ? currentLanguage->on : currentLanguage->off));
			break;
		case BATTERY_ITEM_LEFT:
			if (batteryTimeMinutesLeft() < 0)
			{
				snprintf(buf, len, "%s", LANG7("\326\230reniyor", "Learning", "Aprende", "\323\367\350\362\361\377", "Lernt", "Apprend", "Aprende", "Uczy si\206", "Impara"));
				return;
			}
			uiDailyTimeLeftText(buf, len);
			break;
		default:
			getBatteryVoltage(&v, &mv);
			snprintf(buf, len, "%d.%dV %d%%", v, mv, getBatteryPercentage());
			break;
	}
}

static const char *netLabel(int item)
{
	switch (item)
	{
		case NET_ITEM_WHICH:   return LANG7("Kay\223t", "Entry", "Entrada", "\307\340\357\350\361\374", "Eintrag", "Entr\351e", "Entrada", "Wpis", "Voce");
		case NET_ITEM_ON:      return LANG7("Durum", "Status", "Estado", "\321\362\340\362\363\361", "Status", "\311tat", "Estado", "Stan", "Stato");
		case NET_ITEM_DAY:     return LANG7("G\374n", "Day", "D\355a", "\304\345\355\374", "Tag", "Jour", "Dia", "Dzie\213", "Giorno");
		case NET_ITEM_TIME:    return LANG7("Saat", "Time", "Hora", "\302\360\345\354\377", "Zeit", "Heure", "Hora", "Godzina", "Ora");
		case NET_ITEM_CHANNEL: return LANG7("Kanal", "Channel", "Canal", "\312\340\355\340\353", "Kanal", "Canal", "Canal", "Kana\210", "Canale");
		case NET_ITEM_BEFORE:  return LANG7("\326nceden", "Before", "Antes", "\307\340\360\340\355\345\345", "Vorher", "Avant", "Antes", "Wcze\215niej", "Prima");
		case NET_ITEM_GO:      return LANG7("Kanala ge\347", "Go there", "Ir al canal", "\317\345\360\345\351\362\350", "Hinwechseln", "Y aller", "Ir ao canal", "Przejd\220", "Vai al can.");
		default:               return LANG7("\225imdi", "Now", "Ahora", "\321\345\351\367\340\361", "Jetzt", "Actuel", "Agora", "Teraz", "Ora");
	}
}

static void netValue(int item, char *buf, size_t len)
{
	const netReminder_t *r = &netEdit[netWhich];

	switch (item)
	{
		case NET_ITEM_WHICH:
			snprintf(buf, len, "%u/%u", (netWhich + 1u), NET_REMINDERS);
			break;
		case NET_ITEM_ON:
			snprintf(buf, len, "%s", ((r->on != 0u) ? currentLanguage->on : currentLanguage->off));
			break;
		case NET_ITEM_DAY:
			snprintf(buf, len, "%s", netDayText(r->day));
			break;
		case NET_ITEM_TIME:
			if (netTyped[0] != 0)
			{
				snprintf(buf, len, "%.2s%s%s_", netTyped, ((strlen(netTyped) > 2u) ? ":" : ""), ((strlen(netTyped) > 2u) ? &netTyped[2] : ""));
				return;
			}
			snprintf(buf, len, "%02u:%02u", r->hour, r->minute);
			break;
		case NET_ITEM_CHANNEL:
			if (netTyped[0] != 0)
			{
				snprintf(buf, len, "%s_", netTyped);
				return;
			}
			netChannelText(r->channel, buf, len);
			break;
		case NET_ITEM_BEFORE:
			snprintf(buf, len, "%u %s", netReminderBefore(r->before), LANG7("dk", "min", "min", "\354\350\355", "min", "min", "min", "min", "min"));
			break;
		case NET_ITEM_GO:
			snprintf(buf, len, "%s", ((r->go != 0u) ? currentLanguage->yes : currentLanguage->no));
			break;
		default:
		{
			uint32_t t = uiDailyLocalSecs();

			if (netReminderClockIsSet(t) == false)
			{
				snprintf(buf, len, "%s", LANG7("Saat kur!", "Set clock!", "Ajuste hora", "\327\340\361\373!", "Uhr stell.", "Horloge !", "Ajuste hora", "Ustaw zegar", "Regola ora"));
				return;
			}
			snprintf(buf, len, "%.3s %02u:%02u", netDayText((uint8_t) ((((t / 86400u) + 3u) % 7u) + 1u)), (unsigned) ((t / 3600u) % 24u), (unsigned) ((t / 60u) % 60u));
			break;
		}
	}
}

static bool netIsChanged(void)
{
	for (int i = 0; i < NET_REMINDERS; i++)
	{
		if (memcmp(&netEdit[i], netReminderGet(i), sizeof(netEdit[i])) != 0)
		{
			return true;
		}
	}
	return (netTyped[0] != 0);
}

// Both pages are drawn alike
static void dailyDraw(bool net, bool isFirstRun, bool speak)
{
	char label[SCREEN_LINE_BUFFER_SIZE];
	char value[SCREEN_LINE_BUFFER_SIZE];
	char buf[SCREEN_LINE_BUFFER_SIZE * 2];
	int count = (net ? (int) NET_NUM_ITEMS : (int) BATTERY_NUM_ITEMS);

	menuPageSetChanged(net ? netIsChanged() : (memcmp(&batteryEdit, batteryTimeGet(), sizeof(batteryEdit)) != 0));
	displayClearBuf();
	menuDisplayTitle(net ? currentLanguage->netReminder : currentLanguage->battery);

	for (int i = MENU_START_ITERATION_VALUE; i <= MENU_END_ITERATION_VALUE; i++)
	{
		int item = menuGetMenuOffset(count, i);
		int room;

		if (item == MENU_OFFSET_BEFORE_FIRST_ENTRY)
		{
			continue;
		}
		else if (item == MENU_OFFSET_AFTER_LAST_ENTRY)
		{
			break;
		}

		snprintf(label, sizeof(label), "%s", (net ? netLabel(item) : batteryLabel(item)));
		if (net)
		{
			netValue(item, value, sizeof(value));
		}
		else
		{
			batteryValue(item, value, sizeof(value));
		}
		// The classic rows cut off what does not fit: the label is shortened rather than the value
		room = (DAILY_LINE_CHARS - 1 - (int) strlen(value));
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
			voicePromptsAppendString(label);
			voicePromptsAppendPrompt(PROMPT_SILENCE);
			voicePromptsAppendString(value);
			promptsPlayNotAfterTx();
		}

		menuDisplayEntry(i, item, buf, (strlen(label) + 1), THEME_ITEM_FG_MENU_ITEM, THEME_ITEM_FG_OPTIONS_VALUE, THEME_ITEM_BG);
	}

	displayRender();
	dailyDrawn = ticksGetMillis();
}

// The time or the channel number typed so far. False: there is no such time or channel
static bool netTypedDone(int item)
{
	netReminder_t *r = &netEdit[netWhich];
	unsigned n = 0;
	size_t len = strlen(netTyped);

	if (len == 0u)
	{
		return true;
	}
	for (size_t i = 0; i < len; i++)
	{
		n = ((n * 10u) + (unsigned) (netTyped[i] - '0'));
	}
	memset(netTyped, 0, sizeof(netTyped));

	if ((item == NET_ITEM_TIME) && (len == 4u) && ((n / 100u) < 24u) && ((n % 100u) < 60u))
	{
		r->hour = (uint8_t) (n / 100u);
		r->minute = (uint8_t) (n % 100u);
		return true;
	}
	if ((item == NET_ITEM_CHANNEL) && (n <= 1024u) && ((n == 0u) || codeplugAllChannelsIndexIsInUse((int) n)))
	{
		r->channel = (uint16_t) n;
		return true;
	}
	soundSetMelody(MELODY_ERROR_BEEP);
	return false;
}

static void netChange(int item, int direction)
{
	netReminder_t *r = &netEdit[netWhich];

	if (netTyped[0] != 0)
	{
		if (direction < 0)
		{
			netTyped[strlen(netTyped) - 1u] = 0;
		}
		return;
	}
	switch (item)
	{
		case NET_ITEM_WHICH:
			netWhich = (uint8_t) ((netWhich + NET_REMINDERS + direction) % NET_REMINDERS);
			break;
		case NET_ITEM_ON:
			r->on = ((direction > 0) ? 1u : 0u);
			if ((r->on != 0u) && (r->channel == 0u) && (menuSystemGetRootMenuNumber() == UI_CHANNEL_MODE) && (uiAbSelectedIsVfo() == false) &&
					codeplugAllChannelsIndexIsInUse(uiDataGlobal.currentSelectedChannelNumber))
			{
				r->channel = (uint16_t) uiDataGlobal.currentSelectedChannelNumber;    // the one in use, to start from
			}
			break;
		case NET_ITEM_DAY:
			r->day = (uint8_t) ((r->day + 8 + direction) % 8);
			break;
		case NET_ITEM_TIME:
		{
			int m = ((r->hour * 60) + r->minute);

			m = ((direction > 0) ? (((m / NET_MINUTE_STEP) + 1) * NET_MINUTE_STEP) : (((m + NET_MINUTE_STEP - 1) / NET_MINUTE_STEP) - 1) * NET_MINUTE_STEP);
			m = ((m + 1440) % 1440);
			r->hour = (uint8_t) (m / 60);
			r->minute = (uint8_t) (m % 60);
			break;
		}
		case NET_ITEM_CHANNEL:
		{
			int c = r->channel;

			for (int i = 0; i <= 1024; i++)
			{
				c = ((c + 1025 + direction) % 1025);
				if ((c == 0) || codeplugAllChannelsIndexIsInUse(c))
				{
					break;
				}
			}
			r->channel = (uint16_t) c;
			break;
		}
		case NET_ITEM_BEFORE:
			r->before = (uint8_t) ((r->before + NET_BEFORES + direction) % NET_BEFORES);
			break;
		case NET_ITEM_GO:
			r->go = ((direction > 0) ? 1u : 0u);
			break;
		default:
			break;
	}
}

static void batteryChange(int item, int direction)
{
	if (item == BATTERY_ITEM_WARN)
	{
		int w = ((batteryEdit.warnAt == 0u) ? (int) (BATTERY_WARN_MIN - BATTERY_WARN_STEP) : batteryEdit.warnAt);

		w += (direction * (int) BATTERY_WARN_STEP);
		if (w > (int) BATTERY_WARN_MAX)
		{
			w = BATTERY_WARN_MAX;
		}
		batteryEdit.warnAt = (uint8_t) ((w < (int) BATTERY_WARN_MIN) ? 0 : w);
	}
	else if (item == BATTERY_ITEM_STRETCH)
	{
		batteryEdit.stretch = ((direction > 0) ? 1u : 0u);
	}
}

static void dailyKeep(bool net)
{
	if (net)
	{
		uint32_t now = uiDailyLocalSecs();

		for (int i = 0; i < NET_REMINDERS; i++)
		{
			(void) netReminderSet(i, &netEdit[i], now);
		}
		(void) netReminderSave();
	}
	else
	{
		(void) batteryTimeSet(&batteryEdit);
		(void) batteryTimeSave();
	}
}

static menuStatus_t dailyPage(bool net, uiEvent_t *ev, bool isFirstRun)
{
	menuStatus_t status = MENU_STATUS_SUCCESS;
	int item = menuDataGlobal.currentItemIndex;
	int count = (net ? (int) NET_NUM_ITEMS : (int) BATTERY_NUM_ITEMS);
	bool typing = (net && ((item == NET_ITEM_TIME) || (item == NET_ITEM_CHANNEL)));

	if (isFirstRun)
	{
		batteryEdit = *batteryTimeGet();
		for (int i = 0; i < NET_REMINDERS; i++)
		{
			netEdit[i] = *netReminderGet(i);
		}
		netWhich = 0;
		memset(netTyped, 0, sizeof(netTyped));
		menuDataGlobal.numItems = count;
		menuDataGlobal.menuOptionsSetQuickkey = 0;
		menuDataGlobal.menuOptionsTimeout = 0;
		voicePromptsInit();
		dailyDraw(net, true, true);
		return (MENU_STATUS_LIST_TYPE | MENU_STATUS_SUCCESS);
	}

	if (ev->hasEvent == false)
	{
		if ((item >= (net ? (int) NET_ITEM_CLOCK : (int) BATTERY_ITEM_LEFT)) && ((ticksGetMillis() - dailyDrawn) >= 2000u))
		{
			dailyDraw(net, false, false);
		}
		return status;
	}

	if ((ev->events & BUTTON_EVENT) && repeatVoicePromptOnSK1(ev))
	{
		return status;
	}

	if ((ev->events & FUNCTION_EVENT) && (ev->function == FUNC_REDRAW))
	{
		dailyDraw(net, false, false);
		return status;
	}

	if ((ev->events & KEY_EVENT) == 0)
	{
		return status;
	}

	if (KEYCHECK_PRESS(ev->keys, KEY_DOWN))
	{
		(void) netTypedDone(item);
		menuSystemMenuIncrement(&menuDataGlobal.currentItemIndex, count);
		status |= MENU_STATUS_LIST_TYPE;
	}
	else if (KEYCHECK_PRESS(ev->keys, KEY_UP))
	{
		(void) netTypedDone(item);
		menuSystemMenuDecrement(&menuDataGlobal.currentItemIndex, count);
		status |= MENU_STATUS_LIST_TYPE;
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN))
	{
		if (netTypedDone(item))
		{
			dailyKeep(net);
			menuSystemPopAllAndDisplayRootMenu();
			return status;
		}
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
	{
		if (netTyped[0] == 0)
		{
			menuSystemPopPreviousMenu();     // nothing kept
			return status;
		}
		memset(netTyped, 0, sizeof(netTyped));
	}
	else if (KEYCHECK_PRESS(ev->keys, KEY_RIGHT)
#if defined(PLATFORM_RT84_DM1701) || defined(PLATFORM_MD2017)
			|| KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_INCREMENT)
#endif
	)
	{
		if (net)
		{
			netChange(item, 1);
		}
		else
		{
			batteryChange(item, 1);
		}
	}
	else if (KEYCHECK_PRESS(ev->keys, KEY_LEFT)
#if defined(PLATFORM_RT84_DM1701) || defined(PLATFORM_MD2017)
			|| KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_DECREMENT)
#endif
	)
	{
		if (net)
		{
			netChange(item, -1);
		}
		else
		{
			batteryChange(item, -1);
		}
	}
	else if (KEYCHECK_SHORTUP_NUMBER(ev->keys) && typing)
	{
		size_t n = strlen(netTyped);

		netTyped[n] = (char) ev->keys.key;
		netTyped[n + 1u] = 0;
		if ((n + 1u) >= 4u)
		{
			(void) netTypedDone(item);
		}
	}
	else
	{
		return status;
	}

	dailyDraw(net, false, true);
	return status;
}

menuStatus_t menuBattery(uiEvent_t *ev, bool isFirstRun)
{
	return dailyPage(false, ev, isFirstRun);
}

menuStatus_t menuNetReminder(uiEvent_t *ev, bool isFirstRun)
{
	return dailyPage(true, ev, isFirstRun);
}

// As choosing a zone in its list does it, with the channel too. In the zone in use when it is one of its channels
static bool netGoToChannel(uint16_t channel)
{
	int at = -1;

	if ((channel == 0u) || (codeplugAllChannelsIndexIsInUse(channel) == false) || (uiAbEnabled() && uiAbSelectedIsVfo()))
	{
		return false;                        // A/B with a VFO on the side in use: that side stays as the user set it
	}

	if (uiDataGlobal.Scan.active)
	{
		if (menuSystemGetCurrentMenuNumber() == UI_VFO_MODE)
		{
			uiVFOModeStopScanning();
		}
		else
		{
			uiChannelModeStopScanning();
		}
	}

	uiChannelInitializeCurrentZone();
	if (CODEPLUG_ZONE_IS_ALLCHANNELS(currentZone) == false)
	{
		for (int i = 0; i < currentZone.NOT_IN_CODEPLUGDATA_numChannelsInZone; i++)
		{
			if (currentZone.channels[i] == channel)
			{
				at = i;
				break;
			}
		}
	}
	if (at >= 0)
	{
		codeplugSetLastUsedChannelInZone(currentZone.NOT_IN_CODEPLUGDATA_indexNumber, (int16_t) at);
	}
	else
	{
		settingsSet(nonVolatileSettings.currentZone, (int16_t) (codeplugZonesGetCount() - 1));     // All Channels
		codeplugSetLastUsedChannelInZone(-1, (int16_t) channel);
	}

	settingsSet(nonVolatileSettings.overrideTG, 0);
	settingsSet(nonVolatileSettings.currentIndexInTRxGroupList[SETTINGS_CHANNEL_MODE], 0);
	channelScreenChannelData.rxFreq = 0x00;  // to be loaded again
	settingsSaveIfNeeded(true);
	menuSystemPopAllAndDisplaySpecificRootMenu(UI_CHANNEL_MODE, true);
	uiDataGlobal.displayQSOState = QSO_DISPLAY_DEFAULT_SCREEN;
	return true;
}

static void netTell(int i, uint32_t now, bool mayGo)
{
	const netReminder_t *r = netReminderGet(i);
	char name[SCREEN_LINE_BUFFER_SIZE];
	char buf[SCREEN_LINE_BUFFER_SIZE * 2];

	netReminderDone(i, now);
	if (mayGo && (r->go != 0u))
	{
		(void) netGoToChannel(r->channel);
	}
	name[0] = 0;
	if (r->channel != 0u)
	{
		netChannelText(r->channel, name, sizeof(name));
	}
	snprintf(buf, sizeof(buf), "%s %02u:%02u%s%s", LANG7("Net saati", "Net at", "Net a las", "\315\345\362 \342", "Runde um", "Net \340", "Net \340s", "Net o", "Net alle"), r->hour, r->minute, ((name[0] != 0) ? "\n" : ""), name);
	displayLightTrigger(true);
	soundSetMelody(MELODY_NET);
	uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, NET_SHOW_MS, buf, true);
}

void uiDailyTick(void)
{
	static uint32_t last = 0;
	static bool batteryWaits = false;
	uint32_t t = ticksGetMillis();
	int menu = menuSystemGetCurrentMenuNumber();
	uint32_t now;
	uint32_t late = 0;
	int due;
	aprsAutoRadio_t radio;

	if ((t - last) < DAILY_TICK_MS)
	{
		return;
	}
	last = t;

	if (batteryTimeTakeWarning())
	{
		batteryWaits = true;
	}
	if (((menu != UI_CHANNEL_MODE) && (menu != UI_VFO_MODE)) || (settingsUsbMode == USB_MODE_HOTSPOT))
	{
		return;
	}
	radio = aprsAutoRadioState();                // nothing of its own: whether the radio is free, as automatic APRS asks it

	now = uiDailyLocalSecs();
	due = netReminderDue(now, &late);
	if (due >= 0)
	{
		if (radio == APRS_AUTO_RADIO_FREE)
		{
			netTell(due, now, true);
			return;
		}
		if ((late >= (NET_GRACE_MIN - 1u)) && (radio == APRS_AUTO_RADIO_CHANNEL_BUSY))
		{
			netTell(due, now, false);            // still listening to somebody: told, and left there
			return;
		}
	}

	if (batteryWaits && (radio == APRS_AUTO_RADIO_FREE))
	{
		char left[SCREEN_LINE_BUFFER_SIZE];
		char buf[SCREEN_LINE_BUFFER_SIZE * 2];

		batteryWaits = false;
		if (batteryTimeMinutesLeft() >= 0)
		{
			char time[SCREEN_LINE_BUFFER_SIZE];

			uiDailyTimeLeftText(time, sizeof(time));
			snprintf(left, sizeof(left), "\n%s %s", batteryLabel(BATTERY_ITEM_LEFT), time);
		}
		else
		{
			left[0] = 0;
		}
		snprintf(buf, sizeof(buf), "%s %d%%%s", LANG7("Pil d\374\226\374k", "Low battery", "Bater\355a baja", "\301\340\362\340\360\345\377", "Akku schwach", "Batt. faible", "Bateria fraca", "Bateria", "Batt. scarica"), getBatteryPercentage(), left);
		displayLightTrigger(true);
		soundSetMelody(MELODY_LOW_BATTERY);
		uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, BATTERY_SHOW_MS, buf, true);
	}
}
