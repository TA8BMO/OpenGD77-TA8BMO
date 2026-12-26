/*
 * Copyright (C) 2026 TA8BMO
 *
 * Net reminder (TA8BMO, v2.1): at a day and a time it tells, and may take the radio to a channel.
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
#ifndef _OPENGD77_NETREMINDER_H_
#define _OPENGD77_NETREMINDER_H_

#include <stdint.h>
#include <stdbool.h>

#define NET_REMINDERS     4
#define NET_BEFORES       4
#define NET_GRACE_MIN     10u      // the radio off, or in use: told up to this late

typedef struct
{
	uint8_t  on;
	uint8_t  day;       // 0: every day, 1 Monday .. 7 Sunday
	uint8_t  hour;      // as the radio's own clock shows it
	uint8_t  minute;
	uint16_t channel;   // 1 .. 1024, 0: none
	uint8_t  before;    // netReminderBefore()
	uint8_t  go;        // to the channel by itself
} netReminder_t;

void netReminderLoad(void);
void netReminderDefaults(void);
bool netReminderSave(void);
const netReminder_t *netReminderGet(int i);
bool netReminderSet(int i, const netReminder_t *r, uint32_t localSecs);   // one whose time has just gone by is not told now
uint8_t netReminderBefore(uint8_t i);                 // minutes

// The local time in seconds since 1970. The one that is due, -1: none. It stays due until it is done or too late
int netReminderDue(uint32_t localSecs, uint32_t *late);   // late: whole minutes
void netReminderDone(int i, uint32_t localSecs);
bool netReminderClockIsSet(uint32_t localSecs);

#endif
