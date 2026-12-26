/*
 * Copyright (C) 2026 TA8BMO
 *
 * DMR voice with AES-256, as other DMR radios with it do it: the 49 vocoder bits of each voice frame, between the vocoder
 * and its FEC, are added to an AES-256 OFB key stream that starts anew with each superframe (360 ms).
 *
 *   PI header     one burst before the voice: algorithm, key number, the first superframe's message indicator (MI)
 *   MI            32 bits, a shift register: each superframe's is the one before run on by 32 steps, and it also gives the
 *                 128-bit start value (IV)
 *   late entry    the next superframe's MI, with a check, in four bits of each voice frame of this one (they are not voice:
 *                 the vocoder's least important ones)
 *   burst F       algorithm and key number again, in its embedded signalling
 *
 * No RTOS or board call: sim/host/test_dmraes.c runs it as it is. The keys and the channels' choice: dmrAes.h.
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
#ifndef _OPENGD77_RFDMRAES_H_
#define _OPENGD77_RFDMRAES_H_

#include <stdbool.h>
#include <stdint.h>

#define DMRAES_KEY_BYTES    32u
#define DMRAES_ALG          0x25u     // AES-256 in the PI header; 0x05 in burst F (three bits), and in some radios' PI header
#define DMRAES_BURST_BYTES  27u       // three voice frames of 72 bits, first bit on the air in bit 7
#define DMRAES_PI_BYTES     10u

typedef struct
{
	uint8_t round[15][16];               // the key schedule
} dmrAesKey_t;

typedef struct
{
	uint8_t block[16];                   // the key stream's block in use
	uint8_t at;                          // superframe bytes made so far / 16
	uint32_t mi;                         // of the superframe the block is of
	bool on;
} dmrAesStream_t;

typedef struct
{
	dmrAesStream_t ks;
	uint32_t nextMi;                     // the superframe's after this one
	uint16_t late[3];                    // this superframe's late entry words, to be sent: data << 12 | parity, in two halves
	uint16_t lateParity[3];
} dmrAesTx_t;

typedef struct
{
	dmrAesStream_t ks;
	uint32_t mi;                         // this superframe's
	uint32_t nextMi;
	bool miKnown;
	bool nextKnown;
	uint8_t seq;                         // the last burst's place, 1 .. 6; 0: none yet
	uint8_t nibbles;                     // which bursts' late entry bits are there (bit 0: A)
	uint32_t lastMs;                     // when that burst came
	uint32_t otherMi;                    // a late entry that said something else: what the next one has to say then
	uint32_t word[3];
	bool piSeen;
	uint8_t alg;                         // 0: not told yet
	uint8_t keyId;
	uint8_t superframes;                 // heard since the call began (saturates)
} dmrAesRx_t;

void dmrAesKeySetup(dmrAesKey_t *k, const uint8_t key[DMRAES_KEY_BYTES]);
void dmrAesBlock(const dmrAesKey_t *k, const uint8_t in[16], uint8_t out[16]);
uint32_t dmrAesNextMi(uint32_t mi, uint8_t steps32[4]); // the next one; steps32 (or NULL): the same, as four bytes

// One 72-bit voice frame and its 49 vocoder bits (bit 7 of byte 0 first)
void dmrAmbeUnpack(const uint8_t frame[9], uint8_t bits[7]);
void dmrAmbePack(const uint8_t bits[7], uint8_t frame[9]);

void dmrAesTxOpen(dmrAesTx_t *t, uint32_t mi);
void dmrAesTxPi(const dmrAesTx_t *t, uint8_t keyId, uint32_t destination, uint8_t pi[DMRAES_PI_BYTES]); // before the first burst; the chip adds the CRC
void dmrAesTxBurst(dmrAesTx_t *t, const dmrAesKey_t *k, uint8_t seq, const uint8_t in[DMRAES_BURST_BYTES], uint8_t out[DMRAES_BURST_BYTES]); // seq 0 .. 5
void dmrAesTxKeyInfo(uint8_t keyId, uint8_t rc[4]);     // burst F's embedded signalling: the 32 bits as they go out

void dmrAesRxOpen(dmrAesRx_t *r);
bool dmrAesRxPi(dmrAesRx_t *r, const uint8_t *pi, uint32_t ms);   // false: not a PI header of ours
void dmrAesRxKeyInfo(dmrAesRx_t *r, uint8_t keyId, uint8_t alg);  // from burst F
// seq 1 .. 6. k NULL: no key for it. True: the burst is clear now; false: it is still encrypted
bool dmrAesRxBurst(dmrAesRx_t *r, const dmrAesKey_t *k, uint8_t seq, uint32_t ms, uint8_t burst[DMRAES_BURST_BYTES]);

#endif
