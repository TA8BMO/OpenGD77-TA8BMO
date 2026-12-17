// TA8BMO simulation: whose callsign a D-STAR transmission's repeater fields carry (digModes.c, rfDstar.c), and that the
// choice survives a power cycle without touching the records older firmware wrote.
#include <string.h>
#include "sim_common.h"
#include "functions/digModes.h"
#include "functions/rfDstar.h"
#include "functions/settings.h"

settingsStruct_t nonVolatileSettings;
bool spiFlashInitHasFailed = false;
static uint8_t flash[0x7000];
static int writes;
bool EEPROM_Read(int address, uint8_t *buf, int size) { memcpy(buf, &flash[address], (size_t) size); return true; }
bool EEPROM_Write(int address, uint8_t *buf, int size) { memcpy(&flash[address], buf, (size_t) size); writes++; return true; }

static void name(const char *text, const char *want)
{
	char out[8];
	bool ok = dstar_rpt_call(text, true, out);
	CHECK((ok == (want != NULL)) && (strcmp(out, want ? want : "") == 0), "callsign in a channel's name", "\"%s\" gave \"%s\"", text, out);
}
static void typed(const char *text, const char *want)
{
	char out[8];
	bool ok = dstar_rpt_call(text, false, out);
	CHECK((ok == (want != NULL)) && (strcmp(out, want ? want : "") == 0), "typed callsign", "\"%s\" gave \"%s\"", text, out);
}
static void pick(const char *channel, bool shift, int want, const char *call)
{
	char out[8] = "";
	int got = digModesDstarRptPick(channel, shift, out);
	CHECK((got == want) && ((want != 1) || (strcmp(out, call) == 0)), "callsign sent", "mode %u \"%s\" shift %d gave %d \"%s\"",
		(unsigned) digModesDstarRpt()->mode, channel, shift, got, out);
}

int main(void)
{
	simBegin("dstar_rpt");
	name("DB0XYZ", "DB0XYZ"); name("ym1ktc b", "YM1KTC"); name("R70 TA1ABC", "TA1ABC"); name("DSTAR-DB0XYZ-B", "DB0XYZ");
	name("R70", NULL); name("RV60", NULL); name("Hotspot", NULL); name("", NULL); name("   ", NULL); name("ABCDEFG1HI", NULL);
	name("ABCDEFG1HI DB0XYZ", "DB0XYZ"); name("DB0XYZ ", "DB0XYZ");
	typed("DB0XYZ", "DB0XYZ"); typed("N1A", "N1A"); typed("W1", NULL); typed("", NULL); typed("DB0XYZAB", NULL); typed("DB0 XY", NULL);

	// A radio whose flash never had this record, with the record older firmware wrote
	memset(flash, 0xFF, sizeof(flash));
	digModesLoad(); digModesDefaults(); digModesSetDstarModule(2); digModesSave();
	memset(&flash[0x6120], 0xFF, 16);
	uint8_t old[0x20]; memcpy(old, &flash[0x6100], sizeof(old));
	digModesLoad();
	CHECK((digModesDstarRpt()->mode == DIGM_RPT_OWN) && (digModesGet()->ds.module == 2), "from older firmware", "mode %u", (unsigned) digModesDstarRpt()->mode);
	pick("DB0XYZ", true, 0, ""); pick("DB0XYZ", false, 0, "");
	writes = 0; digModesSave();
	CHECK(writes == 0, "nothing changed, nothing written", "%d", writes);

	digModesSetDstarRpt(DIGM_RPT_CALL, "DB0XYZ");
	digModesSave();
	CHECK((writes == 1) && (memcmp(old, &flash[0x6100], sizeof(old)) == 0), "the older record is left alone", "%d writes", writes);
	for (int i = 0x6130; i < 0x6A20; i++) if (flash[i] != 0xFF) { CHECK(false, "other records", "0x%X written", i); break; }
	digModesSetDstarRpt(DIGM_RPT_OWN, "");
	digModesLoad();                                           // power cycle
	pick("Relais", true, 1, "DB0XYZ"); pick("Relais", false, 0, "");
	digModesSetDstarRpt(DIGM_RPT_CALL, "D"); pick("DB0XYZ", true, -1, ""); pick("DB0XYZ", false, 0, "");
	digModesSetDstarRpt(DIGM_RPT_NAME, "DB0XYZ");
	pick("TA1ABC B", true, 1, "TA1ABC"); pick("TA1ABC B", false, 1, "TA1ABC"); pick("R70", true, -1, ""); pick("R70", false, 0, "");
	digModesSetDstarRpt(9, "X"); CHECK(digModesDstarRpt()->mode == DIGM_RPT_NAME, "no such mode", "%u", (unsigned) digModesDstarRpt()->mode);
	digModesSave(); flash[0x6126] ^= 1; digModesLoad();
	CHECK(digModesDstarRpt()->mode == DIGM_RPT_OWN, "a damaged record is not used", "%u", (unsigned) digModesDstarRpt()->mode);

	dstar_tx_t t;
	dstar_tx_init(&t, "CQCQCQ", "DB0XYZ B", "DB0XYZ G", "TA8BMO", "AMBE", "");
	CHECK((memcmp(&t.hdr[3], "DB0XYZ GDB0XYZ BCQCQCQ  TA8BMO  ", 32) == 0) && (t.hdr[0] == 0x40), "header fields", "%.32s", (char *) &t.hdr[3]);
	return simEnd();
}
