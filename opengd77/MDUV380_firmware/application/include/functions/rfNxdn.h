/*
 * Copyright (C) 2026 TA8BMO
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

// NXDN (4800 bit/s, NXDN48: 2400 symbols/s, 6.25 kHz; and 9600 bit/s, NXDN96: the same frames at 4800 symbols/s, 12.5
// kHz, with the half rate voice in every other one) conventional voice frames, both ways: the frame sync word, the
// LICH, the SACCH (and the superframe a layer 3 message takes in four of them), FACCH1, and the four voice channels.
// A frame is 192 symbols (80 ms), 48 bytes as the framer packs dibits (four to a byte, the first symbol in bits 7-6),
// and that is the frame's bit order too (the dibit map is DMR's: 01 +3, 00 +1, 10 -1, 11 -3). The voice channels are
// 72-bit AMBE+2 frames laid out as DMR's: they go to and come from the DMR vocoder as they are (initFrame(),
// codecEncodeBlockFromPCM()). No board or RTOS call: the host tests run it as it is. Our own implementation of the
// published NXDN air interface (Common Air Interface: K = 5 rate 1/2 code, punctures, interleaves, CRCs, the PN9
// scrambler), interworking with MMDVM hotspots (Pi-Star).
#ifndef RF_NXDN_H
#define RF_NXDN_H

#include <stdbool.h>
#include <stdint.h>

#define NXDN_FRAME_SYMS       192u
#define NXDN_FRAME_BYTES      48u
#define NXDN_FSW_SYMS         10u
#define NXDN_HEAD_SYMS        18u     // the frame sync word and the LICH
#define NXDN_VCH_BYTES        9u      // a 72-bit AMBE+2 voice frame (20 ms), DMR's layout, first bit in bit 7 of byte 0
#define NXDN_VCH_PER_FRAME    4u
#define NXDN_L3_BYTES         10u     // a FACCH1's layer 3 message (80 bits)
#define NXDN_SACCH_L3_BYTES   9u      // a superframe's layer 3 message (four SACCHs of 18 bits)

// LICH fields
#define NXDN_RFCT_RCCH        0u
#define NXDN_RFCT_RTCH        1u
#define NXDN_RFCT_RDCH        2u      // conventional traffic (what MMDVM sends and takes)
#define NXDN_RFCT_RTCH_C      3u
#define NXDN_USC_SACCH_NS     0u      // SACCH not in a superframe: a header or the end (FACCH1)
#define NXDN_USC_UDCH         1u      // data
#define NXDN_USC_SACCH_SS     2u      // SACCH in a superframe: voice
#define NXDN_USC_SACCH_IDLE   3u
#define NXDN_OPT_FACCH        0u      // both halves FACCH1 (the same message twice)
#define NXDN_OPT_FACCH1_1     1u      // the first half FACCH1, voice channels 2 and 3
#define NXDN_OPT_FACCH1_2     2u      // voice channels 0 and 1, the second half FACCH1
#define NXDN_OPT_NONE         3u      // four voice channels
#define NXDN_DIR_INBOUND      0u      // a radio to a repeater or hotspot
#define NXDN_DIR_OUTBOUND     1u

// SACCH structure (which quarter of a superframe's layer 3 message)
#define NXDN_SR_SINGLE        0u
#define NXDN_SR_4_4           0u
#define NXDN_SR_3_4           1u
#define NXDN_SR_2_4           2u
#define NXDN_SR_1_4           3u

// A voice call's transmission mode
#define NXDN_RATE_48          0u      // 4800 bit/s, half rate voice
#define NXDN_RATE_96_EHR      2u      // 9600 bit/s, half rate voice
#define NXDN_RATE_96_EFR      3u      // 9600 bit/s, full rate voice: another vocoder

// Layer 3 message types
#define NXDN_MSG_VCALL        0x01u
#define NXDN_MSG_TX_REL       0x08u
#define NXDN_MSG_IDLE         0x10u

typedef struct
{
	uint8_t rfct;    // NXDN_RFCT_xxx
	uint8_t usc;     // NXDN_USC_xxx
	uint8_t opt;     // NXDN_OPT_xxx
	uint8_t dir;     // NXDN_DIR_xxx
} nxdn_lich_t;

typedef struct
{
	uint8_t sr;      // NXDN_SR_xxx
	uint8_t ran;     // radio access number, 0..63
	uint8_t data[3]; // 18 bits, first bit in bit 7 of data[0]
} nxdn_sacch_t;

typedef struct
{
	uint8_t type;    // NXDN_MSG_xxx
	bool group;
	uint16_t src;    // the caller's unit ID
	uint16_t dst;    // the talk group (or the called unit)
	uint8_t rate;    // NXDN_RATE_xxx: the voice call option's transmission mode
} nxdn_call_t;

extern const uint8_t nxdn_fsw[3];   // ten symbols, the last byte's low four bits unused

// The frame sync word into the first ten symbols
void nxdn_fsw_put(uint8_t *frame);

// The scrambler (PN9: odd symbols' signs) over the whole frame, in place; it is its own inverse
void nxdn_scramble(uint8_t *frame);

// The LICH (eight bits, each a symbol's sign, the other bit of each symbol 1; an even parity). On a descrambled
// frame. False when its parity is wrong or more than two check bits are
bool nxdn_lich_decode(const uint8_t *frame, nxdn_lich_t *l);
void nxdn_lich_encode(uint8_t *frame, const nxdn_lich_t *l);

// The first 18 symbols of a frame as on air (packed as the framer packs them): the frame sync word is followed by a
// clean LICH a voice call has. What the framer's head hook asks before it takes a sync
bool nxdn_head_ok(const uint8_t *head);

// SACCH (26 bits: structure, RAN, 18 data bits; CRC6, K = 5 rate 1/2 code, punctured to 60 bits, 5 x 12 interleave).
// On a descrambled frame. False when the CRC fails
bool nxdn_sacch_decode(const uint8_t *frame, nxdn_sacch_t *s);
void nxdn_sacch_encode(uint8_t *frame, const nxdn_sacch_t *s);

// FACCH1 in half 0 (bits 96..239) or 1 (bits 240..383): 80 bits of layer 3 (CRC12, the code punctured to 144 bits,
// 9 x 16 interleave). On a descrambled frame. False when the CRC fails
bool nxdn_facch1_decode(const uint8_t *frame, uint8_t half, uint8_t l3[NXDN_L3_BYTES]);
void nxdn_facch1_encode(uint8_t *frame, uint8_t half, const uint8_t l3[NXDN_L3_BYTES]);

// Voice channel n (0..3) of a descrambled frame
void nxdn_vch_get(const uint8_t *frame, uint8_t n, uint8_t vch[NXDN_VCH_BYTES]);
// The bits its two Golay codes find wrong (0 .. 7); *lost: the first word is past repair. Bad: not worth playing (random bits
// are, four times in five)
uint8_t nxdn_vch_errs(const uint8_t vch[NXDN_VCH_BYTES], bool *lost);
bool nxdn_vch_is_bad(const uint8_t vch[NXDN_VCH_BYTES]);
void nxdn_vch_put(uint8_t *frame, uint8_t n, const uint8_t vch[NXDN_VCH_BYTES]);

// Layer 3 voice call (VCALL) and its end (TX_REL): message type, call type, source and destination. l3 is at least
// NXDN_SACCH_L3_BYTES long; nxdn_call_build fills NXDN_L3_BYTES
bool nxdn_call_parse(const uint8_t *l3, nxdn_call_t *c);
void nxdn_call_build(uint8_t l3[NXDN_L3_BYTES], const nxdn_call_t *c);

// A superframe's quarter sr (NXDN_SR_1_4 the first 18 bits ... NXDN_SR_4_4 the last) out of / into a layer 3 message
void nxdn_sf_get(const uint8_t *l3, uint8_t sr, uint8_t data[3]);
void nxdn_sf_put(uint8_t *l3, uint8_t sr, const uint8_t data[3]);

// Whole frames as a radio sends them to a repeater or hotspot (conventional traffic, inbound), scrambled and ready for
// the air. A call is a header (VCALL), voice frames, the end (TX_REL); MMDVM sends and takes them so.
// The header or the end: both halves FACCH1 with l3, an idle SACCH
void nxdn_build_control(uint8_t *frame, uint8_t ran, const uint8_t l3[NXDN_L3_BYTES]);
// A voice frame: the four voice channels already put in (nxdn_vch_put), the SACCH the superframe's quarter sr of l3
void nxdn_build_voice(uint8_t *frame, uint8_t ran, uint8_t sr, const uint8_t l3[NXDN_L3_BYTES]);
// NXDN96: the frame after each voice frame. Four 20 ms voice channels fill two 40 ms frames' time, so this one has none:
// both halves FACCH1 with l3, the SACCH going on with the superframe
void nxdn_build_between(uint8_t *frame, uint8_t ran, uint8_t sr, const uint8_t l3[NXDN_L3_BYTES]);

#endif
