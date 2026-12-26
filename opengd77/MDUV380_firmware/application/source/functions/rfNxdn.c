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

// NXDN frames (rfNxdn.h). The constants are the published NXDN Common Air Interface's (the frame sync word, the LICH
// layout, the K = 5 rate 1/2 code and its punctures, the SACCH and FACCH1 interleaves, CRC6 and CRC12, the PN9
// scrambler's sign pattern), as MMDVM hotspots use them; the code is our own.
#include "functions/rfNxdn.h"
#include "functions/rfFecGolay.h"
#include <string.h>

const uint8_t nxdn_fsw[3] = { 0xCD, 0xF5, 0x90 };

// The scrambler's sign flips over a frame (a 1 in a symbol's first bit turns +3 to -3, +1 to -1)
static const uint8_t SCRAMBLER[NXDN_FRAME_BYTES] = {
	0x00, 0x00, 0x00, 0x82, 0xA0, 0x88, 0x8A, 0x00, 0xA2, 0xA8, 0x82, 0x8A, 0x82, 0x02, 0x20, 0x08,
	0x8A, 0x20, 0xAA, 0xA2, 0x82, 0x08, 0x22, 0x8A, 0xAA, 0x08, 0x28, 0x88, 0x28, 0x28, 0x00, 0x0A,
	0x02, 0x82, 0x20, 0x28, 0x82, 0x2A, 0xAA, 0x20, 0x22, 0x80, 0xA8, 0x8A, 0x08, 0xA0, 0xAA, 0x02 };

#define LICH_AT       20u      // bit offsets in a frame
#define SACCH_AT      36u
#define FACCH1_AT     96u
#define FACCH1_BITS   144u
#define VCH_AT_BYTE   12u
#define ERASED        2u       // a punctured bit, for the decoder

static inline uint8_t bitGet(const uint8_t *p, uint16_t i)
{
	return (uint8_t)((p[i >> 3] >> (7u - (i & 7u))) & 1u);
}

static inline void bitPut(uint8_t *p, uint16_t i, uint8_t b)
{
	uint8_t m = (uint8_t)(0x80u >> (i & 7u));

	if (b)
	{
		p[i >> 3] |= m;
	}
	else
	{
		p[i >> 3] &= (uint8_t)~m;
	}
}

// CRC over n bits (first bit first), width bits wide: shifted out at the top, the polynomial in when the bit in and the
// bit out differ
static uint16_t crcBits(const uint8_t *in, uint16_t n, uint16_t init, uint16_t poly, uint8_t width)
{
	uint16_t crc = init;
	uint16_t top = (uint16_t)(1u << (width - 1u));

	for (uint16_t i = 0; i < n; i++)
	{
		uint8_t out = ((crc & top) != 0u) ? 1u : 0u;

		crc = (uint16_t)(crc << 1);
		if (bitGet(in, i) ^ out)
		{
			crc ^= poly;
		}
	}
	return (uint16_t)(crc & ((1u << width) - 1u));
}

// The K = 5 rate 1/2 code: g1 = d + d3 + d4, g2 = d + d1 + d2 + d4 (d1 the bit before d), g1 first. The state holds
// d1 in bit 0 ... d4 in bit 3
static inline uint8_t convOut(uint8_t s, uint8_t d)
{
	uint8_t g1 = (uint8_t)(d ^ ((s >> 2) & 1u) ^ ((s >> 3) & 1u));
	uint8_t g2 = (uint8_t)(d ^ (s & 1u) ^ ((s >> 1) & 1u) ^ ((s >> 3) & 1u));

	return (uint8_t)((g1 << 1) | g2);
}

static void convEncode(const uint8_t *in, uint16_t nbits, uint8_t *out)
{
	uint8_t s = 0;

	for (uint16_t i = 0; i < nbits; i++)
	{
		uint8_t d = bitGet(in, i);
		uint8_t g = convOut(s, d);

		bitPut(out, (uint16_t)(2u * i), (uint8_t)(g >> 1));
		bitPut(out, (uint16_t)((2u * i) + 1u), (uint8_t)(g & 1u));
		s = (uint8_t)(((s << 1) | d) & 0x0Fu);
	}
}

// Viterbi over nbits steps (the last four the zero tail: it ends in state 0). coded: 2 x nbits values, 0, 1 or ERASED.
// The decisions are kept here, not on the caller's stack (the receive side runs in one task)
#define VIT_MAX_STEPS 96u
static uint16_t vitDecisions[VIT_MAX_STEPS];

