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

// D-STAR DV link layer (rfDstar.h). The constants are the published D-STAR standard's (the frame and data syncs, the end
// pattern, the K = 3 rate 1/2 code, the 24 column interleaver, the x^7 + x^4 + 1 scrambler, CRC-CCITT), as MMDVM
// hotspots use them; the code is our own.
#include "functions/rfDstar.h"
#include "functions/rfMbe2400.h"
#include <string.h>

// On the radio this file's code goes to the flash after the DMR vocoder (as rfCodec2.h's): there is no room before it
#if defined(STM32F405xx)
#define DSTAR_CODE           __attribute__((section(".hiconst.dstar")))
#else
#define DSTAR_CODE
#endif

#define SYNC_HEADER          0x557650u
#define SYNC_DATA            0xAAB468u
#define SYNC_MASK            0xFFFFFFu
#define END_PATTERN          0xAAAAAAAA135EuLL
#define END_MASK             0xFFFFFFFFFFFFuLL
#define END_ERRS             3u
#define HEADER_SYNC_ERRS     2u
#define DATA_SYNC_ERRS       3u        // where one is due
#define MISSES_MAX           3u        // data syncs in a row (1.3 s)
// Noise after a signal that stopped without the end pattern: the two Golay words of a random frame correct fewer than
// NOISY_ERRS bits together (4 a word that can't be corrected) one time in twenty
#define NOISY_ERRS           5u
#define NOISE_LOST           10u
#define NOISE_ENTRY          4u        // a call come into late starts here: two good frames before any is given out
#define VITERBI_STEPS        (DSTAR_HEADER_SYMS / 2u)

enum { ST_SEARCH = 0, ST_HEADER, ST_FRAMES };

static const uint8_t SD_SCRAMBLE[3] = { 0x70, 0x4F, 0x93 };   // the scrambler's first 24 bits

static DSTAR_CODE uint8_t errsOf(uint64_t x)
{
	uint8_t n = 0;

	while (x != 0u)
	{
		x &= (x - 1u);
		n++;
	}
	return n;
}

DSTAR_CODE uint16_t dstar_crc(const uint8_t *p, uint16_t n)
{
	uint16_t crc = 0xFFFFu;

	while (n-- != 0u)
	{
		crc ^= *p++;
		for (uint8_t k = 0; k < 8u; k++)
		{
			crc = (uint16_t)(((crc & 1u) != 0u) ? ((crc >> 1) ^ 0x8408u) : (crc >> 1));
		}
	}
	return (uint16_t) ~crc;
}

static DSTAR_CODE bool headerGood(const uint8_t *h)
{
	uint16_t crc = dstar_crc(h, DSTAR_HEADER_BYTES - 2u);

	return ((h[DSTAR_HEADER_BYTES - 2u] == (uint8_t) crc) && (h[DSTAR_HEADER_BYTES - 1u] == (uint8_t)(crc >> 8)));
}

// The interleaver writes the coded bits in rows of 24 and sends them by columns: the first 12 columns have 28 bits,
// the others 27
DSTAR_CODE uint16_t dstar_header_air_index(uint16_t coded)
{
	uint16_t col = (uint16_t)(coded % 24u);

	return (uint16_t)((coded / 24u) + ((col < 12u) ? (28u * col) : (336u + (27u * (col - 12u)))));
}

