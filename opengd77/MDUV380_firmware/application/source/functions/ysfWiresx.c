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
 */
#include <stdio.h>
#include <string.h>
#include "functions/ysfWiresx.h"

// A message: a sequence byte, 5D, the command, 5F, a byte for the radio's model, what the command takes, 03, the sum of
// all that. In the frames: frame 0 the callsigns, 1 the third callsign channel and the first piece, 2 to 7 two pieces
// each; longer ones in blocks of eight frames (BN), where each block after the first starts with a byte of no use
#define YWX_DG_ID         127u         // Wires-X's own, of the first question; the others go with 0
#define YWX_MODEL         0x28u
#define YWX_END           0x03u
#define YWX_BLOCK_0       (YWX_PIECE * YWX_BLOCK_PIECES)
#define YWX_BLOCK_N       (YWX_BLOCK_0 - 1u)
#define YWX_LIST_AT       29u
#define YWX_LIST_STEP     50u

void ywxAsk(ywxTx_t *t, ywxAsk_t what, uint16_t first, const char *text, const uint8_t call[YWX_CALL_LEN])
{
	static const uint8_t COMMAND[] = { 0x71u, 0x66u, 0x66u, 0x23u, 0x2Au };
	uint8_t n = 5u;
	size_t len = ((text != NULL) ? strlen(text) : 0u);

	memset(t, 0, sizeof(*t));
	memcpy(t->call, call, YWX_CALL_LEN);
	t->msg[1] = 0x5Du;
	t->msg[2] = COMMAND[what];
	t->msg[3] = 0x5Fu;
	t->msg[4] = YWX_MODEL;
	if ((what == YWX_ASK_LIST) || (what == YWX_ASK_SEARCH))
	{
		char num[6];

		// Radios leave the number out on a search's first page
		snprintf(num, sizeof(num), (((what == YWX_ASK_SEARCH) && (first <= 1u)) ? "   " : "%03u"), (unsigned) (first % 1000u));
		t->msg[n++] = (uint8_t) ((what == YWX_ASK_SEARCH) ? '1' : '0');
		t->msg[n++] = '1';
		memcpy(&t->msg[n], num, 3u);
		n += 3u;
		if (what == YWX_ASK_SEARCH)
		{
			memset(&t->msg[n], ' ', YWX_NAME_LEN);
			memcpy(&t->msg[n], text, ((len > YWX_NAME_LEN) ? YWX_NAME_LEN : len));
			n += YWX_NAME_LEN;
		}
	}
	else
	{
		memset(&t->msg[n], ' ', 10u);
		if (what == YWX_ASK_CONNECT)
		{
			memcpy(&t->msg[n], text, ((len > 5u) ? 5u : len));
		}
		n += 10u;
	}
	t->msg[n++] = YWX_END;

	// The other side looks for the last 03: the sum must not be one. The sequence byte moves it
	uint8_t sum;

	do
	{
		t->msg[0]++;
		sum = 0;
		for (uint8_t i = 0; i < n; i++)
		{
			sum += t->msg[i];
		}
	} while (sum == YWX_END);
	t->msg[n++] = sum;
	t->ft = ((n <= YWX_PIECE) ? 1u : 2u);
	t->dgid = ((what == YWX_ASK_STATE) ? YWX_DG_ID : 0u);
}

uint8_t ywxTxFrames(const ywxTx_t *t)
{
	return (uint8_t) (t->ft + 3u);         // the header, 0 to ft, the terminator
}

void ywxTxFrame(const ywxTx_t *t, uint8_t n, uint8_t *frame)
{
	static const uint8_t REMARKS[YWX_CALL_LEN + 1u] = YSF_TX_REM34;
	uint8_t first[YWX_PIECE];
	uint8_t second[YWX_PIECE];
	ysf_fich_t f;
	uint8_t fn = (uint8_t) (n - 1u);       // of a frame between the two

	memset(&f, 0, sizeof(f));
	f.cs = 2u;
	f.ft = t->ft;
	f.dt = YSF_DT_DATA_FR;
	f.dgid = t->dgid;
	memset(first, ' ', sizeof(first));
	memset(second, ' ', sizeof(second));
	if ((n == 0u) || (n >= (t->ft + 2u)))
	{
		f.fi = ((n == 0u) ? YSF_FI_HEADER : YSF_FI_TERMINATOR);
		f.fn = ((n == 0u) ? 0u : fn);
		fn = 0u;
	}
	else
	{
		f.fi = YSF_FI_COMMS;
		f.fn = fn;
	}
	if (fn == 0u)
	{
		memset(first, '*', YWX_CALL_LEN);
		memcpy(&first[YWX_CALL_LEN], t->call, YWX_CALL_LEN);
	}
	else if (fn == 1u)
	{
		memcpy(&first[YWX_CALL_LEN], REMARKS, YWX_CALL_LEN);
		memcpy(second, t->msg, YWX_PIECE);
	}
	else
	{
		memcpy(first, &t->msg[YWX_PIECE], YWX_PIECE);
		memcpy(second, &t->msg[2u * YWX_PIECE], YWX_PIECE);
	}
	memset(frame, 0, YSF_FRAME_BYTES);
	ysf_sync_put(frame);
	ysf_fich_encode(frame, &f);
	ysf_csd_encode(frame, 0u, first);
	ysf_csd_encode(frame, 1u, second);
}

// ---------------------------------------------------------------------------
void ywxRxStart(ywxRx_t *r)
{
	memset(r, 0, sizeof(*r));
}

