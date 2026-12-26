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

// M17 stream frames (rfM17.h). The constants are the published M17 protocol specification's (the sync words, the
// base 40 character set, CRC16 0x5935, the Golay(24,12) code, the K = 5 rate 1/2 code and its punctures, the
// interleaver's quadratic permutation, the randomizer's bytes), as MMDVM hotspots use them; the code is our own.
#include "functions/rfM17.h"
#include "functions/rfFecGolay.h"
#include "functions/rfHalAir.h"
#include <string.h>

#define PAYLOAD_BITS   368u     // a frame's bits behind the sync word
#define PAYLOAD_BYTES  (PAYLOAD_BITS / 8u)
#define LSF_BITS       (M17_LSF_BYTES * 8u)
#define STR_BYTES      (2u + M17_PAYLOAD_BYTES)    // the frame number and the payload
#define STR_BITS       (STR_BYTES * 8u)
#define LICH_BITS      96u
#define TAIL_BITS      4u
#define LSF_STEPS      (LSF_BITS + TAIL_BITS)
#define SOFT_MAX       127
#define SOFT_LSB_EDGE  ((2 * AIR_SOFT_OUTER) / 3)  // between +1 and +3: the second bit of a dibit

static const char CHARMAP[41] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-/.";
#define CALL_EXT_BASE  262144000000000ull         // 40^9: the extended range's first address ('#')
#define CALL_BROADCAST 0xFFFFFFFFFFFFull

// The randomizer: XOR over a frame's 368 bits behind the sync word
static const uint8_t RAND[PAYLOAD_BYTES] = {
	0xD6, 0xB5, 0xE2, 0x30, 0x82, 0xFF, 0x84, 0x62, 0xBA, 0x4E, 0x96, 0x90, 0xD8, 0x98, 0xDD, 0x5D,
	0x0C, 0xC8, 0x52, 0x43, 0x91, 0x1D, 0xF8, 0x6E, 0x68, 0x2F, 0x35, 0xDA, 0x14, 0xEA, 0xCD, 0x76,
	0x19, 0x8D, 0xD5, 0x80, 0xD1, 0x33, 0x87, 0x13, 0x57, 0x18, 0x2D, 0x29, 0x78, 0xC3 };

typedef struct
{
	int8_t de[PAYLOAD_BITS];   // a frame's soft bits, derandomized and deinterleaved (+ is a 0)
	uint16_t dec[LSF_STEPS];   // the Viterbi decoder's decisions, a bit per state and step
} work_t;

_Static_assert(sizeof(work_t) <= M17_WORK_BYTES, "M17_WORK_BYTES is too small");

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

// Punctures: P1 (the LSF, 61 long: 1, then 1 0 1 1 fifteen times) keeps 46 of 61, P2 (stream frames, 12 long: eleven
// 1s and a 0) 11 of 12
static inline bool kept(bool lsf, uint16_t k)
{
	return (lsf ? (((k % 61u) % 4u) != 2u) : ((k % 12u) != 11u));
}

// The encoder's state: the last four input bits, the newest in bit 0
static inline uint8_t outG1(uint8_t st, uint8_t b)
{
	return (uint8_t)(b ^ ((st >> 2) & 1u) ^ ((st >> 3) & 1u));          // 1 + D^3 + D^4
}

static inline uint8_t outG2(uint8_t st, uint8_t b)
{
	return (uint8_t)(b ^ (st & 1u) ^ ((st >> 1) & 1u) ^ ((st >> 3) & 1u));   // 1 + D + D^2 + D^4
}

// nBits of in, the four tail bits, encoded and punctured into out from bit `at`; the bit after the last
static uint16_t convEncode(const uint8_t *in, uint16_t nBits, bool lsf, uint8_t *out, uint16_t at)
{
	uint8_t st = 0;
	uint16_t k = 0;

	for (uint16_t i = 0; i < (nBits + TAIL_BITS); i++)
	{
		uint8_t b = ((i < nBits) ? bitGet(in, i) : 0u);

		if (kept(lsf, k++))
		{
			bitPut(out, at++, outG1(st, b));
		}
		if (kept(lsf, k++))
		{
			bitPut(out, at++, outG2(st, b));
		}
		st = (uint8_t)(((st << 1) | b) & 0x0Fu);
	}
	return at;
}

// The interleaver: frame bit i carries code bit (45 i + 92 i^2) mod 368. The step from i to i + 1 is 137 + 184 i
#define PERM_START_STEP 137u
#define PERM_STEP_STEP  184u

