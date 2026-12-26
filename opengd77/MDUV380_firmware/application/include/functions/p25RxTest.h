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
 * 5. The conditions of LICENSE-TA8BMO.txt also apply (SPDX-License-Identifier: LicenseRef-TA8BMO-1.0). Among them: every firmware with
 *    this code, or a part of it, shows "Based on TA8BMO All Mode - github.com/TA8BMO/OpenGD77-TA8BMO" on its Credits screen, and
 *    the source code of changed versions is published under the same license.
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
#include <stddef.h>
#include "functions/codeplug.h"
#include "functions/ysfWiresx.h"

// All Mode: the P25 Phase 1 mode, after DMR in the mode cycle (FM -> DMR -> P25 -> FM).
// The radio keeps DMR's screens and set-up; the P25 receiver runs in the HR-C6000
// task in place of the DMR engine, the PTT sends a P25 call to the mode's own
// talk group (digModes.h), not DMR's.
bool p25ModeStart(void);          // from DMR; false: not on DMR, or transmitting
bool c4fmModeStart(void);         // the same for C4FM (System Fusion DN); also false without the DMR vocoder
bool c4fmModeIsOn(void);          // the mode that is on (p25ModeIsOn) is C4FM
uint8_t c4fmModeDgid(void);       // C4FM: the DG-ID of the call being heard, else the one the PTT sends
bool nxdnModeStart(void);         // the same for NXDN (NXDN48, 6.25 kHz); also false without the DMR vocoder
bool nxdnModeIsOn(void);          // the mode that is on (p25ModeIsOn) is NXDN
uint8_t nxdnModeRan(void);        // NXDN: the RAN of the call being heard, else the one the PTT sends
uint16_t nxdnOwnId(void);         // NXDN: the radio's own unit ID (Dijital Modlar: NXDN ID; else the DMR ID's low 16 bits)
int8_t nxdnTxFreqUnits(void);     // NXDN: the transmit frequency's correction, 62.5 Hz units (Dijital Modlar: NXDN Frk; saved)
void nxdnTxFreqSetUnits(int8_t u); // -31 .. 31
int16_t nxdnTxFreqHz(void);       // the same in Hz
bool nxdnSweepIsArmed(void);      // Dijital Modlar: NXDN Tara: the next NXDN PTT sends the frequency sweep
void nxdnSweepArm(bool on);
bool m17ModeStart(void);          // the same for M17 (Codec2 3200, its own vocoder)
bool m17ModeIsOn(void);           // the mode that is on (p25ModeIsOn) is M17
bool dstarModeStart(void);        // the same for D-STAR (DV), its own vocoder
bool dstarModeIsOn(void);         // the mode that is on (p25ModeIsOn) is D-STAR
uint8_t m17ModeCan(void);         // M17: the CAN of the call being heard, else the one the PTT sends
uint8_t m17Can(void);             // M17: the CAN the PTT sends (Dijital Modlar: M17 CAN; saved)
void m17CanSet(uint8_t can);      // 0 .. 15
uint8_t m17DstIndex(void);        // M17: where the PTT sends (Dijital Modlar: M17 Hedef; saved): an index into ...
void m17DstIndexSet(uint8_t i);
uint8_t m17DstCount(void);        // ... this many: @ALL, ECHO, UNLINK, INFO, the channel's name
const char *m17DstText(uint8_t i);
// D-STAR: the same: CQCQCQ, echo, info, link to the reflector set (Dijital Modlar), unlink. Not saved: CQCQCQ each time
// the mode starts, and again after a call that was a command
uint8_t dstarDstIndex(void);
void dstarDstIndexSet(uint8_t i);
uint8_t dstarDstCount(void);
void dstarDstText(uint8_t i, char *buf, size_t len);
const char *dstarReflTypeText(uint8_t type);
// Where the mode that is on sends. P25 and NXDN: a talk group each; C4FM: a DG-ID; M17 and D-STAR: one
// of a list
typedef enum { DIGMODE_NONE = 0, DIGMODE_P25, DIGMODE_YSF, DIGMODE_NXDN, DIGMODE_M17, DIGMODE_DSTAR } digModeKind_t;
digModeKind_t digModeKind(void);  // DIGMODE_NONE: DMR or FM
// A VFO's data taken for a channel (new, or over an old one): its digital mode becomes the channel's own, with the settings
// in use now. It was lost, and the channel sent DMR to a D-STAR repeater
void digModeVfoToChannel(struct_codeplugChannel_t *ch);
bool digModeCallIsEncrypted(void);  // the call coming in now says so (P25, NXDN, M17): nothing of it is played
bool digModeHasSync(void);        // frames of the mode that is on are coming in
void digModeSetVolume(int8_t volume);   // the knob, -31 .. 31 (-99 off): the lower half turns these modes' voice down further
// The target and the code of a channel or VFO with a digital mode (2 P25 ... 6 D-STAR) whose decoder is not on; dst: M17's or
// D-STAR's destination when another than the stored one was chosen, else -1
void digModeStoredText(const struct_codeplugChannel_t *ch, uint8_t mode, int dst, char *target, size_t len, char *code, size_t codeLen);
void digModeTargetText(char *buf, size_t len);      // as the screens show it
// A talk group chosen in a list, or the caller's: the mode's target when it takes one, else a message says why not.
// False: no digital mode is on, it is DMR's
digModeKind_t digModeTargetKind(void);    // whose target # and the contact list change: the mode that is on; while ALL is looking, the one its PTT uses
bool digModeSetTarget(uint32_t tgOrPc, bool privateCall);
bool digModeCallIsOther(uint32_t tgOrPc);           // a call on this one is not on the mode's target
void digModeStepTarget(bool up);                    // the left and right keys
void digModeChannelPrepare(const struct_codeplugChannel_t *channel, int channelNumber);
bool digModeChannelSave(void); // what was set on a channel with a mode of its own, into that channel (GitHub #31)
void digModeChannelStart(void);
uint8_t digModeVfoMode(const struct_codeplugChannel_t *vfo); // the digital mode this VFO was left in (2 P25 ... 6 D-STAR), 0: FM or DMR
void digModeVfoSetMode(struct_codeplugChannel_t *vfo, uint8_t mode);
void digModeRestart(digModeKind_t kind, uint8_t dstarDst); // after p25ModeStop() and back on the channel: the mode that was on
void digModeStopUnless(uint8_t mode); // before a channel or VFO is loaded: the digital mode now on goes, unless it is this one
void digModeChannelSetMode(struct_codeplugChannel_t *ch, uint8_t mode);
void digModeChannelEncode(struct_codeplugChannel_t *ch, uint8_t mode);
// The "ALL" mode (allMode.c): 7 beside the digital modes' numbers 2 (P25) ... 6 (D-STAR), kept on a channel or VFO as a mark
#define DIGMODE_ALL          7u
bool digModeIsAll(const struct_codeplugChannel_t *ch);
bool digModeHuntStart(void);         // from DMR: listens for any mode. One of the digital modes starts by itself once found (p25ModeIsOn)
bool digModeHuntIsOn(void);
// C4FM: Wires-X's search and connect (ysfWiresx.h, uiWiresx.c). From the main loop
bool c4fmWiresxCan(void);             // the channel is C4FM's and its receiver is on (not in the mode ALL)
bool c4fmWiresxBusy(void);            // something is being received
bool c4fmWiresxAsk(ywxAsk_t what, uint16_t first, const char *text); // sends a request (about a second). False: could not, and has said why
bool c4fmWiresxReply(ywxReply_t *r);  // the reply, once
void c4fmWiresxListen(bool on);
bool nxdnModeIsFast(void);            // NXDN96 is on (else NXDN48)
void nxdnModeSetFast(bool fast);      // the setting; a receiver that is on starts again with it
uint8_t digModeHuntFound(void);      // 6: DMR is on the frequency; 0: nothing yet
uint16_t digModeHuntSounds(void);    // how much there was on it, in 16 ms, counted through (the difference of two is of use)
uint32_t digModeHuntQuietMs(void);   // how long the carrier has had nothing on it (FM)
bool digModeEngineIsOn(void);        // a digital mode or the hunt has the HR-C6000
void p25ModeStop(void);           // back to DMR receive
bool p25ModeIsOn(void);           // P25, C4FM, NXDN, M17 or D-STAR: the DMR engine stands aside
bool p25ModeInCall(void);         // a P25 call is being heard
uint16_t p25ModeNac(void);        // the NAC of the call being heard, else the one the PTT sends
void p25ModeService(void);        // the HR-C6000 task, every tick while the mode is on
void p25ModeUiTick(void);         // the main loop: the caller into the Last Heard list
void p25ModeTransmit(void);       // the main loop's PTT: transmit until it is let go
bool p25RxTestIsActive(void);
void p25RxTestSysISR(void);
void p25RxTestTimeslotISR(void);
// The HR-C6000's FM copy (8 kHz, filters off) to the PC over the USB serial port, until any key
bool p25CaptureRun(void);

#endif