static void piecePut(ywxRx_t *r, uint8_t bn, uint8_t piece, const uint8_t *frame, uint8_t channel)
{
	uint8_t d[YWX_PIECE];
	uint32_t bit = (((uint32_t) bn * YWX_BLOCK_PIECES) + piece);
	uint8_t skip = (((bn != 0u) && (piece == 0u)) ? 1u : 0u);

	if (ysf_csd_decode(frame, channel, d) == false)
	{
		return;
	}
	memcpy(&r->msg[(bn * YWX_BLOCK_0) + (piece * YWX_PIECE) + skip - bn], &d[skip], (YWX_PIECE - skip));
	r->have[bit >> 5] |= (1uL << (bit & 31u));
}

void ywxRxFrame(ywxRx_t *r, const ysf_fich_t *f, const uint8_t *frame, uint32_t now)
{
	if ((f->dt != YSF_DT_DATA_FR) || (f->fi > YSF_FI_TERMINATOR))
	{
		return;
	}
	if ((f->fi == YSF_FI_HEADER) || r->ended)
	{
		ywxRxStart(r);                 // another call
	}
	r->any = true;
	r->lastMs = now;
	if (f->fi == YSF_FI_TERMINATOR)
	{
		r->ended = true;
	}
	else if ((f->fi == YSF_FI_COMMS) && (f->fn != 0u) && (f->fn <= 7u) && (f->bn < YWX_BLOCKS))
	{
		if (f->fn > 1u)
		{
			piecePut(r, f->bn, (uint8_t) ((2u * f->fn) - 3u), frame, 0u);
		}
		piecePut(r, f->bn, (uint8_t) ((2u * f->fn) - 2u), frame, 1u);
	}
}

// Whether the message's bytes from at on have come
static bool has(const ywxRx_t *r, uint32_t at, uint32_t n)
{
	for (uint32_t i = at; i < (at + n); i++)
	{
		uint32_t bn = ((i < YWX_BLOCK_0) ? 0u : (1u + ((i - YWX_BLOCK_0) / YWX_BLOCK_N)));
		uint32_t bit = ((bn * YWX_BLOCK_PIECES) + ((i - (bn * YWX_BLOCK_N)) / YWX_PIECE));

		if ((i >= (YWX_MSG_MAX - (YWX_BLOCKS - 1u))) || ((r->have[bit >> 5] & (1uL << (bit & 31u))) == 0u))
		{
			return false;
		}
	}
	return true;
}

static void textGet(char *dst, const uint8_t *src, uint8_t n)
{
	for (uint8_t i = 0; i < n; i++)
	{
		dst[i] = (char) (((src[i] < 0x20u) || (src[i] > 0x7Eu)) ? ' ' : src[i]);
	}
	while ((n > 0u) && (dst[n - 1u] == ' '))
	{
		n--;
	}
	dst[n] = 0;
}

static bool digits(const uint8_t *p, uint8_t n)
{
	for (uint8_t i = 0; i < n; i++)
	{
		if ((p[i] < '0') || (p[i] > '9'))
		{
			return false;
		}
	}
	return true;
}

static uint16_t number(const uint8_t *p, uint8_t n)
{
	uint16_t v = 0;

	for (uint8_t i = 0; digits(p, n) && (i < n); i++)
	{
		v = (uint16_t) ((v * 10u) + (p[i] - '0'));
	}
	return v;
}

static bool readList(const ywxRx_t *r, ywxReply_t *out)
{
	uint16_t n = number(&r->msg[23], 2u);  // the digit before it says that it is a search's

	if (has(r, 22u, 6u) == false)
	{
		return false;
	}
	out->isList = true;
	out->total = number(&r->msg[25], 3u);
	n = ((n > YWX_ROOMS_MAX) ? YWX_ROOMS_MAX : n);
	for (uint32_t i = 0; i < n; i++)
	{
		uint32_t at = (YWX_LIST_AT + (i * YWX_LIST_STEP));
		ywxRoom_t *m = &out->room[out->n];

		if (has(r, at, 25u) == false)
		{
			out->lost++;
			continue;
		}
		if (digits(&r->msg[at + 1u], 5u) == false)
		{
			break;                         // the page is filled up with empty ones
		}
		textGet(m->id, &r->msg[at + 1u], 5u);
		textGet(m->name, &r->msg[at + 6u], YWX_NAME_LEN);
		textGet(m->users, &r->msg[at + 22u], 3u);
		out->n++;
	}
	return true;
}

bool ywxRxRead(const ywxRx_t *r, ywxReply_t *out)
{
	const uint8_t *m = r->msg;
	uint32_t by = 0;

	memset(out, 0, sizeof(*out));
	if ((has(r, 0u, YWX_PIECE) == false) || (m[1] != 0x5Du) || (m[3] != 0x5Fu))
	{
		return false;
	}
	switch (m[2])
	{
		case 0x46u:
			return readList(r, out);
		case 0x52u:                            // a Yaesu node's: 18 characters more before the rest
		case 0x42u:
			by = 18u;
			// Falls through
		case 0x51u:                            // YSFGateway's: the state asked for
		case 0x41u:                            // connected, disconnected
			if (has(r, (by + 10u), 50u) == false)
			{
				return false;
			}
			textGet(out->node, &m[by + 10u], YWX_CALL_LEN);
			out->linked = (digits(&m[by + 36u], 5u) && (m[by + 35u] != '2') && (m[by + 35u] != '0')); // 0: could not connect, 2: no room
			if (out->linked)
			{
				out->n = 1u;
				textGet(out->room[0].id, &m[by + 36u], 5u);
				textGet(out->room[0].name, &m[by + 41u], YWX_NAME_LEN);
				textGet(out->room[0].users, &m[by + 57u], 3u);
			}
			return true;
		default:
			return false;
	}
}
