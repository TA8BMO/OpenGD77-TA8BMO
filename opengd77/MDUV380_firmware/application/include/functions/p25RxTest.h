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
#ifndef _OPENGD77_P25RXTEST_H_
#define _OPENGD77_P25RXTEST_H_

#include <stdint.h>
#include <stdbool.h>

// All Mode: the P25 Phase 1 mode, after DMR in the mode cycle (FM -> DMR -> P25 -> FM).
// The radio keeps DMR's screens and set-up; the P25 receiver runs in the HR-C6000
// task in place of the DMR engine, the PTT sends a P25 call to the DMR screen's
// talk group.
bool p25ModeStart(void);          // from DMR; false: not on DMR, or transmitting
bool c4fmModeStart(void);         // the same for C4FM (System Fusion DN); also false without the DMR vocoder
bool c4fmModeIsOn(void);          // the mode that is on (p25ModeIsOn) is C4FM
uint8_t c4fmModeDgid(void);       // C4FM: the DG-ID last heard (0 before any)
void p25ModeStop(void);           // back to DMR receive
bool p25ModeIsOn(void);           // P25 or C4FM: the DMR engine stands aside
bool p25ModeInCall(void);         // a P25 call is being heard
uint16_t p25ModeNac(void);        // the NAC last heard (293 before any)
void p25ModeService(void);        // the HR-C6000 task, every tick while the mode is on
void p25ModeUiTick(void);         // the main loop: the caller into the Last Heard list
void p25ModeTransmit(void);       // the main loop's PTT: transmit until it is let go
bool p25RxTestIsActive(void);
void p25RxTestSysISR(void);
void p25RxTestTimeslotISR(void);
// The HR-C6000's FM copy (8 kHz, filters off) to the PC over the USB serial port, until any key
bool p25CaptureRun(void);

#endif