static void viterbi(const uint8_t *coded, uint16_t nbits, uint8_t *out)
{
	uint16_t pm[16];
	uint16_t nm[16];

	pm[0] = 0;
	for (uint8_t s = 1; s < 16u; s++)
	{
		pm[s] = 0x3FFFu;
	}
	for (uint16_t t = 0; t < nbits; t++)
	{
		uint8_t c1 = coded[2u * t];
		uint8_t c2 = coded[(2u * t) + 1u];
		uint16_t dec = 0;

		for (uint8_t ns = 0; ns < 16u; ns++)
		{
			uint8_t d = (uint8_t)(ns & 1u);
			uint16_t m[2];

			for (uint8_t x = 0; x < 2u; x++)
			{
				uint8_t s = (uint8_t)((ns >> 1) | (x << 3));   // the state before: d4 (dropped now) is x
				uint8_t g = convOut(s, d);

				m[x] = pm[s];
				if ((c1 != ERASED) && (c1 != (g >> 1)))
				{
					m[x]++;
				}
				if ((c2 != ERASED) && (c2 != (g & 1u)))
				{
					m[x]++;
				}
			}
			if (m[1] < m[0])
			{
				dec |= (uint16_t)(1u << ns);
				nm[ns] = m[1];
			}
			else
			{
				nm[ns] = m[0];
			}
		}
		vitDecisions[t] = dec;
		memcpy(pm, nm, sizeof(pm));
	}

	uint8_t s = 0;

	for (uint16_t t = nbits; t-- > 0u;)
	{
		bitPut(out, t, (uint8_t)(s & 1u));
		s = (uint8_t)((s >> 1) | (((vitDecisions[t] >> s) & 1u) << 3));
	}
}

static inline uint16_t sacchAt(uint16_t i)
{
	return (uint16_t)(SACCH_AT + ((i % 12u) * 5u) + (i / 12u));
}

static inline uint16_t facch1At(uint8_t half, uint16_t i)
{
	return (uint16_t)(FACCH1_AT + (half ? FACCH1_BITS : 0u) + ((i % 16u) * 9u) + (i / 16u));
}

void nxdn_fsw_put(uint8_t *frame)
{
	frame[0] = nxdn_fsw[0];
	frame[1] = nxdn_fsw[1];
	frame[2] = (uint8_t)((frame[2] & 0x0Fu) | nxdn_fsw[2]);
}

void nxdn_scramble(uint8_t *frame)
{
	for (uint8_t k = 0; k < NXDN_FRAME_BYTES; k++)
	{
		frame[k] ^= SCRAMBLER[k];
	}
}

// The even parity over the top four bits. MMDVM sets the parity bit only for 0x8x and 0xBx (where the two agree for
// conventional traffic, RDCH): either is taken
static uint8_t lichParity(uint8_t lich)
{
	uint8_t t = (uint8_t)(lich >> 4);

	t ^= (uint8_t)(t >> 2);
	t ^= (uint8_t)(t >> 1);
	return (uint8_t)(t & 1u);
}

static bool lichRead(const uint8_t *frame, uint8_t *lich, uint8_t *checkErrs)
{
	uint8_t v = 0;
	uint8_t e = 0;

	for (uint8_t i = 0; i < 8u; i++)
	{
		v = (uint8_t)((v << 1) | bitGet(frame, (uint16_t)(LICH_AT + (2u * i))));
		e = (uint8_t)(e + (bitGet(frame, (uint16_t)(LICH_AT + (2u * i) + 1u)) ^ 1u));
	}
	*lich = v;
	*checkErrs = e;

	uint8_t top = (uint8_t)(v & 0xF0u);
	uint8_t mmdvm = (uint8_t)(((top == 0x80u) || (top == 0xB0u)) ? 1u : 0u);

	return (((v & 1u) == lichParity(v)) || ((v & 1u) == mmdvm));
}

bool nxdn_lich_decode(const uint8_t *frame, nxdn_lich_t *l)
{
	uint8_t v;
	uint8_t e;

	if ((lichRead(frame, &v, &e) == false) || (e > 2u))
	{
		return false;
	}
	l->rfct = (uint8_t)(v >> 6);
	l->usc = (uint8_t)((v >> 4) & 3u);
	l->opt = (uint8_t)((v >> 2) & 3u);
	l->dir = (uint8_t)((v >> 1) & 1u);
	return true;
}