// Soft decision Viterbi over the code's four states (state: the last bit and, times two, the one before it). A coded
// pair is d + d1 + d2, then d + d2
DSTAR_CODE bool dstar_header_decode(const int8_t soft[DSTAR_HEADER_SYMS], uint8_t hdr[DSTAR_HEADER_BYTES])
{
	uint8_t from[(VITERBI_STEPS + 1u) / 2u];    // each step's four decisions: the older bit of the state before
	uint8_t scr[16];                            // the scrambler's 127 bits
	int32_t pm[4] = { 0, -100000, -100000, -100000 };
	uint8_t lfsr = 0x7Fu;

	memset(scr, 0, sizeof(scr));
	for (uint8_t i = 0; i < 127u; i++)
	{
		uint8_t b = (uint8_t)(((lfsr >> 6) ^ (lfsr >> 3)) & 1u);

		scr[i >> 3] |= (uint8_t)(b << (i & 7u));
		lfsr = (uint8_t)(((lfsr << 1) | b) & 0x7Fu);
	}
	memset(from, 0, sizeof(from));
	for (uint16_t t = 0; t < VITERBI_STEPS; t++)
	{
		int32_t v[2];
		int32_t nm[4];

		for (uint8_t k = 0; k < 2u; k++)
		{
			uint16_t at = dstar_header_air_index((uint16_t)((2u * t) + k));
			uint16_t s = (uint16_t)(at % 127u);

			v[k] = ((((scr[s >> 3] >> (s & 7u)) & 1u) != 0u) ? -soft[at] : soft[at]);
		}
		for (uint8_t ns = 0; ns < 4u; ns++)
		{
			uint8_t d = (ns & 1u);
			uint8_t d1 = (uint8_t)(ns >> 1);
			int32_t m[2];

			for (uint8_t d2 = 0; d2 < 2u; d2++)
			{
				m[d2] = pm[d1 | (d2 << 1)] + (((d ^ d1 ^ d2) != 0u) ? v[0] : -v[0]) + (((d ^ d2) != 0u) ? v[1] : -v[1]);
			}
			uint8_t best = (uint8_t)((m[1] > m[0]) ? 1u : 0u);

			nm[ns] = m[best];
			from[t >> 1] |= (uint8_t)(best << (ns + (((t & 1u) != 0u) ? 4u : 0u)));
		}
		memcpy(pm, nm, sizeof(pm));
	}

	// Back from state 0: two zeros end the header
	uint8_t st = 0;

	memset(hdr, 0, DSTAR_HEADER_BYTES);
	for (uint16_t t = VITERBI_STEPS; t-- > 0u; )
	{
		uint8_t d2 = (uint8_t)((from[t >> 1] >> (st + (((t & 1u) != 0u) ? 4u : 0u))) & 1u);

		if ((t < (8u * DSTAR_HEADER_BYTES)) && ((st & 1u) != 0u))
		{
			hdr[t >> 3] |= (uint8_t)(1u << (t & 7u));
		}
		st = (uint8_t)((st >> 1) | (d2 << 1));
	}
	return headerGood(hdr);
}

// n characters without the spaces at their end (nor anything a screen can't show)
static DSTAR_CODE uint8_t nameCopy(char *out, const uint8_t *in, uint8_t n)
{
	uint8_t len = 0;

	for (uint8_t i = 0; i < n; i++)
	{
		uint8_t c = (uint8_t)(in[i] & 0x7Fu);

		out[i] = (char)(((c > ' ') && (c < 0x7Fu)) ? c : ' ');
		if (out[i] != ' ')
		{
			len = (uint8_t)(i + 1u);
		}
	}
	out[len] = 0;
	return len;
}

DSTAR_CODE void dstar_header_my(const uint8_t *hdr, char out[DSTAR_CALL_CHARS])
{
	uint8_t n = nameCopy(out, &hdr[27], 8u);

	if (nameCopy(&out[n + 1u], &hdr[35], 4u) != 0u)
	{
		out[n] = '/';
	}
	else
	{
		out[n] = 0;
	}
}

DSTAR_CODE void dstar_header_ur(const uint8_t *hdr, char out[DSTAR_CALL_CHARS])
{
	(void) nameCopy(out, &hdr[19], 8u);
}

static DSTAR_CODE void slowDataReset(dstar_rx_t *r)
{
	r->sdHdrN = 0;
	r->textMask = 0;
}

DSTAR_CODE void dstar_rx_reset(dstar_rx_t *r)
{
	r->reg = 0;
	r->n = 0;
	r->state = ST_SEARCH;
	r->after = 0;
	r->hdrOk = false;
	r->open = false;
	r->text[0] = 0;
	slowDataReset(r);
}

DSTAR_CODE void dstar_rx_init(dstar_rx_t *r, int8_t *headerSoft)
{
	memset(r, 0, sizeof(*r));
	r->soft = headerSoft;
}

DSTAR_CODE bool dstar_rx_in_call(const dstar_rx_t *r)
{
	return ((r->state == ST_FRAMES) && r->open);
}

static DSTAR_CODE void framesStart(dstar_rx_t *r, uint8_t idx, bool known)
{
	r->state = ST_FRAMES;
	r->n = 0;
	r->idx = idx;
	r->misses = 0;
	r->noise = (known ? 0u : NOISE_ENTRY);
	r->open = known;
	r->after = 0;
	slowDataReset(r);
}

