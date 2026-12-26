/*
 * Copyright (C) 2026 TA8BMO
 *
 * A settings page of rows (TA8BMO, v2.1). See uiPage.h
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
#include "user_interface/uiPage.h"
#include "user_interface/uiGlobals.h"
#include "user_interface/uiUtilities.h"
#include "user_interface/uiLocalisation.h"
#include "functions/settings.h"
#include "functions/sound.h"
#include "functions/ticks.h"
#include "functions/voicePrompts.h"

#define PAGE_LINE_CHARS   19       // a menu row in the classic style: what is past it is cut off

static char typed[UI_PAGE_DIGITS + 1u];
static uint32_t drawn;

const char *uiPageTyped(void)
{
	return typed;
}

static void pageDraw(const uiPage_t *p, bool isFirstRun, bool speak)
{
	char label[SCREEN_LINE_BUFFER_SIZE];
	char value[SCREEN_LINE_BUFFER_SIZE];
	char buf[SCREEN_LINE_BUFFER_SIZE * 2];

	menuPageSetChanged(p->changed() || (typed[0] != 0));
	displayClearBuf();
	menuDisplayTitle(p->title());

	for (int i = MENU_START_ITERATION_VALUE; i <= MENU_END_ITERATION_VALUE; i++)
	{
		int item = menuGetMenuOffset(p->count, i);
		int room;

		if (item == MENU_OFFSET_BEFORE_FIRST_ENTRY)
		{
			continue;
		}
		else if (item == MENU_OFFSET_AFTER_LAST_ENTRY)
		{
			break;
		}

		snprintf(label, sizeof(label), "%s", p->label(item));
		value[0] = 0;
		p->value(item, value, sizeof(value));

		// The classic rows cut off what does not fit: the label is shortened rather than the value
		room = (PAGE_LINE_CHARS - 1 - (int) strlen(value));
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
	drawn = ticksGetMillis();
}

// What was typed goes in. False: there is no such value, and the row stays as it was
static bool pageTypedDone(const uiPage_t *p, int item)
{
	char text[sizeof(typed)];

	if (typed[0] == 0)
	{
		return true;
	}
	memcpy(text, typed, sizeof(text));
	memset(typed, 0, sizeof(typed));
	if (p->typed(item, text))
	{
		return true;
	}
	soundSetMelody(MELODY_ERROR_BEEP);
	return false;
}

static void pageChange(const uiPage_t *p, int item, int direction)
{
	if (typed[0] == 0)
	{
		p->change(item, direction);
	}
	else if (direction < 0)
	{
		typed[strlen(typed) - 1u] = 0;
	}
}

menuStatus_t uiPageRun(const uiPage_t *p, uiEvent_t *ev, bool isFirstRun)
{
	menuStatus_t status = MENU_STATUS_SUCCESS;
	int item = menuDataGlobal.currentItemIndex;
	unsigned digits;

	if (isFirstRun)
	{
		memset(typed, 0, sizeof(typed));
		menuDataGlobal.numItems = p->count;
		menuDataGlobal.menuOptionsSetQuickkey = 0;
		menuDataGlobal.menuOptionsTimeout = 0;
		voicePromptsInit();
		pageDraw(p, true, true);
		return (MENU_STATUS_LIST_TYPE | MENU_STATUS_SUCCESS);
	}

	if (ev->hasEvent == false)
	{
		if ((p->refreshMs != 0u) && ((ticksGetMillis() - drawn) >= p->refreshMs))
		{
			pageDraw(p, false, false);
		}
		return status;
	}

	if ((ev->events & BUTTON_EVENT) && repeatVoicePromptOnSK1(ev))
	{
		return status;
	}

	if ((ev->events & FUNCTION_EVENT) && (ev->function == FUNC_REDRAW))
	{
		pageDraw(p, false, false);
		return status;
	}

	if ((ev->events & KEY_EVENT) == 0)
	{
		return status;
	}

	digits = ((p->digits != NULL) ? p->digits(item) : 0u);

	if (KEYCHECK_PRESS(ev->keys, KEY_DOWN))
	{
		(void) pageTypedDone(p, item);
		menuSystemMenuIncrement(&menuDataGlobal.currentItemIndex, p->count);
		status |= MENU_STATUS_LIST_TYPE;
	}
	else if (KEYCHECK_PRESS(ev->keys, KEY_UP))
	{
		(void) pageTypedDone(p, item);
		menuSystemMenuDecrement(&menuDataGlobal.currentItemIndex, p->count);
		status |= MENU_STATUS_LIST_TYPE;
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN))
	{
		if (pageTypedDone(p, item) && ((p->mayKeep == NULL) || p->mayKeep()))
		{
			p->keep();
			if (p->goBack)
			{
				menuSystemPopPreviousMenu();
			}
			else
			{
				menuSystemPopAllAndDisplayRootMenu();
			}
			return status;
		}
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
	{
		if (typed[0] == 0)
		{
			menuSystemPopPreviousMenu();     // nothing kept
			return status;
		}
		memset(typed, 0, sizeof(typed));
	}
	else if (KEYCHECK_PRESS(ev->keys, KEY_RIGHT)
#if defined(PLATFORM_RT84_DM1701) || defined(PLATFORM_MD2017)
			|| KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_INCREMENT)
#endif
	)
	{
		pageChange(p, item, 1);
	}
	else if (KEYCHECK_PRESS(ev->keys, KEY_LEFT)
#if defined(PLATFORM_RT84_DM1701) || defined(PLATFORM_MD2017)
			|| KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_DECREMENT)
#endif
	)
	{
		pageChange(p, item, -1);
	}
	else if ((digits != 0u) && (KEYCHECK_SHORTUP_NUMBER(ev->keys) ||
			((p->hex != NULL) && p->hex(item) && KEYCHECK_LONGDOWN_NUMBER(ev->keys) && (ev->keys.key >= KEY_1) && (ev->keys.key <= KEY_6))))
	{
		size_t len = strlen(typed);

		if (len < digits)
		{
			typed[len] = (KEYCHECK_SHORTUP_NUMBER(ev->keys) ? ev->keys.key : (char) ('A' + (ev->keys.key - KEY_1)));
			len++;
		}
		if ((len >= digits) && pageTypedDone(p, item) && (p->hex != NULL) && p->hex(item))
		{
			menuSystemMenuIncrement(&menuDataGlobal.currentItemIndex, p->count); // the next row of the same number
			status |= MENU_STATUS_LIST_TYPE;
		}
	}
	else
	{
		return status;
	}

	pageDraw(p, false, true);
	return status;
}
