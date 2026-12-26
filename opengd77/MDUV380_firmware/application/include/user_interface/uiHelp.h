/*
 * Copyright (C) 2026 TA8BMO
 *
 * The introduction, the help and the quick panel (TA8BMO). See uiHelp.c.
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
#ifndef _OPENGD77_UIHELP_H_
#define _OPENGD77_UIHELP_H_

#include <stdbool.h>
#include "user_interface/menuSystem.h"

void uiHelpTick(void); // the main loop: opens the introduction once, on the first start with it

menuStatus_t menuHelp(uiEvent_t *ev, bool isFirstRun);
menuStatus_t menuQuickPanel(uiEvent_t *ev, bool isFirstRun);

#endif
