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

#include "user_interface/uiGlobals.h"
#include "user_interface/menuSystem.h"
#include "user_interface/uiLocalisation.h"
#include "user_interface/uiUtilities.h"
#include "functions/digModes.h"
#include "functions/p25RxTest.h"
#include "functions/p25Trunk.h"
#include "utils.h"

// All Mode: two screens for P25, C4FM, NXDN, M17 and D-STAR.
//  - "Dijital Modlar" (Options): everything those modes keep, in one list. The number keys type a number, right adds
//    one, left takes the last digit off (a long number) or one away (a short one); below its smallest value a code
//    that can be automatic is. Green saves, red leaves things as they were
//  - the # key while one of them is on: that mode's target (menuNumericalEntry hands over to menuDigitalTarget)

static void updateScreen(bool isFirstRun);
static void handleEvent(uiEvent_t *ev);
static void exitCallback(void *data);
static void targetDraw(void);

enum
{
	DIGITAL_MENU_P25_TG = 0U,
	DIGITAL_MENU_P25_NAC,
	DIGITAL_MENU_NXDN_TG,
	DIGITAL_MENU_NXDN_ID,      // p25RxTest.c nxdnOwnId; kept in the settings' spare UNUSED_2, 0: not set
	DIGITAL_MENU_NXDN_RAN,
	DIGITAL_MENU_NXDN_FRQ,     // transmit frequency correction (p25RxTest.c nxdnTxFreqUnits)
	DIGITAL_MENU_NXDN_SWEEP,   // the next NXDN PTT sends the frequency sweep that finds it
	DIGITAL_MENU_YSF_DGID,
	DIGITAL_MENU_M17_DST,
	DIGITAL_MENU_M17_CAN,
	DIGITAL_MENU_DST_MODULE,   // D-STAR: the hotspot's module
	DIGITAL_MENU_DST_REFL,     // the reflector the target "Baglan" links to: its kind, number and module
	DIGITAL_MENU_DST_NUM,
	DIGITAL_MENU_DST_REFLMOD,
	DIGITAL_MENU_P25_TRUNK,    // new ones at the end: the quick keys keep these numbers. itemOrder is how they are shown
	DIGITAL_MENU_DST_RPT,      // D-STAR: the callsign for the repeater fields, typed in letters
	DIGITAL_MENU_YSF_TX,
	DIGITAL_MENU_TG_KEEP,      // a TG chosen on a channel, DMR too: the channel's, or for now
	DIGITAL_MENU_NXDN_RATE,    // NXDN48 or NXDN96
	DIGITAL_MENU_LEVEL,        // the talkers' levels evened out
	NUM_DIGITAL_MENU_ITEMS
};

static const char *const itemNames[NUM_DIGITAL_MENU_ITEMS] =
{
	"P25 TG", "P25 NAC", "NXDN TG", "NXDN ID", "NXDN RAN", LANG7C("NXDN Frk", "NXDN Freq", "NXDN Frec", "NXDN \xD7\xE0\xF1\xF2", "NXDN Frq", "NXDN Fr\xE9q", "NXDN Freq", "NXDN Cz\206st.", "NXDN Freq"), LANG7C("NXDN Tara", "NXDN Scan", "NXDN Barr.", "NXDN \xD1\xEA\xE0\xED", "NXDN Scan", "NXDN Scan", "NXDN Varr.", "NXDN Skan", "NXDN Scan"), "YSF DG-ID", LANG7C("M17 Hedef", "M17 Dest", "M17 Dest.", "M17 \xD6\xE5\xEB\xFC", "M17 Ziel", "M17 Dest", "M17 Dest", "M17 Cel", "M17 Dest"), "M17 CAN",
	LANG7C("DST Mod\xFCl", "DST Module", "DST M\xF3""dulo", "DST \xCC\xEE\xE4\xF3\xEB\xFC", "DST Modul", "DST Module", "DST M\xF3""dulo", "DST Modu\210", "DST Modulo"), "DST Refl.", "DST Refl.No", "DST Refl.Mod",
	"P25 Trunk", LANG7C("DST R\xF6le", "DST Rptr", "DST Repet.", "DST \xD0\xE5\xEF.", "DST Relais", "DST Relais", "DST Repet.", "DST Przem.", "DST Ripet."), "YSF TX",
	LANG7C("TG se\347imi", "TG choice", "TG elegido", "\302\373\341\356\360 TG", "TG-Wahl", "Choix TG", "Escolha TG", "Wyb\363r TG", "Scelta TG"),
	LANG7C("NXDN H\223z", "NXDN Speed", "NXDN Vel.", "NXDN \xD1\xEA\xEE\xF0.", "NXDN Tempo", "NXDN D\xE9""bit", "NXDN Vel.", "NXDN Pr\204d.", "NXDN Vel."),
	LANG7C("Ses e\226itle", "Even voices", "Igualar voz", "\302\373\360\356\342\355. \347\342.", "Pegel gleich", "Voix \351gales", "Igualar voz", "R\363wny g\210os", "Voci pari")
};

