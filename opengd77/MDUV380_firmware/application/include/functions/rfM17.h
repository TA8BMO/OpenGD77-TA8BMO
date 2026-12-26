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

// M17 (4800 symbols/s, 9.6 kbit/s, +-2.4 kHz) voice stream frames, both ways: the link setup frame (LSF), the stream
// frames with their LICH (the LSF a sixth at a time, for a receiver that missed it) and two Codec2 3200 frames each,
// the preamble and the end of transmission marker. A frame is 192 symbols (40 ms), 48 bytes as the framer packs
// dibits (four to a byte, the first symbol in bits 7-6; the dibit map is DMR's: 01 +3, 00 +1, 10 -1, 11 -3), the
// 8-symbol sync word first. Received frames are decoded from the framer's soft values (+3 = AIR_SOFT_OUTER): a soft
// decision Viterbi decoder for the K = 5 code, the punctured bits as erasures. No board or RTOS call: the host tests
// run it as it is. Our own implementation of the published M17 protocol specification's stream mode (the addresses'
// base 40 code, CRC16 0x5935, Golay(24,12), the K = 5 rate 1/2 code and its punctures P1 and P2, the quadratic
// permutation interleaver, the randomizer), as MMDVM hotspots (Pi-Star) use it.
#ifndef RF_M17_H
#define RF_M17_H

#include <stdbool.h>
#include <stdint.h>

#define M17_FRAME_SYMS        192u
#define M17_FRAME_BYTES       48u
#define M17_SYNC_SYMS         8u
#define M17_LSF_BYTES         30u
#define M17_LICH_BYTES        6u
#define M17_LICH_PARTS        6u      // LICH counter values: the LSF in six 5-byte parts
#define M17_PAYLOAD_BYTES     16u     // a stream frame's payload: two Codec2 3200 frames (20 ms, 8 bytes each)
#define M17_ADDR_BYTES        6u
#define M17_CALL_CHARS        9u      // the longest callsign an address holds

#define M17_SYNC_LSF          0x55F7u
#define M17_SYNC_STR          0xFF5Du
#define M17_SYNC_PKT          0x75FFu
#define M17_SYNC_EOT          0x555Du // the end of transmission marker: this word 24 times
#define M17_PREAMBLE_BYTE     0x77u   // +3 -3 +3 -3 ...: the preamble before an LSF

#define M17_FN_EOS            0x8000u // in a stream frame's frame number: the last frame
#define M17_FN_MASK           0x7FFFu
#define M17_TYPE_STREAM       0x0001u
#define M17_TYPE_VOICE        0x0004u // data type 2: voice (Codec2 3200)
#define M17_CAN_SHIFT         7u
#define M17_TYPE_META_MASK    0x0078u // the encryption type (0: none) and its subtype: without encryption, what META holds
#define M17_TYPE_META_CALLS   0x0040u // Extended Callsign Data
#define M17_META_AT           14u     // the META field's place in the LSF
#define M17_CAN_MAX           15u

// The receive side's work memory (the deinterleaved soft bits and the Viterbi decoder's decisions); the caller's,
// so that it can live in a buffer shared with other work
#define M17_WORK_BYTES        856u

// Callsigns (base 40 addresses). Encode: up to nine of A-Z 0-9 - / . and space (lower case taken as upper case),
// "@ALL" the broadcast address; false (and the address all zero) when empty, too long or another character is in
// it. Decode: the callsign, "@ALL", or '#' and the rest for an address of the extended range; "" for zero
bool m17_call_encode(const char *call, uint8_t addr[M17_ADDR_BYTES]);
void m17_call_decode(const uint8_t addr[M17_ADDR_BYTES], char call[M17_CALL_CHARS + 2]);

// CRC16 (polynomial 0x5935, initial value 0xFFFF): an LSF's last two bytes are the first 28 bytes' CRC, high byte first
uint16_t m17_crc(const uint8_t *d, uint16_t n);

// A voice stream's LSF: destination, source, TYPE (stream, voice, the channel access number), no META, the CRC
void m17_lsf_make(uint8_t lsf[M17_LSF_BYTES], const uint8_t dst[M17_ADDR_BYTES], const uint8_t src[M17_ADDR_BYTES],
		uint8_t can);
