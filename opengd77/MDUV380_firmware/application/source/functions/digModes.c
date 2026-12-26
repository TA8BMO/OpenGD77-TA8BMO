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

#include <string.h>
#include <stddef.h>
#include "functions/digModes.h"
#include "functions/p25Trunk.h"
#include "functions/rfDstar.h"
#include "functions/settings.h"
#include "hardware/EEPROM.h"

extern bool spiFlashInitHasFailed;   // applicationMain.c

// The settings block ends at 0x60BB (settingsStorage.c: 0x604B, 112 bytes), the codeplug goes on at 0x7500; the PC
// software writes neither the settings nor this
#define DIGM_ADDRESS         0x6100
#define DIGM_MAGIC           0x314D4754u   // "TGM1": another one when digModes_t changes
#define DIGM_RPT_ADDRESS     0x6120        // digDstarRpt_t; the next one in use is the Morse log, 0x6400
#define DIGM_RPT_MAGIC       0x31525444u   // "DTR1"
#define DIGM_MIC_ADDRESS     0x6130        // digMic_t, after digDstarRpt_t
#define DIGM_MIC_MAGIC       0x3143494Du   // "MIC1"
#define DIGM_MIC_MODES       5u            // P25, YSF, NXDN, M17, D-STAR
#define DIGM_MIC_MAX         15u           // as the DMR mic gain
#define DIGM_MIC_UNSET       0xFFu         // the DMR mic gain is used

typedef struct
{
	uint32_t magic;
	uint8_t gain[DIGM_MIC_MODES];      // 0 .. DIGM_MIC_MAX, or DIGM_MIC_UNSET
	uint8_t spare;
	uint16_t crc;
} digMic_t;
#define DIGM_KEYS_ADDRESS    0x6140        // digKeys_t, after digMic_t
#define DIGM_KEYS_MAGIC      0x3159454Bu   // "KEY1"
#define DIGM_KEYS_FILTERS    0x8000u
#define DIGM_KEYS_SLOTS      8u            // KEYS_NUM_SLOTS, and room for more

typedef struct
{
	uint32_t magic;
	uint8_t act[DIGM_KEYS_SLOTS];      // keysAction_t, by keysSlot_t
	uint16_t filters;                  // the DMR filters from before the monitor: DIGM_KEYS_FILTERS | destination << 4 | CC/TS; 0: none
	uint16_t crc;
} digKeys_t;

// A record not there yet (a new radio, or an update from a version without it): Red goes between the VFO and the
// channel screen, SK2 to the other A/B side (the user's choice for v2.1). The rest as before.
static const uint8_t DIGM_KEYS_DEFAULT[KEYS_NUM_SLOTS] =
{
	[KEYS_SLOT_SK1_SHORT] = KEYS_ACT_STANDARD,
	[KEYS_SLOT_SK1_LONG]  = KEYS_ACT_STANDARD,
	[KEYS_SLOT_SK2_SHORT] = KEYS_ACT_AB_SWAP,
	[KEYS_SLOT_RED_SHORT] = KEYS_ACT_VFO_CHANNEL,
	[KEYS_SLOT_RED_LONG]  = KEYS_ACT_STANDARD,
};
#define DIGM_DST_MAGIC       0x31534454u   // "TDS1": the same for digDstar_t

// In CCM, not cleared at start-up: digModesLoad() runs before anything reads it
__attribute__((section(".ccmnoload"))) static digModes_t dm;
__attribute__((section(".ccmnoload"))) static bool dmDirty;
__attribute__((section(".ccmnoload"))) static digModes_t channelSettings;
static bool usingChannelSettings;
__attribute__((section(".ccmnoload"))) static digDstarRpt_t rpt;
__attribute__((section(".ccmnoload"))) static bool rptDirty;
__attribute__((section(".ccmnoload"))) static digMic_t mic;
__attribute__((section(".ccmnoload"))) static bool micDirty;

#define DIGM_KEEP_ADDRESS    0x6190        // digKeep_t, after the introduction's record (uiHelp.c, 0x6180); then the Morse log, 0x6400
#define DIGM_KEEP_MAGIC      0x314B4754u   // "TGK1"
typedef struct
{
	uint32_t magic;
	uint8_t temporary;                 // 1: a chosen TG goes with the channel change
	uint8_t noLabels;                  // 1: the lists do without the key labels at the bottom
	uint16_t crc;
} digKeep_t;
_Static_assert(sizeof(digKeep_t) == 8u, "digKeep_t: not the size the flash has");
__attribute__((section(".ccmnoload"))) static digKeep_t keep;
__attribute__((section(".ccmnoload"))) static bool keepDirty;
__attribute__((section(".ccmnoload"))) static digKeys_t keys;
__attribute__((section(".ccmnoload"))) static bool keysDirty;

