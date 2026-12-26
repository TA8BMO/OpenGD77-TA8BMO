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

// System Fusion (YSF, C4FM) frames: the FICH, the header's and terminator's callsign data (CSD), and the V/D mode 2
// (DN) data and voice channels, both ways. A frame is 480 symbols, 120 bytes as the framer packs dibits (four to a
// byte, the first symbol in bits 7-6): 5 bytes of sync, 25 of FICH, 90 of payload. No board or RTOS call: the host
// tests run it as it is. Our own implementation of the published YSF air interface (as tools/allmode/gen_test_frames.py).
#ifndef RF_YSF_H
#define RF_YSF_H

#include <stdbool.h>
#include <stdint.h>

#define YSF_FRAME_SYMS        480u
#define YSF_FRAME_BYTES       120u
#define YSF_SYNC_SYMS         20u
#define YSF_CALLSIGN_LEN      10u
#define YSF_AMBE_BYTES        7u      // the 49 AMBE+2 bits of a 20 ms voice frame, first bit in bit 7 of byte 0
#define YSF_VCH_PER_FRAME     5u

#define YSF_FI_HEADER         0u
#define YSF_FI_COMMS          1u
#define YSF_FI_TERMINATOR     2u
// The data channel of a DN call's frames 0..YSF_TX_FT, as the MMDVM bridges send it and Yaesu radios show the callsign
// from (GitHub issue #17): destination, source, downlink, uplink, remarks 1+2, remarks 3+4, data 1 (no position)
#define YSF_TX_FT             6u
#define YSF_TX_REM34          "     *****"
#define YSF_TX_DT1            { 0x01, 0x22, 0x61, 0x5F, 0x2B, 0x03, 0x11, 0x00, 0x00, 0x00 }
#define YSF_DT_VD1            0u
#define YSF_DT_DATA_FR        1u
#define YSF_DT_VD2            2u      // DN: AMBE+2, as DMR's
#define YSF_DT_VOICE_FR       3u      // VW: IMBE

// VW: voice frame n (0..4) of a frame is P25's 144-bit code word, from this byte (rfP25.h p25_voice_code_get)
#define YSF_VW_VCH_AT(n)      (30u + (18u * (n)))
// The first frame after a VW call's header has callsign data in the place of voice frames 0..2 (as MMDVM reads it)
#define YSF_VW_FIRST_VCH(f)   ((((f)->fn == 0u) && ((f)->ft == 1u)) ? 3u : 0u)

typedef struct
{
	uint8_t fi;      // YSF_FI_xxx
	uint8_t cs;      // callsign data sequence
	uint8_t cm;      // call mode: 0 group (CQ), 3 individual
	uint8_t bn;      // block number
	uint8_t bt;      // block total
	uint8_t fn;      // frame number
	uint8_t ft;      // frame total
	uint8_t dev;
	uint8_t mr;      // message route: 0 direct
	uint8_t voip;
	uint8_t dt;      // YSF_DT_xxx
	uint8_t dgid;    // digital group ID, 0..127
} ysf_fich_t;

extern const uint8_t ysf_sync[5];

// The sync into bytes 0..4
void ysf_sync_put(uint8_t *frame);

// FICH: Golay(24,12), the rate 1/2 code, the 20 x 5 interleave, CRC. False when it can't be trusted
bool ysf_fich_decode(const uint8_t *frame, ysf_fich_t *f);
void ysf_fich_encode(uint8_t *frame, const ysf_fich_t *f);

// Header and terminator payload: CSD1 (which 0: destination + source) or CSD2 (which 1: downlink + uplink), 20
// characters
bool ysf_csd_decode(const uint8_t *frame, uint8_t which, uint8_t *out20);
void ysf_vw_start(uint8_t *frame, const uint8_t *csd);
void ysf_csd_encode(uint8_t *frame, uint8_t which, const uint8_t *in20);

// V/D mode 2 data channel: 10 characters (what they are follows the FICH's frame number: 0 destination, 1 source,
// 2 downlink, 3 uplink)
bool ysf_vd2_dch_decode(const uint8_t *frame, uint8_t *out10);
void ysf_vd2_dch_encode(uint8_t *frame, const uint8_t *in10);

// V/D mode 2 voice channel n (0..4): the 49 AMBE+2 bits. Returns the repetition code's corrections (0..27)
uint8_t ysf_vd2_vch_decode(const uint8_t *frame, uint8_t n, uint8_t *ambe7);
void ysf_vd2_vch_encode(uint8_t *frame, uint8_t n, const uint8_t *ambe7);

#endif
