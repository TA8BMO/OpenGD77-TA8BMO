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
#ifndef _OPENGD77_APRSINBOX_H_
#define _OPENGD77_APRSINBOX_H_

#include <stdint.h>
#include <stdbool.h>

// The messages sent to this station, kept in the external flash: two sectors below the SSTV gallery
#define APRS_INBOX_START    0xD66000u
#define APRS_INBOX_MAX      64
#define APRS_INBOX_TEXT     88

typedef struct
{
	uint32_t magic;
	uint32_t seq;                    // the newest has the highest
	uint32_t time;                   // UTC seconds, 0: the clock was not set
	char     from[10];
	char     text[APRS_INBOX_TEXT];
	uint16_t crc;                    // of all before it
	uint8_t  unread;                 // 0xFF, and cleared once it is read
	uint8_t  kept;                   // 0xFF, and cleared once it is deleted
	uint8_t  kind;                   // 0xFF: APRS, 'D': a DMR text message
	uint8_t  group[3];               // DMR: the talk group it was sent to, 0: to this radio
	uint8_t  spare[8];
} aprsInboxRecord_t;                     // half a page

// The DMR text messages (dmrSms.c) are kept in the same place. Count, unread, read ... are about the APRS ones, or the others
// between aprsInboxChoose(true) and aprsInboxChoose(false)
#define APRS_INBOX_DMR      'D'
void aprsInboxChoose(bool dmr);
void aprsInboxAddDmr(const char *from, const char *text, uint32_t group); // a long one becomes two

void aprsInboxAdd(const char *from, const char *text);
bool aprsInboxIsWriting(void);                   // one is still to be written
void aprsInboxTick(void);                        // what could not be written yet
int  aprsInboxCount(void);
int  aprsInboxUnread(void);
bool aprsInboxRead(int index, aprsInboxRecord_t *r); // 0: the newest
bool aprsInboxMarkRead(int index);
bool aprsInboxDelete(int index);
bool aprsInboxDeleteAll(void);

#endif