_Static_assert((sizeof(digMic_t) == 12u) && ((DIGM_RPT_ADDRESS + sizeof(digDstarRpt_t)) <= DIGM_MIC_ADDRESS) &&
		((DIGM_MIC_ADDRESS + sizeof(digMic_t)) <= 0x6400u), "digMic_t: not the size or the place the flash has");
_Static_assert((sizeof(digKeys_t) == 16u) && (KEYS_NUM_SLOTS <= DIGM_KEYS_SLOTS) && (KEYS_NUM_ACTIONS < 0xFF) &&
		((DIGM_MIC_ADDRESS + sizeof(digMic_t)) <= DIGM_KEYS_ADDRESS) && ((DIGM_KEYS_ADDRESS + sizeof(digKeys_t)) <= 0x6400u),
		"digKeys_t: not the size or the place the flash has");

_Static_assert((offsetof(digModes_t, ds) == 16u) && (sizeof(digDstar_t) == 12u) && (sizeof(digModes_t) == 28u), "digModes_t: not the size the flash has");

_Static_assert((sizeof(digDstarRpt_t) == 16u) && ((DIGM_ADDRESS + sizeof(digModes_t)) <= DIGM_RPT_ADDRESS), "digDstarRpt_t: not the size or the place the flash has");

static uint16_t digmCrcOf(const uint8_t *p, uint32_t n)
{
	uint16_t crc = 0xFFFFu;

	for (uint32_t i = 0; i < n; i++)
	{
		crc ^= (uint16_t)((uint16_t) p[i] << 8);
		for (uint8_t b = 0; b < 8u; b++)
		{
			crc = (uint16_t)(((crc & 0x8000u) != 0u) ? ((uint32_t)(crc << 1) ^ 0x1021u) : (uint32_t)(crc << 1));
		}
	}
	return crc;
}

static uint16_t digmCrc(const digModes_t *r)
{
	return digmCrcOf((const uint8_t *) r, offsetof(digModes_t, crc));
}

static uint16_t digmDsCrc(const digDstar_t *d)
{
	return digmCrcOf((const uint8_t *) d, offsetof(digDstar_t, crc));
}

static bool digmDsValid(const digDstar_t *d)
{
	return ((d->magic == DIGM_DST_MAGIC) && (d->crc == digmDsCrc(d)) && (d->module < DIGM_DST_MODULES) &&
			(d->reflType < DIGM_DST_TYPES) && (d->reflNum <= DIGM_DST_NUM_MAX) && (d->reflModule < 26u));
}

static void digmDsDefaults(void)
{
	memset(&dm.ds, 0, sizeof(dm.ds));
	dm.ds.magic = DIGM_DST_MAGIC;
	dm.ds.module = 1u;             // B: a hotspot's on 70 cm
	dm.ds.reflNum = 1u;            // DCS001 C
	dm.ds.reflModule = 2u;
}

static bool digmRptValid(const digDstarRpt_t *r)
{
	return ((r->magic == DIGM_RPT_MAGIC) && (r->crc == digmCrcOf((const uint8_t *) r, offsetof(digDstarRpt_t, crc))) &&
			(r->mode < DIGM_RPT_MODES) && (r->call[sizeof(r->call) - 1u] == 0));
}

static void digmRptDefaults(void)
{
	memset(&rpt, 0, sizeof(rpt));      // DIGM_RPT_OWN: as it was before there was a choice
	rpt.magic = DIGM_RPT_MAGIC;
}

const digDstarRpt_t *digModesDstarRpt(void)
{
	return &rpt;
}

static void digmOption(uint8_t bit, bool enabled)
{
	uint8_t v = (uint8_t)(enabled ? (rpt.ysfVw | bit) : (rpt.ysfVw & (uint8_t) ~bit));

	if (rpt.ysfVw != v)
	{
		rpt.ysfVw = v;
		rptDirty = true;
	}
}

void digModesSetYsfVw(bool enabled)
{
	digmOption(DIGM_OPT_YSF_VW, enabled);
}

bool digModesNxdn96(void)
{
	return ((rpt.ysfVw & DIGM_OPT_NXDN96) != 0u);
}

