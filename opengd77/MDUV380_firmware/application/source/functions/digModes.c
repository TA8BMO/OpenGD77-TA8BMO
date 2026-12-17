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
#define DIGM_DST_MAGIC       0x31534454u   // "TDS1": the same for digDstar_t

// In CCM, not cleared at start-up: digModesLoad() runs before anything reads it
__attribute__((section(".ccmnoload"))) static digModes_t dm;
__attribute__((section(".ccmnoload"))) static bool dmDirty;
__attribute__((section(".ccmnoload"))) static digModes_t channelSettings;
static bool usingChannelSettings;
__attribute__((section(".ccmnoload"))) static digDstarRpt_t rpt;
__attribute__((section(".ccmnoload"))) static bool rptDirty;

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

void digModesDefaults(void)
{
	digmDefaults();
	digmDsDefaults();
	dm.ds.txFrq = DIGM_FRQ_SET;    // 0 Hz, whatever the old place holds
	digmRptDefaults();
	dmDirty = true;
	rptDirty = true;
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
	return true;
}

const digModes_t *digModesGet(void)
{
	return usingChannelSettings ? &channelSettings : &dm;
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