// The CRC is right (an all-zero LSF's is not)
bool m17_lsf_ok(const uint8_t lsf[M17_LSF_BYTES]);
uint16_t m17_lsf_type(const uint8_t lsf[M17_LSF_BYTES]);
static inline uint8_t m17_lsf_can(const uint8_t lsf[M17_LSF_BYTES])
{
	return (uint8_t)((m17_lsf_type(lsf) >> M17_CAN_SHIFT) & 0x0Fu);
}

// The address of who is speaking. A repeater or a hotspot puts its own callsign in SRC and the station's in the META
// field (M17 specification, Extended Callsign Data: encryption type none, META type 2, the first callsign field).
// *extended: it came from there
const uint8_t *m17_lsf_caller(const uint8_t lsf[M17_LSF_BYTES], bool *extended);

// Transmit: whole frames, 48 bytes each
void m17_preamble(uint8_t fr[M17_FRAME_BYTES]);
void m17_eot(uint8_t fr[M17_FRAME_BYTES]);
void m17_lsf_frame(uint8_t fr[M17_FRAME_BYTES], const uint8_t lsf[M17_LSF_BYTES]);
// A stream frame: the LICH carries LSF part (fn & M17_FN_MASK) % 6; fn with M17_FN_EOS on the last frame
void m17_stream_frame(uint8_t fr[M17_FRAME_BYTES], const uint8_t lsf[M17_LSF_BYTES], uint16_t fn,
		const uint8_t payload[M17_PAYLOAD_BYTES]);

// Receive, from a frame's soft values (192, the sync word's first) as the framer cuts it. errs (may be NULL): how
// many of the received code bits differ from the decoded ones re-encoded. A clean frame gives 0, one at 15 dB SNR a
// few (now and then 15 to 20); random symbols give 30 to 50 of the 272 of a stream frame (the decoder finds the path
// nearest to them).
// The LSF: true when its CRC is right
bool m17_lsf_decode(const int8_t *soft, uint8_t lsf[M17_LSF_BYTES], uint16_t *errs, void *work);
// A stream frame: the frame number and the payload (always decoded), and the LICH. Returns the number of the LICH's
// four Golay words that did not decode (0: the LICH is good, its counter at (lich[5] >> 5))
uint8_t m17_stream_decode(const int8_t *soft, uint16_t *fn, uint8_t payload[M17_PAYLOAD_BYTES],
		uint8_t lich[M17_LICH_BYTES], uint16_t *errs, void *work);
// Symbols of the frame that are not the end of transmission marker's (of 192, on the hard decisions)
uint16_t m17_eot_errs(const int8_t *soft);

// The framer's sync ids for the three patterns (the mode table's), and the check that takes a sync: an 8-symbol
// pattern turns up in noise and payload, so the frame behind it must be one. LSF: its CRC is right; stream frame: the
// code bits fit (M17_ERRS_SYNC), the LICH's four Golay words decode and its counter byte is one; end marker: nearly
// every symbol is its
#define M17_SYNC_ID_LSF       0u
#define M17_SYNC_ID_STR       1u
#define M17_SYNC_ID_EOT       2u
#define M17_ERRS_SYNC         34u     // of a stream frame's 272 code bits: one in eight
#define M17_ERRS_BAD          28u     // more and a stream frame's payload is not worth playing: as good as random
#define M17_EOT_ERRS_MAX      24u
bool m17_frame_ok(uint8_t syncId, const int8_t *soft, void *work);

// A soft value per symbol from the framer's hard dibits, for frames that come without soft values
void m17_soft_from_hard(const uint8_t *hard, int8_t *soft, uint16_t nsyms);

// The LSF from the LICH parts of the stream frames (a receiver that missed the LSF frame): put each good LICH in;
// true once all six parts are in and the LSF's CRC is right. Reset at a new transmission
typedef struct
{
	uint8_t lsf[M17_LSF_BYTES];
	uint8_t have;    // a bit per part
} m17_lich_acc_t;

void m17_lich_acc_reset(m17_lich_acc_t *a);
bool m17_lich_update(m17_lich_acc_t *a, const uint8_t lich[M17_LICH_BYTES], const uint8_t *current);
bool m17_lich_acc_put(m17_lich_acc_t *a, const uint8_t lich[M17_LICH_BYTES]);

#endif