void digModesSetNxdn96(bool enabled)
{
	digmOption(DIGM_OPT_NXDN96, enabled);
}

bool digModesLevelOn(void)
{
	return ((rpt.ysfVw & DIGM_OPT_NO_LEVEL) == 0u);
}

void digModesSetLevel(bool on)
{
	digmOption(DIGM_OPT_NO_LEVEL, (on == false));
}

int digModesDstarRptPick(const char *channelName, bool shift, char out[8])
{
	if ((rpt.mode == DIGM_RPT_NAME) && dstar_rpt_call(channelName, true, out))
	{
		return 1;
	}
	if ((rpt.mode == DIGM_RPT_OWN) || (shift == false))
	{
		return 0;
	}
	return (((rpt.mode == DIGM_RPT_CALL) && dstar_rpt_call(rpt.call, false, out)) ? 1 : -1);
}

void digModesSetDstarRpt(uint32_t mode, const char *call)
{
	digDstarRpt_t next = rpt;

	if (mode >= DIGM_RPT_MODES)
	{
		return;
	}
	next.mode = (uint8_t) mode;
	memset(next.call, 0, sizeof(next.call));
	for (uint8_t i = 0; (i < (sizeof(next.call) - 1u)) && (call[i] != 0); i++)
	{
		next.call[i] = call[i];
	}
	if (memcmp(&next, &rpt, offsetof(digDstarRpt_t, crc)) != 0)
	{
		rpt = next;
		rptDirty = true;
	}
}

static int8_t digmOldTxFrq(void);
static bool digmValid(const digModes_t *r)
{
	return ((r->magic == DIGM_MAGIC) && (r->crc == digmCrc(r)) &&
			((r->p25Nac <= DIGM_NAC_MAX) || (r->p25Nac == DIGM_NAC_AUTO)) &&
			((r->nxdnRan <= DIGM_RAN_MAX) || (r->nxdnRan == DIGM_RAN_AUTO)) &&
			(r->ysfDgid <= DIGM_DGID_MAX));
}

static void digmDefaults(void)
{
	memset(&dm, 0, offsetof(digModes_t, ds));
	dm.magic = DIGM_MAGIC;
	dm.p25Nac = DIGM_NAC_AUTO;
	dm.nxdnRan = DIGM_RAN_AUTO;
}

static void digmMicDefaults(void)
{
	memset(&mic, DIGM_MIC_UNSET, sizeof(mic));   // every mode on the DMR mic gain, as before there was a choice
	mic.magic = DIGM_MIC_MAGIC;
	mic.spare = 0;
}

static bool digmMicValid(const digMic_t *r)
{
	if ((r->magic != DIGM_MIC_MAGIC) || (r->crc != digmCrcOf((const uint8_t *) r, offsetof(digMic_t, crc))))
	{
		return false;
	}
	for (uint32_t i = 0; i < DIGM_MIC_MODES; i++)
	{
		if ((r->gain[i] > DIGM_MIC_MAX) && (r->gain[i] != DIGM_MIC_UNSET))
		{
			return false;
		}
	}
	return true;
}

uint8_t digModesMicGain(uint32_t kind)
{
	if ((kind >= 1u) && (kind <= DIGM_MIC_MODES) && (mic.gain[kind - 1u] <= DIGM_MIC_MAX))
	{
		return mic.gain[kind - 1u];
	}
	if (kind == DIGM_MIC_DSTAR)
	{
		return SETTINGS_DMR_MIC_ZERO;   // its level control sets the gain itself: the normal level, whatever DMR's is
	}
	return nonVolatileSettings.micGainDMR;
}

void digModesSetMicGain(uint32_t kind, uint32_t gain)
{
	if ((kind >= 1u) && (kind <= DIGM_MIC_MODES) && ((gain <= DIGM_MIC_MAX) || (gain == DIGM_MIC_UNSET)) && (mic.gain[kind - 1u] != gain))
	{
		mic.gain[kind - 1u] = (uint8_t) gain;
		micDirty = true;
	}
}

uint8_t digModesMicGainStored(uint32_t kind)
{
	return (((kind >= 1u) && (kind <= DIGM_MIC_MODES)) ? mic.gain[kind - 1u] : DIGM_MIC_UNSET);
}

