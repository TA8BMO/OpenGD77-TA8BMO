/*
 * Copyright (C) 2026 TA8BMO
 *
 *
 * Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.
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
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING,
 * BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT
 * SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE
 * OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 */
#ifndef _OPENGD77_DIGMODES_H_
#define _OPENGD77_DIGMODES_H_

#include <stdint.h>
#include <stdbool.h>

// All Mode: what P25, C4FM and NXDN keep for themselves over a power cycle: each its own talk group (DMR's is not
// theirs), the codes the PTT sends, and NXDN Frk. A record of its own in the flash, after the settings block and in the same
// sector: settingsStruct_t (and so every setting already in a radio) stays as it is. A record that does not check is
// not used: the defaults are. The other modes' settings (NXDN ID, M17's) are where they were, in
// settingsStruct_t's spare bits (p25RxTest.c).
#define DIGM_TG_MAX          0xFFFFu
#define DIGM_NAC_AUTO        0xFFFFu   // the NAC last heard, else 293
#define DIGM_NAC_MAX         0xFFFu
#define DIGM_RAN_AUTO        0xFFu     // the RAN last heard, else 1
#define DIGM_RAN_MAX         63u
#define DIGM_DGID_MAX        99u       // 0: everyone

// D-STAR's own record, after the other one: that one is as the firmware before D-STAR wrote it, and stays good both ways
#define DIGM_DST_MODULES     5u        // the hotspot's module: A .. E
#define DIGM_DST_NUM_MAX     999u
#define DIGM_DST_TYPES       4u        // DCS, XRF, REF, XLX

typedef struct
{
	uint32_t magic;
	uint16_t reflNum;                  // 0 .. DIGM_DST_NUM_MAX
	uint8_t reflType;                  // 0 .. DIGM_DST_TYPES - 1
	uint8_t reflModule;                // 0 .. 25: A .. Z
	uint8_t module;                    // 0 .. DIGM_DST_MODULES - 1
	uint8_t txFrq;                     // not D-STAR's alone: digModesTxFrq(). DIGM_FRQ_SET and the value; 0 in a record from before it
	uint16_t crc;
} digDstar_t;

typedef struct
{
	uint32_t magic;
	uint16_t p25Tg;                    // 0: not chosen yet
	uint16_t nxdnTg;                   // the same
	uint16_t p25Nac;                   // 0 .. DIGM_NAC_MAX, or DIGM_NAC_AUTO
	uint8_t nxdnRan;                   // 0 .. DIGM_RAN_MAX, or DIGM_RAN_AUTO
	uint8_t ysfDgid;                   // 0 .. DIGM_DGID_MAX
	uint8_t p25Trunk;                  // p25TrunkMode_t (p25Trunk.h); 0, off, in a record from before it
	uint8_t bootMode;                  // the digital mode chosen last (2 P25 ... 6 D-STAR), started again at power-on; 0: none (was spare, 0)
	uint16_t crc;                      // of everything before it
	digDstar_t ds;
} digModes_t;

// D-STAR: whose callsign the header's repeater fields carry. A real repeater (and a hotspot of another station) takes
// only its own; a record of its own after digModes_t, so that one stays as it is
#define DIGM_RPT_OWN         0u        // the radio's: one's own hotspot
#define DIGM_RPT_NAME        1u        // the one in the channel's name
#define DIGM_RPT_CALL        2u        // call, on a frequency with a shift; without one the radio's own
#define DIGM_RPT_MODES       3u

typedef struct
{
	uint32_t magic;
	char call[8];                      // up to 7 capitals and digits, then zeros
	uint8_t mode;                      // DIGM_RPT_*
	uint8_t ysfVw;                     // DIGM_OPT_*, formerly zero
	uint16_t crc;
} digDstarRpt_t;

#define DIGM_OPT_YSF_VW      0x01u     // full-rate YSF TX
#define DIGM_OPT_NO_LEVEL    0x04u     // the talkers' levels are left as they come (p25RxTest.c vlvFrame); 0, evened out, in every record from before it
#define DIGM_OPT_NXDN96      0x02u     // NXDN at 9600 bit/s, both ways (nxdnModeSetFast() in p25RxTest.h changes it)

const digDstarRpt_t *digModesDstarRpt(void);
bool digModesNxdn96(void);
void digModesSetNxdn96(bool enabled);
bool digModesLevelOn(void);                // the talkers' levels evened out: P25, YSF, NXDN, M17, D-STAR (DMR has its own setting)
void digModesSetLevel(bool on);
// For a transmission on a channel of this name, with a shift or without: 1 out is the repeater's callsign, 0 the radio's
// own goes out, -1 there is none to send
int digModesDstarRptPick(const char *channelName, bool shift, char out[8]);
void digModesSetDstarRpt(uint32_t mode, const char *call);   // not a mode there is: not taken
void digModesSetYsfVw(bool enabled);
// The microphone gain of each All Mode mode (kind: digModeKind_t, 1 P25 ... 5 D-STAR), 0 .. 15 as the DMR one. A mode
// not set yet uses the DMR mic gain. A record of its own, kept over a mode change and a power cycle. D-STAR has a level
// control: its value moves the level that one goes for, 1 dB a step, and is the normal one until set
#define DIGM_MIC_DSTAR       5u
uint8_t digModesMicGain(uint32_t kind);
void digModesSetMicGain(uint32_t kind, uint32_t gain);   // 0xFF: back to the DMR one; past 15 otherwise, or not a mode: not taken
uint8_t digModesMicGainStored(uint32_t kind);            // what the record holds: 0 .. 15, or 0xFF when not set