void nxdn_lich_encode(uint8_t *frame, const nxdn_lich_t *l)
{
	uint8_t v = (uint8_t)(((l->rfct & 3u) << 6) | ((l->usc & 3u) << 4) | ((l->opt & 3u) << 2) | ((l->dir & 1u) << 1));

	v |= lichParity(v);
	for (uint8_t i = 0; i < 8u; i++)
	{
		bitPut(frame, (uint16_t)(LICH_AT + (2u * i)), (uint8_t)((v >> (7u - i)) & 1u));
		bitPut(frame, (uint16_t)(LICH_AT + (2u * i) + 1u), 1u);
	}
}

bool nxdn_head_ok(const uint8_t *head)
{
	uint8_t h[5];
	uint8_t v;
	uint8_t e;

	for (uint8_t k = 0; k < 5u; k++)
	{
		h[k] = (uint8_t)(head[k] ^ SCRAMBLER[k]);
	}
	if ((lichRead(h, &v, &e) == false) || (e != 0u))
	{
		return false;
	}
	uint8_t rfct = (uint8_t)(v >> 6);
	uint8_t usc = (uint8_t)((v >> 4) & 3u);

	return (((rfct == NXDN_RFCT_RDCH) || (rfct == NXDN_RFCT_RTCH)) &&
			((usc == NXDN_USC_SACCH_NS) || (usc == NXDN_USC_SACCH_SS)));
}

bool nxdn_sacch_decode(const uint8_t *frame, nxdn_sacch_t *s)
{
	uint8_t coded[72];
	uint8_t out[5];
	uint16_t n = 0;

	for (uint16_t k = 0; k < 72u; k++)
	{
		// The punctured code's bit i sits at sacchAt(i); bits 5, 11, ... of the code were left out
		coded[k] = ((k % 6u) == 5u) ? ERASED : bitGet(frame, sacchAt(n++));
	}
	memset(out, 0, sizeof(out));
	viterbi(coded, 36u, out);

	uint16_t crc = 0;

	for (uint8_t i = 0; i < 6u; i++)
	{
		crc = (uint16_t)((crc << 1) | bitGet(out, (uint16_t)(26u + i)));
	}
	if (crcBits(out, 26u, 0x3Fu, 0x27u, 6u) != crc)
	{
		return false;
	}
	s->sr = (uint8_t)(out[0] >> 6);
	s->ran = (uint8_t)(out[0] & 0x3Fu);
	memset(s->data, 0, sizeof(s->data));
	for (uint8_t i = 0; i < 18u; i++)
	{
		bitPut(s->data, i, bitGet(out, (uint16_t)(8u + i)));
	}
	return true;
}

void nxdn_sacch_encode(uint8_t *frame, const nxdn_sacch_t *s)
{
	uint8_t in[5];
	uint8_t coded[9];
	uint16_t n = 0;

	memset(in, 0, sizeof(in));
	in[0] = (uint8_t)(((s->sr & 3u) << 6) | (s->ran & 0x3Fu));
	for (uint8_t i = 0; i < 18u; i++)
	{
		bitPut(in, (uint16_t)(8u + i), bitGet(s->data, i));
	}
	uint16_t crc = crcBits(in, 26u, 0x3Fu, 0x27u, 6u);

	for (uint8_t i = 0; i < 6u; i++)
	{
		bitPut(in, (uint16_t)(26u + i), (uint8_t)((crc >> (5u - i)) & 1u));
	}
	convEncode(in, 36u, coded);      // bits 32..35 the zero tail
	for (uint16_t k = 0; k < 72u; k++)
	{
		if ((k % 6u) != 5u)
		{
			bitPut(frame, sacchAt(n++), bitGet(coded, k));
		}
	}
}

bool nxdn_facch1_decode(const uint8_t *frame, uint8_t half, uint8_t l3[NXDN_L3_BYTES])
{
	static uint8_t coded[192];
	uint8_t out[12];
	uint16_t n = 0;

	for (uint16_t k = 0; k < 192u; k++)
	{
		coded[k] = ((k % 4u) == 1u) ? ERASED : bitGet(frame, facch1At(half, n++));
	}
	memset(out, 0, sizeof(out));
	viterbi(coded, 96u, out);

	uint16_t crc = 0;

	for (uint8_t i = 0; i < 12u; i++)
	{
		crc = (uint16_t)((crc << 1) | bitGet(out, (uint16_t)(80u + i)));
	}
	if (crcBits(out, 80u, 0x0FFFu, 0x080Fu, 12u) != crc)
	{
		return false;
	}
	memcpy(l3, out, NXDN_L3_BYTES);
	return true;
}