// The list as it is shown: each mode's items together
static const uint8_t itemOrder[] =
{
	DIGITAL_MENU_TG_KEEP, DIGITAL_MENU_LEVEL,
	DIGITAL_MENU_P25_TG, DIGITAL_MENU_P25_NAC, DIGITAL_MENU_P25_TRUNK,
	DIGITAL_MENU_NXDN_TG, DIGITAL_MENU_NXDN_ID, DIGITAL_MENU_NXDN_RAN, DIGITAL_MENU_NXDN_RATE, DIGITAL_MENU_NXDN_FRQ, DIGITAL_MENU_NXDN_SWEEP,
	DIGITAL_MENU_YSF_DGID, DIGITAL_MENU_YSF_TX,
	DIGITAL_MENU_M17_DST, DIGITAL_MENU_M17_CAN,
	DIGITAL_MENU_DST_RPT, DIGITAL_MENU_DST_MODULE, DIGITAL_MENU_DST_REFL, DIGITAL_MENU_DST_NUM, DIGITAL_MENU_DST_REFLMOD
};
_Static_assert(sizeof(itemOrder) == NUM_DIGITAL_MENU_ITEMS, "itemOrder must have every item once");

// The item under the cursor (currentItemIndex is its place in the list)
static int itemNow(void)
{
	return itemOrder[(menuDataGlobal.currentItemIndex < NUM_DIGITAL_MENU_ITEMS) ? menuDataGlobal.currentItemIndex : 0];
}

static int itemPlace(int item)
{
	for (int i = 0; i < NUM_DIGITAL_MENU_ITEMS; i++)
	{
		if (itemOrder[i] == item)
		{
			return i;
		}
	}
	return 0;
}

#define TARGET_DIGITS        5u
#define NUM_AUTO             0xFFFFFFFFu
#define TEXT_AUTO            LANG5C("Otomatik", "Auto", "Auto", "\xC0\xE2\xF2\xEE", "Auto")

// In CCM, not cleared at start-up: each screen sets its own when it opens
__attribute__((section(".ccmnoload"))) static struct
{
	menuStatus_t exitCode;
	digModes_t saved;                 // as it was when the menu opened
	digDstarRpt_t savedRpt;
	bool savedTemporary;
	bool sweep;                       // NXDN Tara: armed when the page is left with Green, not before
	int8_t savedFrq;                  // NXDN Frk: the channel's on an NXDN channel, else the radio's
	char letter;                      // DST Role: the letter the keypad is still at, 0: none
	digModeKind_t kind;               // the # screen: the mode it was opened in
	uint8_t dst;                      // M17: the one shown
	char digits[TARGET_DIGITS + 1u];
	uint32_t hexMs;                   // P25 NAC: when * last gave a letter, 0: a digit since
} dmm;

// ---------------------------------------------------------------------------
// The numbers of the list
// ---------------------------------------------------------------------------
typedef struct
{
	uint32_t max;                     // 0: this item is not a number
	uint8_t base;
	bool isShort;                     // left takes one away, not a digit
	uint32_t first;                   // an automatic one: what right starts from
} numRule_t;

static numRule_t numRule(int item)
{
	switch (item)
	{
		case DIGITAL_MENU_P25_TG:
		case DIGITAL_MENU_NXDN_TG:
		case DIGITAL_MENU_NXDN_ID:
			return (numRule_t){ DIGM_TG_MAX, 10u, false, 0u };
		case DIGITAL_MENU_P25_NAC:
			return (numRule_t){ DIGM_NAC_MAX, 16u, true, 0x293u };   // a digit away was F7E, F7, F, automatic: A-F are not on the keypad (GitHub #29)
		case DIGITAL_MENU_NXDN_RAN:
			return (numRule_t){ DIGM_RAN_MAX, 10u, true, 1u };
		case DIGITAL_MENU_YSF_DGID:
			return (numRule_t){ DIGM_DGID_MAX, 10u, true, 0u };
		case DIGITAL_MENU_M17_CAN:
			return (numRule_t){ 15u, 10u, true, 0u };
		case DIGITAL_MENU_DST_NUM:
			return (numRule_t){ DIGM_DST_NUM_MAX, 10u, false, 0u };
		default:
			return (numRule_t){ 0u, 10u, false, 0u };
	}
}

static uint32_t numGet(int item)
{
	const digModes_t *m = digModesGet();

	switch (item)
	{
		case DIGITAL_MENU_P25_TG:
			return m->p25Tg;
		case DIGITAL_MENU_NXDN_TG:
			return m->nxdnTg;
		case DIGITAL_MENU_NXDN_ID:
			return (uint16_t) nonVolatileSettings.UNUSED_2;
		case DIGITAL_MENU_P25_NAC:
			return ((m->p25Nac == DIGM_NAC_AUTO) ? NUM_AUTO : m->p25Nac);
		case DIGITAL_MENU_NXDN_RAN:
			return ((m->nxdnRan == DIGM_RAN_AUTO) ? NUM_AUTO : m->nxdnRan);
		case DIGITAL_MENU_YSF_DGID:
			return m->ysfDgid;
		case DIGITAL_MENU_M17_CAN:
			return m17Can();
		case DIGITAL_MENU_DST_NUM:
			return m->ds.reflNum;
		default:
			return 0u;
	}
}

static void numSet(int item, uint32_t v)
{
	switch (item)
	{
		case DIGITAL_MENU_P25_TG:
			digModesSetP25Tg(v);
			break;
		case DIGITAL_MENU_NXDN_TG:
			digModesSetNxdnTg(v);
			break;
		case DIGITAL_MENU_NXDN_ID:
			settingsSet(nonVolatileSettings.UNUSED_2, (int16_t)(uint16_t) v);
			break;
		case DIGITAL_MENU_P25_NAC:
			digModesSetP25Nac(v);
			break;
		case DIGITAL_MENU_NXDN_RAN:
			digModesSetNxdnRan(v);
			break;
		case DIGITAL_MENU_YSF_DGID:
			digModesSetYsfDgid(v);
			break;
		case DIGITAL_MENU_M17_CAN:
			m17CanSet((uint8_t) v);
			break;
		case DIGITAL_MENU_DST_NUM:
			digModesSetDstarReflNum(v);
			break;
	}
}