// Two frames' data: a type (and for the header how many bytes) and five bytes
static DSTAR_CODE void slowData(dstar_rx_t *r)
{
	uint8_t type = (uint8_t)(r->el[0] & 0xF0u);
	uint8_t low = (uint8_t)(r->el[0] & 0x0Fu);

	if ((type == 0x50u) && (low >= 1u) && (low <= 5u))
	{
		// The header's bytes in order, the last element with one: the last 41 that came are a header when they check
		memmove(&r->sdHdr[0], &r->sdHdr[low], (size_t)(DSTAR_HEADER_BYTES - low));
		memcpy(&r->sdHdr[DSTAR_HEADER_BYTES - low], &r->el[1], low);
		r->sdHdrN = (uint8_t)(((r->sdHdrN + low) > DSTAR_HEADER_BYTES) ? DSTAR_HEADER_BYTES : (r->sdHdrN + low));
		if ((r->sdHdrN == DSTAR_HEADER_BYTES) && headerGood(r->sdHdr))
		{
			memcpy(r->hdr, r->sdHdr, DSTAR_HEADER_BYTES);
			r->hdrOk = true;
			r->sdHdrN = 0;
		}
	}
	else if ((type == 0x40u) && (low < 4u))
	{
		memcpy(&r->textIn[5u * low], &r->el[1], 5u);
		r->textMask |= (uint8_t)(1u << low);
		if (r->textMask == 0x0Fu)
		{
			(void) nameCopy(r->text, (const uint8_t *) r->textIn, DSTAR_TEXT_CHARS);
			r->textMask = 0;
		}
	}
}

// A whole frame is in
static DSTAR_CODE dstar_event_t frameEnd(dstar_rx_t *r)
{
	uint16_t b[MBE2400_FIELDS];
	uint8_t e = mbe2400_frame_unpack(r->frame, b);
	uint8_t idx = r->idx;

	r->n = 0;
	r->idx = (uint8_t)((idx + 1u) % DSTAR_SUPERFRAME);
	r->voiceErrs = (uint8_t)(MBE2400_ERRS_C0(e) + MBE2400_ERRS_C1(e));
	if (r->voiceErrs >= NOISY_ERRS)
	{
		r->noise++;
	}
	else
	{
		r->noise = (uint8_t)((r->noise > 2u) ? (r->noise - 2u) : 0u);
	}
	if (idx == 0u)
	{
		if (errsOf((r->reg & SYNC_MASK) ^ SYNC_DATA) <= DATA_SYNC_ERRS)
		{
			r->misses = 0;
			r->syncs++;
		}
		else
		{
			r->misses++;
		}
	}
	if ((r->noise >= NOISE_LOST) || (r->misses >= MISSES_MAX))
	{
		bool was = r->open;

		dstar_rx_reset(r);
		return (was ? DSTAR_EV_LOST : DSTAR_EV_NONE);
	}
	if (r->noise == 0u)
	{
		r->open = true;
	}
	if (idx != 0u)
	{
		uint8_t half = (uint8_t)(((idx & 1u) != 0u) ? 0u : 3u);

		for (uint8_t i = 0; i < 3u; i++)
		{
			r->el[half + i] = (uint8_t)(r->frame[DSTAR_VOICE_BYTES + i] ^ SD_SCRAMBLE[i]);
		}
		if ((half != 0u) && r->open)
		{
			slowData(r);
		}
	}
	if (r->open == false)
	{
		return DSTAR_EV_NONE;
	}
	r->frames++;
	return DSTAR_EV_FRAME;
}