// Key shortcuts (Options > Key shortcuts): what a side key, or Red, does on the channel and VFO screens. A record
// of its own; KEYS_ACT_STANDARD leaves the key to what it did before there was a choice.
typedef enum
{
	KEYS_SLOT_SK1_SHORT = 0,
	KEYS_SLOT_SK1_LONG,
	KEYS_SLOT_SK2_SHORT,
	KEYS_SLOT_RED_SHORT,
	KEYS_SLOT_RED_LONG,
	KEYS_NUM_SLOTS
} keysSlot_t;

typedef enum
{
	KEYS_ACT_STANDARD = 0,
	KEYS_ACT_AB_SWAP,       // the other A/B side (on the VFO screen without A/B: the other VFO)
	KEYS_ACT_AB_ON_OFF,     // A/B listening on or off
	KEYS_ACT_VFO_CHANNEL,   // the VFO screen <-> the channel screen
	KEYS_ACT_APRS_SEND,     // a position now, as SK1+2
	KEYS_ACT_APRS_AUTO,     // beaconing on/off, as SK1+1
	KEYS_ACT_NIGHT,         // night/day colours, as SK1+Red
	KEYS_ACT_QUICK_MENU,
	KEYS_ACT_LAST_HEARD,
	KEYS_ACT_SCAN,
	KEYS_ACT_KEY_LOCK,
	KEYS_ACT_DMR_MONITOR,   // DMR Monitor on/off: every TG, both slots, any colour code (as in the VFO's quick menu)
	KEYS_ACT_PANEL,         // the quick panel (uiHelp.c)
	KEYS_ACT_REPEATERS,     // the repeaters nearby
	KEYS_ACT_GPS,           // last, left out on radios without one: GPS on/off (radios with a GPS)
	KEYS_NUM_ACTIONS
} keysAction_t;

uint8_t digModesKeyAction(uint32_t slot);                    // KEYS_ACT_STANDARD for a slot that is not one
void digModesSetKeyAction(uint32_t slot, uint32_t action);   // not a slot or not an action: not taken
// The DMR filters from before the monitor shortcut turned them off: put back when it is turned off, a power cycle later too
void digModesKeepDmrFilters(uint32_t destination, uint32_t ccTs);
bool digModesKeptDmrFilters(uint8_t *destination, uint8_t *ccTs);   // false: none kept
// A TG (or DG-ID, M17 destination) chosen with # or the knob on a channel: the channel's from then on, or, temporary, only
// until another channel is chosen
bool digModesTgTemporary(void);
void digModesSetTgTemporary(bool temporary);
bool digModesKeyLabels(void);              // the lists say at the bottom what Green and Red do
void digModesSetKeyLabels(bool on);
void digModesLoad(void);                   // at start-up, with the settings
void digModesDefaults(void);               // with the settings' reset; saved by the digModesSave() after it
bool digModesSave(void);                   // into the flash, when something changed since
const digModes_t *digModesGet(void);
const digModes_t *digModesGlobal(void);        // the radio's own settings, even while a channel with its own is in use
void digModesUseChannel(const digModes_t *channel);
void digModesPut(const digModes_t *from);  // a copy taken before (a menu left without saving)
void digModesSetP25Tg(uint32_t tg);
uint8_t digModesBootMode(void);            // 0, or 2 P25 ... 6 D-STAR (menuChannelDetails.c's numbers)
void digModesSetBootMode(uint32_t m);      // anything else: 0        // past DIGM_TG_MAX: not taken
void digModesSetNxdnTg(uint32_t tg);
void digModesSetP25Nac(uint32_t nac);      // past DIGM_NAC_MAX: automatic
uint8_t digModesP25Trunk(void);            // p25TrunkMode_t
void digModesSetP25Trunk(uint32_t mode);   // past the last one: not taken
void digModesSetNxdnRan(uint32_t ran);     // past DIGM_RAN_MAX: automatic
void digModesSetYsfDgid(uint32_t dgid);    // past DIGM_DGID_MAX: not taken
// The transmit frequency's correction of NXDN, M17 and D-STAR (p25RxTest.c nxdnTxFreqUnits): the radio's, never a
// channel's. Up to v2.0.3 it was in settings bits that the menu's and the password's looks use too (GitHub issue #20)
#define DIGM_FRQ_SET         0x80u
#define DIGM_FRQ_MAX         31
int8_t digModesTxFrq(void);                // -DIGM_FRQ_MAX .. DIGM_FRQ_MAX, 62.5 Hz each
void digModesSetTxFrq(int32_t units);      // past the ends: the end
void digModesSetDstarModule(uint32_t v);   // each past its largest value: not taken
void digModesSetDstarReflType(uint32_t v);
void digModesSetDstarReflNum(uint32_t v);
void digModesSetDstarReflModule(uint32_t v);

#endif