// The next digit; past the largest value the digit starts a new number
static void numType(int item, uint32_t digit)
{
	numRule_t r = numRule(item);
	uint32_t v = numGet(item);

	v = (((v == NUM_AUTO) ? 0u : v) * r.base) + digit;
	numSet(item, ((v > r.max) ? digit : v));
}

// P25 NAC (GitHub #29): the keypad has no A-F. * gives an A, and again soon after B, C ... F; 1 to 6 held give them at once
#define HEX_NEXT_MS   1500u

static void hexStar(int item)
{
	uint32_t v = numGet(item), now = ticksGetMillis();

	if ((dmm.hexMs != 0u) && ((now - dmm.hexMs) < HEX_NEXT_MS) && (v != NUM_AUTO) && ((v & 0xFu) >= 0xAu))
	{
		numSet(item, (((v & 0xFu) == 0xFu) ? (v - 5u) : (v + 1u)));
	}
	else
	{
		numType(item, 0xAu);
	}
	dmm.hexMs = ((now != 0u) ? now : 1u);
}

static void numUp(int item)
{
	numRule_t r = numRule(item);
	uint32_t v = numGet(item);

	if (v == NUM_AUTO)
	{
		numSet(item, r.first);
	}
	else if (v < r.max)
	{
		numSet(item, (v + 1u));
	}
}

static void numDown(int item)
{
	numRule_t r = numRule(item);
	uint32_t v = numGet(item);
	bool canBeAuto = (r.first != 0u);

	if (v == NUM_AUTO)
	{
		return;
	}
	if (v < (r.isShort ? 1u : r.base))     // nothing left of it
	{
		numSet(item, (canBeAuto ? NUM_AUTO : 0u));
	}
	else
	{
		numSet(item, (r.isShort ? (v - 1u) : (v / r.base)));
	}
}

static void itemValue(int item, char *buf, size_t len)
{
	uint32_t v = numGet(item);

	switch (item)
	{
		case DIGITAL_MENU_P25_TG:
		case DIGITAL_MENU_NXDN_TG:
			if (v == 0u)
			{
				snprintf(buf, len, "%s", LANG7("Yok", "None", "Ninguno", "\xCD\xE5\xF2", "Keine", "Aucun", "Nenhum", "Brak", "Nessuno"));
				return;
			}
			break;
		case DIGITAL_MENU_NXDN_ID:
			if (v == 0u)
			{
				snprintf(buf, len, "(%u)", (unsigned) nxdnOwnId());   // not set: what goes out (the DMR ID's low 16 bits)
				return;
			}
			break;
		case DIGITAL_MENU_P25_NAC:
			if (v != NUM_AUTO)
			{
				snprintf(buf, len, ((item == itemNow()) ? "%03X *=A-F" : "%03X"), (unsigned) v);
				return;
			}
			if (item == itemNow())
			{
				snprintf(buf, len, "%s *=A-F", LANG7("Oto", "Auto", "Auto", "\300\342\362\356", "Auto", "Auto", "Auto", "Auto", "Auto"));
				return;
			}
			break;
		case DIGITAL_MENU_YSF_DGID:
			if (v == 0u)
			{
				snprintf(buf, len, "%s", LANG7("Herkes", "All", "Todos", "\xC2\xF1\xE5", "Alle", "Tous", "Todos", "Wszystko", "Tutti"));
				return;
			}
			break;
		case DIGITAL_MENU_NXDN_FRQ:
			snprintf(buf, len, "%+dHz", (int) nxdnTxFreqHz());
			return;
		case DIGITAL_MENU_NXDN_SWEEP:
			snprintf(buf, len, "%s", (dmm.sweep ? LANG7("HAZIR", "ARMED", "LISTO", "\xC3\xCE\xD2\xCE\xC2", "BEREIT", "PR\xCAT", "PRONTO", "GOTOWY", "ARMATO") : LANG7("Kapal\x93", "Off", "No", "\xC2\xFB\xEA\xEB", "Aus", "Non", "Desl.", "Wy\210.", "Off")));
			return;
		case DIGITAL_MENU_M17_DST:
			snprintf(buf, len, "%s", m17DstText(m17DstIndex()));
			return;
		case DIGITAL_MENU_DST_MODULE:
			snprintf(buf, len, "%c", (char)('A' + digModesGet()->ds.module));
			return;
		case DIGITAL_MENU_DST_REFL:
			snprintf(buf, len, "%s", dstarReflTypeText(digModesGet()->ds.reflType));
			return;
		case DIGITAL_MENU_DST_NUM:
			snprintf(buf, len, "%03u", (unsigned) v);
			return;
		case DIGITAL_MENU_DST_REFLMOD:
			snprintf(buf, len, "%c", (char)('A' + digModesGet()->ds.reflModule));
			return;
		case DIGITAL_MENU_DST_RPT:
			if (digModesDstarRpt()->mode == DIGM_RPT_CALL)
			{
				char next[2] = { ((item == itemNow()) ? dmm.letter : 0), 0 };

				snprintf(buf, len, "%s%s%s", digModesDstarRpt()->call, next, (((item == itemNow()) && (next[0] == 0)) ? "_" : ""));
			}
			else
			{
				snprintf(buf, len, "%s", ((digModesDstarRpt()->mode == DIGM_RPT_NAME) ? LANG7("Kanal ad\x93", "Ch. name", "Nombre can.", "\xC8\xEC\xFF \xEA\xE0\xED.", "Kanalname", "Nom canal", "Nome canal", "Nazwa kan.", "Nome can.") : "Hotspot"));
			}
			return;
		case DIGITAL_MENU_TG_KEEP:
			snprintf(buf, len, "%s", (digModesTgTemporary() ? LANG7("Ge\347ici", "Temp.", "Temp.", "\302\360\345\354.", "Temp.", "Temp.", "Temp.", "Czas.", "Temp.") : LANG7("Kal\223c\223", "Kept", "Fijo", "\317\356\361\362.", "Fest", "Fixe", "Fixo", "Sta\210y", "Fissa")));
			return;
		case DIGITAL_MENU_YSF_TX:
			snprintf(buf, len, "%s", (((digModesDstarRpt()->ysfVw & DIGM_OPT_YSF_VW) != 0u) ? "VW" : "DN"));
			return;
		case DIGITAL_MENU_LEVEL:
			snprintf(buf, len, "%s", (digModesLevelOn() ? currentLanguage->on : currentLanguage->off));
			return;
		case DIGITAL_MENU_NXDN_RATE:
			snprintf(buf, len, "%s", (digModesNxdn96() ? "9600" : "4800"));
			return;
		case DIGITAL_MENU_P25_TRUNK:
			snprintf(buf, len, "%s", ((digModesP25Trunk() == P25_TRUNK_OFF) ? LANG7("Kapal\x93", "Off", "No", "\xC2\xFB\xEA\xEB", "Aus", "Non", "Desl.", "Wy\210.", "Off") :
					((digModesP25Trunk() == P25_TRUNK_TG) ? LANG7("Se\xE7ili", "Selected", "Elegido", "\xC2\xFB\xE1\xF0\xE0\xED\xED\xE0\xFF", "Gew\xE4hlt", "Choisi", "Selec.", "Wybrane", "Scelti") : LANG7("T\xFCm TG", "All TGs", "Todos TG", "\xC2\xF1\xE5 TG", "Alle TG", "Tous TG", "Todos TG", "Wsz. TG", "Tutti i TG"))));
			return;
	}
	if (v == NUM_AUTO)
	{
		snprintf(buf, len, "%s", TEXT_AUTO);
	}
	else
	{
		snprintf(buf, len, "%u", (unsigned) v);
	}
}