DSTAR_CODE dstar_event_t dstar_rx_bit(dstar_rx_t *r, int8_t soft, bool sync)
{
	uint8_t bit = (uint8_t)((soft >= 0) ? 1u : 0u);
	uint8_t he, de;

	r->reg = ((r->reg << 1) | bit);
	he = errsOf((r->reg & SYNC_MASK) ^ SYNC_HEADER);
	de = errsOf((r->reg & SYNC_MASK) ^ SYNC_DATA);

	// A header starts: searching, in place of a header whose sync was no better, or over frames that went bad
	if ((he <= HEADER_SYNC_ERRS) && ((r->state == ST_SEARCH) || ((r->state == ST_HEADER) && (he <= r->syncErrs)) ||
			((r->state == ST_FRAMES) && (he == 0u) && ((r->noise > NOISE_ENTRY) || (r->misses != 0u)))))
	{
		r->state = ST_HEADER;
		r->syncErrs = he;
		r->n = 0;
		return DSTAR_EV_NONE;
	}

	if (r->state == ST_HEADER)
	{
		r->soft[r->n++] = soft;
		if (r->n < DSTAR_HEADER_SYMS)
		{
			return DSTAR_EV_NONE;
		}
		if (dstar_header_decode(r->soft, r->hdr))
		{
			r->headers++;
			r->hdrOk = true;
			r->text[0] = 0;
			framesStart(r, 0, true);
			return DSTAR_EV_HEADER;
		}
		r->headersBad++;
		dstar_rx_reset(r);
		r->after = DSTAR_FRAME_BITS;           // the header is lost, not the call: its first data sync is 96 bits on
		return DSTAR_EV_NONE;
	}

	if (r->state == ST_SEARCH)
	{
		uint8_t allow = (uint8_t)(sync ? 1u : 0u);

		if ((r->after != 0u) && (--r->after == 0u))
		{
			allow = HEADER_SYNC_ERRS;
		}
		if (de <= allow)
		{
			r->hdrOk = false;
			r->text[0] = 0;
			r->syncs++;
			framesStart(r, 1u, false);
		}
		return DSTAR_EV_NONE;
	}

	// The frames
	if (errsOf((r->reg & END_MASK) ^ END_PATTERN) <= END_ERRS)
	{
		bool was = r->open;

		r->ends++;
		dstar_rx_reset(r);
		return (was ? DSTAR_EV_END : DSTAR_EV_NONE);
	}
	if (bit != 0u)
	{
		r->frame[r->n >> 3] |= (uint8_t)(1u << (r->n & 7u));
	}
	else
	{
		r->frame[r->n >> 3] &= (uint8_t) ~(1u << (r->n & 7u));
	}
	r->n++;
	if (r->n == DSTAR_FRAME_BITS)
	{
		return frameEnd(r);
	}
	if ((de == 0u) && (r->misses != 0u))
	{
		framesStart(r, 1u, false);             // a data sync where none is due, after one was missed: another signal
	}
	return DSTAR_EV_NONE;
}

// ---------------------------------------------------------------------------
// The transmitter
// ---------------------------------------------------------------------------
#define FLAG_REPEATER        0x40u     // flag 1: by way of a repeater (a hotspot refuses a header without it)
#define SD_FILLER            0x66u

static DSTAR_CODE void nameFill(uint8_t *out, const char *in, uint8_t n)
{
	uint8_t i = 0;

	for (; (i < n) && (in[i] != 0); i++)
	{
		out[i] = (uint8_t) in[i];
	}
	for (; i < n; i++)
	{
		out[i] = ' ';
	}
}

// Symbol at of out: 01 for a 1, 11 for a 0
static DSTAR_CODE void symPut(uint8_t *out, uint16_t at, uint8_t bit)
{
	uint8_t shift = (uint8_t)(6u - (2u * (at & 3u)));

	out[at >> 2] = (uint8_t)((out[at >> 2] & ~(3u << shift)) | (((bit != 0u) ? 1u : 3u) << shift));
}

// n bits of v, the top one first
static DSTAR_CODE void symPutWord(uint8_t *out, uint16_t at, uint64_t v, uint8_t n)
{
	while (n-- != 0u)
	{
		symPut(out, at++, (uint8_t)((v >> n) & 1u));
	}
}

DSTAR_CODE void dstar_tx_init(dstar_tx_t *t, const char *ur, const char *rpt1, const char *rpt2, const char *my, const char *suffix, const char *text)
{
	uint16_t crc;

	memset(t, 0, sizeof(*t));
	t->hdr[0] = FLAG_REPEATER;
	nameFill(&t->hdr[3], rpt2, 8u);
	nameFill(&t->hdr[11], rpt1, 8u);
	nameFill(&t->hdr[19], ur, 8u);
	nameFill(&t->hdr[27], my, 8u);
	nameFill(&t->hdr[35], suffix, 4u);
	crc = dstar_crc(t->hdr, DSTAR_HEADER_BYTES - 2u);
	t->hdr[DSTAR_HEADER_BYTES - 2u] = (uint8_t) crc;
	t->hdr[DSTAR_HEADER_BYTES - 1u] = (uint8_t)(crc >> 8);
	nameFill((uint8_t *) t->text, text, DSTAR_TEXT_CHARS);
}

// A letter (as a capital) or a digit, else 0
static DSTAR_CODE char callChar(char c)
{
	if ((c >= 'a') && (c <= 'z'))
	{
		return (char)(c - 'a' + 'A');
	}
	return ((((c >= 'A') && (c <= 'Z')) || ((c >= '0') && (c <= '9'))) ? c : 0);
}

