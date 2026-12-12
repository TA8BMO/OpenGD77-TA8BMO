/*
 * Copyright (C) 2026 TA8BMO
 *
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
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 * HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
 * ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE
 * USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 */
#ifndef _OPENGD77_LINK_H_
#define _OPENGD77_LINK_H_

#include <stdint.h>
#include <stdbool.h>

// USB remote link (link edition only): received audio to the computer, audio
// from the computer onto the air, remote PTT, keys and VFO frequency, and the
// screen. See link.c for the protocol.
#if defined(LINK_EDITION)

#define LINK_PROTOCOL_VERSION 1

extern volatile bool linkActive;
extern volatile uint32_t linkVirtualKey;     // returned by keyboardRead() while the remote holds a key
extern volatile uint32_t linkVirtualButtons; // OR'd into buttonsRead() (SK1, SK2, Orange)

bool linkUsbReceive(const uint8_t *buf, uint32_t len); // CDC receive interrupt: true when the link took the data
void linkI2SBlock(uint32_t bufNum);                    // I2S interrupt: one 20ms block of audio
void linkVoiceChunk(const int16_t *pcm, uint32_t n);   // TIM7 interrupt: the digital modes' received voice (p25RxTest.c)
void linkTick(bool hasSignal);                         // main loop
bool linkPttIsDown(void);                              // read by buttonsRead()
void linkWatchdogFeed(void);                           // power-off loops: once started the watchdog cannot be stopped
void linkFaultReset(uint32_t *frame, uint32_t reason); // HardFault: note where it happened, then restart

bool uiVFOModeLinkSetFrequency(int frequency);         // uiVFOMode.c

#endif

#endif
