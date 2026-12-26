/*
 * Copyright (C) 2026 TA8BMO
 *
 * DMR voice with AES-256 (rfDmrAes.h).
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
 */
#include <string.h>
#include "functions/rfDmrAes.h"
#include "functions/rfFecGolay.h"

#define SF_BURSTS        6u
#define SF_MS            360u
#define BURST_MS         60u
#define LATE_EASY        4u        // bits of the 72
#define FRAME_KS_BYTES   7u        // of the key stream, for each voice frame's 49 bits

// The vocoder's silence is sent in the clear by some radios
static const uint8_t SILENCE_BITS[7] = { 0xF8, 0x01, 0xA9, 0x9F, 0x8C, 0xE0, 0x80 };

static const uint8_t SBOX[256] =
{
	0x63, 0x7C, 0x77, 0x7B, 0xF2, 0x6B, 0x6F, 0xC5, 0x30, 0x01, 0x67, 0x2B, 0xFE, 0xD7, 0xAB, 0x76, 0xCA, 0x82, 0xC9, 0x7D, 0xFA, 0x59, 0x47, 0xF0, 0xAD, 0xD4, 0xA2, 0xAF, 0x9C, 0xA4, 0x72, 0xC0,
	0xB7, 0xFD, 0x93, 0x26, 0x36, 0x3F, 0xF7, 0xCC, 0x34, 0xA5, 0xE5, 0xF1, 0x71, 0xD8, 0x31, 0x15, 0x04, 0xC7, 0x23, 0xC3, 0x18, 0x96, 0x05, 0x9A, 0x07, 0x12, 0x80, 0xE2, 0xEB, 0x27, 0xB2, 0x75,
	0x09, 0x83, 0x2C, 0x1A, 0x1B, 0x6E, 0x5A, 0xA0, 0x52, 0x3B, 0xD6, 0xB3, 0x29, 0xE3, 0x2F, 0x84, 0x53, 0xD1, 0x00, 0xED, 0x20, 0xFC, 0xB1, 0x5B, 0x6A, 0xCB, 0xBE, 0x39, 0x4A, 0x4C, 0x58, 0xCF,
	0xD0, 0xEF, 0xAA, 0xFB, 0x43, 0x4D, 0x33, 0x85, 0x45, 0xF9, 0x02, 0x7F, 0x50, 0x3C, 0x9F, 0xA8, 0x51, 0xA3, 0x40, 0x8F, 0x92, 0x9D, 0x38, 0xF5, 0xBC, 0xB6, 0xDA, 0x21, 0x10, 0xFF, 0xF3, 0xD2,
	0xCD, 0x0C, 0x13, 0xEC, 0x5F, 0x97, 0x44, 0x17, 0xC4, 0xA7, 0x7E, 0x3D, 0x64, 0x5D, 0x19, 0x73, 0x60, 0x81, 0x4F, 0xDC, 0x22, 0x2A, 0x90, 0x88, 0x46, 0xEE, 0xB8, 0x14, 0xDE, 0x5E, 0x0B, 0xDB,
	0xE0, 0x32, 0x3A, 0x0A, 0x49, 0x06, 0x24, 0x5C, 0xC2, 0xD3, 0xAC, 0x62, 0x91, 0x95, 0xE4, 0x79, 0xE7, 0xC8, 0x37, 0x6D, 0x8D, 0xD5, 0x4E, 0xA9, 0x6C, 0x56, 0xF4, 0xEA, 0x65, 0x7A, 0xAE, 0x08,
	0xBA, 0x78, 0x25, 0x2E, 0x1C, 0xA6, 0xB4, 0xC6, 0xE8, 0xDD, 0x74, 0x1F, 0x4B, 0xBD, 0x8B, 0x8A, 0x70, 0x3E, 0xB5, 0x66, 0x48, 0x03, 0xF6, 0x0E, 0x61, 0x35, 0x57, 0xB9, 0x86, 0xC1, 0x1D, 0x9E,
	0xE1, 0xF8, 0x98, 0x11, 0x69, 0xD9, 0x8E, 0x94, 0x9B, 0x1E, 0x87, 0xE9, 0xCE, 0x55, 0x28, 0xDF, 0x8C, 0xA1, 0x89, 0x0D, 0xBF, 0xE6, 0x42, 0x68, 0x41, 0x99, 0x2D, 0x0F, 0xB0, 0x54, 0xBB, 0x16
};

static inline uint8_t times2(uint8_t x)
{
	return (uint8_t) ((x << 1) ^ ((x & 0x80u) ? 0x1Bu : 0u));
}