void nxdn_facch1_encode(uint8_t *frame, uint8_t half, const uint8_t l3[NXDN_L3_BYTES])
{
	uint8_t in[12];
	uint8_t coded[24];
	uint16_t n = 0;

	memset(in, 0, sizeof(in));
	memcpy(in, l3, NXDN_L3_BYTES);
	uint16_t crc = crcBits(in, 80u, 0x0FFFu, 0x080Fu, 12u);

	for (uint8_t i = 0; i < 12u; i++)
	{
		bitPut(in, (uint16_t)(80u + i), (uint8_t)((crc >> (11u - i)) & 1u));
	}
	convEncode(in, 96u, coded);      // bits 92..95 the zero tail
	for (uint16_t k = 0; k < 192u; k++)
	{
		if ((k % 4u) != 1u)
		{
			bitPut(frame, facch1At(half, n++), bitGet(coded, k));
		}
	}
}

void nxdn_vch_get(const uint8_t *frame, uint8_t n, uint8_t vch[NXDN_VCH_BYTES])
{
	memcpy(vch, &frame[VCH_AT_BYTE + (n * NXDN_VCH_BYTES)], NXDN_VCH_BYTES);
}

// Where the 36 dibits of a voice channel go (DMR's interleaving, as dmr_codec/codec.c initFrame() has it): 0 .. 23 the first
// code word, 24 .. 47 the second, 48 and up the bits without a code. A dibit's high bit, its low bit
static const uint8_t VCH_HI[36] = {
	23, 34, 22, 33, 21, 32, 20, 31, 19, 30, 18, 29, 17, 28, 16, 27, 15, 26, 14, 25, 13, 24, 12, 58, 11, 57, 10, 56, 9, 55, 8, 54, 7, 53, 6, 52
};
static const uint8_t VCH_LO[36] = {
	5, 51, 4, 50, 3, 49, 2, 48, 1, 85, 0, 84, 46, 83, 45, 82, 44, 81, 43, 80, 42, 79, 41, 78, 40, 77, 39, 76, 38, 75, 37, 74, 36, 73, 35, 72
};

uint8_t nxdn_vch_errs(const uint8_t vch[NXDN_VCH_BYTES], bool *lost)
{
	uint32_t c0 = 0;
	uint32_t c1 = 0;
	uint16_t data;
	uint16_t pr;
	int e0;
	int e1;

	for (uint8_t k = 0; k < 36u; k++)
	{
		uint8_t at[2] = { VCH_HI[k], VCH_LO[k] };

		for (uint8_t b = 0; b < 2u; b++)
		{
			uint32_t v = bitGet(vch, (uint16_t)((2u * k) + b));

			if (at[b] < 24u)
			{
				c0 |= (v << at[b]);
			}
			else if (at[b] < 47u)
			{
				c1 |= (v << (at[b] - 24u));
			}
		}
	}
	e0 = fec_golay24_decode(c0, &data);
	*lost = (e0 < 0);
	if (e0 < 0)
	{
		return 4u;                  // four or more in the first word: the second can't be read without it
	}
	// The second word is scrambled with a sequence made from the first one's data
	pr = (uint16_t)(data << 4);
	for (int i = 22; i >= 0; i--)
	{
		pr = (uint16_t)((pr * 173u) + 13849u);
		c1 ^= ((uint32_t)(pr >> 15) << i);
	}
	e1 = fec_golay23_decode(c1, &data);
	return (uint8_t)(e0 + ((e1 < 0) ? 3 : e1));
}

bool nxdn_vch_is_bad(const uint8_t vch[NXDN_VCH_BYTES])
{
	bool lost;
	uint8_t errs = nxdn_vch_errs(vch, &lost);

	return (lost || (errs >= 6u));
}

void nxdn_vch_put(uint8_t *frame, uint8_t n, const uint8_t vch[NXDN_VCH_BYTES])
{
	memcpy(&frame[VCH_AT_BYTE + (n * NXDN_VCH_BYTES)], vch, NXDN_VCH_BYTES);
}

