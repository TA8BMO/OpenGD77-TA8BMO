/*
 * Copyright (C) 2026 TA8BMO
 *
 * DMR AES-256: the keys, the channels' choice, and the calls for HR-C6000.c (dmrAes.h).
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
#include <stddef.h>
#include <string.h>
#if ! defined(DMRAES_HOST_TEST)
#include "main.h"
#endif
#include "functions/dmrAes.h"
#include "functions/digModes.h"
#include "functions/p25RxTest.h"
#include "functions/rfM17.h"      // m17_crc()
#include "functions/settings.h"
#include "functions/ticks.h"
#include "functions/trx.h"
#include "hardware/EEPROM.h"
#include "applicationMain.h"

#define AES_ADDRESS   0x62D4      // after the automatic digipeater's settings (aprsDigi.c)
#define AES_MAGIC     0x31534541u // "AES1"

// The channel's byte _UNUSED_1. On FM it is the 5-Tone code's last digit and its mode: 5 with a mode that there is not. The
// other digital modes' has the top bit
#define CH_TAG        0x58u
#define CH_TAG_MASK   0xFCu

#define RX_WAIT_SUPERFRAMES   4u  // so long an encrypted call may take to open

typedef struct
{
	uint32_t magic;
	dmrAesSlot_t slot[DMRAES_SLOTS];
	uint16_t spare;
	uint16_t crc;
} aesRecord_t;

_Static_assert((sizeof(aesRecord_t) == 140u) && ((AES_ADDRESS + sizeof(aesRecord_t)) <= 0x6400u), "aesRecord_t: not the size or the place the flash has");

static aesRecord_t rec;
static bool dirty = false;

static struct
{
	dmrAesKey_t key;              // one is enough: the radio does not hear while it sends
	uint8_t loaded;               // whose it is, 0: nobody's

	dmrAesTx_t tx;
	volatile bool txOn;
	volatile bool txReady;
	uint8_t txReadySeq;
	uint8_t txSlot;
	uint8_t txBurst[DMRAES_BURST_BYTES];
	dmrAesTx_t nextTx;            // the task's own copy, for the burst it is at
	uint8_t nextBurst[DMRAES_BURST_BYTES];

	dmrAesRx_t rx;
	bool rxEncrypted;
	bool rxOpen;
	uint8_t rxLastId;             // burst F's, not believed yet
	uint8_t rxLastAlg;
} aes;

extern bool spiFlashInitHasFailed;

// ---------------------------------------------------------------------------
// The keys
// ---------------------------------------------------------------------------
static uint16_t recordCrc(void)
{
	return m17_crc((const uint8_t *) &rec, (uint16_t) offsetof(aesRecord_t, crc));
}

static void recordDefaults(void)
{
	memset(&rec, 0, sizeof(rec));
	rec.magic = AES_MAGIC;
	aes.loaded = 0;
}

void dmrAesDefaults(void)
{
	recordDefaults();
	dirty = true;
}

void dmrAesLoad(void)
{
	if ((EEPROM_Read(AES_ADDRESS, (uint8_t *) &rec, (int) sizeof(rec)) == false) || (rec.magic != AES_MAGIC) || (rec.crc != recordCrc()))
	{
		recordDefaults();
	}
	aes.loaded = 0;
	dirty = false;
}

bool dmrAesSave(void)
{
	if (dirty && (spiFlashInitHasFailed == false))
	{
		rec.crc = recordCrc();
		if (EEPROM_Write(AES_ADDRESS, (uint8_t *) &rec, (int) sizeof(rec)) == false)
		{
			return false;
		}
		dirty = false;
	}
	return true;
}

const dmrAesSlot_t *dmrAesSlots(void)
{
	return rec.slot;
}

void dmrAesPut(const dmrAesSlot_t slots[DMRAES_SLOTS])
{
	if (memcmp(rec.slot, slots, sizeof(rec.slot)) != 0)
	{
		memcpy(rec.slot, slots, sizeof(rec.slot));
		aes.loaded = 0;
		dirty = true;
	}
}

bool dmrAesHasKeys(void)
{
	return ((rec.slot[0].id | rec.slot[1].id | rec.slot[2].id | rec.slot[3].id) != 0u);
}

static uint8_t slotOfId(uint8_t id)
{
	for (uint8_t i = 0; (id != 0u) && (i < DMRAES_SLOTS); i++)
	{
		if (rec.slot[i].id == id)
		{
			return (uint8_t) (i + 1u);
		}
	}
	return 0;
}

static void keyLoad(uint8_t slot)
{
	if (aes.loaded != slot)
	{
		aes.loaded = 0;
		dmrAesKeySetup(&aes.key, rec.slot[slot - 1u].key);
		aes.loaded = slot;
	}
}

uint32_t dmrAesCheck(const uint8_t key[DMRAES_KEY_BYTES])
{
	dmrAesKey_t k;
	uint8_t block[16] = { 0 };

	dmrAesKeySetup(&k, key);
	dmrAesBlock(&k, block, block);
	return (((uint32_t) block[0] << 16) | ((uint32_t) block[1] << 8) | block[2]);
}

// ---------------------------------------------------------------------------
// The channel
// ---------------------------------------------------------------------------
static bool channelIsDmr(const struct_codeplugChannel_t *ch)
{
	return ((ch->chMode == RADIO_MODE_DIGITAL) && (codeplugChannelDigitalMode(ch) == 0u));
}

uint8_t dmrAesChannelSlot(const struct_codeplugChannel_t *ch)
{
	return ((channelIsDmr(ch) && ((ch->_UNUSED_1 & CH_TAG_MASK) == CH_TAG)) ? (uint8_t) ((ch->_UNUSED_1 & (uint8_t) ~CH_TAG_MASK) + 1u) : 0u);
}

void dmrAesChannelSet(struct_codeplugChannel_t *ch, uint8_t slot)
{
	if ((slot != 0u) && (slot <= DMRAES_SLOTS))
	{
		if (channelIsDmr(ch))
		{
			ch->_UNUSED_1 = (uint8_t) (CH_TAG | (slot - 1u));
		}
	}
	else if ((ch->_UNUSED_1 & CH_TAG_MASK) == CH_TAG)
	{
		ch->_UNUSED_1 = 0;
	}
}

void dmrAesChannelFollow(struct_codeplugChannel_t *ch, int channelNumber)
{
	uint8_t slot = (channelIsDmr(ch) ? dmrAesChannelSlot(ch) : 0u); // DMR to ALL: as it is

	if (channelIsDmr(ch) && (slot == 0u) && (channelNumber > 0))
	{
		struct_codeplugChannel_t stored;

		codeplugChannelGetDataForIndex(channelNumber, &stored);
		slot = dmrAesChannelSlot(&stored);
	}
	dmrAesChannelSet(ch, slot);
}

uint8_t dmrAesStoredSlot(const struct_codeplugChannel_t *ch, int channelNumber)
{
	struct_codeplugChannel_t stored;

	if (channelIsDmr(ch) || (channelNumber <= 0))
	{
		return dmrAesChannelSlot(ch);
	}
	codeplugChannelGetDataForIndex(channelNumber, &stored);
	return dmrAesChannelSlot(&stored);
}

// The choice into the channel as it is in the codeplug. It can be on another mode there than here: then the byte is that mode's
void dmrAesChannelStore(struct_codeplugChannel_t *stored, const struct_codeplugChannel_t *asItWas, uint8_t slot)
{
	if (channelIsDmr(stored))
	{
		dmrAesChannelSet(stored, slot);
	}
	else if ((stored->_UNUSED_1 & CH_TAG_MASK) == CH_TAG)
	{
		stored->_UNUSED_1 = asItWas->_UNUSED_1;
	}
}

bool dmrAesMayTransmit(void)
{
	uint8_t slot = ((currentChannelData != NULL) ? dmrAesChannelSlot(currentChannelData) : 0u);

	return ((slot == 0u) || (rec.slot[slot - 1u].id != 0u) || (trxGetMode() != RADIO_MODE_DIGITAL) || (settingsUsbMode == USB_MODE_HOTSPOT) || digModeEngineIsOn());
}

bool dmrAesIsShown(void)
{
	return (aes.rxOpen || ((currentChannelData != NULL) && (dmrAesChannelSlot(currentChannelData) != 0u)));
}

// ---------------------------------------------------------------------------
// Transmit
// ---------------------------------------------------------------------------
// The start value of a call. It is told to everyone, but the same one twice with one key would give away both calls
static uint32_t randomWord(void)
{
	static uint32_t last = 0;
	uint32_t r = 0;

#if ! defined(DMRAES_HOST_TEST)
	RCC->AHB2ENR |= RCC_AHB2ENR_RNGEN;
	(void) RCC->AHB2ENR;
	RNG->CR = RNG_CR_RNGEN;
	for (uint8_t n = 0; n < 2u; n++) // the first one after it is switched on is not to be used
	{
		uint32_t wait = 2000u;

		while (((RNG->SR & RNG_SR_DRDY) == 0u) && (--wait != 0u))
		{
		}
		if ((wait != 0u) && ((RNG->SR & (RNG_SR_SECS | RNG_SR_CECS)) == 0u))
		{
			r = RNG->DR;
		}
	}
	RNG->CR = 0;
	RCC->AHB2ENR &= ~RCC_AHB2ENR_RNGEN;
	r ^= (SysTick->VAL << 13);
#endif
	last = (dmrAesNextMi((last ^ 0x5A17C3E9u), NULL) + (ticksGetMillis() * 2654435761u)) ^ r;
	return ((last != 0u) ? last : 1u);
}

void dmrAesTxArm(const struct_codeplugChannel_t *ch)
{
	uint8_t slot = ((ch != NULL) ? dmrAesChannelSlot(ch) : 0u);

	aes.txOn = false;
	if ((slot != 0u) && (rec.slot[slot - 1u].id != 0u))
	{
		keyLoad(slot);
		aes.txSlot = slot;
		dmrAesTxOpen(&aes.tx, randomWord());
		aes.txReady = false;
		aes.txOn = true;
	}
}

void dmrAesTxStart(void)
{
	aes.txReady = false;
}

void dmrAesTxStop(void)
{
	aes.txOn = false;
}

bool dmrAesTxIsOn(void)
{
	return aes.txOn;
}

void dmrAesTxHeader(uint32_t destination, uint8_t pi[DMRAES_PI_BYTES], uint8_t rc[4])
{
	uint8_t id = rec.slot[aes.txSlot - 1u].id;

	dmrAesTxPi(&aes.tx, id, destination, pi);
	dmrAesTxKeyInfo(id, rc);
}

bool dmrAesTxWants(uint8_t seq)
{
	return (aes.txOn && ((aes.txReady == false) || (aes.txReadySeq != seq)));
}

void dmrAesTxPrepare(uint8_t seq, const uint8_t burst[DMRAES_BURST_BYTES])
{
	aes.nextTx = aes.tx;
	dmrAesTxBurst(&aes.nextTx, &aes.key, seq, burst, aes.nextBurst);
}

void dmrAesTxCommit(uint8_t seq)
{
	aes.tx = aes.nextTx;
	memcpy(aes.txBurst, aes.nextBurst, sizeof(aes.txBurst));
	aes.txReadySeq = seq;
	aes.txReady = true;
}

const uint8_t *dmrAesTxTake(uint8_t seq, const uint8_t silence[DMRAES_BURST_BYTES])
{
	if ((aes.txReady == false) || (aes.txReadySeq != seq))
	{
		dmrAesTxBurst(&aes.tx, &aes.key, seq, silence, aes.txBurst); // the voice is late
	}
	aes.txReady = false;
	return aes.txBurst;
}

// ---------------------------------------------------------------------------
// Receive
// ---------------------------------------------------------------------------
static void rxOpenSet(bool open)
{
	if (open != aes.rxOpen)
	{
		aes.rxOpen = open;
		headerRowIsDirty = true;
	}
}

void dmrAesRxCallStarts(void)
{
	dmrAesRxOpen(&aes.rx);
	aes.rxEncrypted = false;
	aes.rxLastId = aes.rxLastAlg = 0;
	rxOpenSet(false);
}

void dmrAesRxLc(bool encrypted)
{
	aes.rxEncrypted = encrypted;
}

bool dmrAesRxHeader(const uint8_t *pi, uint32_t ms)
{
	if (dmrAesRxPi(&aes.rx, pi, ms) == false)
	{
		return false;
	}
	aes.rxEncrypted = true;
	return true;
}

bool dmrAesRxWantsKeyNumber(void)
{
	return (aes.rxEncrypted && (aes.rx.piSeen == false) && dmrAesHasKeys());
}

// One of ours is taken at once. That it is somebody else's only when it is said twice: its check is not known here
void dmrAesRxKeyNumber(uint8_t id, uint8_t alg)
{
	if (((alg == (DMRAES_ALG & 7u)) && (slotOfId(id) != 0u)) || ((alg != 0u) && (id == aes.rxLastId) && (alg == aes.rxLastAlg)))
	{
		dmrAesRxKeyInfo(&aes.rx, id, alg);
	}
	aes.rxLastId = id;
	aes.rxLastAlg = alg;
}

static uint8_t rxSlot(void)
{
	uint8_t slot;

	if (aes.rx.alg != 0u)
	{
		return ((aes.rx.alg == DMRAES_ALG) ? slotOfId(aes.rx.keyId) : 0u);
	}
	if (aes.rx.superframes < 2u)
	{
		return 0;
	}
	// It did not say which key: the channel's, or the only one there is
	slot = ((currentChannelData != NULL) ? dmrAesChannelSlot(currentChannelData) : 0u);
	if ((slot != 0u) && (rec.slot[slot - 1u].id != 0u))
	{
		return slot;
	}
	slot = 0;
	for (uint8_t i = 0; i < DMRAES_SLOTS; i++)
	{
		if (rec.slot[i].id != 0u)
		{
			if (slot != 0u)
			{
				return 0;
			}
			slot = (uint8_t) (i + 1u);
		}
	}
	return slot;
}

bool dmrAesRxVoice(uint8_t burst[DMRAES_BURST_BYTES], uint8_t seq, uint32_t ms)
{
	uint8_t slot;
	bool open;

	if (aes.txOn)
	{
		return (aes.rxEncrypted == false); // the key in use is the sender's
	}
	slot = (aes.rxEncrypted ? rxSlot() : 0u);
	if (slot != 0u)
	{
		keyLoad(slot);
	}
	open = dmrAesRxBurst(&aes.rx, ((slot != 0u) ? &aes.key : NULL), seq, ms, burst);
	rxOpenSet(open);
	return (open || (aes.rxEncrypted == false));
}

bool dmrAesRxIsOpen(void)
{
	return aes.rxOpen;
}

bool dmrAesRxMayOpen(void)
{
	return (dmrAesHasKeys() && (aes.rxOpen || ((aes.rx.superframes < RX_WAIT_SUPERFRAMES) && ((aes.rx.alg == 0u) || (rxSlot() != 0u)))));
}
