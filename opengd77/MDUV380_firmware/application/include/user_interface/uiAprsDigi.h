/*
 * Copyright (C) 2026 TA8BMO
 *
 * Priority channel of the channel scan (TA8BMO, v2.1): which one it is and how often the scan looks at it.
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
#ifndef _OPENGD77_UIAPRSDIGI_H_
#define _OPENGD77_UIAPRSDIGI_H_

#include "user_interface/menuSystem.h"

menuStatus_t menuAprsDigi(uiEvent_t *ev, bool isFirstRun);     // the digipeater: UI_APRS_DIGI
menuStatus_t menuAprsDigiSet(uiEvent_t *ev, bool isFirstRun);  // its settings: UI_APRS_DIGI_SET
bool uiAprsDigiIsHeard(void);                                  // its loudspeaker is on
menuStatus_t menuRepeaters(uiEvent_t *ev, bool isFirstRun);    // the repeaters nearby (uiRepeaters.c): UI_REPEATERS
menuStatus_t menuAprsInbox(uiEvent_t *ev, bool isFirstRun);    // the messages kept (uiAprsInbox.c): UI_APRS_INBOX
menuStatus_t menuDmrSms(uiEvent_t *ev, bool isFirstRun);       // the DMR text messages kept (uiDmrSms.c): UI_DMR_SMS
menuStatus_t menuDmrSmsNew(uiEvent_t *ev, bool isFirstRun);    // one has just come: UI_DMR_SMS_NEW
menuStatus_t menuAPRSNew(uiEvent_t *ev, bool isFirstRun);      // an APRS station just heard, in a window: UI_APRS_NEW
void uiDmrSmsArrived(uint32_t from, const char *text, uint32_t group);
void uiDmrSmsSending(bool all);                                // on the transmit screen, while one goes out
menuStatus_t menuDmrSmsWrite(uiEvent_t *ev, bool isFirstRun);  // one to send (uiDmrSms.c): UI_DMR_SMS_WRITE
void uiDmrSmsPresetTo(uint32_t to, bool group);
const char *uiAprsReadyText(const char *now);                  // uiTxScreen.c: the ready-made words after these, NULL: something was typed

#endif