// DST Role: a typed one is kept while another choice is shown
static void rptStep(bool up)
{
	const digDstarRpt_t *r = digModesDstarRpt();
	char call[sizeof(r->call)];
	size_t n;

	memcpy(call, r->call, sizeof(call));
	n = strlen(call);
	if (up)
	{
		digModesSetDstarRpt(((r->mode == DIGM_RPT_OWN) ? DIGM_RPT_NAME : (((r->mode == DIGM_RPT_NAME) && (n != 0u)) ? DIGM_RPT_CALL : DIGM_RPT_OWN)), call);
	}
	else if (r->mode != DIGM_RPT_CALL)
	{
		digModesSetDstarRpt(DIGM_RPT_OWN, call);
	}
	else
	{
		if (n != 0u)
		{
			call[--n] = 0;
		}
		digModesSetDstarRpt(((n != 0u) ? DIGM_RPT_CALL : DIGM_RPT_OWN), call);
	}
}

// A letter or a digit from the keypad, as a capital. preview: it can still change. False: not one, nothing done
static bool rptType(char c, bool preview)
{
	const digDstarRpt_t *r = digModesDstarRpt();
	char call[sizeof(r->call)];
	size_t n;

	c = (char)(((c >= 'a') && (c <= 'z')) ? (c - 'a' + 'A') : c);
	if ((((c >= 'A') && (c <= 'Z')) || ((c >= '0') && (c <= '9'))) == false)
	{
		dmm.letter = 0;
		return false;
	}
	memset(call, 0, sizeof(call));
	if (r->mode == DIGM_RPT_CALL)
	{
		memcpy(call, r->call, sizeof(call));      // else a new one starts
	}
	n = strlen(call);
	if (n >= (sizeof(call) - 1u))
	{
		dmm.letter = 0;
		return false;
	}
	dmm.letter = (preview ? c : 0);
	if (preview == false)
	{
		call[n] = c;
	}
	digModesSetDstarRpt(DIGM_RPT_CALL, call);
	return true;
}

static void itemStep(int item, bool up)
{
	switch (item)
	{
		case DIGITAL_MENU_NXDN_FRQ:
			nxdnTxFreqSetUnits((int8_t)(nxdnTxFreqUnits() + (up ? 1 : -1)));
			break;
		case DIGITAL_MENU_NXDN_SWEEP:
			dmm.sweep = up;
			break;
		case DIGITAL_MENU_TG_KEEP:
			digModesSetTgTemporary(digModesTgTemporary() == false);
			break;
		case DIGITAL_MENU_LEVEL:
			digModesSetLevel(digModesLevelOn() == false);
			break;
		case DIGITAL_MENU_YSF_TX:
			digModesSetYsfVw((digModesDstarRpt()->ysfVw & DIGM_OPT_YSF_VW) == 0u);
			break;
		case DIGITAL_MENU_NXDN_RATE:
			nxdnModeSetFast(digModesNxdn96() == false);
			break;
		case DIGITAL_MENU_M17_DST:
			m17DstIndexSet((uint8_t)((m17DstIndex() + (up ? 1u : (m17DstCount() - 1u))) % m17DstCount()));
			break;
		case DIGITAL_MENU_DST_MODULE:
			digModesSetDstarModule((digModesGet()->ds.module + (up ? 1u : (DIGM_DST_MODULES - 1u))) % DIGM_DST_MODULES);
			break;
		case DIGITAL_MENU_DST_REFL:
			digModesSetDstarReflType((digModesGet()->ds.reflType + (up ? 1u : (DIGM_DST_TYPES - 1u))) % DIGM_DST_TYPES);
			break;
		case DIGITAL_MENU_DST_REFLMOD:
			digModesSetDstarReflModule((digModesGet()->ds.reflModule + (up ? 1u : 25u)) % 26u);
			break;
		case DIGITAL_MENU_DST_RPT:
			if (dmm.letter == 0)       // else the keypad is still to send it: a moment later
			{
				rptStep(up);
			}
			break;
		case DIGITAL_MENU_P25_TRUNK:
			digModesSetP25Trunk((digModesP25Trunk() + (up ? 1u : (P25_TRUNK_MODES - 1u))) % P25_TRUNK_MODES);
			break;
		default:
			if (up)
			{
				numUp(item);
			}
			else
			{
				numDown(item);
			}
			break;
	}
}

