/*
 * Copyright (C) 2026 TA8BMO
 *
 * SSTV sender (TA8BMO, v2.1): the sound of a picture. The screen is in user_interface/uiSstv.c.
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
#ifndef _OPENGD77_SSTVSEND_H_
#define _OPENGD77_SSTVSEND_H_

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

// The sound of a picture. The main loop makes it a part of a line at a time, a second ahead; an interrupt plays it.

#define SSTV_SEND_WIDTH   320

// One row of the picture, SSTV_SEND_WIDTH times red, green, blue, as if it were `high` rows high
typedef void (*sstvSendRowFn)(int row, int high, uint8_t *rgb);

size_t sstvSendMemSize(void);                          // the work memory sstvSendBegin() is given
bool sstvSendModeOk(int mode);                         // sstv.h; the ones over 2 min 10 s are left out: the transmitter gets hot
int sstvSendSeconds(int mode);                         // how long a picture takes
void sstvSendBegin(void *mem, int mode, uint32_t leadMs, sstvSendRowFn fn); // leadMs: only the carrier first, for a repeater to open
void sstvSendTick(void);                               // main loop, often
int16_t sstvSendSample(void);                          // the interrupt: the next sample, 8000 a second
int sstvSendPercent(void);
int sstvSendSecondsLeft(void);
bool sstvSendFinished(void);                           // all of it has been played
bool sstvSendBroken(void);                             // the main loop came too late once: the picture is spoilt

#endif