static void frameOut(uint8_t fr[M17_FRAME_BYTES], uint16_t sync, const uint8_t bits[PAYLOAD_BYTES])
{
	uint16_t p = 0;
	uint16_t d = PERM_START_STEP;

	memset(fr, 0, M17_FRAME_BYTES);
	fr[0] = (uint8_t)(sync >> 8);
	fr[1] = (uint8_t)sync;
	for (uint16_t i = 0; i < PAYLOAD_BITS; i++)
	{
		if (bitGet(bits, p) ^ bitGet(RAND, i))
		{
			fr[2u + (i >> 3)] |= (uint8_t)(0x80u >> (i & 7u));
		}
		p = (uint16_t)((p + d) % PAYLOAD_BITS);
		d = (uint16_t)((d + PERM_STEP_STEP) % PAYLOAD_BITS);
	}
}

// A frame's soft values (sync word first) to its code bits' soft values, derandomized and deinterleaved
static void softIn(const int8_t *soft, int8_t de[PAYLOAD_BITS])
{
	uint16_t p = 0;
	uint16_t d = PERM_START_STEP;

	for (uint16_t i = 0; i < PAYLOAD_BITS; i++)
	{
		int v = soft[M17_SYNC_SYMS + (i >> 1)];
		int l;

		if ((i & 1u) == 0u)
		{
			l = v;                                  // the sign: + (+1, +3) is a 0
		}
		else
		{
			l = SOFT_LSB_EDGE - ((v < 0) ? -v : v); // inner (+-1) is a 0, outer (+-3) a 1
		}
		if (bitGet(RAND, i))
		{
			l = -l;
		}
		de[p] = (int8_t)((l > SOFT_MAX) ? SOFT_MAX : ((l < -SOFT_MAX) ? -SOFT_MAX : l));
		p = (uint16_t)((p + d) % PAYLOAD_BITS);
		d = (uint16_t)((d + PERM_STEP_STEP) % PAYLOAD_BITS);
	}
}

// Soft decision Viterbi decoder: the punctured code bits from de (P1 or P2 put back as erasures), nBits decoded into
// out (the tail bits end the code in state 0). Returns how many of the received code bits differ from the decoded
// bits re-encoded
static uint16_t viterbi(const int8_t *de, uint16_t nBits, bool lsf, uint8_t *out, uint16_t *dec)
{
	const uint16_t steps = (uint16_t)(nBits + TAIL_BITS);
	int32_t m[16];
	int32_t n[16];
	uint16_t k = 0;
	uint16_t j = 0;

	uint8_t g0[16];            // per state: the code bits of the step into it, from each of the two states before it
	uint8_t g1[16];            // (bit 0 G1's, bit 1 G2's), worked out once and not at each of the steps

	for (uint8_t s = 0; s < 16u; s++)
	{
		const uint8_t b = (uint8_t)(s & 1u);

		m[s] = ((s == 0u) ? 0 : -100000);
		g0[s] = (uint8_t)((outG1((uint8_t)(s >> 1), b) ? 1u : 0u) | (outG2((uint8_t)(s >> 1), b) ? 2u : 0u));
		g1[s] = (uint8_t)((outG1((uint8_t)((s >> 1) | 8u), b) ? 1u : 0u) | (outG2((uint8_t)((s >> 1) | 8u), b) ? 2u : 0u));
	}
	for (uint16_t t = 0; t < steps; t++)
	{
		int32_t l1 = (kept(lsf, k) ? de[j++] : 0);
		int32_t l2 = (kept(lsf, (uint16_t)(k + 1u)) ? de[j++] : 0);
		const int32_t step[4] = { l1 + l2, l2 - l1, l1 - l2, -l1 - l2 };
		uint32_t d = 0;

		k = (uint16_t)(k + 2u);
		for (uint32_t s = 0; s < 16u; s++)
		{
			int32_t c0 = m[s >> 1] + step[g0[s]];
			int32_t c1 = m[(s >> 1) + 8u] + step[g1[s]];

			if (c1 > c0)
			{
				c0 = c1;
				d |= (1u << s);
			}
			n[s] = c0;
		}
		dec[t] = (uint16_t) d;
		memcpy(m, n, sizeof(m));
	}

	uint8_t s = 0;

	for (uint16_t t = steps; t-- > 0u;)
	{
		if (t < nBits)
		{
			bitPut(out, t, (uint8_t)(s & 1u));
		}
		s = (uint8_t)((s >> 1) | (((dec[t] >> s) & 1u) << 3));
	}

	// Re-encode and count the differences
	uint16_t errs = 0;
	uint8_t st = 0;

	k = 0;
	j = 0;
	for (uint16_t i = 0; i < steps; i++)
	{
		uint8_t b = ((i < nBits) ? bitGet(out, i) : 0u);

		if (kept(lsf, k++))
		{
			errs = (uint16_t)(errs + ((outG1(st, b) != (uint8_t)(de[j++] < 0)) ? 1u : 0u));
		}
		if (kept(lsf, k++))
		{
			errs = (uint16_t)(errs + ((outG2(st, b) != (uint8_t)(de[j++] < 0)) ? 1u : 0u));
		}
		st = (uint8_t)(((st << 1) | b) & 0x0Fu);
	}
	return errs;
}

