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
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 * HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
 * ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE
 * USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 */

// All Mode: D-STAR (DV mode) link layer
// D-STAR on the air: 4800 bit/s, two levels (GMSK), a bit is a symbol. A transmission is
//   preamble (1010...) and a 24-bit frame sync, the header (660 bits: 41 bytes, rate 1/2, interleaved, scrambled),
//   then 96-bit frames every 20 ms: 72 bits of voice (3600 x 2400 vocoder) and 24 bits of data. The data of the first
//   frame and of every 21st after it is the data sync; the other frames' data, two by two, are 6-byte elements: the
//   header again, a 20 character message, GPS. A 48-bit pattern ends it.
// Bytes are sent least significant bit first.
//
// The receiver takes one bit at a time, with its soft value, as the soft modem gives them. No RTOS or board call.
#ifndef _OPENGD77_RFDSTAR_H_
#define _OPENGD77_RFDSTAR_H_

#include <stdbool.h>
#include <stdint.h>

#define DSTAR_SYNC_BITS      24u
#define DSTAR_HEADER_SYMS    660u
#define DSTAR_HEADER_BYTES   41u
#define DSTAR_VOICE_BYTES    9u
#define DSTAR_FRAME_BYTES    12u
#define DSTAR_FRAME_BITS     96u
#define DSTAR_SUPERFRAME     21u       // frames from one data sync to the next
#define DSTAR_CALL_CHARS     14u       // a callsign, a slash, the four characters after it, a zero
#define DSTAR_TEXT_CHARS     20u
// The soft modem's patterns (rfHalAir.h): a 1 bit is the +3 symbol, a 0 bit the -3 one
#define DSTAR_SYNC_ID_HEADER 1u
#define DSTAR_SYNC_ID_DATA   2u
#define DSTAR_SYNC_SYMS_HEADER { 0xDD, 0xDD, 0xD5, 0xD7, 0xDD, 0xFF }   // 55 76 50 on the air
#define DSTAR_SYNC_SYMS_DATA   { 0x77, 0x77, 0x75, 0xDF, 0xD7, 0x7F }   // AA B4 68 on the air

typedef enum
{
	DSTAR_EV_NONE = 0,
	DSTAR_EV_HEADER,       // a header was read (hdr): a call starts
	DSTAR_EV_FRAME,        // a voice frame: frame's first nine bytes
	DSTAR_EV_END,          // the end pattern
	DSTAR_EV_LOST          // the signal is gone without one
} dstar_event_t;

typedef struct
{
	uint64_t reg;                          // the newest 64 bits, the last one in bit 0
	int8_t *soft;                          // the caller's: DSTAR_HEADER_SYMS, the header as it comes in
	uint16_t n;                            // bits taken of the header or the frame
	uint8_t state;
	uint8_t syncErrs;                      // of the frame sync the header follows
	uint8_t after;                         // a header that failed its check: bits until its first data sync is due
	uint8_t frame[DSTAR_FRAME_BYTES];
	uint8_t idx;                           // of the frame being taken: 0 has the data sync
	uint8_t misses;                        // data syncs missed in a row
	uint8_t noise;                         // rises with frames that are as good as random, falls with good ones
	bool open;                             // frames are given out
	uint8_t voiceErrs;                     // of the frame given out: bits corrected (4 in a word: more than it can)
	// The slow data
	uint8_t el[6];                         // the element being put together
	uint8_t sdHdr[DSTAR_HEADER_BYTES];     // the last bytes of header elements
	uint8_t sdHdrN;
	uint8_t textMask;
	char textIn[DSTAR_TEXT_CHARS];
	// What the call says
	bool hdrOk;
	uint8_t hdr[DSTAR_HEADER_BYTES];       // flags 3, RPT2 8, RPT1 8, UR 8, MY 8 + 4, CRC 2
	char text[DSTAR_TEXT_CHARS + 1u];      // empty until all of it came
	// Counts
	uint32_t headers;
	uint32_t headersBad;
	uint32_t frames;
	uint32_t syncs;
	uint32_t ends;
} dstar_rx_t;

void dstar_rx_init(dstar_rx_t *r, int8_t *headerSoft);
// Forget the call and search again
void dstar_rx_reset(dstar_rx_t *r);
// One symbol. sync: the soft modem found a pattern that ends with it
dstar_event_t dstar_rx_bit(dstar_rx_t *r, int8_t soft, bool sync);
bool dstar_rx_in_call(const dstar_rx_t *r);

// The names in a header, without the spaces at their ends
void dstar_header_my(const uint8_t *hdr, char out[DSTAR_CALL_CHARS]);
void dstar_header_ur(const uint8_t *hdr, char out[DSTAR_CALL_CHARS]);

// The header's parts, for the receiver and its test
uint16_t dstar_crc(const uint8_t *p, uint16_t n);
uint16_t dstar_header_air_index(uint16_t coded);          // where coded bit n (0 .. 659) is sent
bool dstar_header_decode(const int8_t soft[DSTAR_HEADER_SYMS], uint8_t hdr[DSTAR_HEADER_BYTES]);

// The transmitter: symbols for the HR-C6000's physical layer, four to a byte, the first one in the top bits; a 1 bit is
// the +3 symbol and a 0 bit the -3 one (the outer two of the chip's four levels, at D-STAR's 1200 Hz)
#define DSTAR_TX_IDLE        0xDDu     // 0101: the preamble, and what goes out before it
#define DSTAR_TX_START_BYTES (16u + (DSTAR_SYNC_BITS / 4u) + (DSTAR_HEADER_SYMS / 4u))   // 64 bits of preamble, sync, header
#define DSTAR_TX_FRAME_BYTES (DSTAR_FRAME_BITS / 4u)
#define DSTAR_TX_END_BYTES   12u

typedef struct
{
	uint8_t hdr[DSTAR_HEADER_BYTES];
	char text[DSTAR_TEXT_CHARS];           // the message, filled up with spaces
	uint8_t idx;                           // the next frame: 0 has the data sync
	bool textTurn;                         // this superframe's slow data: the message, else the header again
} dstar_tx_t;

// The names filled up with spaces: ur, rpt1 and rpt2 8 characters, my 8 and suffix 4. Through a repeater or a hotspot:
// rpt1 its callsign and module, rpt2 its gateway (the callsign and G)
void dstar_tx_init(dstar_tx_t *t, const char *ur, const char *rpt1, const char *rpt2, const char *my, const char *suffix, const char *text);
// A repeater's callsign in capitals, out of a text. inName: a channel's name, of which the first word that looks like a
// callsign is taken (4 to 7 letters and digits, a digit among them, a letter last: "R70" is none); else the whole text
// (3 to 7 letters and digits). False: there is none, and out is empty
bool dstar_rpt_call(const char *text, bool inName, char out[8]);
void dstar_tx_start(const dstar_tx_t *t, uint8_t out[DSTAR_TX_START_BYTES]);
void dstar_tx_frame(dstar_tx_t *t, const uint8_t voice[DSTAR_VOICE_BYTES], uint8_t out[DSTAR_TX_FRAME_BYTES]);
void dstar_tx_end(uint8_t out[DSTAR_TX_END_BYTES]);

#endif