void dmrAesKeySetup(dmrAesKey_t *k, const uint8_t key[DMRAES_KEY_BYTES])
{
	uint8_t *w = k->round[0];
	uint8_t rcon = 1u;

	memcpy(w, key, DMRAES_KEY_BYTES);
	for (uint8_t i = 8u; i < 60u; i++)
	{
		uint8_t t[4];

		memcpy(t, &w[(i - 1u) * 4u], 4);
		if ((i % 8u) == 0u)
		{
			uint8_t first = t[0];

			t[0] = (uint8_t) (SBOX[t[1]] ^ rcon);
			t[1] = SBOX[t[2]];
			t[2] = SBOX[t[3]];
			t[3] = SBOX[first];
			rcon = times2(rcon);
		}
		else if ((i % 8u) == 4u)
		{
			for (uint8_t j = 0; j < 4u; j++)
			{
				t[j] = SBOX[t[j]];
			}
		}
		for (uint8_t j = 0; j < 4u; j++)
		{
			w[(i * 4u) + j] = (uint8_t) (w[((i - 8u) * 4u) + j] ^ t[j]);
		}
	}
}

void dmrAesBlock(const dmrAesKey_t *k, const uint8_t in[16], uint8_t out[16])
{
	uint8_t s[16];

	for (uint8_t i = 0; i < 16u; i++)
	{
		s[i] = (uint8_t) (in[i] ^ k->round[0][i]);
	}
	for (uint8_t r = 1u; r < 15u; r++)
	{
		uint8_t t[16];

		for (uint8_t i = 0; i < 16u; i++)
		{
			t[i] = SBOX[s[(i + (4u * (i & 3u))) & 15u]]; // SubBytes, ShiftRows
		}
		for (uint8_t c = 0; c < 16u; c += 4u)
		{
			uint8_t all = (uint8_t) (t[c] ^ t[c + 1u] ^ t[c + 2u] ^ t[c + 3u]);

			for (uint8_t i = 0; i < 4u; i++)
			{
				uint8_t mixed = ((r == 14u) ? 0u : (uint8_t) (all ^ times2((uint8_t) (t[c + i] ^ t[c + ((i + 1u) & 3u)]))));

				s[c + i] = (uint8_t) (t[c + i] ^ mixed ^ k->round[r][c + i]);
			}
		}
	}
	memcpy(out, s, 16);
}

uint32_t dmrAesNextMi(uint32_t mi, uint8_t steps32[4])
{
	for (uint8_t i = 0; i < 32u; i++)
	{
		mi = ((mi << 1) | (((mi >> 31) ^ (mi >> 21) ^ (mi >> 1) ^ mi) & 1u));
	}
	if (steps32 != NULL)
	{
		for (uint8_t i = 0; i < 4u; i++)
		{
			steps32[i] = (uint8_t) (mi >> (24u - (8u * i)));
		}
	}
	return mi;
}

// The superframe's key stream from its beginning. The first block is not used
static void streamStart(dmrAesStream_t *s, const dmrAesKey_t *k, uint32_t mi)
{
	uint32_t w = mi;

	for (uint8_t i = 0; i < 4u; i++)
	{
		s->block[i] = (uint8_t) (mi >> (24u - (8u * i)));
	}
	for (uint8_t i = 4u; i < 16u; i += 4u)
	{
		w = dmrAesNextMi(w, &s->block[i]);
	}
	dmrAesBlock(k, s->block, s->block);
	dmrAesBlock(k, s->block, s->block);
	s->at = 0;
	s->mi = mi;
	s->on = true;
}

// Voice frame n (0 .. 17) of the superframe with this MI: its 49 bits with the key stream added
static void streamAdd(dmrAesStream_t *s, const dmrAesKey_t *k, uint32_t mi, uint8_t n, uint8_t bits[7])
{
	uint8_t from = (uint8_t) (n * FRAME_KS_BYTES);

	if ((s->on == false) || (s->mi != mi) || ((from / 16u) < s->at))
	{
		streamStart(s, k, mi);
	}
	for (uint8_t i = 0; i < FRAME_KS_BYTES; i++)
	{
		uint8_t at = (uint8_t) (from + i);

		while ((at / 16u) != s->at)
		{
			dmrAesBlock(k, s->block, s->block);
			s->at++;
		}
		bits[i] ^= s->block[at % 16u];
	}
	bits[6] &= 0x80u;
}

