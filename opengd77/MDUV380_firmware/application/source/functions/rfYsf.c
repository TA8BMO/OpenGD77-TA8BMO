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

// System Fusion frames (rfYsf.h). The constants are the published YSF air interface's (sync, FICH and CSD layout,
// Golay(24,12), the CRC, the K = 5 rate 1/2 code, the interleavers, the whitening sequence), as
// tools/allmode/gen_test_frames.py has them; the code is our own.
#include "functions/rfYsf.h"
#include <string.h>

const uint8_t ysf_sync[5] = { 0xD4, 0x71, 0xC9, 0x63, 0x4D };

static const uint8_t WHITEN[20] = { 0x93, 0xD7, 0x51, 0x21, 0x9C, 0x2F, 0x6C, 0xD0, 0xEF, 0x0F,
                                    0xF8, 0x3D, 0xF1, 0x73, 0x20, 0x94, 0xED, 0x1E, 0x7C, 0xD8 };

// Golay(24,12): codeword = data << 12 | parity, the parity of data bit i is GOLAY_P[i]
static const uint16_t GOLAY_P[12] = { 0x8EB, 0x93E, 0xA97, 0xDC6, 0x367, 0x6CD, 0xD99, 0x3DA, 0x7B4, 0xF68, 0x63B, 0xC75 };

#define FICH_BIT0       40u      // after the sync
#define PAYLOAD_BIT0    240u     // after the FICH
#define BLOCK_BITS      144u     // the payload's five blocks: 18 bytes each
#define DCH_BITS        40u      // V/D mode 2: each block's data channel piece, then its voice channel
#define CSD_BITS        72u      // header and terminator: each block's CSD1 piece, then its CSD2 piece
#define VCH_BITS        104u

static inline uint8_t bitGet(const uint8_t *b, uint32_t i)
{
	return (uint8_t)((b[i >> 3] >> (7u - (i & 7u))) & 1u);
}

static inline void bitPut(uint8_t *b, uint32_t i, uint8_t v)
{
	uint8_t m = (uint8_t)(0x80u >> (i & 7u));

	if (v)
	{
		b[i >> 3] |= m;
	}
	else
	{
		b[i >> 3] &= (uint8_t)~m;
	}
}

static uint8_t popcount16(uint32_t x)
{
	return (uint8_t)__builtin_popcount(x);
}

// CRC-16/CCITT (0x1021), starting at 0, inverted; high byte first after the data
static uint16_t crc16(const uint8_t *d, uint8_t n)
{
	uint16_t crc = 0;

	for (uint8_t i = 0; i < n; i++)
	{
		crc ^= (uint16_t)(d[i] << 8);
		for (uint8_t k = 0; k < 8u; k++)
		{
			crc = (crc & 0x8000u) ? (uint16_t)((crc << 1) ^ 0x1021u) : (uint16_t)(crc << 1);
		}
	}
	return (uint16_t)~crc;
}

static bool crcCheck(const uint8_t *d, uint8_t n)
{
	uint16_t crc = crc16(d, n);

	return (d[n] == (uint8_t)(crc >> 8)) && (d[n + 1u] == (uint8_t)crc);
}

static void crcAdd(uint8_t *d, uint8_t n)
{
	uint16_t crc = crc16(d, n);

	d[n] = (uint8_t)(crc >> 8);
	d[n + 1u] = (uint8_t)crc;
}

// ---------------------------------------------------------------------------
// Golay(24,12)
// ---------------------------------------------------------------------------
static uint16_t golayMul(uint16_t v, const uint16_t *m)
{
	uint16_t r = 0;

	for (uint8_t i = 0; i < 12u; i++)
	{
		if (v & (1u << i))
		{
			r ^= m[i];
		}
	}
	return r;
}

static uint16_t golayPinv[12];
static bool golayPinvReady = false;