DSTAR_CODE bool dstar_rpt_call(const char *text, bool inName, char out[8])
{
	const char *p = text;

	while (*p != 0)
	{
		uint8_t n = 0;
		bool digit = false;
		bool letter = false;       // the last character is one
		char c;

		for (; (c = callChar(*p)) != 0; p++)
		{
			letter = (c >= 'A');
			digit |= (letter == false);
			if (n < 7u)
			{
				out[n] = c;
			}
			if (n < 8u)
			{
				n++;               // 8: too long
			}
		}
		if ((n <= 7u) && (inName ? ((n >= 4u) && digit && letter) : ((n >= 3u) && (*p == 0))))
		{
			out[n] = 0;
			return true;
		}
		if ((inName == false) || (*p == 0))
		{
			break;
		}
		p++;                       // past what is between two words
	}
	out[0] = 0;
	return false;
}

DSTAR_CODE void dstar_tx_start(const dstar_tx_t *t, uint8_t out[DSTAR_TX_START_BYTES])
{
	uint8_t *air = &out[DSTAR_TX_START_BYTES - (DSTAR_HEADER_SYMS / 4u)];
	uint8_t d1 = 0;
	uint8_t d2 = 0;
	uint8_t lfsr = 0x7Fu;

	memset(out, DSTAR_TX_IDLE, DSTAR_TX_START_BYTES);
	symPutWord(out, 64u, SYNC_HEADER, DSTAR_SYNC_BITS);

	// The code (two zeros end it), interleaved
	for (uint16_t n = 0; n < VITERBI_STEPS; n++)
	{
		uint8_t d = (uint8_t)((n < (8u * DSTAR_HEADER_BYTES)) ? ((t->hdr[n >> 3] >> (n & 7u)) & 1u) : 0u);

		symPut(air, dstar_header_air_index((uint16_t)(2u * n)), (uint8_t)(d ^ d1 ^ d2));
		symPut(air, dstar_header_air_index((uint16_t)((2u * n) + 1u)), (uint8_t)(d ^ d2));
		d2 = d1;
		d1 = d;
	}
	// The scrambler: a 1 turns the symbol's sign (its upper bit) over
	for (uint16_t i = 0; i < DSTAR_HEADER_SYMS; i++)
	{
		uint8_t b = (uint8_t)(((lfsr >> 6) ^ (lfsr >> 3)) & 1u);

		lfsr = (uint8_t)(((lfsr << 1) | b) & 0x7Fu);
		air[i >> 2] ^= (uint8_t)(b << (7u - (2u * (i & 3u))));
	}
}

// The slow data of one superframe is ten 6-byte elements: the message's four, or the header's nine (for who came in
// late), the rest filler
static DSTAR_CODE uint8_t slowDataByte(const dstar_tx_t *t, uint8_t at)
{
	uint8_t el = (uint8_t)(at / 6u);
	uint8_t k = (uint8_t)(at % 6u);

	if (t->textTurn)
	{
		if (el < 4u)
		{
			return (uint8_t)((k == 0u) ? (0x40u + el) : (uint8_t) t->text[(5u * el) + k - 1u]);
		}
	}
	else if (el < 9u)
	{
		uint8_t n = (uint8_t)((el < 8u) ? 5u : 1u);

		if (k == 0u)
		{
			return (uint8_t)(0x50u + n);
		}
		if (k <= n)
		{
			return t->hdr[(5u * el) + k - 1u];
		}
	}
	return SD_FILLER;
}

DSTAR_CODE void dstar_tx_frame(dstar_tx_t *t, const uint8_t voice[DSTAR_VOICE_BYTES], uint8_t out[DSTAR_TX_FRAME_BYTES])
{
	for (uint16_t i = 0; i < (8u * DSTAR_VOICE_BYTES); i++)
	{
		symPut(out, i, (uint8_t)((voice[i >> 3] >> (i & 7u)) & 1u));
	}
	if (t->idx == 0u)
	{
		symPutWord(out, (8u * DSTAR_VOICE_BYTES), SYNC_DATA, DSTAR_SYNC_BITS);
		t->textTurn = (t->textTurn == false);
	}
	else
	{
		for (uint8_t k = 0; k < 3u; k++)
		{
			uint8_t v = (uint8_t)(slowDataByte(t, (uint8_t)((3u * (t->idx - 1u)) + k)) ^ SD_SCRAMBLE[k]);

			for (uint8_t b = 0; b < 8u; b++)
			{
				symPut(out, (uint16_t)((8u * (DSTAR_VOICE_BYTES + k)) + b), (uint8_t)((v >> b) & 1u));
			}
		}
	}
	t->idx = (uint8_t)((t->idx + 1u) % DSTAR_SUPERFRAME);
}

DSTAR_CODE void dstar_tx_end(uint8_t out[DSTAR_TX_END_BYTES])
{
	symPutWord(out, 0, END_PATTERN, 48u);
}