// ---------------------------------------------------------------------------
// The vocoder's frame: 12 bits in a Golay(24,12), 12 in a Golay(23,12) that is whitened from the first ones, 11 and 14 without
// protection: 72 bits in a row, sent by columns of a 4 x 18 table
// ---------------------------------------------------------------------------
static uint32_t whitening(uint16_t d0)
{
	uint32_t x = ((uint32_t) d0 << 4);
	uint32_t m = 0;

	for (uint8_t i = 0; i < 23u; i++)
	{
		x = (((173u * x) + 13849u) & 0xFFFFu);
		m = ((m << 1) | (x >> 15));
	}
	return m;
}

static inline uint8_t airPlace(uint8_t a) // the row's bit sent as number a
{
	return (uint8_t) ((18u * (a & 3u)) + (a >> 2));
}

static void bitsPut(uint8_t *to, uint8_t at, uint8_t n, uint32_t v)
{
	while (n-- != 0u)
	{
		uint8_t mask = (uint8_t) (0x80u >> (at & 7u));

		to[at >> 3] = (uint8_t) ((to[at >> 3] & ~mask) | (((v >> n) & 1u) ? mask : 0u));
		at++;
	}
}

static uint32_t bitsGet(const uint8_t *from, uint8_t at, uint8_t n)
{
	uint32_t v = 0;

	while (n-- != 0u)
	{
		v = ((v << 1) | ((uint32_t) (from[at >> 3] >> (7u - (at & 7u))) & 1u));
		at++;
	}
	return v;
}

void dmrAmbeUnpack(const uint8_t frame[9], uint8_t bits[7])
{
	uint8_t row[9] = { 0 };
	uint16_t d0, d1;

	for (uint8_t a = 0; a < 72u; a++)
	{
		if ((frame[a >> 3] >> (7u - (a & 7u))) & 1u)
		{
			uint8_t p = airPlace(a);

			row[p >> 3] |= (uint8_t) (0x80u >> (p & 7u));
		}
	}
	(void) fec_golay23_decode(bitsGet(row, 0, 23), &d0);
	(void) fec_golay23_decode((bitsGet(row, 24, 23) ^ whitening(d0)), &d1);
	memset(bits, 0, 7);
	bitsPut(bits, 0, 12, d0);
	bitsPut(bits, 12, 12, d1);
	bitsPut(bits, 24, 25, bitsGet(row, 47, 25));
}

void dmrAmbePack(const uint8_t bits[7], uint8_t frame[9])
{
	uint8_t row[9];
	uint16_t d0 = (uint16_t) bitsGet(bits, 0, 12);

	bitsPut(row, 0, 24, fec_golay24_encode(d0));
	bitsPut(row, 24, 23, (fec_golay23_encode((uint16_t) bitsGet(bits, 12, 12)) ^ whitening(d0)));
	bitsPut(row, 47, 25, bitsGet(bits, 24, 25));
	memset(frame, 0, 9);
	for (uint8_t a = 0; a < 72u; a++)
	{
		uint8_t p = airPlace(a);

		if ((row[p >> 3] >> (7u - (p & 7u))) & 1u)
		{
			frame[a >> 3] |= (uint8_t) (0x80u >> (a & 7u));
		}
	}
}

// ---------------------------------------------------------------------------
// The late entry: MI and a 4-bit CRC, 36 bits, in three Golay(24,12) words. Word p is in frame p of each burst, the data in A,
// B and C, the parity in D, E and F, in the frame's last four vocoder bits
// ---------------------------------------------------------------------------
static uint8_t lateCrc(uint32_t mi)
{
	uint8_t c = 0;

	for (uint8_t i = 0; i < 32u; i++)
	{
		uint8_t in = (uint8_t) (((mi >> (31u - i)) & 1u) ^ ((c >> 3) & 1u));

		c = (uint8_t) (((c << 1) & 0x0Fu) ^ (in ? 0x03u : 0u));
	}
	return (uint8_t) (c ^ 0x0Fu);
}

// These radios' code is the usual one but for two parity bits, turned over with the parity of five of the data bits
static uint32_t lateTwist(uint16_t data)
{
	return (uint32_t) (__builtin_parity(data & 0x0DCu) ? 0x201u : 0u);
}

static uint8_t lateGet(const uint8_t bits[7])
{
	return (uint8_t) (((bits[5] << 1) | (bits[6] >> 7)) & 0x0Fu);
}

static void latePut(uint8_t bits[7], uint8_t v)
{
	bits[5] = (uint8_t) ((bits[5] & 0xF8u) | (v >> 1));
	bits[6] = (uint8_t) (v << 7);
}