// ---------------------------------------------------------------------------
// Options > Dijital Modlar
// ---------------------------------------------------------------------------
menuStatus_t menuDigitalModes(uiEvent_t *ev, bool isFirstRun)
{
	if (isFirstRun)
	{
		menuDataGlobal.menuOptionsSetQuickkey = 0;
		menuDataGlobal.menuOptionsTimeout = 0;
		menuDataGlobal.newOptionSelected = true;
		menuDataGlobal.numItems = NUM_DIGITAL_MENU_ITEMS;

		if (originalNonVolatileSettings.magicNumber == 0xDEADBEEF)
		{
			// Store original settings, used on cancel event.
			memcpy(&originalNonVolatileSettings, &nonVolatileSettings, sizeof(settingsStruct_t));
		}
		dmm.saved = *digModesGet();
		dmm.savedRpt = *digModesDstarRpt();
		dmm.savedTemporary = digModesTgTemporary();
		dmm.savedFrq = nxdnTxFreqUnits();
		dmm.sweep = nxdnSweepIsArmed();
		dmm.letter = 0;
		dmm.hexMs = 0;
		dmm.exitCode = MENU_STATUS_SUCCESS;

		voicePromptsInit();
		voicePromptsAppendPrompt(PROMPT_SILENCE);
		voicePromptsAppendLanguageString(currentLanguage->digitalModes);
		voicePromptsAppendPrompt(PROMPT_SILENCE);

		menuSystemRegisterExitCallback(exitCallback, NULL);

		updateScreen(true);
		return (MENU_STATUS_LIST_TYPE | MENU_STATUS_SUCCESS);
	}

	dmm.exitCode = MENU_STATUS_SUCCESS;
	if (ev->hasEvent || (menuDataGlobal.menuOptionsTimeout > 0))
	{
		handleEvent(ev);
	}
	return dmm.exitCode;
}

static void updateScreen(bool isFirstRun)
{
	char buf[SCREEN_LINE_BUFFER_SIZE * 2]; // label and value
	char value[SCREEN_LINE_BUFFER_SIZE];

	menuPageSetChanged((memcmp(&dmm.saved, digModesGet(), sizeof(dmm.saved)) != 0) ||
			(memcmp(&dmm.savedRpt, digModesDstarRpt(), sizeof(dmm.savedRpt)) != 0) || (nxdnTxFreqUnits() != dmm.savedFrq) ||
			(digModesTgTemporary() != dmm.savedTemporary) || (dmm.sweep != nxdnSweepIsArmed()));
	displayClearBuf();
	bool settingOption = uiQuickKeysShowChoices(buf, SCREEN_LINE_BUFFER_SIZE, currentLanguage->digitalModes);

	for (int i = MENU_START_ITERATION_VALUE; i <= MENU_END_ITERATION_VALUE; i++)
	{
		if (settingOption && (i != 0))
		{
			continue;
		}

		int mNum = menuGetMenuOffset(NUM_DIGITAL_MENU_ITEMS, i);

		if (mNum == MENU_OFFSET_BEFORE_FIRST_ENTRY)
		{
			continue;
		}
		else if (mNum == MENU_OFFSET_AFTER_LAST_ENTRY)
		{
			break;
		}

		int item = itemOrder[mNum];

		itemValue(item, value, sizeof(value));
		snprintf(buf, sizeof(buf), "%s:%s", itemNames[item], value);

		if (i == 0)
		{
			bool wasPlaying = voicePromptsIsPlaying();

			if (!isFirstRun && (menuDataGlobal.menuOptionsSetQuickkey == 0))
			{
				voicePromptsInit();
			}

			if (!wasPlaying || (menuDataGlobal.newOptionSelected || (menuDataGlobal.menuOptionsTimeout > 0)))
			{
				voicePromptsAppendString((char *) itemNames[item]);
			}
			voicePromptsAppendString(value);

			if (menuDataGlobal.menuOptionsTimeout != -1)
			{
				promptsPlayNotAfterTx();
			}
			else
			{
				menuDataGlobal.menuOptionsTimeout = 0;// clear flag indicating that a QuickKey has just been set
			}
		}

		// QuickKeys
		if (menuDataGlobal.menuOptionsTimeout > 0)
		{
			menuDisplaySettingOption(itemNames[item], value);
		}
		else
		{
			menuDisplayEntry(i, mNum, buf, (strlen(itemNames[item]) + 1), THEME_ITEM_FG_MENU_ITEM, THEME_ITEM_FG_OPTIONS_VALUE, THEME_ITEM_BG);
		}
	}

	displayRender();
	keypadAlphaEnable = (itemNow() == DIGITAL_MENU_DST_RPT);   // the others take plain digits
}