// The parity matrix's inverse (Gauss-Jordan over GF(2)): (d x P) x Pinv = d
static void golayPinvMake(void)
{
	uint16_t l[12];
	uint16_t r[12];

	for (uint8_t i = 0; i < 12u; i++)
	{
		l[i] = GOLAY_P[i];
		r[i] = (uint16_t)(1u << i);
	}
	for (uint8_t c = 0; c < 12u; c++)
	{
		uint8_t p = c;

		while ((p < 12u) && ((l[p] & (1u << c)) == 0u))
		{
			p++;
		}
		if (p == 12u)
		{
			return;   // not invertible: can't be (the code's distance is 8), the 3 error search is then left out
		}
		uint16_t t = l[p]; l[p] = l[c]; l[c] = t;
		t = r[p]; r[p] = r[c]; r[c] = t;
		for (uint8_t k = 0; k < 12u; k++)
		{
			if ((k != c) && (l[k] & (1u << c)))
			{
				l[k] ^= l[c];
				r[k] ^= r[c];
			}
		}
	}
	memcpy(golayPinv, r, sizeof(golayPinv));
	golayPinvReady = true;
}

static uint32_t golayEncode(uint16_t d)
{
	d &= 0xFFFu;
	return ((uint32_t)d << 12) | golayMul(d, GOLAY_P);
}

// Up to three errors in the 24 bits corrected; false for more (seen)
static bool golayDecode(uint32_t w, uint16_t *data)
{
	uint16_t d = (uint16_t)((w >> 12) & 0xFFFu);
	uint16_t s = (uint16_t)(golayMul(d, GOLAY_P) ^ (w & 0xFFFu));

	if (popcount16(s) <= 3u)
	{
		*data = d;                                      // the errors are in the parity only
		return true;
	}
	for (uint8_t i = 0; i < 12u; i++)
	{
		if (popcount16(s ^ GOLAY_P[i]) <= 2u)
		{
			*data = (uint16_t)(d ^ (1u << i));          // one data bit, two parity bits at most
			return true;
		}
	}
	if (golayPinvReady == false)
	{
		golayPinvMake();
	}
	if (golayPinvReady)
	{
		for (int8_t j = -1; j < 12; j++)                // two or three data bits, one parity bit at most
		{
			uint16_t ep = (j < 0) ? 0u : (uint16_t)(1u << j);
			uint16_t ed = golayMul((uint16_t)(s ^ ep), golayPinv);

			if ((popcount16(ed) + popcount16(ep)) <= 3u)
			{
				*data = (uint16_t)(d ^ ed);
				return true;
			}
		}
	}
	return false;
}

// ---------------------------------------------------------------------------
// The rate 1/2, K = 5 code: G1 = 1 + D^3 + D^4, G2 = 1 + D + D^2 + D^4. The state's bit 0 is the newest input
// ---------------------------------------------------------------------------
static void convEncode(const uint8_t *in, uint16_t nBits, uint8_t *out)
{
	uint8_t s = 0;

	for (uint16_t i = 0; i < nBits; i++)
	{
		uint8_t b = bitGet(in, i);
		uint8_t g1 = (uint8_t)(b ^ ((s >> 2) & 1u) ^ ((s >> 3) & 1u));
		uint8_t g2 = (uint8_t)(b ^ (s & 1u) ^ ((s >> 1) & 1u) ^ ((s >> 3) & 1u));

		bitPut(out, 2u * i, g1);
		bitPut(out, (2u * i) + 1u, g2);
		s = (uint8_t)(((s << 1) | b) & 0x0Fu);
	}
}

#define VIT_STEPS_MAX   180u

// Hard decision Viterbi over nSteps bit pairs; the code ends in state 0 (four zero tail bits)
static void viterbiDecode(const uint8_t *in, uint16_t nSteps, uint8_t *out)
{
	uint16_t dec[VIT_STEPS_MAX];
	uint16_t m[16];
	uint16_t nm[16];

	for (uint8_t i = 0; i < 16u; i++)
	{
		m[i] = (i == 0u) ? 0u : 0x3FFFu;
	}
	for (uint16_t t = 0; t < nSteps; t++)
	{
		uint8_t r1 = bitGet(in, 2u * t);
		uint8_t r2 = bitGet(in, (2u * t) + 1u);
		uint16_t d = 0;

		for (uint8_t ns = 0; ns < 16u; ns++)
		{
			uint8_t b = (uint8_t)(ns & 1u);
			uint16_t best = 0xFFFFu;

			for (uint8_t x = 0; x < 2u; x++)
			{
				uint8_t ps = (uint8_t)((ns >> 1) | (x << 3));
				uint8_t g1 = (uint8_t)(b ^ ((ps >> 2) & 1u) ^ ((ps >> 3) & 1u));
				uint8_t g2 = (uint8_t)(b ^ (ps & 1u) ^ ((ps >> 1) & 1u) ^ ((ps >> 3) & 1u));
				uint16_t mt = (uint16_t)(m[ps] + (g1 != r1) + (g2 != r2));

				if (mt < best)
				{
					best = mt;
					if (x)
					{
						d |= (uint16_t)(1u << ns);
					}
				}
			}
			nm[ns] = best;
		}
		memcpy(m, nm, sizeof(m));
		dec[t] = d;
	}

	uint8_t s = 0;

	for (int32_t t = (int32_t)nSteps - 1; t >= 0; t--)
	{
		bitPut(out, (uint32_t)t, (uint8_t)(s & 1u));
		s = (uint8_t)((s >> 1) | (((dec[t] >> s) & 1u) << 3));
	}
}