static void digmKeysDefaults(void)
{
	memset(&keys, 0, sizeof(keys));    // the slots past KEYS_NUM_SLOTS: KEYS_ACT_STANDARD
	keys.magic = DIGM_KEYS_MAGIC;
	memcpy(keys.act, DIGM_KEYS_DEFAULT, sizeof(DIGM_KEYS_DEFAULT));
}

static bool digmKeysValid(const digKeys_t *r)
{
	if ((r->magic != DIGM_KEYS_MAGIC) || (r->crc != digmCrcOf((const uint8_t *) r, offsetof(digKeys_t, crc))))
	{
		return false;
	}
	for (uint32_t i = 0; i < DIGM_KEYS_SLOTS; i++)
	{
		if (r->act[i] >= KEYS_NUM_ACTIONS)
		{
			return false;
		}
	}
	return true;
}

uint8_t digModesKeyAction(uint32_t slot)
{
	return (((slot < KEYS_NUM_SLOTS) && (keys.act[slot] < KEYS_NUM_ACTIONS)) ? keys.act[slot] : KEYS_ACT_STANDARD);
}

void digModesSetKeyAction(uint32_t slot, uint32_t action)
{
	if ((slot < KEYS_NUM_SLOTS) && (action < KEYS_NUM_ACTIONS) && (keys.act[slot] != action))
	{
		keys.act[slot] = (uint8_t) action;
		keysDirty = true;
	}
}

void digModesKeepDmrFilters(uint32_t destination, uint32_t ccTs)
{
	uint16_t v = (uint16_t) (DIGM_KEYS_FILTERS | ((destination & 0x0Fu) << 4) | (ccTs & 0x0Fu));

	if (keys.filters != v)
	{
		keys.filters = v;
		keysDirty = true;
	}
}

bool digModesKeptDmrFilters(uint8_t *destination, uint8_t *ccTs)
{
	*destination = (uint8_t) ((keys.filters >> 4) & 0x0Fu);
	*ccTs = (uint8_t) (keys.filters & 0x0Fu);
	return ((keys.filters & DIGM_KEYS_FILTERS) != 0u);
}

static void digmKeepDefaults(void)
{
	memset(&keep, 0, sizeof(keep));
	keep.magic = DIGM_KEEP_MAGIC;
}

bool digModesTgTemporary(void)
{
	return (keep.temporary == 1u);
}

void digModesSetTgTemporary(bool temporary)
{
	if (temporary != (keep.temporary == 1u))
	{
		keep.temporary = (temporary ? 1u : 0u);
		keepDirty = true;
	}
}

bool digModesKeyLabels(void)
{
	return (keep.noLabels != 1u);
}

void digModesSetKeyLabels(bool on)
{
	if (on != (keep.noLabels != 1u))
	{
		keep.noLabels = (on ? 0u : 1u);
		keepDirty = true;
	}
}

void digModesDefaults(void)
{
	digmDefaults();
	digmDsDefaults();
	dm.ds.txFrq = DIGM_FRQ_SET;    // 0 Hz, whatever the old place holds
	digmRptDefaults();
	digmMicDefaults();
	digmKeysDefaults();
	digmKeepDefaults();
	keepDirty = true;
	dmDirty = true;
	rptDirty = true;
	micDirty = true;
	keysDirty = true;
}

void digModesLoad(void)
{
	bool ok = EEPROM_Read(DIGM_ADDRESS, (uint8_t *) &dm, (int) sizeof(dm));

	if ((ok == false) || (digmValid(&dm) == false))
	{
		digmDefaults();
	}
	if ((ok == false) || (digmDsValid(&dm.ds) == false))
	{
		digmDsDefaults();
	}
	if ((EEPROM_Read(DIGM_RPT_ADDRESS, (uint8_t *) &rpt, (int) sizeof(rpt)) == false) || (digmRptValid(&rpt) == false))
	{
		digmRptDefaults();
	}
	if ((EEPROM_Read(DIGM_MIC_ADDRESS, (uint8_t *) &mic, (int) sizeof(mic)) == false) || (digmMicValid(&mic) == false))
	{
		digmMicDefaults();             // not written until a gain is set: an update leaves the flash alone
	}
	if ((EEPROM_Read(DIGM_KEYS_ADDRESS, (uint8_t *) &keys, (int) sizeof(keys)) == false) || (digmKeysValid(&keys) == false))
	{
		digmKeysDefaults();            // the same: written when a shortcut is changed
	}
	if ((EEPROM_Read(DIGM_KEEP_ADDRESS, (uint8_t *) &keep, (int) sizeof(keep)) == false) || (keep.magic != DIGM_KEEP_MAGIC) ||
			(keep.temporary > 1u) || (keep.crc != digmCrcOf((const uint8_t *) &keep, offsetof(digKeep_t, crc))))
	{
		digmKeepDefaults();
	}
	keepDirty = false;
	keysDirty = false;
	micDirty = false;
	rptDirty = false;
	dmDirty = false;               // the defaults are not written until something is set
	if ((dm.ds.txFrq & DIGM_FRQ_SET) == 0u)
	{
		// After an update: the old value is taken over once, before another look can change what the old place says
		int32_t old = digmOldTxFrq();

		digModesSetTxFrq(old);
		dmDirty = (old != 0);
	}
}