// The bits lost in one word, or -1. Both ways of the code are taken, the better one of them
static int lateDecode(uint32_t word, uint16_t *data)
{
	int best = -1;

	for (uint8_t twist = 0; twist < 3u; twist++)
	{
		uint16_t d;
		int e = fec_golay24_decode((word ^ ((twist == 1u) ? 0x201u : 0u)), &d);

		if ((e >= 0) && ((twist == 2u) || ((lateTwist(d) != 0u) == (twist == 1u))) && ((best < 0) || (e < best)))
		{
			best = e;
			*data = d;
		}
	}
	return best;
}

static bool lateMi(const uint32_t word[3], uint32_t *mi, uint8_t *errors)
{
	uint16_t d[3] = { 0 };

	*errors = 0;
	for (uint8_t p = 0; p < 3u; p++)
	{
		int e = lateDecode(word[p], &d[p]);

		if (e < 0)
		{
			return false;
		}
		*errors = (uint8_t) (*errors + e);
	}
	*mi = (((uint32_t) d[0] << 20) | ((uint32_t) d[1] << 8) | ((uint32_t) d[2] >> 4));
	return ((d[2] & 0x0Fu) == lateCrc(*mi));
}

// ---------------------------------------------------------------------------
// Transmit
// ---------------------------------------------------------------------------
void dmrAesTxOpen(dmrAesTx_t *t, uint32_t mi)
{
	memset(t, 0, sizeof(*t));
	t->nextMi = ((mi != 0u) ? mi : 1u); // 0 would stay 0
}

void dmrAesTxPi(const dmrAesTx_t *t, uint8_t keyId, uint32_t destination, uint8_t pi[DMRAES_PI_BYTES])
{
	pi[0] = DMRAES_ALG;
	pi[1] = 0x10u;
	pi[2] = keyId;
	bitsPut(pi, 24, 32, t->nextMi);
	bitsPut(pi, 56, 24, (destination & 0x00FFFFFFu));
}

void dmrAesTxBurst(dmrAesTx_t *t, const dmrAesKey_t *k, uint8_t seq, const uint8_t in[DMRAES_BURST_BYTES], uint8_t out[DMRAES_BURST_BYTES])
{
	if (seq == 0u)
	{
		uint32_t mi = t->nextMi;
		uint16_t d[3];

		t->nextMi = dmrAesNextMi(mi, NULL);
		streamStart(&t->ks, k, mi);
		d[0] = (uint16_t) (t->nextMi >> 20);
		d[1] = (uint16_t) ((t->nextMi >> 8) & 0xFFFu);
		d[2] = (uint16_t) (((t->nextMi & 0xFFu) << 4) | lateCrc(t->nextMi));
		for (uint8_t p = 0; p < 3u; p++)
		{
			t->late[p] = d[p];
			t->lateParity[p] = (uint16_t) ((fec_golay24_encode(d[p]) ^ lateTwist(d[p])) & 0xFFFu);
		}
	}
	for (uint8_t f = 0; f < 3u; f++)
	{
		uint8_t bits[7];

		dmrAmbeUnpack(&in[f * 9u], bits);
		streamAdd(&t->ks, k, t->ks.mi, (uint8_t) ((seq * 3u) + f), bits);
		latePut(bits, (uint8_t) ((((seq < 3u) ? t->late[f] : t->lateParity[f]) >> (8u - (4u * (seq % 3u)))) & 0x0Fu));
		dmrAmbePack(bits, &out[f * 9u]);
	}
}

void dmrAesTxKeyInfo(uint8_t keyId, uint8_t rc[4])
{
	// Hamming(16,11,4), sent twice, the second half a turn on
	static const uint8_t TAKES[5][7] = { { 0, 1, 2, 3, 5, 7, 8 }, { 1, 2, 3, 4, 6, 8, 9 }, { 2, 3, 4, 5, 7, 9, 10 }, { 0, 1, 2, 4, 6, 7, 10 }, { 0, 2, 5, 6, 8, 9, 10 } };
	uint16_t info = (uint16_t) (((uint16_t) keyId << 3) | (DMRAES_ALG & 7u));
	uint16_t row = (uint16_t) (info << 5);

	for (uint8_t p = 0; p < 5u; p++)
	{
		uint8_t sum = 0;

		for (uint8_t i = 0; i < 7u; i++)
		{
			sum ^= (uint8_t) ((info >> (10u - TAKES[p][i])) & 1u);
		}
		row |= (uint16_t) (sum << (4u - p));
	}
	memset(rc, 0, 4);
	for (uint8_t a = 0; a < 32u; a++)
	{
		uint8_t from = (uint8_t) ((a & 1u) ? (((a >> 1) + 8u) & 15u) : (a >> 1));

		if ((row >> (15u - from)) & 1u)
		{
			rc[a >> 3] |= (uint8_t) (0x80u >> (a & 7u));
		}
	}
}

