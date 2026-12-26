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
#ifndef _OPENGD77_YSFWIRESX_H_
#define _OPENGD77_YSFWIRESX_H_

#include <stdbool.h>
#include <stdint.h>
#include "functions/rfYsf.h"

// Wires-X's "search and connect" over the air, as C4FM radios ask a node or an MMDVM hotspot (YSFGateway): a request is
// a short data call (FICH DT = data FR), the reply another, about a second later. Built and read here; no board call,
// the host test runs it as it is (sim/host/wiresx.c).

#define YWX_CALL_LEN      10u
#define YWX_NAME_LEN      16u
#define YWX_ROOMS_MAX     20u          // in one reply
#define YWX_REQUEST_MAX   60u
#define YWX_QUIET_MS      600u         // no frame for so long: the call is over, its terminator lost
#define YWX_PIECE         20u          // characters of one data channel, each with its own CRC
#define YWX_BLOCK_PIECES  13u          // in the eight frames of a block: one in frame 1, two in 2 to 7
#define YWX_BLOCKS        4u
#define YWX_MSG_MAX       (YWX_PIECE * YWX_BLOCK_PIECES * YWX_BLOCKS)

typedef enum
{
	YWX_ASK_STATE = 0,             // which room is it on
	YWX_ASK_LIST,                  // the rooms, from the first'th
	YWX_ASK_SEARCH,                // the ones with text in the name
	YWX_ASK_CONNECT,               // to the room of the five digits in text
	YWX_ASK_DISCONNECT
} ywxAsk_t;

typedef struct
{
	uint8_t msg[YWX_REQUEST_MAX];
	uint8_t call[YWX_CALL_LEN];
	uint8_t ft;                    // the FICH's frame total
	uint8_t dgid;
} ywxTx_t;

typedef struct
{
	uint8_t msg[YWX_MSG_MAX];
	uint32_t have[2];              // the pieces that came, a bit each
	uint32_t lastMs;
	bool any;
	bool ended;                    // the terminator came
} ywxRx_t;

typedef struct
{
	char id[6];
	char users[4];
	char name[YWX_NAME_LEN + 1u];
} ywxRoom_t;

typedef struct
{
	bool isList;                   // else the state: node and room[0], when linked
	bool linked;
	uint8_t n;                     // rooms in this reply
	uint8_t lost;                  // ... and how many more of it did not come through
	uint16_t total;                // rooms there are
	char node[YWX_CALL_LEN + 1u];
	ywxRoom_t room[YWX_ROOMS_MAX];
} ywxReply_t;

void ywxAsk(ywxTx_t *t, ywxAsk_t what, uint16_t first, const char *text, const uint8_t call[YWX_CALL_LEN]);
uint8_t ywxTxFrames(const ywxTx_t *t);                             // the call's length
void ywxTxFrame(const ywxTx_t *t, uint8_t n, uint8_t *frame);      // its n'th frame, YSF_FRAME_BYTES

void ywxRxStart(ywxRx_t *r);
void ywxRxFrame(ywxRx_t *r, const ysf_fich_t *f, const uint8_t *frame, uint32_t now);
bool ywxRxRead(const ywxRx_t *r, ywxReply_t *out);                 // false: no reply in it, or its start is missing

#endif