bool m17_call_encode(const char *call, uint8_t addr[M17_ADDR_BYTES])
{
	uint64_t v = 0;
	size_t n;

	memset(addr, 0, M17_ADDR_BYTES);
	if (call == NULL)
	{
		return false;
	}
	if (strcmp(call, "@ALL") == 0)
	{
		memset(addr, 0xFF, M17_ADDR_BYTES);
		return true;
	}
	n = strlen(call);
	while ((n > 0u) && (call[n - 1u] == ' '))
	{
		n--;
	}
	if ((n == 0u) || (n > M17_CALL_CHARS))
	{
		return false;
	}
	for (size_t i = n; i-- > 0u;)        // the first character is the least significant
	{
		char c = call[i];
		const char *p;

		if ((c >= 'a') && (c <= 'z'))
		{
			c = (char)(c - 'a' + 'A');
		}
		p = ((c != '\0') ? strchr(CHARMAP, c) : NULL);
		if (p == NULL)
		{
			return false;
		}
		v = (v * 40u) + (uint64_t)(p - CHARMAP);
	}
	for (uint8_t i = 0; i < M17_ADDR_BYTES; i++)
	{
		addr[i] = (uint8_t)(v >> (40u - (8u * i)));
	}
	return true;
}

void m17_call_decode(const uint8_t addr[M17_ADDR_BYTES], char call[M17_CALL_CHARS + 2])
{
	uint64_t v = 0;
	uint8_t n = 0;

	for (uint8_t i = 0; i < M17_ADDR_BYTES; i++)
	{
		v = (v << 8) | addr[i];
	}
	if (v == CALL_BROADCAST)
	{
		strcpy(call, "@ALL");
		return;
	}
	if (v >= CALL_EXT_BASE)
	{
		call[n++] = '#';
		v -= CALL_EXT_BASE;
	}
	while ((v != 0u) && (n < (M17_CALL_CHARS + 1u)))
	{
		call[n++] = CHARMAP[v % 40u];
		v /= 40u;
	}
	while ((n > 0u) && (call[n - 1u] == ' '))
	{
		n--;
	}
	call[n] = '\0';
}

uint16_t m17_crc(const uint8_t *d, uint16_t n)
{
	uint16_t crc = 0xFFFFu;

	for (uint16_t i = 0; i < n; i++)
	{
		crc ^= (uint16_t)((uint16_t)d[i] << 8);
		for (uint8_t b = 0; b < 8u; b++)
		{
			crc = (uint16_t)((crc & 0x8000u) ? ((crc << 1) ^ 0x5935u) : (crc << 1));
		}
	}
	return crc;
}

void m17_lsf_make(uint8_t lsf[M17_LSF_BYTES], const uint8_t dst[M17_ADDR_BYTES], const uint8_t src[M17_ADDR_BYTES],
		uint8_t can)
{
	uint16_t type = (uint16_t)(M17_TYPE_STREAM | M17_TYPE_VOICE | ((uint16_t)(can & M17_CAN_MAX) << M17_CAN_SHIFT));
	uint16_t crc;

	memset(lsf, 0, M17_LSF_BYTES);
	memcpy(&lsf[0], dst, M17_ADDR_BYTES);
	memcpy(&lsf[6], src, M17_ADDR_BYTES);
	lsf[12] = (uint8_t)(type >> 8);
	lsf[13] = (uint8_t)type;
	crc = m17_crc(lsf, M17_LSF_BYTES - 2u);
	lsf[28] = (uint8_t)(crc >> 8);
	lsf[29] = (uint8_t)crc;
}

bool m17_lsf_ok(const uint8_t lsf[M17_LSF_BYTES])
{
	return (m17_crc(lsf, M17_LSF_BYTES - 2u) == (uint16_t)(((uint16_t)lsf[28] << 8) | lsf[29]));
}

