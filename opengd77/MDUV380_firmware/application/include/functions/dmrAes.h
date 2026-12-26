/*
 * Copyright (C) 2026 TA8BMO
 *
 * The radio's side of DMR AES-256 (rfDmrAes.h): four keys kept in the radio, the channel's choice of one, and what
 * HR-C6000.c calls for a voice it receives or sends.
 *
 * Nothing changes until a key is stored: a channel without a key talks as before, and an encrypted call stays silent.
 * A channel that asks for a key the radio does not have does not transmit at all.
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
#ifndef _OPENGD77_DMRAES_H_
#define _OPENGD77_DMRAES_H_

#include <stdbool.h>
#include <stdint.h>
#include "functions/codeplug.h"
#include "functions/rfDmrAes.h"

#define DMRAES_SLOTS   4u

typedef struct
{
	uint8_t id;                            // the key number the radios tell each other, 1 .. 255. 0: this place is free
	uint8_t key[DMRAES_KEY_BYTES];
} dmrAesSlot_t;

// Kept in flash with the settings
void dmrAesDefaults(void);
void dmrAesLoad(void);
bool dmrAesSave(void);
const dmrAesSlot_t *dmrAesSlots(void);
void dmrAesPut(const dmrAesSlot_t slots[DMRAES_SLOTS]);
bool dmrAesHasKeys(void);
uint32_t dmrAesCheck(const uint8_t key[DMRAES_KEY_BYTES]);           // 24 bits: the same on two radios, the same key

// The channel's or VFO's key: 0 none, else place 1 .. DMRAES_SLOTS. A DMR channel's (ALL too), nothing on any other
uint8_t dmrAesChannelSlot(const struct_codeplugChannel_t *ch);
void dmrAesChannelSet(struct_codeplugChannel_t *ch, uint8_t slot);
uint8_t dmrAesStoredSlot(const struct_codeplugChannel_t *ch, int channelNumber); // the stored channel's if this one is not on DMR now
void dmrAesChannelStore(struct_codeplugChannel_t *stored, const struct_codeplugChannel_t *asItWas, uint8_t slot);
void dmrAesChannelFollow(struct_codeplugChannel_t *ch, int channelNumber); // its mode was changed for now: the stored channel's again
bool dmrAesMayTransmit(void);                                        // false: DMR, and the channel's key is not there
bool dmrAesIsShown(void);                                            // "AES" for "DMR" in the header

// HR-C6000.c, sending. The task arms it when the PTT goes down, and has each burst ready before the interrupt takes it
void dmrAesTxArm(const struct_codeplugChannel_t *ch);                // NULL: this one is not encrypted
void dmrAesTxStart(void);
void dmrAesTxStop(void);
bool dmrAesTxIsOn(void);
void dmrAesTxHeader(uint32_t destination, uint8_t pi[DMRAES_PI_BYTES], uint8_t rc[4]);
bool dmrAesTxWants(uint8_t seq);
void dmrAesTxPrepare(uint8_t seq, const uint8_t burst[DMRAES_BURST_BYTES]);
void dmrAesTxCommit(uint8_t seq);                                    // with the interrupt held off
const uint8_t *dmrAesTxTake(uint8_t seq, const uint8_t silence[DMRAES_BURST_BYTES]); // interrupt

// HR-C6000.c, receiving
void dmrAesRxCallStarts(void);                                       // or has ended
void dmrAesRxLc(bool encrypted);
bool dmrAesRxHeader(const uint8_t *pi, uint32_t ms);                 // true: it was one
bool dmrAesRxWantsKeyNumber(void);
void dmrAesRxKeyNumber(uint8_t id, uint8_t alg);
bool dmrAesRxVoice(uint8_t burst[DMRAES_BURST_BYTES], uint8_t seq, uint32_t ms); // false: it has to stay silent
bool dmrAesRxIsOpen(void);                 // the call being heard is decrypted with one of our keys
bool dmrAesRxMayOpen(void);                                          // the call is heard, or it is too early to say

#endif