static void applySettings(void)
{
	settingsSaveIfNeeded(true);
	(void) digModesSave();
	(void) digModeChannelSave();   // on a channel with a mode of its own they are the channel's (GitHub #31)
	nxdnSweepArm(dmm.sweep);
	resetOriginalSettingsData();
}

static void handleEvent(uiEvent_t *ev)
{
	bool isDirty = false;

	if (ev->events & BUTTON_EVENT)
	{
		if (repeatVoicePromptOnSK1(ev))
		{
			return;
		}
	}

	if ((menuDataGlobal.menuOptionsTimeout > 0) && (!BUTTONCHECK_DOWN(ev, BUTTON_SK2)))
	{
		if (voicePromptsIsPlaying() == false)
		{
			menuDataGlobal.menuOptionsTimeout--;
			if (menuDataGlobal.menuOptionsTimeout == 0)
			{
				applySettings();
				menuSystemPopPreviousMenu();
				return;
			}
		}
	}

	if (ev->events & FUNCTION_EVENT)
	{
		isDirty = true;
		if (ev->function == FUNC_REDRAW)
		{
			updateScreen(false);
			return;
		}
		else if ((QUICKKEY_TYPE(ev->function) == QUICKKEY_MENU) && (QUICKKEY_ENTRYID(ev->function) < NUM_DIGITAL_MENU_ITEMS))
		{
			menuDataGlobal.currentItemIndex = itemPlace(QUICKKEY_ENTRYID(ev->function));
		}

		if ((QUICKKEY_FUNCTIONID(ev->function) != 0))
		{
			menuDataGlobal.menuOptionsTimeout = 1000;
		}
	}

	if ((ev->events & KEY_EVENT) && (itemNow() == DIGITAL_MENU_DST_RPT) && (menuDataGlobal.menuOptionsSetQuickkey == 0) &&
			(menuDataGlobal.menuOptionsTimeout == 0) && ((dmm.letter != 0) || (BUTTONCHECK_DOWN(ev, BUTTON_SK2) == 0)) && (ev->keys.key >= ' ') && (ev->keys.key < 127) &&
			((ev->keys.event & (KEY_MOD_PREVIEW | KEY_MOD_PRESS)) != 0))
	{
		menuDataGlobal.newOptionSelected = false;
		(void) rptType((char) ev->keys.key, ((ev->keys.event & KEY_MOD_PREVIEW) != 0));
		updateScreen(false);
		return;
	}

	if ((ev->events & KEY_EVENT) && (menuDataGlobal.menuOptionsSetQuickkey == 0) && (menuDataGlobal.menuOptionsTimeout == 0))
	{
		if (KEYCHECK_PRESS(ev->keys, KEY_DOWN) && (menuDataGlobal.numItems != 0))
		{
			isDirty = true;
			menuSystemMenuIncrement(&menuDataGlobal.currentItemIndex, NUM_DIGITAL_MENU_ITEMS);
			menuDataGlobal.newOptionSelected = true;
			dmm.exitCode |= MENU_STATUS_LIST_TYPE;
		}
		else if (KEYCHECK_PRESS(ev->keys, KEY_UP))
		{
			isDirty = true;
			menuSystemMenuDecrement(&menuDataGlobal.currentItemIndex, NUM_DIGITAL_MENU_ITEMS);
			menuDataGlobal.newOptionSelected = true;
			dmm.exitCode |= MENU_STATUS_LIST_TYPE;
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN))
		{
			applySettings();
			menuSystemPopAllAndDisplayRootMenu();
			return;
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
		{
			menuSystemPopPreviousMenu();
			return;
		}
		else if (KEYCHECK_SHORTUP_NUMBER(ev->keys) && BUTTONCHECK_DOWN(ev, BUTTON_SK2))
		{
			menuDataGlobal.menuOptionsSetQuickkey = ev->keys.key;
			isDirty = true;
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_STAR) && (itemNow() == DIGITAL_MENU_P25_NAC))
		{
			hexStar(DIGITAL_MENU_P25_NAC);
			menuDataGlobal.newOptionSelected = false;
			isDirty = true;
		}
		else if (KEYCHECK_LONGDOWN_NUMBER(ev->keys) && (BUTTONCHECK_DOWN(ev, BUTTON_SK2) == 0) &&
				(itemNow() == DIGITAL_MENU_P25_NAC) && (ev->keys.key >= KEY_1) && (ev->keys.key <= KEY_6))
		{
			numType(DIGITAL_MENU_P25_NAC, (uint32_t) (0xA + (ev->keys.key - KEY_1)));
			dmm.hexMs = 0;
			menuDataGlobal.newOptionSelected = false;
			isDirty = true;
		}
		else if (KEYCHECK_SHORTUP_NUMBER(ev->keys) && (numRule(itemNow()).max != 0u))
		{
			numType(itemNow(), (uint32_t)(ev->keys.key - '0'));
			dmm.hexMs = 0;
			menuDataGlobal.newOptionSelected = false;
			isDirty = true;
		}
	}

	if ((ev->events & (KEY_EVENT | FUNCTION_EVENT)) && (menuDataGlobal.menuOptionsSetQuickkey == 0))
	{
		// The knob: on the DM-1701 it is not turned into right and left (menuSystem.c)
		if (KEYCHECK_PRESS(ev->keys, KEY_RIGHT) || KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_INCREMENT) || (QUICKKEY_FUNCTIONID(ev->function) == FUNC_RIGHT))
		{
			isDirty = true;
			menuDataGlobal.newOptionSelected = false;
			itemStep(itemNow(), true);
		}
		else if (KEYCHECK_PRESS(ev->keys, KEY_LEFT) || KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_DECREMENT) || (QUICKKEY_FUNCTIONID(ev->function) == FUNC_LEFT))
		{
			isDirty = true;
			menuDataGlobal.newOptionSelected = false;
			itemStep(itemNow(), false);
		}
		else if ((ev->keys.event & KEY_MOD_PRESS) && (menuDataGlobal.menuOptionsTimeout > 0))
		{
			menuDataGlobal.menuOptionsTimeout = 0;
			resetOriginalSettingsData();
			menuSystemPopPreviousMenu();
			return;
		}
	}

	if (uiQuickKeysIsStoring(ev))
	{
		int place = menuDataGlobal.currentItemIndex;

		menuDataGlobal.currentItemIndex = itemNow(); // what a quick key keeps
		uiQuickKeysStore(ev, &dmm.exitCode);
		menuDataGlobal.currentItemIndex = place;
		isDirty = true;
	}

	if (isDirty)
	{
		updateScreen(false);
	}
}