// Dibit i of a rows x 20 interleave to its bit position
static inline uint16_t dibitPos(uint16_t i, uint8_t rows)
{
	return (uint16_t)((((i % rows) * 20u) + (i / rows)) * 2u);
}

// ---------------------------------------------------------------------------
void ysf_sync_put(uint8_t *frame)
{
	memcpy(frame, ysf_sync, sizeof(ysf_sync));
}

// ---------------------------------------------------------------------------
// FICH: four Golay words (FI CS CM BN BT FN FT, Dev MR VoIP DT, SQL DG-ID, CRC), four tail bits, the code, 100 dibits
// interleaved 20 x 5
// ---------------------------------------------------------------------------
bool ysf_fich_decode(const uint8_t *frame, ysf_fich_t *f)
{
	uint8_t conv[25];
	uint8_t bits[13];
	uint8_t b[6];
	uint16_t w[4];

	memset(conv, 0, sizeof(conv));
	for (uint16_t i = 0; i < 100u; i++)
	{
		uint16_t p = (uint16_t)(FICH_BIT0 + dibitPos(i, 5));

		bitPut(conv, 2u * i, bitGet(frame, p));
		bitPut(conv, (2u * i) + 1u, bitGet(frame, p + 1u));
	}
	memset(bits, 0, sizeof(bits));
	viterbiDecode(conv, 100u, bits);

	for (uint8_t k = 0; k < 4u; k++)
	{
		uint32_t cw = 0;

		for (uint8_t i = 0; i < 24u; i++)
		{
			cw = (cw << 1) | bitGet(bits, (uint32_t)(24u * k) + i);
		}
		if (golayDecode(cw, &w[k]) == false)
		{
			return false;
		}
	}
	b[0] = (uint8_t)(w[0] >> 4);
	b[1] = (uint8_t)(((w[0] & 0x0Fu) << 4) | (w[1] >> 8));
	b[2] = (uint8_t)w[1];
	b[3] = (uint8_t)(w[2] >> 4);
	b[4] = (uint8_t)(((w[2] & 0x0Fu) << 4) | (w[3] >> 8));
	b[5] = (uint8_t)w[3];
	if (crcCheck(b, 4u) == false)
	{
		return false;
	}

	f->fi = (uint8_t)(b[0] >> 6);
	f->cs = (uint8_t)((b[0] >> 4) & 3u);
	f->cm = (uint8_t)((b[0] >> 2) & 3u);
	f->bn = (uint8_t)(b[0] & 3u);
	f->bt = (uint8_t)(b[1] >> 6);
	f->fn = (uint8_t)((b[1] >> 3) & 7u);
	f->ft = (uint8_t)(b[1] & 7u);
	f->dev = (uint8_t)((b[2] >> 6) & 1u);
	f->mr = (uint8_t)((b[2] >> 3) & 3u);
	f->voip = (uint8_t)((b[2] >> 2) & 1u);
	f->dt = (uint8_t)(b[2] & 3u);
	f->dgid = (uint8_t)(b[3] & 0x7Fu);
	return true;
}