uint16_t m17_lsf_type(const uint8_t lsf[M17_LSF_BYTES])
{
	return (uint16_t)(((uint16_t)lsf[12] << 8) | lsf[13]);
}

const uint8_t *m17_lsf_caller(const uint8_t lsf[M17_LSF_BYTES], bool *extended)
{
	uint64_t v = 0;

	for (uint8_t i = 0; i < M17_ADDR_BYTES; i++)
	{
		v = (v << 8) | lsf[M17_META_AT + i];
	}
	// A callsign, not an empty field, a special address or the broadcast one
	*extended = (((m17_lsf_type(lsf) & M17_TYPE_META_MASK) == M17_TYPE_META_CALLS) && (v != 0u) && (v < CALL_EXT_BASE));
	return (*extended ? &lsf[M17_META_AT] : &lsf[M17_ADDR_BYTES]);
}

void m17_preamble(uint8_t fr[M17_FRAME_BYTES])
{
	memset(fr, M17_PREAMBLE_BYTE, M17_FRAME_BYTES);
}

void m17_eot(uint8_t fr[M17_FRAME_BYTES])
{
	for (uint8_t i = 0; i < M17_FRAME_BYTES; i += 2u)
	{
		fr[i] = (uint8_t)(M17_SYNC_EOT >> 8);
		fr[i + 1u] = (uint8_t)M17_SYNC_EOT;
	}
}

void m17_lsf_frame(uint8_t fr[M17_FRAME_BYTES], const uint8_t lsf[M17_LSF_BYTES])
{
	uint8_t bits[PAYLOAD_BYTES];

	memset(bits, 0, sizeof(bits));
	convEncode(lsf, LSF_BITS, true, bits, 0);
	frameOut(fr, M17_SYNC_LSF, bits);
}

void m17_stream_frame(uint8_t fr[M17_FRAME_BYTES], const uint8_t lsf[M17_LSF_BYTES], uint16_t fn,
		const uint8_t payload[M17_PAYLOAD_BYTES])
{
	uint8_t bits[PAYLOAD_BYTES];
	uint8_t data[STR_BYTES];
	uint8_t l[M17_LICH_BYTES];
	const uint8_t cnt = (uint8_t)((fn & M17_FN_MASK) % M17_LICH_PARTS);
	uint16_t w[4];

	memset(bits, 0, sizeof(bits));
	memcpy(l, &lsf[5u * cnt], 5u);
	l[5] = (uint8_t)(cnt << 5);
	w[0] = (uint16_t)((l[0] << 4) | (l[1] >> 4));
	w[1] = (uint16_t)(((l[1] & 0x0Fu) << 8) | l[2]);
	w[2] = (uint16_t)((l[3] << 4) | (l[4] >> 4));
	w[3] = (uint16_t)(((l[4] & 0x0Fu) << 8) | l[5]);
	for (uint8_t j = 0; j < 4u; j++)
	{
		uint32_t c = fec_golay24_encode(w[j]);

		for (uint8_t i = 0; i < 24u; i++)
		{
			bitPut(bits, (uint16_t)((24u * j) + i), (uint8_t)((c >> (23u - i)) & 1u));
		}
	}
	data[0] = (uint8_t)(fn >> 8);
	data[1] = (uint8_t)fn;
	memcpy(&data[2], payload, M17_PAYLOAD_BYTES);
	convEncode(data, STR_BITS, false, bits, LICH_BITS);
	frameOut(fr, M17_SYNC_STR, bits);
}

bool m17_lsf_decode(const int8_t *soft, uint8_t lsf[M17_LSF_BYTES], uint16_t *errs, void *work)
{
	work_t *w = (work_t *)work;
	uint16_t e;

	softIn(soft, w->de);
	e = viterbi(w->de, LSF_BITS, true, lsf, w->dec);
	if (errs != NULL)
	{
		*errs = e;
	}
	return m17_lsf_ok(lsf);
}