static void exitCallback(void *data)
{
	keypadAlphaEnable = false;
	if (originalNonVolatileSettings.magicNumber != 0xDEADBEEF)
	{
		// Restore original settings.
		memcpy(&nonVolatileSettings, &originalNonVolatileSettings, sizeof(settingsStruct_t));
		digModesPut(&dmm.saved);
		digModesSetDstarRpt(dmm.savedRpt.mode, dmm.savedRpt.call);
		digModesSetYsfVw((dmm.savedRpt.ysfVw & DIGM_OPT_YSF_VW) != 0u);
		digModesSetLevel((dmm.savedRpt.ysfVw & DIGM_OPT_NO_LEVEL) == 0u);
		nxdnModeSetFast((dmm.savedRpt.ysfVw & DIGM_OPT_NXDN96) != 0u);
		digModesSetTgTemporary(dmm.savedTemporary);
		if (nxdnTxFreqUnits() != dmm.savedFrq)
		{
			nxdnTxFreqSetUnits(dmm.savedFrq);
		}
		settingsSaveIfNeeded(true);

		resetOriginalSettingsData();
	}
}

// ---------------------------------------------------------------------------
// The # key in P25, C4FM, NXDN, M17 and D-STAR
// ---------------------------------------------------------------------------
// M17 and D-STAR: one of a list
static bool targetIsList(void)
{
	return ((dmm.kind == DIGMODE_M17) || (dmm.kind == DIGMODE_DSTAR));
}

static void targetName(char *buf, size_t len)
{
	if (dmm.kind == DIGMODE_DSTAR)
	{
		dstarDstText(dmm.dst, buf, len);
	}
	else
	{
		snprintf(buf, len, "%s", m17DstText(dmm.dst));
	}
}

static bool targetOk(uint32_t v)
{
	if (dmm.digits[0] == 0)
	{
		return false;
	}
	return ((dmm.kind == DIGMODE_YSF) ? (v <= DIGM_DGID_MAX) : ((v != 0u) && (v <= DIGM_TG_MAX)));
}

static void targetDraw(void)
{
	const char *title = ((dmm.kind == DIGMODE_P25) ? "P25 TG" : ((dmm.kind == DIGMODE_NXDN) ? "NXDN TG" :
			((dmm.kind == DIGMODE_YSF) ? "YSF DG-ID" : ((dmm.kind == DIGMODE_DSTAR) ? LANG7("D-STAR Hedef", "D-STAR Dest", "D-STAR Destino", "D-STAR \xD6\xE5\xEB\xFC", "D-STAR Ziel", "D-STAR Dest", "D-STAR Destino", "D-STAR Cel", "D-STAR Dest") : LANG7("M17 Hedef", "M17 Dest", "M17 Destino", "M17 \xD6\xE5\xEB\xFC", "M17 Ziel", "M17 Dest", "M17 Destino", "M17 Cel", "M17 Dest")))));
	char buf[SCREEN_LINE_BUFFER_SIZE];
	char name[SCREEN_LINE_BUFFER_SIZE - 4];

	displayClearBuf();

	displayThemeApply(THEME_ITEM_FG_DECORATION, THEME_ITEM_BG_MENU_NAME);
	displayDrawRoundRectWithDropShadow(2, 7, (DISPLAY_SIZE_X - 6), TITLE_BOX_HEIGHT, 3, true);
	displayThemeApply(THEME_ITEM_FG_MENU_NAME, THEME_ITEM_BG_MENU_NAME);
	displayPrintAt((((DISPLAY_SIZE_X - (strlen(title) * 8)) >> 1) - 2), 8, title, FONT_SIZE_3);

	displayThemeApply(THEME_ITEM_FG_TEXT_INPUT, THEME_ITEM_BG);
	if (targetIsList())
	{
		targetName(name, sizeof(name));
		snprintf(buf, sizeof(buf), "<%s>", name);
	}
	else
	{
		snprintf(buf, sizeof(buf), "%s_", dmm.digits);
	}
	displayPrintCentered((DISPLAY_SIZE_Y / 2), buf, FONT_SIZE_3);

	displayThemeApply(THEME_ITEM_FG_CHANNEL_CONTACT, THEME_ITEM_BG);
	displayPrintCentered((DISPLAY_SIZE_Y - 24), (targetIsList() ? LANG7("Ok tu\x96lar\x93yla se\xE7", "Pick with arrows", "Elegir con flechas", "\xC2\xFB\xE1\xEE\xF0 \xF1\xF2\xF0\xE5\xEB\xEA\xE0\xEC\xE8", "Mit Pfeilen w\xE4hlen", "Choix par fl\xE8""ches", "Escolha com setas", "Wybierz strza\210kami", "Scegli con frecce") :
			((dmm.kind == DIGMODE_YSF) ? LANG7("0 = Herkes", "0 = All", "0 = Todos", "0 = \xC2\xF1\xE5", "0 = Alle", "0 = Tous", "0 = Todos", "0 = Wszystko", "0 = Tutti") : "1 - 65535")), FONT_SIZE_1);
	displayPrintCentered((DISPLAY_SIZE_Y - 12), ((dmm.kind == DIGMODE_DSTAR) ? LANG7("Ye\x96il: Se\xE7", "Green: select", "Verde: elegir", "\xC7\xE5\xEB: \xE2\xFB\xE1\xEE\xF0", "Gr\xFCn: w\xE4hlen", "Vert: choisir", "Verde: selec.", "Ziel.: wybierz", "Verde: scegli") : LANG7("Ye\x96il: Kaydet", "Green: save", "Verde: guardar", "\xC7\xE5\xEB: \xF1\xEE\xF5\xF0\xE0\xED\xE8\xF2\xFC", "Gr\xFCn: speich.", "Vert: sauver", "Verde: salvar", "Zielony: zapisz", "Verde: salva")), FONT_SIZE_1);

	displayThemeResetToDefault();
	displayRender();
}

