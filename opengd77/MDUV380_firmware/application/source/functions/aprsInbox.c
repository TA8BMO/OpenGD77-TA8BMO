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
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "functions/aprsInbox.h"
#include "functions/rfM17.h"      // m17_crc()
#include "functions/sstvGallery.h"
#include "functions/ticks.h"
#include "functions/voiceRecorder.h"
#include "hardware/SPI_Flash.h"
#include "user_interface/uiGlobals.h"
#include "user_interface/uiUtilities.h"

#define INBOX_MAGIC      0x31534D41u // "AMS1"
#define SECTOR           4096u
#define PAGE             256u
#define SLOTS            APRS_INBOX_MAX
#define SLOTS_SECTOR     (SLOTS / 2)
#define WAITING          3           // not written yet: the cable is in
#define AGAIN_S          900u        // the same words from the same station, that soon: another copy

_Static_assert((sizeof(aprsInboxRecord_t) * 2u) == PAGE, "aprsInboxRecord_t: two on a page");
_Static_assert((APRS_INBOX_START + (2u * SECTOR)) == SSTV_GALLERY_START, "the inbox ends where the gallery begins");

static uint8_t order[SLOTS];             // slots, the newest first
static uint8_t count;                    // of both kinds
static uint8_t unread[2];                // of each
static bool isDmr[SLOTS];                // as order[]
static bool chosen;                      // the DMR ones
static uint32_t newest;                  // its number, 0: none
static int8_t last = -1;                 // slot written last, deleted ones too
static bool loaded;
static uint8_t page[PAGE];
static struct { char from[10]; char text[APRS_INBOX_TEXT]; uint32_t time; uint8_t kind; uint32_t group; } waiting[WAITING];
static uint8_t waits;

static uint32_t slotAddress(int slot)
{
	return (APRS_INBOX_START + ((uint32_t) slot * sizeof(aprsInboxRecord_t)));
}

static bool flashIsOurs(void)
{
	return (((flashChipPartNumber == 0x4018u) || (flashChipPartNumber == 0x7018u)) && (dmrIDDatabaseEndAddress() <= APRS_INBOX_START));
}

static bool mayWrite(void)
{
	return (flashIsOurs() && (voiceRecorderCpsMayBeOnUsb() == false));
}

static uint16_t recordCrc(const aprsInboxRecord_t *r)
{
	return m17_crc((const uint8_t *) r, (uint16_t) offsetof(aprsInboxRecord_t, crc));
}

// The ends of the texts are looked at too: the check alone lets one in 65536 of the half-written ones through
static bool slotRead(int slot, aprsInboxRecord_t *r)
{
	return (SPI_Flash_read(slotAddress(slot), (uint8_t *) r, (int) sizeof(*r)) && (r->magic == INBOX_MAGIC) && (r->crc == recordCrc(r)) &&
			(r->from[sizeof(r->from) - 1u] == 0) && (r->text[sizeof(r->text) - 1u] == 0));
}

static void load(void)
{
	aprsInboxRecord_t r;
	uint32_t seqs[SLOTS];

	loaded = true;
	count = unread[0] = unread[1] = 0;
	newest = 0;
	last = -1;
	if (flashIsOurs() == false)
	{
		return;
	}
	for (int i = 0; i < SLOTS; i++)
	{
		int at = count;

		if (slotRead(i, &r) == false)
		{
			continue;
		}
		if (r.seq > newest)
		{
			newest = r.seq;
			last = (int8_t) i;
		}
		if (r.kept == 0u)
		{
			continue;
		}
		unread[r.kind == APRS_INBOX_DMR] += (r.unread != 0u);
		while ((at > 0) && (seqs[at - 1] < r.seq))
		{
			seqs[at] = seqs[at - 1];
			order[at] = order[at - 1];
			isDmr[at] = isDmr[at - 1];
			at--;
		}
		seqs[at] = r.seq;
		order[at] = (uint8_t) i;
		isDmr[at] = (r.kind == APRS_INBOX_DMR);
		count++;
	}
}

static void need(void)
{
	if (loaded == false)
	{
		load();
	}
}

static bool isBlank(uint32_t address, unsigned size)
{
	uint8_t b[32];

	for (unsigned at = 0; at < size; at += sizeof(b))
	{
		if (SPI_Flash_read((address + at), b, (int) sizeof(b)) == false)
		{
			return false;
		}
		for (unsigned i = 0; i < sizeof(b); i++)
		{
			if (b[i] != 0xFFu)
			{
				return false;
			}
		}
	}
	return true;
}

// The half page of one slot; the other half is left as it is
static bool slotProgram(int slot, const aprsInboxRecord_t *r)
{
	memset(page, 0xFF, sizeof(page));
	memcpy(&page[((slot & 1) != 0) ? sizeof(*r) : 0u], r, sizeof(*r));
	return SPI_Flash_writePage((slotAddress(slot) & ~(PAGE - 1u)), page);
}

static bool put(const char *from, const char *text, uint32_t time, uint8_t kind, uint32_t group)
{
	aprsInboxRecord_t r, back;
	int slot = ((last + 1) % SLOTS);

	// Into the other sector: it is emptied first, the 32 before it stay. A slot spoilt by a power cut is passed over.
	for (int tries = 0; tries <= SLOTS_SECTOR; tries++, slot = ((slot + 1) % SLOTS))
	{
		if (((slot % SLOTS_SECTOR) == 0) && (isBlank(slotAddress(slot), SECTOR) == false) && (SPI_Flash_eraseSector(slotAddress(slot)) == false))
		{
			return false;
		}
		if (isBlank(slotAddress(slot), sizeof(r)) == false)
		{
			continue;
		}
		memset(&r, 0xFF, sizeof(r));
		r.magic = INBOX_MAGIC;
		r.seq = newest + 1u;
		r.time = time;
		memset(r.from, 0, sizeof(r.from));
		strncpy(r.from, from, (sizeof(r.from) - 1u));
		memset(r.text, 0, sizeof(r.text));
		strncpy(r.text, text, (sizeof(r.text) - 1u));
		r.kind = kind;
		r.group[0] = (uint8_t) (group >> 16);
		r.group[1] = (uint8_t) (group >> 8);
		r.group[2] = (uint8_t) group;
		r.crc = recordCrc(&r);
		if (slotProgram(slot, &r) && slotRead(slot, &back) && (memcmp(&r, &back, sizeof(r)) == 0))
		{
			load();
			return true;
		}
	}
	return false;
}