// ---------------------------------------------------------------------------
// Receive
// ---------------------------------------------------------------------------
void dmrAesRxOpen(dmrAesRx_t *r)
{
	memset(r, 0, sizeof(*r));
}

bool dmrAesRxPi(dmrAesRx_t *r, const uint8_t *pi, uint32_t ms)
{
	if ((pi[1] != 0x10u) || ((pi[0] & 0xF0u) != 0x20u && (pi[0] != 0x05u)))
	{
		return false;
	}
	r->alg = (((pi[0] == DMRAES_ALG) || (pi[0] == 0x05u)) ? DMRAES_ALG : pi[0]);
	r->keyId = pi[2];
	r->nextMi = bitsGet(pi, 24, 32);
	r->nextKnown = (r->nextMi != 0u);
	r->piSeen = true;
	r->miKnown = false;
	r->otherMi = 0;
	r->seq = SF_BURSTS; // the voice's first burst is the next one
	r->nibbles = 0;
	r->lastMs = ms;
	return true;
}

void dmrAesRxKeyInfo(dmrAesRx_t *r, uint8_t keyId, uint8_t alg)
{
	if (r->piSeen == false)
	{
		r->keyId = keyId;
		r->alg = (((alg & 7u) == (DMRAES_ALG & 7u)) ? DMRAES_ALG : (uint8_t) (0x20u | (alg & 7u)));
	}
}

static void rxNextSuperframe(dmrAesRx_t *r)
{
	if (r->nibbles == 0x3Fu)
	{
		uint32_t mi;
		uint8_t errors;

		// Its check is four bits only: what it says is taken when it is what was expected, when it was read easily and
		// nothing is known yet, or when two superframes agree - on another call, then
		if (lateMi(r->word, &mi, &errors) && (mi != 0u))
		{
			if ((mi == r->otherMi) || ((r->nextKnown == false) && (errors <= LATE_EASY)))
			{
				r->nextMi = mi;
				r->nextKnown = true;
			}
			r->otherMi = ((mi != r->nextMi) ? mi : 0u);
		}
	}
	r->otherMi = ((r->otherMi != 0u) ? dmrAesNextMi(r->otherMi, NULL) : 0u);
	r->mi = r->nextMi;
	r->miKnown = r->nextKnown;
	if (r->nextKnown)
	{
		r->nextMi = dmrAesNextMi(r->mi, NULL);
	}
	r->nibbles = 0;
	if (r->superframes < 255u)
	{
		r->superframes++;
	}
}

bool dmrAesRxBurst(dmrAesRx_t *r, const dmrAesKey_t *k, uint8_t seq, uint32_t ms, uint8_t burst[DMRAES_BURST_BYTES])
{
	bool open;

	if ((seq == 0u) || (seq > SF_BURSTS))
	{
		return false;
	}
	if (r->seq != 0u)
	{
		// How many bursts on: from its place, and from the time how many whole superframes were lost with it
		uint32_t steps = (((seq + SF_BURSTS - r->seq - 1u) % SF_BURSTS) + 1u);
		uint32_t late = (ms - r->lastMs);
		uint32_t whole = ((late > (steps * BURST_MS)) ? ((late - (steps * BURST_MS) + (SF_MS / 2u)) / SF_MS) : 0u);

		if (whole > 30u)
		{
			dmrAesRxOpen(r); // over ten seconds: another call
		}
		else
		{
			for (uint32_t n = ((r->seq + steps + (whole * SF_BURSTS) - 1u) / SF_BURSTS); n != 0u; n--)
			{
				rxNextSuperframe(r);
			}
		}
	}
	r->seq = seq;
	r->lastMs = ms;

	open = ((k != NULL) && r->miKnown);
	for (uint8_t f = 0; f < 3u; f++)
	{
		uint8_t bits[7];

		dmrAmbeUnpack(&burst[f * 9u], bits);
		r->word[f] = ((r->word[f] & ~(0x0FUL << (24u - (4u * seq)))) | ((uint32_t) lateGet(bits) << (24u - (4u * seq))));
		if (open && (memcmp(bits, SILENCE_BITS, sizeof(bits)) != 0))
		{
			streamAdd(&r->ks, k, r->mi, (uint8_t) (((seq - 1u) * 3u) + f), bits);
			dmrAmbePack(bits, &burst[f * 9u]);
		}
	}
	r->nibbles |= (uint8_t) (1u << (seq - 1u));
	return open;
}
