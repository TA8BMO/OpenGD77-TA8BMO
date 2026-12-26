/*
 * Copyright (C) 2026 TA8BMO
 *
 * A settings page of rows (TA8BMO, v2.1): what its keys do and how it is drawn, once for all of them.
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
#ifndef _OPENGD77_UIPAGE_H_
#define _OPENGD77_UIPAGE_H_

#include <stddef.h>
#include "user_interface/menuSystem.h"

#define UI_PAGE_DIGITS   10u      // the most that can be typed in a row

typedef struct
{
	uint8_t count;
	const char *(*title)(void);
	const char *(*label)(int item);
	void (*value)(int item, char *buf, size_t len);
	void (*change)(int item, int direction);            // the knob, Left and Right
	uint8_t (*digits)(int item);                        // how many digits its number can have, 0: none. NULL: no row has
	bool (*typed)(int item, const char *text);          // what was typed. False: there is no such value
	bool (*changed)(void);                              // against what is kept
	void (*keep)(void);                                 // Green
	uint16_t refreshMs;                                 // drawn again that often by itself, 0: never
	bool goBack;                                        // Green goes back one page, not to the channel
	bool (*hex)(int item);                              // its digits go on to F: 1 to 6 held are A to F. NULL: no row's do
	bool (*mayKeep)(void);                              // Green, first: false, and the page stays, having said why. NULL: always
} uiPage_t;

// The page's own copy of the settings is taken by the caller, before its first run
menuStatus_t uiPageRun(const uiPage_t *p, uiEvent_t *ev, bool isFirstRun);
const char *uiPageTyped(void);                         // the digits so far, "" none: for a value() that shows them its own way

#endif