static uint32_t timeNow(void)
{
	return ((uiDataGlobal.dateTimeSecs >= 1577836800u) ? (uint32_t) uiDataGlobal.dateTimeSecs : 0u); // 2020: the clock is set
}

static void wait(const char *from, const char *text, uint8_t kind, uint32_t group)
{
	if (waits >= WAITING)                    // the oldest gives way
	{
		memmove(&waiting[0], &waiting[1], ((WAITING - 1) * sizeof(waiting[0])));
		waits--;
	}
	memset(&waiting[waits], 0, sizeof(waiting[0]));
	strncpy(waiting[waits].from, from, (sizeof(waiting[0].from) - 1u));
	strncpy(waiting[waits].text, text, (sizeof(waiting[0].text) - 1u));
	waiting[waits].time = timeNow();
	waiting[waits].kind = kind;
	waiting[waits].group = group;
	waits++;
}

void aprsInboxChoose(bool dmr)
{
	chosen = dmr;
}

void aprsInboxAddDmr(const char *from, const char *text, uint32_t group)
{
	const size_t room = (APRS_INBOX_TEXT - 5u);
	size_t len = strlen(text);

	need();
	if (len >= APRS_INBOX_TEXT)
	{
		char part[APRS_INBOX_TEXT];
		size_t cut = room;

		for (size_t i = room; (i > (len - room)) && (i > (room / 2u)); i--) // between two words
		{
			if (text[i] == ' ')
			{
				cut = i;
				break;
			}
		}
		snprintf(part, sizeof(part), "2/2 %s", &text[cut + (text[cut] == ' ')]);
		wait(from, part, APRS_INBOX_DMR, group);  // the first part is the newer one, and so above it
		snprintf(part, sizeof(part), "1/2 %.*s", (int) cut, text);
		wait(from, part, APRS_INBOX_DMR, group);
		return;
	}
	wait(from, text, APRS_INBOX_DMR, group);
}

void aprsInboxAdd(const char *from, const char *text)
{
	aprsInboxRecord_t r;
	uint32_t now = timeNow();

	need();
	for (int i = 0; (i < 4) && aprsInboxRead(i, &r); i++)
	{
		if ((strcmp(r.from, from) == 0) && (strncmp(r.text, text, (sizeof(r.text) - 1u)) == 0) && (now != 0u) && (r.time != 0u) && ((now - r.time) < AGAIN_S))
		{
			return;
		}
	}
	wait(from, text, 0xFFu, 0xFFFFFFu);
}

bool aprsInboxIsWriting(void)
{
	return (waits != 0u);
}

void aprsInboxTick(void)
{
	static uint32_t lastTry;

	if ((waits == 0u) || ((ticksGetMillis() - lastTry) < 500u))
	{
		return;
	}
	lastTry = ticksGetMillis();
	if (mayWrite() == false)
	{
		return;
	}
	(void) put(waiting[0].from, waiting[0].text, waiting[0].time, waiting[0].kind, waiting[0].group); // a flash that does not take it will not take it later
	waits--;
	memmove(&waiting[0], &waiting[1], (waits * sizeof(waiting[0])));
}

// Where the one with this number among the chosen kind is in order[], -1: nowhere
static int nth(int index)
{
	need();
	for (int i = 0; (index >= 0) && (i < count); i++)
	{
		if ((isDmr[i] == chosen) && (index-- == 0))
		{
			return i;
		}
	}
	return -1;
}

int aprsInboxCount(void)
{
	int n = 0;

	need();
	for (int i = 0; i < count; i++)
	{
		n += (isDmr[i] == chosen);
	}
	return n;
}

int aprsInboxUnread(void)
{
	need();
	return unread[chosen];
}

bool aprsInboxRead(int index, aprsInboxRecord_t *r)
{
	index = nth(index);
	return ((index >= 0) && slotRead(order[index], r));
}

static bool clearByte(int slot, bool deleted)
{
	aprsInboxRecord_t r;

	memset(&r, 0xFF, sizeof(r));
	if (deleted)
	{
		r.kept = 0u;
	}
	r.unread = 0u;
	return (mayWrite() && slotProgram(slot, &r));
}

bool aprsInboxMarkRead(int index)
{
	aprsInboxRecord_t r;

	if (aprsInboxRead(index, &r) == false)
	{
		return false;
	}
	if (r.unread == 0u)
	{
		return true;
	}
	if (clearByte(order[nth(index)], false) == false)
	{
		return false;
	}
	if (unread[chosen] != 0u)
	{
		unread[chosen]--;
	}
	return true;
}

bool aprsInboxDelete(int index)
{
	index = nth(index);
	if ((index < 0) || (clearByte(order[index], true) == false))
	{
		return false;
	}
	load();
	return true;
}

bool aprsInboxDeleteAll(void)
{
	bool ok = mayWrite();

	need();
	for (int i = 0; ok && (i < count); i++)
	{
		ok = ((isDmr[i] != chosen) || clearByte(order[i], true));
	}
	load();
	return ok;
}