void ysf_fich_encode(uint8_t *frame, const ysf_fich_t *f)
{
	uint8_t b[6];
	uint8_t bits[13];
	uint8_t conv[25];
	uint16_t w[4];

	b[0] = (uint8_t)(((f->fi & 3u) << 6) | ((f->cs & 3u) << 4) | ((f->cm & 3u) << 2) | (f->bn & 3u));
	b[1] = (uint8_t)(((f->bt & 3u) << 6) | ((f->fn & 7u) << 3) | (f->ft & 7u));
	b[2] = (uint8_t)((f->dev ? 0x40u : 0u) | ((f->mr & 3u) << 3) | (f->voip ? 0x04u : 0u) | (f->dt & 3u));
	b[3] = (uint8_t)(f->dgid & 0x7Fu);
	crcAdd(b, 4u);

	w[0] = (uint16_t)((b[0] << 4) | (b[1] >> 4));
	w[1] = (uint16_t)(((b[1] & 0x0Fu) << 8) | b[2]);
	w[2] = (uint16_t)((b[3] << 4) | (b[4] >> 4));
	w[3] = (uint16_t)(((b[4] & 0x0Fu) << 8) | b[5]);

	memset(bits, 0, sizeof(bits));
	for (uint8_t k = 0; k < 4u; k++)
	{
		uint32_t cw = golayEncode(w[k]);

		for (uint8_t i = 0; i < 24u; i++)
		{
			bitPut(bits, (uint32_t)(24u * k) + i, (uint8_t)((cw >> (23u - i)) & 1u));
		}
	}
	convEncode(bits, 100u, conv);   // 96 bits and four zero tail bits
	for (uint16_t i = 0; i < 100u; i++)
	{
		uint16_t p = (uint16_t)(FICH_BIT0 + dibitPos(i, 5));

		bitPut(frame, p, bitGet(conv, 2u * i));
		bitPut(frame, p + 1u, bitGet(conv, (2u * i) + 1u));
	}
}

// ---------------------------------------------------------------------------
// Header and terminator: CSD1 and CSD2, each 20 characters whitened, CRC, four tail bits, the code, 180 dibits
// interleaved 20 x 9, in 72 bit pieces: block j holds CSD1's piece j then CSD2's
// ---------------------------------------------------------------------------
static inline uint16_t csdBit(uint8_t which, uint16_t k)
{
	return (uint16_t)(PAYLOAD_BIT0 + (BLOCK_BITS * (k / CSD_BITS)) + (which ? CSD_BITS : 0u) + (k % CSD_BITS));
}

bool ysf_csd_decode(const uint8_t *frame, uint8_t which, uint8_t *out20)
{
	uint8_t conv[45];
	uint8_t d[23];

	memset(conv, 0, sizeof(conv));
	for (uint16_t i = 0; i < 180u; i++)
	{
		uint16_t p = dibitPos(i, 9);

		bitPut(conv, 2u * i, bitGet(frame, csdBit(which, p)));
		bitPut(conv, (2u * i) + 1u, bitGet(frame, csdBit(which, (uint16_t)(p + 1u))));
	}
	memset(d, 0, sizeof(d));
	viterbiDecode(conv, 180u, d);
	if (crcCheck(d, 20u) == false)
	{
		return false;
	}
	for (uint8_t i = 0; i < 20u; i++)
	{
		out20[i] = (uint8_t)(d[i] ^ WHITEN[i]);
	}
	return true;
}

// VW uses a contiguous 360-bit data channel instead of alternating CSD blocks.
void ysf_vw_start(uint8_t *frame, const uint8_t *csd)
{
	uint8_t encoded[YSF_FRAME_BYTES] = {0};

	memset(frame, 0, YSF_FRAME_BYTES);
	ysf_csd_encode(encoded, 0, csd);
	for (uint16_t i = 0; i < 360u; i++)
	{
		bitPut(frame, PAYLOAD_BIT0 + i, bitGet(encoded, csdBit(0, i)));
	}
}

void ysf_csd_encode(uint8_t *frame, uint8_t which, const uint8_t *in20)
{
	uint8_t d[23];
	uint8_t conv[45];

	for (uint8_t i = 0; i < 20u; i++)
	{
		d[i] = (uint8_t)(in20[i] ^ WHITEN[i]);
	}
	crcAdd(d, 20u);
	d[22] = 0;
	convEncode(d, 180u, conv);
	for (uint16_t i = 0; i < 180u; i++)
	{
		uint16_t p = dibitPos(i, 9);

		bitPut(frame, csdBit(which, p), bitGet(conv, 2u * i));
		bitPut(frame, csdBit(which, (uint16_t)(p + 1u)), bitGet(conv, (2u * i) + 1u));
	}
}

// ---------------------------------------------------------------------------
// V/D mode 2 data channel: 10 characters whitened, CRC, four tail bits, the code, 100 dibits interleaved 20 x 5, in
// 40 bit pieces at the start of each block
// ---------------------------------------------------------------------------
static inline uint16_t dchBit(uint16_t k)
{
	return (uint16_t)(PAYLOAD_BIT0 + (BLOCK_BITS * (k / DCH_BITS)) + (k % DCH_BITS));
}