static void targetSay(void)
{
	char name[SCREEN_LINE_BUFFER_SIZE];

	if (targetIsList())
	{
		targetName(name, sizeof(name));
	}
	voicePromptsInit();
	voicePromptsAppendString(targetIsList() ? name : dmm.digits);
	voicePromptsPlay();
}

menuStatus_t menuDigitalTarget(uiEvent_t *ev, bool isFirstRun)
{
	if (isFirstRun)
	{
		dmm.kind = digModeTargetKind();
		dmm.dst = ((dmm.kind == DIGMODE_DSTAR) ? dstarDstIndex() : m17DstIndex());
		memset(dmm.digits, 0, sizeof(dmm.digits));
		menuDataGlobal.numItems = 1;
		targetDraw();
		return (MENU_STATUS_INPUT_TYPE | MENU_STATUS_SUCCESS);
	}

	dmm.exitCode = MENU_STATUS_SUCCESS;
	if (ev->hasEvent == false)
	{
		return dmm.exitCode;
	}

	if ((ev->events & FUNCTION_EVENT) && (ev->function == FUNC_REDRAW))
	{
		targetDraw();
		return dmm.exitCode;
	}

	if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
	{
		menuSystemPopPreviousMenu();
		return dmm.exitCode;
	}

	if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN))
	{
		uint32_t v = (uint32_t) strtoul(dmm.digits, NULL, 10);

		if (dmm.kind == DIGMODE_M17)
		{
			m17DstIndexSet(dmm.dst);
		}
		else if (dmm.kind == DIGMODE_DSTAR)
		{
			dstarDstIndexSet(dmm.dst);
		}
		else if (targetOk(v) == false)
		{
			dmm.exitCode |= MENU_STATUS_ERROR;
			return dmm.exitCode;
		}
		else if (dmm.kind == DIGMODE_P25)
		{
			digModesSetP25Tg(v);
		}
		else if (dmm.kind == DIGMODE_NXDN)
		{
			digModesSetNxdnTg(v);
		}
		else if (dmm.kind == DIGMODE_YSF)
		{
			digModesSetYsfDgid(v);
		}
		(void) digModesSave();
		if (digModesTgTemporary() == false)
		{
			(void) digModeChannelSave();
		}

		uiDataGlobal.VoicePrompts.inhibitInitial = true;
		menuSystemPopAllAndDisplayRootMenu();
		announceItem(PROMPT_SEQUENCE_CONTACT_TG_OR_PC, PROMPT_THRESHOLD_3);
		return dmm.exitCode;
	}

	if (targetIsList())
	{
		uint8_t count = ((dmm.kind == DIGMODE_DSTAR) ? dstarDstCount() : m17DstCount());
		bool next = (KEYCHECK_SHORTUP(ev->keys, KEY_DOWN) || KEYCHECK_SHORTUP(ev->keys, KEY_RIGHT) || KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_INCREMENT) || KEYCHECK_PRESS(ev->keys, KEY_HASH));
		bool prev = (KEYCHECK_SHORTUP(ev->keys, KEY_UP) || KEYCHECK_SHORTUP(ev->keys, KEY_LEFT) || KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_DECREMENT));

		if (next || prev)
		{
			dmm.dst = (uint8_t)((dmm.dst + (next ? 1u : (count - 1u))) % count);
			targetSay();
			targetDraw();
		}
		return dmm.exitCode;
	}

	size_t len = strlen(dmm.digits);
	int key = menuGetKeypadKeyValue(ev, true);

	if (KEYCHECK_PRESS(ev->keys, KEY_LEFT))
	{
		if (len > 0u)
		{
			dmm.digits[len - 1u] = 0;
			targetDraw();
		}
	}
	else if ((key >= 0) && (key <= 9))
	{
		if (len < ((dmm.kind == DIGMODE_YSF) ? 2u : TARGET_DIGITS))
		{
			dmm.digits[len] = (char)('0' + key);
			dmm.digits[len + 1u] = 0;
			targetSay();
			targetDraw();
		}
		else
		{
			dmm.exitCode |= MENU_STATUS_ERROR;
		}
	}
	return dmm.exitCode;
}