// Layer 3: message type (low six bits of byte 0), CC option (byte 1), call type (top three bits of byte 2: 001 a
// group (conference) call, 1xx a unit), source unit ID (bytes 3-4), destination (bytes 5-6), cipher (byte 7)
bool nxdn_call_parse(const uint8_t *l3, nxdn_call_t *c)
{
	uint8_t type = (uint8_t)(l3[0] & 0x3Fu);

	if ((type != NXDN_MSG_VCALL) && (type != NXDN_MSG_TX_REL))
	{
		return false;
	}
	c->type = type;
	c->group = ((l3[2] & 0x80u) == 0u);
	c->src = (uint16_t)((l3[3] << 8) | l3[4]);
	c->dst = (uint16_t)((l3[5] << 8) | l3[6]);
	c->rate = (uint8_t)(l3[2] & 7u);
	return true;
}

void nxdn_call_build(uint8_t l3[NXDN_L3_BYTES], const nxdn_call_t *c)
{
	memset(l3, 0, NXDN_L3_BYTES);
	l3[0] = (uint8_t)(c->type & 0x3Fu);
	l3[2] = (uint8_t)((c->group ? 0x20u : 0x80u) | (c->rate & 7u));   // voice call option: half duplex, the rate
	l3[3] = (uint8_t)(c->src >> 8);
	l3[4] = (uint8_t)c->src;
	l3[5] = (uint8_t)(c->dst >> 8);
	l3[6] = (uint8_t)c->dst;
}

void nxdn_sf_get(const uint8_t *l3, uint8_t sr, uint8_t data[3])
{
	uint16_t at = (uint16_t)((3u - (sr & 3u)) * 18u);

	memset(data, 0, 3);
	for (uint8_t i = 0; i < 18u; i++)
	{
		bitPut(data, i, bitGet(l3, (uint16_t)(at + i)));
	}
}

void nxdn_sf_put(uint8_t *l3, uint8_t sr, const uint8_t data[3])
{
	uint16_t at = (uint16_t)((3u - (sr & 3u)) * 18u);

	for (uint8_t i = 0; i < 18u; i++)
	{
		bitPut(l3, (uint16_t)(at + i), bitGet(data, i));
	}
}

void nxdn_build_control(uint8_t *frame, uint8_t ran, const uint8_t l3[NXDN_L3_BYTES])
{
	static const uint8_t SACCH_IDLE[3] = { NXDN_MSG_IDLE, 0x00, 0x00 };
	nxdn_lich_t l = { NXDN_RFCT_RDCH, NXDN_USC_SACCH_NS, NXDN_OPT_FACCH, NXDN_DIR_INBOUND };
	nxdn_sacch_t s;

	memset(frame, 0, NXDN_FRAME_BYTES);
	nxdn_fsw_put(frame);
	nxdn_lich_encode(frame, &l);
	s.sr = NXDN_SR_SINGLE;
	s.ran = ran;
	memcpy(s.data, SACCH_IDLE, sizeof(s.data));
	nxdn_sacch_encode(frame, &s);
	nxdn_facch1_encode(frame, 0u, l3);
	nxdn_facch1_encode(frame, 1u, l3);
	nxdn_scramble(frame);
}

void nxdn_build_voice(uint8_t *frame, uint8_t ran, uint8_t sr, const uint8_t l3[NXDN_L3_BYTES])
{
	nxdn_lich_t l = { NXDN_RFCT_RDCH, NXDN_USC_SACCH_SS, NXDN_OPT_NONE, NXDN_DIR_INBOUND };
	nxdn_sacch_t s;

	frame[2] &= 0x0Fu;
	nxdn_fsw_put(frame);
	nxdn_lich_encode(frame, &l);
	s.sr = sr;
	s.ran = ran;
	nxdn_sf_get(l3, sr, s.data);
	nxdn_sacch_encode(frame, &s);
	nxdn_scramble(frame);
}

void nxdn_build_between(uint8_t *frame, uint8_t ran, uint8_t sr, const uint8_t l3[NXDN_L3_BYTES])
{
	nxdn_lich_t l = { NXDN_RFCT_RDCH, NXDN_USC_SACCH_IDLE, NXDN_OPT_FACCH, NXDN_DIR_INBOUND };
	nxdn_sacch_t s;

	memset(frame, 0, NXDN_FRAME_BYTES);
	nxdn_fsw_put(frame);
	nxdn_lich_encode(frame, &l);
	s.sr = sr;
	s.ran = ran;
	nxdn_sf_get(l3, sr, s.data);
	nxdn_sacch_encode(frame, &s);
	nxdn_facch1_encode(frame, 0u, l3);
	nxdn_facch1_encode(frame, 1u, l3);
	nxdn_scramble(frame);
}
