/*
 * Copyright (C) 2026 TA8BMO
 *
 * The SSTV gallery (TA8BMO, v2.1): pictures kept in the external flash. The screen is in user_interface/uiSstv.c.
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
#include <string.h>
#include <stddef.h>
#include "functions/sstvGallery.h"
#include "functions/sstv.h"
#include "functions/rfM17.h"
#include "functions/voiceRecorder.h"
#include "hardware/SPI_Flash.h"
#include "user_interface/uiUtilities.h"

#define SECTOR 4096u
#define PAGE   256u

_Static_assert(sizeof(sstvGalleryHeader_t) == 64u, "sstvGalleryHeader_t: the Web CPS writes it too");
_Static_assert(SSTV_GALLERY_END == VOICE_RECORDER_FLASH_START, "the gallery ends where the recordings begin");
_Static_assert((SSTV_GALLERY_START % SECTOR) == 0u, "the gallery must start on a sector");
_Static_assert((SSTV_GALLERY_PIXELS + (SSTV_WIDTH * 120u * 2u)) <= SSTV_GALLERY_RX_SIZE, "a received picture fits in its place");
_Static_assert((SSTV_GALLERY_PIXELS + (SSTV_GALLERY_MAX_W * SSTV_GALLERY_MAX_H * 2u)) <= SSTV_GALLERY_TX_SIZE, "and one to be sent");

static sstvGalleryPicture_t places[SSTV_GALLERY_RX_PLACES + SSTV_GALLERY_TX]; // as in the flash: received, then to be sent
static uint8_t order[SSTV_GALLERY_RX_PLACES];  // the received ones, the newest first
static int received;

static struct
{
	bool on;
	sstvSave_t trouble;
	uint8_t place;
	uint8_t erased;        // sectors
	int rows;
	uint32_t at;           // of the page being filled, from the start of the place
	uint32_t fill;
	sstvGalleryHeader_t h;
} save;

static uint8_t page[PAGE];
static uint8_t fileRow[SSTV_GALLERY_MAX_W * 2];

static uint32_t placeAddress(int place)
{
	return ((place < SSTV_GALLERY_RX_PLACES) ? (SSTV_GALLERY_RX_START + ((uint32_t) place * SSTV_GALLERY_RX_SIZE)) :
			(SSTV_GALLERY_START + ((uint32_t) (place - SSTV_GALLERY_RX_PLACES) * SSTV_GALLERY_TX_SIZE)));
}

static bool flashIsRight(void)
{
	return ((flashChipPartNumber == 0x4018u) || (flashChipPartNumber == 0x7018u)); // 16 MB
}

// Asked before every write, as the recorder does: the CPS can write a larger DMR ID database at any time
static sstvSave_t mayWrite(void)
{
	if ((flashIsRight() == false) || (dmrIDDatabaseEndAddress() > SSTV_GALLERY_START))
	{
		return SSTV_SAVE_FAILED;
	}
	return (voiceRecorderCpsMayBeOnUsb() ? SSTV_SAVE_CABLE : SSTV_SAVE_NONE);
}

static uint16_t headerCrc(const sstvGalleryHeader_t *h)
{
	return m17_crc((const uint8_t *) h, (uint16_t) offsetof(sstvGalleryHeader_t, crc));
}

static void readPlace(int place)
{
	sstvGalleryPicture_t *p = &places[place];
	bool toSend = (place >= SSTV_GALLERY_RX_PLACES);
	int gone = 0;

	memset(p, 0, sizeof(*p));
	if ((flashIsRight() == false) || (dmrIDDatabaseEndAddress() > SSTV_GALLERY_START) ||
			(SPI_Flash_read(placeAddress(place), (uint8_t *) &p->h, (int) sizeof(p->h)) == false))
	{
		return;
	}
	p->used = ((p->h.magic == SSTV_GALLERY_MAGIC) && (p->h.crc == headerCrc(&p->h)) &&
			(p->h.type == (toSend ? SSTV_GALLERY_TO_SEND : SSTV_GALLERY_RECEIVED)) && (toSend || (p->h.gone != 0u)) &&
			(p->h.w != 0u) && (p->h.w <= (toSend ? SSTV_GALLERY_MAX_W : SSTV_WIDTH)) &&
			(p->h.h != 0u) && (p->h.h <= (toSend ? SSTV_GALLERY_MAX_H : 120u)) && (p->h.rows <= p->h.h));
	for (int i = 0; i < 64; i++)
	{
		gone += (((p->h.lock[i / 8] >> (i % 8)) & 1u) == 0u);
	}
	p->locked = (toSend || ((gone & 1) != 0));
	p->h.title[sizeof(p->h.title) - 1u] = 0;
}

static void sortPlaces(void)
{
	received = 0;
	for (int i = 0; i < SSTV_GALLERY_RX_PLACES; i++)
	{
		int at = received;

		if (places[i].used == false)
		{
			continue;
		}
		while ((at > 0) && (places[order[at - 1]].h.seq < places[i].h.seq))
		{
			order[at] = order[at - 1];
			at--;
		}
		order[at] = (uint8_t) i;
		received++;
	}
}

static bool programHeader(int place, const sstvGalleryHeader_t *h)
{
	memset(page, 0xFF, sizeof(page));
	memcpy(page, h, sizeof(*h));
	return ((mayWrite() == SSTV_SAVE_NONE) && SPI_Flash_writePage(placeAddress(place), page));
}

static bool forget(int place)
{
	sstvGalleryHeader_t h;
	bool ok;

	memset(&h, 0xFF, sizeof(h));
	h.gone = 0u;
	ok = programHeader(place, &h);
	readPlace(place);
	return (ok && (places[place].used == false));
}

// The oldest that is not locked, or -1
static int oldest(void)
{
	for (int i = (received - 1); i >= 0; i--)
	{
		if (places[order[i]].locked == false)
		{
			return order[i];
		}
	}
	return -1;
}

void sstvGalleryLoad(void)
{
	for (int i = 0; i < (SSTV_GALLERY_RX_PLACES + SSTV_GALLERY_TX); i++)
	{
		readPlace(i);
	}
	sortPlaces();
}

int sstvGalleryReceived(void)
{
	return ((received > SSTV_GALLERY_RX) ? SSTV_GALLERY_RX : received);
}

static int placeOf(int n)
{
	if ((n < 0) || (n >= SSTV_GALLERY_NUM))
	{
		return -1;
	}
	if (n >= SSTV_GALLERY_RX)
	{
		return (SSTV_GALLERY_RX_PLACES + (n - SSTV_GALLERY_RX));
	}
	return ((n < received) ? order[n] : -1);
}

const sstvGalleryPicture_t *sstvGalleryGet(int n)
{
	static const sstvGalleryPicture_t NONE;
	int place = placeOf(n);

	return ((place >= 0) ? &places[place] : &NONE);
}

// The row in fileRow[], wide pixels of it, fitted to w
static void lineToRgb(int wide, int w, uint8_t *rgb)
{
	for (int x = 0; x < w; x++)
	{
		int i = (((x * wide) / w) * 2);
		uint32_t c = ((uint32_t) fileRow[i] | ((uint32_t) fileRow[i + 1] << 8));

		rgb[(x * 3)] = (uint8_t) ((((c >> 11) & 0x1Fu) * 255u) / 31u);
		rgb[(x * 3) + 1] = (uint8_t) ((((c >> 5) & 0x3Fu) * 255u) / 63u);
		rgb[(x * 3) + 2] = (uint8_t) (((c & 0x1Fu) * 255u) / 31u);
	}
}

bool sstvGalleryRow(int n, int row, int w, int h, uint8_t *rgb)
{
	const sstvGalleryPicture_t *p = sstvGalleryGet(n);
	int from;

	memset(rgb, 0, ((size_t) w * 3u));
	if (p->used == false)
	{
		return false;
	}
	from = ((row * p->h.h) / h);
	if (from >= p->h.rows)
	{
		return true;                  // it broke off: black
	}
	if (SPI_Flash_read((placeAddress(placeOf(n)) + SSTV_GALLERY_PIXELS + ((uint32_t) from * p->h.w * 2u)), fileRow, (p->h.w * 2)) == false)
	{
		return false;
	}
	lineToRgb(p->h.w, w, rgb);
	return true;
}

bool sstvGalleryTurnLock(int n)
{
	int place = placeOf(n);
	sstvGalleryHeader_t h;
	bool was;

	if ((place < 0) || (place >= SSTV_GALLERY_RX_PLACES) || (places[place].used == false))
	{
		return false;
	}
	was = places[place].locked;
	memset(&h, 0xFF, sizeof(h));
	for (int i = 0; i < 64; i++)
	{
		if (((places[place].h.lock[i / 8] >> (i % 8)) & 1u) != 0u)
		{
			h.lock[i / 8] &= (uint8_t) ~(1u << (i % 8));
			(void) programHeader(place, &h);
			readPlace(place);
			break;
		}
	}
	return (places[place].locked != was);
}

bool sstvGalleryDelete(int n)
{
	int place = placeOf(n);
	bool ok;

	if ((place < 0) || (place >= SSTV_GALLERY_RX_PLACES) || (places[place].used == false) || places[place].locked)
	{
		return false;
	}
	ok = forget(place);
	sortPlaces();
	return ok;
}

// Of the one being received, as far as it is in the flash
bool sstvGalleryRowSoFar(int row, uint8_t *rgb)
{
	uint32_t from = (SSTV_GALLERY_PIXELS + ((uint32_t) row * SSTV_WIDTH * 2u));

	if ((save.on == false) || (save.trouble != SSTV_SAVE_NONE) || ((from + (SSTV_WIDTH * 2u)) > save.at) ||
			(SPI_Flash_read((placeAddress(save.place) + from), fileRow, (SSTV_WIDTH * 2)) == false))
	{
		return false;
	}
	lineToRgb(SSTV_WIDTH, SSTV_WIDTH, rgb);
	return true;
}

bool sstvGallerySaving(void)
{
	return save.on;
}

void sstvGalleryBegin(int mode, uint32_t freq, uint32_t time, int rows)
{
	int place = 0;

	memset(&save, 0, sizeof(save));
	save.on = true;
	save.at = SSTV_GALLERY_PIXELS;
	save.h.magic = SSTV_GALLERY_MAGIC;
	save.h.time = time;
	save.h.freq = freq;
	save.h.w = SSTV_WIDTH;
	save.h.h = (uint16_t) rows;
	save.h.mode = (uint8_t) mode;
	save.h.type = SSTV_GALLERY_RECEIVED;

	save.trouble = mayWrite();
	if (save.trouble != SSTV_SAVE_NONE)
	{
		return;
	}
	if ((received >= SSTV_GALLERY_RX) && (oldest() < 0))
	{
		save.trouble = SSTV_SAVE_LOCKED;
		return;
	}
	while ((place < SSTV_GALLERY_RX_PLACES) && places[place].used)
	{
		place++;
	}
	if (place == SSTV_GALLERY_RX_PLACES)
	{
		place = oldest();             // all seven: the power went before the oldest was let go
		if ((place < 0) || (forget(place) == false))
		{
			save.trouble = SSTV_SAVE_FAILED;
			return;
		}
		sortPlaces();
	}
	save.place = (uint8_t) place;
}

static void savePage(void)
{
	uint32_t sector = (save.at / SECTOR);

	if (save.trouble == SSTV_SAVE_NONE)
	{
		save.trouble = mayWrite();
	}
	// Each sector as it is come to: they take their time, and sound is coming in
	while ((save.trouble == SSTV_SAVE_NONE) && (save.erased <= sector))
	{
		if (SPI_Flash_eraseSector(placeAddress(save.place) + (save.erased * SECTOR)) == false)
		{
			save.trouble = SSTV_SAVE_FAILED;
		}
		save.erased++;
	}
	if ((save.trouble == SSTV_SAVE_NONE) && (SPI_Flash_writePage((placeAddress(save.place) + save.at), page) == false))
	{
		save.trouble = SSTV_SAVE_FAILED;
	}
	save.at += PAGE;
	save.fill = 0;
}

void sstvGalleryPut(int row, const uint8_t *rgb)
{
	if ((save.on == false) || (row != save.rows) || (row >= save.h.h))
	{
		return;
	}
	save.rows++;
	for (int x = 0; (x < SSTV_WIDTH) && (save.trouble == SSTV_SAVE_NONE); x++, rgb += 3)
	{
		uint32_t c = ((((uint32_t) rgb[0] >> 3) << 11) | (((uint32_t) rgb[1] >> 2) << 5) | ((uint32_t) rgb[2] >> 3));

		page[save.fill++] = (uint8_t) c;
		page[save.fill++] = (uint8_t) (c >> 8);
		if (save.fill == PAGE)
		{
			savePage();
		}
	}
}

sstvSave_t sstvGalleryEnd(void)
{
	if (save.on == false)
	{
		return SSTV_SAVE_NONE;
	}
	save.on = false;
	if ((save.rows * 2) < save.h.h)
	{
		return SSTV_SAVE_NONE;        // its place is still free: nothing says otherwise until the header is there
	}
	if ((save.fill != 0u) && (save.trouble == SSTV_SAVE_NONE))
	{
		memset(&page[save.fill], 0xFF, (PAGE - save.fill));
		savePage();
	}
	if (save.trouble != SSTV_SAVE_NONE)
	{
		return save.trouble;
	}
	save.h.rows = (uint16_t) save.rows;
	save.h.seq = ((received > 0) ? (places[order[0]].h.seq + 1u) : 1u);
	save.h.crc = headerCrc(&save.h);
	memset(((uint8_t *) &save.h) + offsetof(sstvGalleryHeader_t, spare), 0xFF, (sizeof(save.h) - offsetof(sstvGalleryHeader_t, spare)));
	(void) programHeader(save.place, &save.h);
	readPlace(save.place);
	sortPlaces();
	if (places[save.place].used == false)
	{
		return SSTV_SAVE_FAILED;
	}
	if (received > SSTV_GALLERY_RX)
	{
		int last = oldest();

		if (last >= 0)
		{
			(void) forget(last);
			sortPlaces();
		}
	}
	return SSTV_SAVE_DONE;
}
