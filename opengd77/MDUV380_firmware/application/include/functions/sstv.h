/*
 * Copyright (C) 2026 TA8BMO
 *
 * SSTV receiver (TA8BMO, v2.1): pictures out of the FM audio. The screen is in user_interface/uiSstv.c.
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
#ifndef _OPENGD77_SSTV_H_
#define _OPENGD77_SSTV_H_

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define SSTV_WIDTH      160
#define SSTV_NUM_MODES  13
#define SSTV_AUTO       (-1)      // the mode from the picture's own header (VIS), or from the spacing of its lines

typedef enum { FAMILY_PD, FAMILY_MARTIN, FAMILY_SCOTTIE, FAMILY_ROBOT36, FAMILY_ROBOT72 } sstvFamily_t;

typedef struct
{
	const char *name;
	uint8_t vis;
	uint8_t family;
	uint16_t lines;                   // of the picture
	float sync;                       // ms
	float scan;                       // ms: one colour (PD, Martin, Scottie), or Y (Robot)
	float period;                     // ms from one sync to the next
} sstvMode_t;

extern const sstvMode_t sstvModes[SSTV_NUM_MODES];     // the receiver's and the sender's (sstvSend.c)

// One finished row of the picture: SSTV_WIDTH times red, green, blue
typedef void (*sstvRowFn)(int row, const uint8_t *rgb);

size_t sstvMemSize(void);                              // the work memory sstvOpen() is given
void sstvOpen(void *mem, int rows, sstvRowFn fn);      // rows: the height the pictures are fitted to
void sstvClose(void);
bool sstvIsOpen(void);
void sstvAudio(const int16_t *samples, int count, int step); // 8 kHz, from the I2S interrupt
void sstvTick(void);                                   // main loop: finds the pictures and draws what has arrived
void sstvRestart(int mode);                            // drop the picture being received; look for this mode or SSTV_AUTO

const char *sstvModeName(int mode);
int sstvMode(void);                                    // being received, or -1
int sstvPercent(void);                                 // of the picture, 0-100
bool sstvInStep(void);                                 // the last line's sync was where it should be
uint32_t sstvPictures(void);                           // counts up at each picture's start
bool sstvFinished(void);                               // a whole picture is on the screen

#endif
