/*
 * Copyright (C) 2026 TA8BMO
 *
 * DMR text messages (TA8BMO, v2.1).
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
#ifndef _OPENGD77_DMRSMS_H_
#define _OPENGD77_DMRSMS_H_

#include <stdint.h>
#include <stdbool.h>

// DMR text messages as packet data (ETSI TS 102 361-1 and -3). Sent: the text format of the MOTOTRBO radios (TMS, UDP port 4007),
// which BrandMeister and most other makes take, unconfirmed data at rate 1/2. Received: that one, text on UDP port 5016 and
// defined short data, confirmed or not, at rate 1/2 and 3/4. Not encrypted.

#define DMR_SMS_TEXT         100       // letters in one sent
#define DMR_SMS_TEXT_RX      160       // and in one received

#define DMR_SMS_HEADER       6         // burst data types
#define DMR_SMS_RATE_12      7
#define DMR_SMS_RATE_34      8
#define DMR_SMS_BURST_MAX    18        // bytes

typedef enum
{
	DMR_SMS_NOTHING = 0,
	DMR_SMS_WAITS,                     // for a free channel
	DMR_SMS_SENDS,
	DMR_SMS_SENT,                      // no more is known
	DMR_SMS_DELIVERED,                 // the other radio (or the network) has said so
	DMR_SMS_FAILED
} dmrSmsState_t;

typedef enum
{
	DMR_SMS_OK = 0,
	DMR_SMS_NOT_DMR,                   // the channel in use is not a DMR one
	DMR_SMS_RX_ONLY,                   // or must not transmit
	DMR_SMS_ENCRYPTED,                 // or is an encrypted one: a message would go in the clear
	DMR_SMS_CABLE,
	DMR_SMS_BUSY                       // the one before is still on its way
} dmrSmsRefusal_t;

// Main loop
dmrSmsRefusal_t dmrSmsSend(uint32_t to, bool group, const char *text);
dmrSmsState_t dmrSmsState(void);
int dmrSmsProgress(void);                          // of a text on its way, in percent; -1: none, or an answer
bool dmrSmsWaitsForAnswer(void);                   // the other side may still say that it has it
void dmrSmsCancel(void);                           // one that still waits for a free channel
void dmrSmsStateSeen(void);                        // a new page: the last one's result is no longer shown
void dmrSmsTick(void);
uint32_t dmrSmsButtons(uint32_t buttons);          // the PTT held down, or let go, for a message
bool dmrSmsTxIsOn(void);                           // the transmission now is a message, not speech

// The DMR interrupts (HR-C6000.c)
bool dmrSmsRxWants(uint8_t type);                  // is it worth reading?
int  dmrSmsRxLength(uint8_t type);
bool dmrSmsRxBurst(uint8_t type, const uint8_t *data, bool crcOk); // true: a block of a message to this radio, nothing else is to look at it
int  dmrSmsTxNext(uint8_t burst[12]);              // the data type of the next one, -1: that was all

#endif