bool digModesSave(void)
{
	if (dmDirty && (spiFlashInitHasFailed == false))   // as settingsSaveSettings()
	{
		dm.crc = digmCrc(&dm);
		dm.ds.crc = digmDsCrc(&dm.ds);
		if (EEPROM_Write(DIGM_ADDRESS, (uint8_t *) &dm, (int) sizeof(dm)) == false)
		{
			return false;
		}
		dmDirty = false;
	}
	if (rptDirty && (spiFlashInitHasFailed == false))
	{
		rpt.crc = digmCrcOf((const uint8_t *) &rpt, offsetof(digDstarRpt_t, crc));
		if (EEPROM_Write(DIGM_RPT_ADDRESS, (uint8_t *) &rpt, (int) sizeof(rpt)) == false)
		{
			return false;
		}
		rptDirty = false;
	}
	if (micDirty && (spiFlashInitHasFailed == false))
	{
		mic.crc = digmCrcOf((const uint8_t *) &mic, offsetof(digMic_t, crc));
		if (EEPROM_Write(DIGM_MIC_ADDRESS, (uint8_t *) &mic, (int) sizeof(mic)) == false)
		{
			return false;
		}
		micDirty = false;
	}
	if (keysDirty && (spiFlashInitHasFailed == false))
	{
		keys.crc = digmCrcOf((const uint8_t *) &keys, offsetof(digKeys_t, crc));
		if (EEPROM_Write(DIGM_KEYS_ADDRESS, (uint8_t *) &keys, (int) sizeof(keys)) == false)
		{
			return false;
		}
		keysDirty = false;
	}
	if (keepDirty && (spiFlashInitHasFailed == false))
	{
		keep.crc = digmCrcOf((const uint8_t *) &keep, offsetof(digKeep_t, crc));
		if (EEPROM_Write(DIGM_KEEP_ADDRESS, (uint8_t *) &keep, (int) sizeof(keep)) == false)
		{
			return false;
		}
		keepDirty = false;
	}
	return true;
}

const digModes_t *digModesGet(void)
{
	return usingChannelSettings ? &channelSettings : &dm;
}

// The radio's own, whatever channel is in use
const digModes_t *digModesGlobal(void)
{
	return &dm;
}

__attribute__((section(".hiconst.channelMode"), noinline))
void digModesUseChannel(const digModes_t *channel)
{
	if (channel != NULL)
	{
		channelSettings = *channel;
	}
	usingChannelSettings = (channel != NULL);
}

void digModesPut(const digModes_t *from)
{
	if (usingChannelSettings)
	{
		channelSettings = *from;
		return;
	}
	if ((memcmp(&dm, from, offsetof(digModes_t, crc)) != 0) || (memcmp(&dm.ds, &from->ds, offsetof(digDstar_t, crc)) != 0))
	{
		dm = *from;
		dmDirty = true;
	}
}

static void digmSet16(uint16_t *field, uint16_t v)
{
	if (*field != v)
	{
		*field = v;
		dmDirty |= !usingChannelSettings;
	}
}

static void digmSet8(uint8_t *field, uint8_t v)
{
	if (*field != v)
	{
		*field = v;
		dmDirty |= !usingChannelSettings;
	}
}

__attribute__((section(".hiconst.channelMode"), noinline))
static digModes_t *digmEdit(void)
{
	return usingChannelSettings ? &channelSettings : &dm;
}

// The mode chosen last, for the next power-on (TA8BMO). In the byte that was
// spare: a record written before keeps 0 there, and older firmware ignores it.
__attribute__((section(".hiconst.dmb"), noinline)) uint8_t digModesBootMode(void)
{
	return (((dm.bootMode >= 2u) && (dm.bootMode <= 6u)) ? dm.bootMode : 0u);
}