uint8_t m17_stream_decode(const int8_t *soft, uint16_t *fn, uint8_t payload[M17_PAYLOAD_BYTES],
		uint8_t lich[M17_LICH_BYTES], uint16_t *errs, void *work)
{
	work_t *w = (work_t *)work;
	uint8_t data[STR_BYTES];
	uint16_t g[4];
	uint8_t bad = 0;
	uint16_t e;

	softIn(soft, w->de);
	for (uint8_t j = 0; j < 4u; j++)
	{
		uint32_t c = 0;

		for (uint8_t i = 0; i < 24u; i++)
		{
			c = (c << 1) | ((w->de[(24u * j) + i] < 0) ? 1u : 0u);
		}
		if (fec_golay24_decode(c, &g[j]) < 0)
		{
			g[j] = 0;
			bad++;
		}
	}
	lich[0] = (uint8_t)(g[0] >> 4);
	lich[1] = (uint8_t)(((g[0] & 0x0Fu) << 4) | (g[1] >> 8));
	lich[2] = (uint8_t)g[1];
	lich[3] = (uint8_t)(g[2] >> 4);
	lich[4] = (uint8_t)(((g[2] & 0x0Fu) << 4) | (g[3] >> 8));
	lich[5] = (uint8_t)g[3];

	e = viterbi(&w->de[LICH_BITS], STR_BITS, false, data, w->dec);
	*fn = (uint16_t)(((uint16_t)data[0] << 8) | data[1]);
	memcpy(payload, &data[2], M17_PAYLOAD_BYTES);
	if (errs != NULL)
	{
		*errs = e;
	}
	return bad;
}

// A soft value's dibit (01 +3, 00 +1, 10 -1, 11 -3)
static inline uint8_t dibitOf(int v)
{
	if (v >= 0)
	{
		return ((v >= SOFT_LSB_EDGE) ? 1u : 0u);
	}
	return ((v <= -SOFT_LSB_EDGE) ? 3u : 2u);
}

uint16_t m17_eot_errs(const int8_t *soft)
{
	uint16_t errs = 0;

	for (uint16_t i = 0; i < M17_FRAME_SYMS; i++)
	{
		uint8_t want = (uint8_t)((M17_SYNC_EOT >> (14u - (2u * (i & 7u)))) & 3u);

		errs = (uint16_t)(errs + ((dibitOf(soft[i]) != want) ? 1u : 0u));
	}
	return errs;
}

bool m17_frame_ok(uint8_t syncId, const int8_t *soft, void *work)
{
	uint8_t lsf[M17_LSF_BYTES];
	uint8_t payload[M17_PAYLOAD_BYTES];
	uint8_t lich[M17_LICH_BYTES];
	uint16_t fn;
	uint16_t errs;

	switch (syncId)
	{
		case M17_SYNC_ID_LSF:
			return m17_lsf_decode(soft, lsf, NULL, work);
		case M17_SYNC_ID_STR:
			// All four LICH words, the counter a part's (0..5) and the five bits behind it zero, the code bits fitting
			return ((m17_stream_decode(soft, &fn, payload, lich, &errs, work) == 0u) && ((lich[5] & 0x1Fu) == 0u)
					&& ((lich[5] >> 5) < M17_LICH_PARTS) && (errs <= M17_ERRS_SYNC));
		case M17_SYNC_ID_EOT:
			return (m17_eot_errs(soft) <= M17_EOT_ERRS_MAX);
		default:
			return false;
	}
}

void m17_soft_from_hard(const uint8_t *hard, int8_t *soft, uint16_t nsyms)
{
	static const int8_t LEVEL[4] = { AIR_SOFT_OUTER / 3, AIR_SOFT_OUTER, -(AIR_SOFT_OUTER / 3), -AIR_SOFT_OUTER };

	for (uint16_t i = 0; i < nsyms; i++)
	{
		soft[i] = LEVEL[(hard[i >> 2] >> (6u - (2u * (i & 3u)))) & 3u];
	}
}

void m17_lich_acc_reset(m17_lich_acc_t *a)
{
	memset(a, 0, sizeof(*a));
}

bool m17_lich_acc_put(m17_lich_acc_t *a, const uint8_t lich[M17_LICH_BYTES])
{
	uint8_t cnt = (uint8_t)(lich[5] >> 5);

	if (cnt >= M17_LICH_PARTS)
	{
		return false;
	}
	memcpy(&a->lsf[5u * cnt], lich, 5u);
	a->have |= (uint8_t)(1u << cnt);
	return ((a->have == 0x3Fu) && m17_lsf_ok(a->lsf));
}

// A hotspot may start with its own address. Keep checking subsequent LICH
// fragments and replace the displayed LSF only after the complete CRC passes.
bool m17_lich_update(m17_lich_acc_t *a, const uint8_t lich[M17_LICH_BYTES], const uint8_t *current)
{
	return ((lich[5] & 0x1Fu) == 0u) && m17_lich_acc_put(a, lich)
			&& (current == NULL || memcmp(current, a->lsf, M17_LSF_BYTES) != 0);
}
