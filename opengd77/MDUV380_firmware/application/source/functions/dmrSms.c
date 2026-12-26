/*
 * Copyright (C) 2026 TA8BMO
 *
 * DMR text messages (TA8BMO, v2.1).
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
#include <stdio.h>
#include <string.h>
#include "functions/aprs.h"
#include "functions/aprsAuto.h"
#include "functions/aprsInbox.h"
#include "functions/codeplug.h"
#include "functions/digModes.h"
#include "functions/dmrAes.h"
#include "functions/dmrSms.h"
#include "functions/p25RxTest.h"
#include "functions/settings.h"
#include "functions/sound.h"
#include "functions/ticks.h"
#include "functions/trx.h"
#include "hardware/HR-C6000.h"
#include "hardware/HX8353E.h"
#include "io/buttons.h"
#include "user_interface/menuSystem.h"
#include "user_interface/uiAbMode.h"
#include "user_interface/uiAprsDigi.h"
#include "user_interface/uiGlobals.h"
#include "user_interface/uiLocalisation.h"
#include "user_interface/uiUtilities.h"

// A message on the air: "preamble" control blocks that say how many bursts follow, the packet's header, and its data in blocks,
// one burst per frame of 60 ms in one timeslot. The chip adds the error correction, and the checks of the first two kinds; the
// check over the whole packet is done here.

#define PREAMBLES        16u           // BrandMeister gives no answer to a message with one or two
#define PREAMBLES_ANSWER 3u
#define BLOCKS_MAX       36u
#define RAW_BYTES        (24u * DMR_SMS_BURST_MAX) // 24 blocks at rate 3/4, 36 at rate 1/2
#define FRAME_MS         60u
#define FRAME_OFF_MS     20u           // so far from its time a block is another timeslot's, or noise
#define AGAIN_MS         10000u        // the same header so soon: the packet once more, what is missing may be in it
#define COPY_MS          90000u        // the same words from the same radio so soon: a copy
#define TMS_PORT         4007u
#define TEXT_PORT        5016u

#define ANSWER_GAP_MS    1500u         // from the packet's answer to the message's own
#define ANSWER_LATE_MS   5000u         // the other side has given up by then
#define SEND_LATE_MS     15000u        // no free channel for so long: not sent
#define WAKE_MS          8000u         // the repeater does not come up
#define ON_AIR_MS        9000u
#define DELIVERED_MS     40000u        // how long the other side's word is waited for
#define FREE_MS          250u          // how long nothing may have been heard

typedef enum { TX_NONE = 0, TX_WANTED, TX_RUNS, TX_ENDS } txPhase_t;
typedef enum { JOB_ANSWER = 0, JOB_TMS_ANSWER, JOB_TEXT, JOBS } job_t;

// ------------------------------------------------------------------------------------------------------------------- receiving

static struct
{
	volatile enum { RX_NONE = 0, RX_BLOCKS, RX_READY } state; // RX_READY: the main loop's, the interrupt leaves it alone
	uint8_t header[12];
	uint8_t blocks;
	uint8_t type;                      // of the blocks, 0: none yet
	uint8_t got[(BLOCKS_MAX + 7u) / 8u];
	uint32_t startMs;
	uint8_t raw[RAW_BYTES];
} rx;

static uint32_t id24(const uint8_t *p)
{
	return (((uint32_t) p[0] << 16) | ((uint32_t) p[1] << 8) | p[2]);
}

static uint8_t *putId(uint8_t *p, uint32_t id)
{
	p[0] = (uint8_t) (id >> 16);
	p[1] = (uint8_t) (id >> 8);
	p[2] = (uint8_t) id;
	return &p[3];
}

static bool headerIsGood(const uint8_t *h)
{
	uint16_t crc = 0;

	for (int i = 0; i < 10; i++)
	{
		crc ^= (uint16_t) (h[i] << 8);
		for (int b = 0; b < 8; b++)
		{
			crc = (uint16_t) ((crc << 1) ^ (((crc & 0x8000u) != 0u) ? 0x1021u : 0u));
		}
	}
	crc ^= (0xFFFFu ^ 0xCCCCu);
	return ((h[10] == (crc >> 8)) && (h[11] == (crc & 0xFFu)));
}

static bool isShortData(const uint8_t *h)
{
	return ((h[0] & 0x0Fu) == 13u);
}

static bool isToGroup(const uint8_t *h)
{
	return ((h[0] & 0x80u) != 0u);
}

static bool isForUs(const uint8_t *h)
{
	uint32_t to = id24(&h[2]);

	return (isToGroup(h) ? ((to == 0xFFFFFFu) || (((trxTalkGroupOrPcId >> 24) == TG_CALL_FLAG) && (to == (trxTalkGroupOrPcId & 0xFFFFFFu)))) : (to == trxDMRID));
}

bool dmrSmsRxWants(uint8_t type)
{
	return ((type == DMR_SMS_HEADER) ? (rx.state != RX_READY) : (((type == DMR_SMS_RATE_12) || (type == DMR_SMS_RATE_34)) && (rx.state == RX_BLOCKS)));
}

int dmrSmsRxLength(uint8_t type)
{
	return ((type == DMR_SMS_RATE_34) ? 18 : 12);
}

static void rxHeader(const uint8_t *h)
{
	uint8_t format = (h[0] & 0x0Fu);
	uint8_t blocks = (isShortData(h) ? (uint8_t) ((h[0] & 0x30u) | (h[1] & 0x0Fu)) : (h[8] & 0x7Fu));

	if ((headerIsGood(h) == false) || (isForUs(h) == false))
	{
		return;
	}
	if (((format != 2u) && (format != 3u) && (format != 13u)) || (blocks == 0u) || (blocks > BLOCKS_MAX))
	{
		return;
	}
	if ((rx.state != RX_BLOCKS) || (rx.blocks != blocks) || (memcmp(rx.header, h, 8u) != 0) || ((ticksGetMillis() - rx.startMs) > AGAIN_MS))
	{
		memset(rx.got, 0, sizeof(rx.got));
		rx.type = 0u;
	}
	memcpy(rx.header, h, sizeof(rx.header));
	rx.blocks = blocks;
	rx.startMs = ticksGetMillis();
	rx.state = RX_BLOCKS;
}

static bool rxIsWhole(void)
{
	for (unsigned i = 0; i < rx.blocks; i++)
	{
		if ((rx.got[i / 8u] & (1u << (i % 8u))) == 0u)
		{
			return false;
		}
	}
	return true;
}

static bool rxBlock(uint8_t type, const uint8_t *data, bool crcOk)
{
	unsigned len = (unsigned) dmrSmsRxLength(type);
	uint32_t age = (ticksGetMillis() - rx.startMs);
	uint32_t frame = ((age + (FRAME_MS / 2u)) / FRAME_MS);
	uint32_t off = ((age > (frame * FRAME_MS)) ? (age - (frame * FRAME_MS)) : ((frame * FRAME_MS) - age));
	unsigned n = (unsigned) (frame - 1u);

	if ((frame == 0u) || (n >= rx.blocks) || (off > FRAME_OFF_MS))
	{
		return false;
	}
	if ((rx.type != 0u) && (rx.type != type))
	{
		return true;                   // noise read as another kind
	}
	if (((n + 1u) * len) > sizeof(rx.raw))
	{
		rx.state = RX_NONE;            // longer than any text
		return false;
	}
	if (crcOk || ((rx.got[n / 8u] & (1u << (n % 8u))) == 0u))
	{
		rx.type = type;
		memcpy(&rx.raw[n * len], data, len);
		rx.got[n / 8u] |= (uint8_t) (1u << (n % 8u));
	}
	if (((n + 1u) == rx.blocks) && rxIsWhole()) // not before the end: an answer must not go over the rest
	{
		rx.state = RX_READY;
	}
	return true;
}

bool dmrSmsRxBurst(uint8_t type, const uint8_t *data, bool crcOk)
{
	if (type == DMR_SMS_HEADER)
	{
		rxHeader(data);
		return false;                  // the receiver is started by it, as by any other burst
	}
	return rxBlock(type, data, crcOk);
}

// The check over a packet: every two bytes the other way round
static uint32_t crcAdd(uint32_t crc, uint8_t byte)
{
	crc ^= ((uint32_t) byte << 24);
	for (int b = 0; b < 8; b++)
	{
		crc = ((crc << 1) ^ (((crc & 0x80000000u) != 0u) ? 0x04C11DB7u : 0u));
	}
	return crc;
}

static uint16_t crc9(const uint8_t *data, int len, uint8_t serial, uint16_t mask)
{
	uint16_t crc = 0;

	for (int i = 0; i < ((len * 8) + 7); i++)
	{
		unsigned bit = ((i < (len * 8)) ? ((data[i / 8] >> (7 - (i % 8))) & 1u) : ((serial >> (6 - (i - (len * 8)))) & 1u));

		bit ^= ((crc >> 8) & 1u);
		crc = (uint16_t) (((crc << 1) & 0x1FFu) ^ ((bit != 0u) ? 0x059u : 0u));
	}
	return (uint16_t) (crc ^ 0x1FFu ^ mask);
}

// The blocks put together in place, with or without the two bytes in front of each that confirmed data has. The length without
// the check, or -1: it is wrong. Short data may come without that check: then those of the blocks decide.
static int packetFrom(uint8_t *out, bool numbered, bool mayLackCheck)
{
	unsigned len = (unsigned) dmrSmsRxLength(rx.type);
	unsigned skip = (numbered ? 2u : 0u);
	int n = 0;
	uint32_t crc = 0;
	bool blocksGood = numbered;

	for (unsigned i = 0; i < rx.blocks; i++)
	{
		const uint8_t *b = &rx.raw[i * len];

		if (numbered && (crc9(&b[2], (int) (len - 2u), (b[0] >> 1), ((rx.type == DMR_SMS_RATE_34) ? 0x1FFu : 0x0F0u)) != (uint16_t) (((b[0] & 1u) << 8) | b[1])))
		{
			blocksGood = false;
		}
		memmove(&out[n], &b[skip], (len - skip)); // it may be where it is already
		n += (int) (len - skip);
	}
	for (int i = 0; i < (n - 4); i++)
	{
		crc = crcAdd(crc, out[i ^ 1]);
	}
	if ((out[n - 4] == (uint8_t) crc) && (out[n - 3] == (uint8_t) (crc >> 8)) && (out[n - 2] == (uint8_t) (crc >> 16)) && (out[n - 1] == (uint8_t) (crc >> 24)))
	{
		return (n - 4);
	}
	return ((mayLackCheck && blocksGood) ? n : -1);
}

// Two bytes a letter into what the screen's fonts have (HX8353E_charset.h)
static char fontLetter(uint16_t c)
{
	static const uint16_t FONT_80[] = { 0x10D, 0x106, 0x107, 0x104, 0x105, 0x118, 0x119, 0x141, 0x142, 0x143, 0x160, 0x144, 0x15A, 0x15B, 0x17D, 0x179, 0x17A, 0x17B, 0x17C,
			0x131, 0x130, 0x15E, 0x15F, 0x11E, 0x11F, 0x158, 0x161, 0x159, 0x11A, 0x11B, 0x17E, 0x178, 0x16E, 0x16F };

	if ((c >= 0x20u) && (c < 0x7Fu))
	{
		return (char) c;
	}
	if (languageIsRussian())
	{
		return (char) (((c >= 0x410u) && (c <= 0x44Fu)) ? ((c - 0x410u) + 0xC0u) : ((c == 0x401u) ? 0xA8u : ((c == 0x451u) ? 0xB8u : '?')));
	}
	for (unsigned i = 0; i < (sizeof(FONT_80) / sizeof(FONT_80[0])); i++)
	{
		if (FONT_80[i] == c)
		{
			return (char) (0x80u + i);
		}
	}
	return (char) (((c >= 0xC0u) && (c <= 0xFFu)) ? c : '?');
}

static void addLetter(char *text, int *n, uint16_t c)
{
	if ((c == '\n') || (c == '\r') || (c == '\t'))
	{
		c = ' ';
	}
	if ((c < 0x20u) || (c == 0xFEFFu) || (c == 0xFFFEu) || (*n >= DMR_SMS_TEXT_RX) || ((c == ' ') && ((*n == 0) || (text[*n - 1] == ' '))))
	{
		return;
	}
	text[(*n)++] = fontLetter(c);
	text[*n] = 0;
}

// Which byte of a letter comes first differs between the makes: the smaller ones are the upper halves
static void textFrom16(const uint8_t *p, int len, char *text)
{
	int n = 0, small[2] = { 0, 0 };

	for (int i = 0; i < (len & ~1); i++)
	{
		small[i & 1] += (p[i] < 0x05u);
	}
	for (int i = 0; (i + 1) < len; i += 2)
	{
		addLetter(text, &n, ((small[0] > small[1]) ? (uint16_t) ((p[i] << 8) | p[i + 1]) : (uint16_t) ((p[i + 1] << 8) | p[i])));
	}
}

static struct { uint32_t to; uint8_t seq; bool waits; uint32_t atMs; } ourText;  // whose word is waited for
static dmrSmsState_t state;

static struct
{
	bool wanted;
	uint32_t to;
	uint8_t seq;                       // the packet's, or the message's
	uint8_t sap;
	uint32_t freq;                     // where the message was heard
	uint32_t dueMs;
} answers[JOB_TEXT];

static void answerLater(job_t job, uint8_t seq, uint32_t inMs)
{
	answers[job].wanted = true;
	answers[job].to = id24(&rx.header[5]);
	answers[job].seq = seq;
	answers[job].sap = (uint8_t) (rx.header[1] >> 4);
	answers[job].freq = currentChannelData->rxFreq;
	answers[job].dueMs = (ticksGetMillis() + inMs);
}

// 0: no text, 1: a text, 2: the other side's word that ours has come
static int fromTms(const uint8_t *p, int len, char *text, int *seq, bool *answer)
{
	int at = 4;

	if ((len < 4) || ((((p[0] << 8) | p[1]) + 2) > len))
	{
		return 0;
	}
	len = (((p[0] << 8) | p[1]) + 2);
	at += p[3];                        // the sender's address, seldom there
	*seq = -1;
	*answer = ((p[2] & 0x40u) != 0u);
	if (((p[2] & 0x80u) != 0u) && (at < len))
	{
		bool more = ((p[at] & 0x80u) != 0u);

		*seq = (p[at++] & 0x1F);
		if (more && (at < len))
		{
			*seq |= (p[at++] & 0x60);
		}
	}
	if ((p[2] & 0x1Fu) == 0x1Fu)
	{
		return 2;
	}
	if (((p[2] & 0x1Fu) != 0u) || (at >= len))
	{
		return 0;
	}
	textFrom16(&p[at], (len - at), text);
	return 1;
}

// UDP in IPv4, the whole headers or the short ones. The port, 0: something else
static unsigned fromIp(const uint8_t *p, int len, uint8_t sap, const uint8_t **data, int *dataLen)
{
	unsigned port;

	if ((sap == 4u) && (len >= 28) && ((p[0] >> 4) == 4u) && (p[9] == 17u))
	{
		int ip = ((p[0] & 0x0F) * 4);
		int udp;

		if ((ip < 20) || ((ip + 8) > len))
		{
			return 0;
		}
		port = (unsigned) ((p[ip + 2] << 8) | p[ip + 3]);
		udp = ((p[ip + 4] << 8) | p[ip + 5]);
		*data = &p[ip + 8];
		*dataLen = (udp - 8);
		return (((udp >= 8) && ((ip + udp) <= len)) ? port : 0u);
	}
	if ((sap == 3u) && (len >= 9))
	{
		int at = 5;
		unsigned from = (p[3] & 0x7Fu);

		port = (p[4] & 0x7Fu);
		at += ((from == 0u) ? 2 : 0);
		if (port == 0u)
		{
			port = (unsigned) ((p[at] << 8) | p[at + 1]);
			at += 2;
		}
		else
		{
			port = ((port == 98u) ? TMS_PORT : ((port == 1u) ? TEXT_PORT : 0u));
		}
		*data = &p[at];
		*dataLen = (len - at);
		return ((*dataLen > 0) ? port : 0u);
	}
	return 0;
}

// Text of a "defined short data" packet: its header says how the letters are written
static bool fromShortData(const uint8_t *p, int len, char *text)
{
	uint8_t format = (rx.header[8] >> 2);
	int bits = ((len * 8) - rx.header[9]);
	int n = 0;

	if (bits <= 0)
	{
		return false;
	}
	if (format == 0x02u)               // seven bits a letter
	{
		for (int i = 0; (i + 7) <= bits; i += 7)
		{
			uint16_t two = (uint16_t) ((p[i / 8] << 8) | (((i / 8) + 1) < len ? p[(i / 8) + 1] : 0));

			addLetter(text, &n, (uint16_t) ((two >> (9 - (i % 8))) & 0x7Fu));
		}
	}
	else if ((format >= 0x03u) && (format <= 0x12u))
	{
		for (int i = 0; i < (bits / 8); i++)
		{
			uint16_t c = p[i];

			if ((format == 0x12u) && (c >= 0xC0u) && ((i + 1) < (bits / 8))) // UTF-8
			{
				c = ((c < 0xE0u) ? (uint16_t) (((c & 0x1Fu) << 6) | (p[++i] & 0x3Fu)) : '?');
			}
			else if ((format == 0x12u) && (c >= 0x80u))
			{
				continue;              // the rest of a letter that is not shown
			}
			addLetter(text, &n, c);
		}
	}
	else if ((format >= 0x13u) && (format <= 0x15u))
	{
		textFrom16(p, (bits / 8), text);
	}
	return (text[0] != 0);
}

static void rxArrived(const char *text, bool toGroup)
{
	static uint32_t lastFrom, lastSum, lastMs;
	uint32_t from = id24(&rx.header[5]);
	uint32_t sum = 0;
	char who[9];

	for (const char *t = text; *t != 0; t++)
	{
		sum = crcAdd(sum, (uint8_t) *t);
	}
	if ((from == lastFrom) && (sum == lastSum) && ((ticksGetMillis() - lastMs) < COPY_MS))
	{
		return;
	}
	lastFrom = from;
	lastSum = sum;
	lastMs = ticksGetMillis();
	snprintf(who, sizeof(who), "%u", (unsigned) from);
	aprsInboxAddDmr(who, text, (toGroup ? id24(&rx.header[2]) : 0u));
	displayLightTrigger(false);
	uiDmrSmsArrived(from, text, (toGroup ? id24(&rx.header[2]) : 0u));
	soundSetMelody(MELODY_PRIVATE_CALL);
}

static void rxTick(void)
{
	// No other user of these: one packet at a time, and the main loop only
	static char text[DMR_SMS_TEXT_RX + 1];
	const uint8_t *h = rx.header;
	bool confirmed, toUs, known = false, answer = false;
	int len, seq = -1;

	if (rx.state != RX_READY)
	{
		return;
	}
	confirmed = ((h[0] & 0x40u) != 0u);
	toUs = (isToGroup(h) == false);
	text[0] = 0;
	if (isShortData(h))
	{
		// Rate 3/4 has the numbers in front of each block when an answer is asked for; rate 1/2 comes both ways
		static uint8_t copy[RAW_BYTES];

		memcpy(copy, rx.raw, sizeof(copy));
		len = packetFrom(rx.raw, (rx.type == DMR_SMS_RATE_34), true);
		if ((len < 0) && confirmed)
		{
			memcpy(rx.raw, copy, sizeof(copy));
			len = packetFrom(rx.raw, (rx.type != DMR_SMS_RATE_34), true);
		}
		known = ((len > 0) && ((h[1] >> 4) == 10u) && fromShortData(rx.raw, len, text));
	}
	else
	{
		const uint8_t *data = NULL;
		int dataLen = 0;
		unsigned port = 0;

		len = packetFrom(rx.raw, ((h[0] & 0x0Fu) == 3u), false);
		len = ((len < 0) ? -1 : (len - (((h[0] & 0x10u) | (h[1] & 0x0Fu)))));
		if (len > 0)
		{
			port = fromIp(rx.raw, len, (h[1] >> 4), &data, &dataLen);
		}
		if (port == TMS_PORT)
		{
			int what = fromTms(data, dataLen, text, &seq, &answer);

			known = (what != 0);
			if ((what == 2) && ourText.waits && (seq == ourText.seq) && (id24(&h[5]) == ourText.to))
			{
				ourText.waits = false;
				state = DMR_SMS_DELIVERED;
			}
			answer = (answer && (what == 1));
		}
		else if (port == TEXT_PORT)
		{
			textFrom16(data, dataLen, text);
			known = (text[0] != 0);
		}
	}
	if (known && toUs && (settingsIsOptionBitSet(BIT_DMR_SMS_NO_ANSWER) == false))
	{
		if (confirmed)
		{
			answerLater(JOB_ANSWER, (isShortData(h) ? 0u : (uint8_t) ((h[9] >> 4) & 7u)), 0u);
		}
		if (answer && (seq >= 0))
		{
			answerLater(JOB_TMS_ANSWER, (uint8_t) seq, ANSWER_GAP_MS);
		}
	}
	if (text[0] != 0)
	{
		rxArrived(text, (toUs == false));
	}
	rx.state = RX_NONE;
}

// --------------------------------------------------------------------------------------------------------------------- sending

static struct
{
	volatile txPhase_t phase;
	job_t job;
	uint8_t preambles;
	uint8_t blocks;                    // 0: the header says it all
	uint8_t at;                        // the next burst
	uint8_t header[10];
	uint8_t front[42];                 // IPv4, UDP, and the message's own header
	uint8_t frontLen;
	uint16_t len;                      // with the text
	uint32_t crc;
	bool confirmed;
	bool wasOn;                        // the transmitter came on
	uint32_t startMs;
} tx;

static struct
{
	bool wanted;
	uint32_t to;
	bool group;
	char text[DMR_SMS_TEXT + 1];
	uint32_t askedMs;
} out;

static uint8_t dataByte(unsigned i)
{
	if (i < tx.frontLen)
	{
		return tx.front[i];
	}
	i -= tx.frontLen;
	return (uint8_t) (((tx.job == JOB_TEXT) && ((i + tx.frontLen) < tx.len) && ((i & 1u) == 0u)) ? out.text[i / 2u] : 0);
}

static void sum16(uint32_t *sum, unsigned from, unsigned to)
{
	for (unsigned i = from; i < to; i++)
	{
		*sum += ((((i - from) & 1u) != 0u) ? dataByte(i) : (uint32_t) (dataByte(i) << 8));
	}
	while (*sum > 0xFFFFu)
	{
		*sum = ((*sum & 0xFFFFu) + (*sum >> 16));
	}
}

// The packet of a message, or of the answer to one: UDP in IPv4, with the radios' numbers as addresses
static void buildUdp(uint32_t to, bool group, uint8_t own, const uint8_t *front, unsigned textLen)
{
	static uint8_t number;             // of the packet
	uint8_t *p = tx.front;
	unsigned udp = (8u + own + (textLen * 2u));
	uint32_t sum = 0;

	tx.frontLen = (uint8_t) (28u + own);
	tx.len = (uint16_t) (20u + udp);
	memset(p, 0, 28u);
	p[0] = 0x45u;
	p[2] = (uint8_t) (tx.len >> 8);
	p[3] = (uint8_t) tx.len;
	p[5] = ++number;
	p[8] = 64u;
	p[9] = 17u;
	p[12] = 12u;
	(void) putId(&p[13], trxDMRID);
	p[16] = (group ? 225u : 12u);
	(void) putId(&p[17], to);
	p[20] = p[22] = (uint8_t) (TMS_PORT >> 8);
	p[21] = p[23] = (uint8_t) TMS_PORT;
	p[24] = (uint8_t) (udp >> 8);
	p[25] = (uint8_t) udp;
	memcpy(&p[28], front, own);
	sum16(&sum, 0u, 20u);
	sum = ~sum;
	p[10] = (uint8_t) (sum >> 8);
	p[11] = (uint8_t) sum;
	sum = (17u + udp);
	sum16(&sum, 12u, tx.len);          // the addresses count once more
	sum = ~sum;
	sum = (((sum & 0xFFFFu) == 0u) ? 0xFFFFu : sum);
	p[26] = (uint8_t) (sum >> 8);
	p[27] = (uint8_t) sum;
}

static void buildPacket(uint32_t to, bool group, bool confirmed, uint8_t seq)
{
	unsigned per = (confirmed ? 10u : 12u);
	unsigned padded;
	unsigned pad;
	uint8_t *h = tx.header;

	tx.confirmed = confirmed;
	tx.blocks = (uint8_t) (((tx.len + 4u) + (per - 1u)) / per);
	padded = ((tx.blocks * per) - 4u);
	pad = (padded - tx.len);
	tx.crc = 0;
	for (unsigned i = 0; i < padded; i++)
	{
		tx.crc = crcAdd(tx.crc, dataByte(i ^ 1u));
	}
	h[0] = (uint8_t) ((group ? 0x80u : 0u) | (confirmed ? 0x43u : 0x02u) | (pad & 0x10u));
	h[1] = (uint8_t) (0x40u | (pad & 0x0Fu));
	(void) putId(putId(&h[2], to), trxDMRID);
	h[8] = (uint8_t) (0x80u | tx.blocks);
	h[9] = (uint8_t) (confirmed ? (0x08u | ((seq & 7u) << 4)) : 0u);
}

int dmrSmsTxNext(uint8_t burst[12])
{
	unsigned n = tx.at;

	if ((tx.phase != TX_WANTED) && (tx.phase != TX_RUNS))
	{
		return -1;
	}
	memset(burst, 0, 12u);
	if (n > (unsigned) (tx.preambles + tx.blocks))
	{
		tx.phase = TX_ENDS;
		return -1;
	}
	tx.phase = TX_RUNS;
	tx.at++;
	if (n < tx.preambles)
	{
		burst[0] = 0xBDu;
		burst[2] = (uint8_t) (0x80u | (((tx.header[0] & 0x80u) != 0u) ? 0x40u : 0u));
		burst[3] = (uint8_t) ((tx.preambles - n) + tx.blocks);
		memcpy(&burst[4], &tx.header[2], 6u);
		return 3;
	}
	if (n == tx.preambles)
	{
		memcpy(burst, tx.header, sizeof(tx.header));
		return DMR_SMS_HEADER;
	}
	n -= (tx.preambles + 1u);
	{
		unsigned per = (tx.confirmed ? 10u : 12u);
		uint8_t *d = (tx.confirmed ? &burst[2] : burst);

		for (unsigned i = 0; i < per; i++)
		{
			d[i] = dataByte((n * per) + i);
		}
		if ((n + 1u) == tx.blocks)
		{
			for (unsigned i = 0; i < 4u; i++)
			{
				d[(per - 4u) + i] = (uint8_t) (tx.crc >> (8u * i));
			}
		}
		if (tx.confirmed)
		{
			uint16_t c = crc9(d, (int) per, (uint8_t) n, 0x0F0u);

			burst[0] = (uint8_t) ((n << 1) | (c >> 8));
			burst[1] = (uint8_t) c;
		}
	}
	return DMR_SMS_RATE_12;
}

bool dmrSmsTxIsOn(void)
{
	return (tx.phase != TX_NONE);
}

uint32_t dmrSmsButtons(uint32_t buttons)
{
	switch (tx.phase)
	{
		case TX_WANTED:
		case TX_RUNS:
			return (buttons | BUTTON_PTT);
		case TX_ENDS:                  // the user's own as well, until this one is off the air: it is a new press then
			return (buttons & ~BUTTON_PTT);
		default:
			return buttons;
	}
}

static const struct_codeplugChannel_t *channelInUse(void)
{
	return (uiAbEnabled() ? uiAbSelectedChannel() : currentChannelData);
}

static dmrSmsRefusal_t channelRefuses(void)
{
	const struct_codeplugChannel_t *ch = channelInUse();

	if ((ch->chMode != RADIO_MODE_DIGITAL) || (codeplugChannelDigitalMode(ch) != 0) || digModeEngineIsOn())
	{
		return DMR_SMS_NOT_DMR;
	}
	if ((codeplugChannelGetFlag((struct_codeplugChannel_t *) ch, CHANNEL_FLAG_RX_ONLY) != 0) || (trxMayTransmit(ch->txFreq) == false) || PTTLocked)
	{
		return DMR_SMS_RX_ONLY;
	}
	if (dmrAesIsShown())
	{
		return DMR_SMS_ENCRYPTED;
	}
	return ((aprsAutoBlocked() != APRS_AUTO_BLOCK_NONE) ? DMR_SMS_CABLE : DMR_SMS_OK);
}

dmrSmsRefusal_t dmrSmsSend(uint32_t to, bool group, const char *text)
{
	dmrSmsRefusal_t no = channelRefuses();

	if (no != DMR_SMS_OK)
	{
		return no;
	}
	if (out.wanted || (tx.phase != TX_NONE))
	{
		return DMR_SMS_BUSY;
	}
	memset(out.text, 0, sizeof(out.text));
	strncpy(out.text, text, DMR_SMS_TEXT);
	out.to = to;
	out.group = group;
	out.askedMs = ticksGetMillis();
	out.wanted = true;
	ourText.waits = false;
	state = DMR_SMS_WAITS;
	return DMR_SMS_OK;
}

dmrSmsState_t dmrSmsState(void)
{
	return state;
}

int dmrSmsProgress(void)
{
	return (((tx.phase == TX_NONE) || (tx.job != JOB_TEXT)) ? -1 : ((tx.at * 100) / (tx.preambles + tx.blocks + 1)));
}

bool dmrSmsWaitsForAnswer(void)
{
	return ourText.waits;
}

void dmrSmsCancel(void)
{
	if (out.wanted && (tx.phase == TX_NONE))
	{
		out.wanted = false;
		state = DMR_SMS_NOTHING;
	}
}

void dmrSmsStateSeen(void)
{
	if (state >= DMR_SMS_SENT)
	{
		state = DMR_SMS_NOTHING;
		ourText.waits = false;
	}
}

// Never over a call, and not from a screen that uses the receiver
static bool channelIsFree(void)
{
	static uint32_t busyMs;
	int menu = menuSystemGetCurrentMenuNumber();

	if (((getAudioAmpStatus() & AUDIO_AMP_MODE_RF) != 0) || ((buttonsRead() & BUTTON_PTT) != 0) || trxTransmissionEnabled || trxIsTransmitting ||
			(rx.state != RX_NONE && ((ticksGetMillis() - rx.startMs) < ((rx.blocks + 2u) * FRAME_MS))) ||
			((currentRadioDevice->trxDMRModeTx == DMR_MODE_DMO) && (slotState != DMR_STATE_IDLE)))
	{
		busyMs = ticksGetMillis();
	}
	return (((ticksGetMillis() - busyMs) >= FREE_MS) && (trxGetMode() == RADIO_MODE_DIGITAL) && uiAbIsOnSelected() && (uiDataGlobal.Scan.active == false) &&
			(monitorModeData.isEnabled == false) && (aprsToolIsAway() == false) && ((MENU_TX_BLOCKED(menu) == false) || (menu == UI_DMR_SMS) || (menu == UI_DMR_SMS_WRITE)) &&
			(menu != UI_TX_SCREEN) && (menu != UI_CPS) && (menu != MENU_CALIBRATION) && (menu != UI_POWER_OFF) && (menu != UI_SPLASH_SCREEN) && (menu != UI_MESSAGE_BOX) && (menu != UI_MORSE));
}

static void txStart(job_t job)
{
	uint32_t now = ticksGetMillis();

	tx.job = job;
	tx.at = 0;
	tx.preambles = PREAMBLES;
	tx.confirmed = false;
	if (job == JOB_ANSWER)
	{
		tx.preambles = PREAMBLES_ANSWER;
		tx.blocks = 0;
		tx.header[0] = 0x01u;
		tx.header[1] = (uint8_t) (answers[job].sap << 4);
		(void) putId(putId(&tx.header[2], answers[job].to), trxDMRID);
		tx.header[8] = 0u;
		tx.header[9] = (uint8_t) (0x08u | answers[job].seq);
	}
	else if (job == JOB_TMS_ANSWER)
	{
		// Confirmed itself: BrandMeister does not take it otherwise
		static uint8_t packets;
		uint8_t s = answers[job].seq;
		uint8_t front[6] = { 0u, 3u, 0xBFu, 0u, s, 0u };

		if (s > 31u)
		{
			front[1] = 4u;
			front[4] = (uint8_t) (0x80u | (s & 0x1Fu));
			front[5] = (s & 0x60u);
		}
		buildUdp(answers[job].to, false, (uint8_t) (front[1] + 2u), front, 0u);
		buildPacket(answers[job].to, false, true, packets++);
	}
	else
	{
		unsigned letters = (unsigned) strlen(out.text);
		unsigned own = (8u + (letters * 2u));   // after the length: 4 of the header, 4 of the new line the MOTOTRBO radios begin with
		uint8_t front[10] = { (uint8_t) (own >> 8), (uint8_t) own, (out.group ? 0xA0u : 0xE0u), 0u, 0x80u, 0x04u, 0x0Du, 0u, 0x0Au, 0u };

		if (ourText.seq == 0u)
		{
			ourText.seq = (uint8_t) (now % 31u); // not the same each time the radio is switched on
		}
		ourText.seq = (uint8_t) ((ourText.seq % 31u) + 1u);
		front[4] |= ourText.seq;
		ourText.to = out.to;
		buildUdp(out.to, out.group, sizeof(front), front, letters);
		buildPacket(out.to, out.group, false, 0u);
		state = DMR_SMS_SENDS;
	}
	tx.wasOn = false;
	tx.startMs = now;
	tx.phase = TX_WANTED;              // the PTT goes down with this (buttonsRead)
}

static void txDone(bool good)
{
	if (tx.job != JOB_TEXT)
	{
		return;
	}
	out.wanted = false;
	state = (good ? DMR_SMS_SENT : DMR_SMS_FAILED);
	ourText.waits = (good && (out.group == false));
	ourText.atMs = ticksGetMillis();
	soundSetMelody(good ? MELODY_ACK_BEEP : MELODY_NACK_BEEP);
}

static void txTick(void)
{
	uint32_t age = (ticksGetMillis() - tx.startMs);

	if (tx.phase == TX_ENDS)
	{
		if (((trxTransmissionEnabled == false) && (trxIsTransmitting == false) && (menuSystemGetCurrentMenuNumber() != UI_TX_SCREEN)) || (age > (WAKE_MS + ON_AIR_MS + 3000u)))
		{
			tx.phase = TX_NONE;
			txDone(tx.at > (tx.preambles + tx.blocks)); // to the last block
		}
		return;
	}
	tx.wasOn = (tx.wasOn || trxTransmissionEnabled);
	if ((tx.wasOn && (trxTransmissionEnabled == false)) ||   // the time limit, a repeater that does not come up
			((tx.wasOn == false) && (age > 1500u)) || ((tx.phase == TX_WANTED) && (age > WAKE_MS)) || (age > (WAKE_MS + ON_AIR_MS)))
	{
		tx.phase = TX_ENDS;
	}
}

void dmrSmsTick(void)
{
	uint32_t now = ticksGetMillis();

	if (rx.state == RX_BLOCKS)
	{
		if ((now - rx.startMs) > AGAIN_MS)
		{
			rx.state = RX_NONE;
		}
		else if (((now - rx.startMs) > ((rx.blocks + 1u) * FRAME_MS)) && rxIsWhole())
		{
			rx.state = RX_READY;       // the last one is from the time before
		}
	}
	rxTick();
	if (tx.phase != TX_NONE)
	{
		txTick();
		return;
	}
	if (ourText.waits && ((now - ourText.atMs) > DELIVERED_MS))
	{
		ourText.waits = false;
	}
	for (int j = 0; j < JOB_TEXT; j++)
	{
		if (answers[j].wanted == false)
		{
			continue;
		}
		if (((int32_t) (now - answers[j].dueMs)) > (int32_t) ANSWER_LATE_MS)
		{
			answers[j].wanted = false;
		}
		else if ((((int32_t) (now - answers[j].dueMs)) >= 0) && channelIsFree() && (currentChannelData->rxFreq == answers[j].freq))
		{
			answers[j].wanted = false;
			if (channelRefuses() == DMR_SMS_OK)
			{
				txStart((job_t) j);
			}
			return;
		}
	}
	if (out.wanted)
	{
		if ((now - out.askedMs) > SEND_LATE_MS)
		{
			tx.job = JOB_TEXT;
			txDone(false);
		}
		else if ((answers[JOB_TMS_ANSWER].wanted == false) && channelIsFree())
		{
			if (channelRefuses() == DMR_SMS_OK)
			{
				txStart(JOB_TEXT);
			}
			else
			{
				tx.job = JOB_TEXT;
				txDone(false);
			}
		}
	}
}
