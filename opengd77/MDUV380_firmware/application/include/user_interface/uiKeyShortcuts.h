/*
 * Copyright (C) 2026 TA8BMO
 *
 * Key shortcuts (TA8BMO): what SK1, SK2 and Red do on the channel and VFO screens. See uiKeyShortcuts.c.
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
#ifndef _OPENGD77_UIKEYSHORTCUTS_H_
#define _OPENGD77_UIKEYSHORTCUTS_H_

#include <stdint.h>
#include <stdbool.h>
#include "user_interface/menuSystem.h"
#include "functions/digModes.h"   // keysSlot_t, keysAction_t, digModesKeyAction()

// The slot a side key's button event is for (KEYS_SLOT_SK1_SHORT, _SK1_LONG, _SK2_SHORT), or -1. To be called once for
// every button event of the channel or VFO screen, before anything returns: it follows SK1+SK2 held together (the
// reverse repeater), whose release is no shortcut.
int keyShortcutsButtonSlot(const uiEvent_t *ev);

// The actions that are the same on both screens. False for KEYS_ACT_STANDARD and for the ones each screen does itself
// (the A/B side, VFO <-> channel, the scan and the quick menu).
bool keyShortcutsRun(int action, bool isChannelScreen);

const char *keyShortcutsSlotLabel(int slot);
const char *keyShortcutsActionLabel(int action);

// SK1+1 and SK1+2, and the shortcuts of the same names
void aprsKeyToggle(void); // the channel's own beacons where it has them, else automatic APRS
void aprsKeySend(void);   // a position now, from any channel and mode; the reason on the screen when it can not

menuStatus_t menuKeyShortcuts(uiEvent_t *ev, bool isFirstRun);

#endif