bool ysf_vd2_dch_decode(const uint8_t *frame, uint8_t *out10)
{
	uint8_t conv[25];
	uint8_t d[13];

	memset(conv, 0, sizeof(conv));
	for (uint16_t i = 0; i < 100u; i++)
	{
		uint16_t p = dibitPos(i, 5);

		bitPut(conv, 2u * i, bitGet(frame, dchBit(p)));
		bitPut(conv, (2u * i) + 1u, bitGet(frame, dchBit((uint16_t)(p + 1u))));
	}
	memset(d, 0, sizeof(d));
	viterbiDecode(conv, 100u, d);
	if (crcCheck(d, 10u) == false)
	{
		return false;
	}
	for (uint8_t i = 0; i < 10u; i++)
	{
		out10[i] = (uint8_t)(d[i] ^ WHITEN[i]);
	}
	return true;
}

void ysf_vd2_dch_encode(uint8_t *frame, const uint8_t *in10)
{
	uint8_t d[13];
	uint8_t conv[25];

	for (uint8_t i = 0; i < 10u; i++)
	{
		d[i] = (uint8_t)(in10[i] ^ WHITEN[i]);
	}
	crcAdd(d, 10u);
	d[12] = 0;
	convEncode(d, 100u, conv);
	for (uint16_t i = 0; i < 100u; i++)
	{
		uint16_t p = dibitPos(i, 5);

		bitPut(frame, dchBit(p), bitGet(conv, 2u * i));
		bitPut(frame, dchBit((uint16_t)(p + 1u)), bitGet(conv, (2u * i) + 1u));
	}
}

// ---------------------------------------------------------------------------
// V/D mode 2 voice channel: 104 bits behind each block's data piece, interleaved bit by bit 26 x 4 and whitened.
// The AMBE+2 frame's first 27 bits (its 12 + 12 most important and 3 more) each three times, then its other 22
// bits, then a pad bit
// ---------------------------------------------------------------------------
static inline uint16_t vchBit(uint8_t n, uint8_t i)
{
	return (uint16_t)(PAYLOAD_BIT0 + (BLOCK_BITS * n) + DCH_BITS + (((i % 26u) * 4u) + (i / 26u)));
}

uint8_t ysf_vd2_vch_decode(const uint8_t *frame, uint8_t n, uint8_t *ambe7)
{
	uint8_t v[13];
	uint8_t fixes = 0;

	memset(v, 0, sizeof(v));
	for (uint8_t i = 0; i < VCH_BITS; i++)
	{
		bitPut(v, i, bitGet(frame, vchBit(n, i)));
	}
	for (uint8_t i = 0; i < 13u; i++)
	{
		v[i] ^= WHITEN[i];
	}
	memset(ambe7, 0, YSF_AMBE_BYTES);
	for (uint8_t k = 0; k < 27u; k++)
	{
		uint8_t votes = (uint8_t)(bitGet(v, 3u * k) + bitGet(v, (3u * k) + 1u) + bitGet(v, (3u * k) + 2u));

		if ((votes == 1u) || (votes == 2u))
		{
			fixes++;
		}
		bitPut(ambe7, k, (uint8_t)(votes >= 2u));
	}
	for (uint8_t k = 0; k < 22u; k++)
	{
		bitPut(ambe7, 27u + k, bitGet(v, 81u + k));
	}
	return fixes;
}

void ysf_vd2_vch_encode(uint8_t *frame, uint8_t n, const uint8_t *ambe7)
{
	uint8_t v[13];

	memset(v, 0, sizeof(v));
	for (uint8_t k = 0; k < 27u; k++)
	{
		uint8_t b = bitGet(ambe7, k);

		bitPut(v, 3u * k, b);
		bitPut(v, (3u * k) + 1u, b);
		bitPut(v, (3u * k) + 2u, b);
	}
	for (uint8_t k = 0; k < 22u; k++)
	{
		bitPut(v, 81u + k, bitGet(ambe7, 27u + k));
	}
	for (uint8_t i = 0; i < 13u; i++)
	{
		v[i] ^= WHITEN[i];
	}
	for (uint8_t i = 0; i < VCH_BITS; i++)
	{
		bitPut(frame, vchBit(n, i), bitGet(v, i));
	}
}