__attribute__((section(".hiconst.dmb"), noinline)) void digModesSetBootMode(uint32_t m)
{
	uint8_t mode = ((m >= 2u) && (m <= 6u)) ? (uint8_t)m : 0;
	if (dm.bootMode != mode)
	{
		dm.bootMode = mode;
		dmDirty = true;
	}
}

// Where v2.0.3 and older kept the correction, for a radio that has not set it since: 6 bits with a sign, the low four
// in the top of the APRS beacon's second word (aprs.c still keeps them), the upper two in the options' bits 30 and 31,
// which are also the menu's and the password's looks. A value from -8 to 7 is read from the low four alone, so that a
// look does not move the frequency; only 8 to 15 with both looks off is what it says.
__attribute__((section(".hiconst.dmb"), noinline)) static int8_t digmOldTxFrq(void)
{
	int32_t low = ((nonVolatileSettings.aprsBeaconingSettingsPart2 >> 12) & 0x0F);
	bool looks = ((nonVolatileSettings.bitfieldOptions >> 30) != 0u);

	return (int8_t)(((low >= 8) && looks) ? (low - 16) : low);
}

__attribute__((section(".hiconst.dmb"), noinline)) int8_t digModesTxFrq(void)
{
	int32_t v = (dm.ds.txFrq & 0x3F);

	if ((dm.ds.txFrq & DIGM_FRQ_SET) == 0u)
	{
		return digmOldTxFrq();
	}
	return (int8_t)((v >= 32) ? (v - 64) : v);
}

__attribute__((section(".hiconst.dmb"), noinline)) void digModesSetTxFrq(int32_t units)
{
	uint8_t v;

	units = ((units > DIGM_FRQ_MAX) ? DIGM_FRQ_MAX : ((units < -DIGM_FRQ_MAX) ? -DIGM_FRQ_MAX : units));
	v = (uint8_t)(DIGM_FRQ_SET | ((uint32_t) units & 0x3Fu));
	if (dm.ds.txFrq != v)
	{
		dm.ds.txFrq = v;
		dmDirty = true;
	}
}

void digModesSetP25Tg(uint32_t tg)
{
	if (tg <= DIGM_TG_MAX)
	{
		digmSet16(&digmEdit()->p25Tg, (uint16_t) tg);
	}
}

void digModesSetNxdnTg(uint32_t tg)
{
	if (tg <= DIGM_TG_MAX)
	{
		digmSet16(&digmEdit()->nxdnTg, (uint16_t) tg);
	}
}

void digModesSetP25Nac(uint32_t nac)
{
	digmSet16(&digmEdit()->p25Nac, (uint16_t)((nac <= DIGM_NAC_MAX) ? nac : DIGM_NAC_AUTO));
}

uint8_t digModesP25Trunk(void)
{
	uint8_t mode = digModesGet()->p25Trunk;
	return (mode < P25_TRUNK_MODES) ? mode : P25_TRUNK_OFF;
}

void digModesSetP25Trunk(uint32_t mode)
{
	if (mode < P25_TRUNK_MODES)
	{
		digmSet8(&digmEdit()->p25Trunk, (uint8_t) mode);
	}
}

void digModesSetNxdnRan(uint32_t ran)
{
	digmSet8(&digmEdit()->nxdnRan, (uint8_t)((ran <= DIGM_RAN_MAX) ? ran : DIGM_RAN_AUTO));
}

void digModesSetYsfDgid(uint32_t dgid)
{
	if (dgid <= DIGM_DGID_MAX)
	{
		digmSet8(&digmEdit()->ysfDgid, (uint8_t) dgid);
	}
}

void digModesSetDstarModule(uint32_t v)
{
	if (v < DIGM_DST_MODULES)
	{
		digmSet8(&digmEdit()->ds.module, (uint8_t) v);
	}
}

void digModesSetDstarReflType(uint32_t v)
{
	if (v < DIGM_DST_TYPES)
	{
		digmSet8(&digmEdit()->ds.reflType, (uint8_t) v);
	}
}

void digModesSetDstarReflNum(uint32_t v)
{
	if (v <= DIGM_DST_NUM_MAX)
	{
		digmSet16(&digmEdit()->ds.reflNum, (uint16_t) v);
	}
}

void digModesSetDstarReflModule(uint32_t v)
{
	if (v < 26u)
	{
		digmSet8(&digmEdit()->ds.reflModule, (uint8_t) v);
	}
}
