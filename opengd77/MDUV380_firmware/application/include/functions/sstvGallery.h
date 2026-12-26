/*
 * Copyright (C) 2026 TA8BMO
 *
 * The SSTV gallery (TA8BMO, v2.1): pictures kept in the external flash.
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
#ifndef _OPENGD77_SSTV_GALLERY_H_
#define _OPENGD77_SSTV_GALLERY_H_

#include <stdint.h>
#include <stdbool.h>

// Six pictures received, the newest first, then two put there by the Web CPS to be sent (any of the
// eight can be). The two are never deleted or written over by the radio.
#define SSTV_GALLERY_RX     6
#define SSTV_GALLERY_TX     2
#define SSTV_GALLERY_NUM    (SSTV_GALLERY_RX + SSTV_GALLERY_TX)

// Where they are: right under the recorder's 2 MB. One more place for received ones than are shown, so that a picture being
// received never costs an old one before it is known to be worth keeping. The Web CPS writes the two at the start.
#define SSTV_GALLERY_START     0xD68000u
#define SSTV_GALLERY_TX_SIZE   0x29000u    // a page for the header, then up to 320 x 256
#define SSTV_GALLERY_RX_SIZE   0xA000u     // the same, 160 x 120
#define SSTV_GALLERY_RX_PLACES (SSTV_GALLERY_RX + 1)
#define SSTV_GALLERY_RX_START  (SSTV_GALLERY_START + (SSTV_GALLERY_TX * SSTV_GALLERY_TX_SIZE))
#define SSTV_GALLERY_END       (SSTV_GALLERY_RX_START + (SSTV_GALLERY_RX_PLACES * SSTV_GALLERY_RX_SIZE))
#define SSTV_GALLERY_PIXELS    256u        // from the start of a place: 16 bit RGB565, low byte first, row by row
#define SSTV_GALLERY_MAX_W     320
#define SSTV_GALLERY_MAX_H     256

#define SSTV_GALLERY_MAGIC     0x31475353u // "SSG1"
enum { SSTV_GALLERY_RECEIVED = 1, SSTV_GALLERY_TO_SEND = 2 };

typedef struct __attribute__((packed))
{
	uint32_t magic;
	uint32_t seq;          // one more for every picture kept
	uint32_t time;         // UTC seconds, 0: the clock was not set
	uint32_t freq;         // 10 Hz units
	uint16_t w;
	uint16_t h;
	uint16_t rows;         // of h, how many came in
	uint8_t  mode;         // sstv.h, 0xFF: none
	uint8_t  type;
	char     title[16];    // of one to be sent, filled up with zeros
	uint16_t crc;          // m17_crc() of all before it
	uint16_t spare;        // 0xFFFF
	// Programmed later without erasing: bits only go from 1 to 0
	uint8_t  lock[8];      // one bit less each time it is turned: locked when an odd number are gone
	uint32_t gone;         // 0: deleted
	uint8_t  pad[8];
} sstvGalleryHeader_t;

typedef struct
{
	bool used;
	bool locked;
	sstvGalleryHeader_t h;
} sstvGalleryPicture_t;

typedef enum
{
	SSTV_SAVE_NONE = 0,    // nothing to say (too little of it came in)
	SSTV_SAVE_DONE,
	SSTV_SAVE_CABLE,       // a computer is on the USB, perhaps the CPS
	SSTV_SAVE_LOCKED,      // all six are locked
	SSTV_SAVE_FAILED       // no room (another flash chip, or a DMR ID database that reaches this far), or the flash refused
} sstvSave_t;

void sstvGalleryLoad(void);
int sstvGalleryReceived(void);                                      // how many there are
const sstvGalleryPicture_t *sstvGalleryGet(int n);                  // 0 .. SSTV_GALLERY_NUM - 1
bool sstvGalleryRow(int n, int row, int w, int h, uint8_t *rgb);    // one row of it fitted to w x h
bool sstvGalleryTurnLock(int n);
bool sstvGalleryDelete(int n);                                      // not a locked one, nor one to be sent

void sstvGalleryBegin(int mode, uint32_t freq, uint32_t time, int rows);
void sstvGalleryPut(int row, const uint8_t *rgb);                   // SSTV_WIDTH pixels; in order
sstvSave_t sstvGalleryEnd(void);                                    // kept if at least half of it came in
bool sstvGallerySaving(void);
bool sstvGalleryRowSoFar(int row, uint8_t *rgb);                    // of the one being received

#endif
