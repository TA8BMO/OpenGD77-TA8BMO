// TA8BMO simulation: the transmit frequency's correction of NXDN, M17 and D-STAR (digModes.c) and the settings bits it
// once shared with the looks of the menus and of the password (GitHub issue #20).
#include <string.h>
#include "sim_common.h"
#include "functions/digModes.h"
#include "functions/settings.h"

settingsStruct_t nonVolatileSettings;
bool spiFlashInitHasFailed = false;
static uint8_t flash[0x7000];
bool EEPROM_Read(int address, uint8_t *buf, int size) { memcpy(buf, &flash[address], (size_t) size); return true; }
bool EEPROM_Write(int address, uint8_t *buf, int size) { memcpy(&flash[address], buf, (size_t) size); return true; }

// As v2.0.3 and older stored it
static void oldStore(int u)
{
	uint32_t v = (uint32_t) u & 0x3Fu;
	nonVolatileSettings.aprsBeaconingSettingsPart2 = (uint16_t)((nonVolatileSettings.aprsBeaconingSettingsPart2 & 0x0FFFu) | ((v & 0x0Fu) << 12));
	nonVolatileSettings.bitfieldOptions = (nonVolatileSettings.bitfieldOptions & ~(3u << 30)) | ((v >> 4) << 30);
}
static void looks(uint32_t l) { nonVolatileSettings.bitfieldOptions = (nonVolatileSettings.bitfieldOptions & ~(3u << 30)) | (l << 30); }

int main(void)
{
	int bad = 0;

	simBegin("txfrq");
	memset(flash, 0xFF, sizeof(flash));
	nonVolatileSettings.aprsBeaconingSettingsPart2 = 0x0ABC;
	nonVolatileSettings.bitfieldOptions = 0x12345678u;
	digModesLoad();
	CHECK(digModesTxFrq() == 0, "a radio that never had one", "%d", digModesTxFrq());

	// Every value with every look: kept over a power cycle, and neither touches the other
	for (int u = -31; u <= 31; u++)
	{
		for (uint32_t l = 0; l < 4; l++)
		{
			looks(l);
			uint32_t o = nonVolatileSettings.bitfieldOptions; uint16_t a = nonVolatileSettings.aprsBeaconingSettingsPart2;
			digModesSetTxFrq(u); digModesSave(); digModesLoad();
			bad += (digModesTxFrq() != u) || (nonVolatileSettings.bitfieldOptions != o) || (nonVolatileSettings.aprsBeaconingSettingsPart2 != a);
			for (uint32_t k = 0; k < 4; k++) { looks(k); bad += (digModesTxFrq() != u); }
		}
	}
	CHECK(bad == 0, "63 values with every look", "%d wrong", bad);
	digModesSetTxFrq(99); CHECK(digModesTxFrq() == 31, "past the end", "%d", digModesTxFrq());
	digModesSetTxFrq(-99); CHECK(digModesTxFrq() == -31, "past the other end", "%d", digModesTxFrq());

	// The update: what an older firmware left, with a D-STAR record of its own and without one
	for (int rec = 0; rec < 2; rec++)
	{
		memset(flash, 0xFF, sizeof(flash));
		if (rec)
		{
			digModesLoad(); digModesSetDstarModule(3);
			digModes_t r = *digModesGet(); r.ds.txFrq = 0; digModesPut(&r); digModesSave(); // as v2.0.3 wrote it
			CHECK(flash[0x6100 + 16 + 9] == 0, "an older D-STAR record", "%02X", flash[0x6100 + 16 + 9]);
		}
		digModesLoad();
		for (int u = -8; u <= 15; u++)
		{
			oldStore(u); digModesLoad();
			bad += (digModesTxFrq() != u);
			for (uint32_t l = 0; l < 4; l++) { looks(l); bad += (digModesTxFrq() != u); } // taken over once: no look moves it any more
		}
		for (int u = -8; u <= 7; u++)                     // and the owner chose another look since
		{
			for (uint32_t l = 1; l < 4; l++) { oldStore(u); looks(l); digModesLoad(); bad += (digModesTxFrq() != u); }
		}
	}
	CHECK(bad == 0, "from v2.0.3", "%d wrong", bad);
	memset(flash, 0xFF, sizeof(flash)); oldStore(10); digModesLoad(); digModesSave(); oldStore(0); looks(3); digModesLoad();
	CHECK(digModesTxFrq() == 10, "taken over for good", "%d", digModesTxFrq());
	memset(flash, 0xFF, sizeof(flash));
	oldStore(0); digModesLoad(); looks(1); CHECK(digModesTxFrq() == 0, "the tuning scale does not move the frequency", "%d", digModesTxFrq());
	looks(2); CHECK(digModesTxFrq() == 0, "nor do the password's boxes", "%d", digModesTxFrq());

	// Settings reset: 0, whatever the old place holds
	oldStore(5); digModesDefaults(); digModesSave(); digModesLoad();
	CHECK(digModesTxFrq() == 0, "after a settings reset", "%d", digModesTxFrq());

	// A menu left without saving
	digModesSetTxFrq(3);
	digModes_t saved = *digModesGet();
	digModesSetTxFrq(-7); digModesPut(&saved);
	CHECK(digModesTxFrq() == 3, "a menu left without saving", "%d", digModesTxFrq());
	// On a channel with a mode of its own the correction is still the radio's
	digModes_t ch = saved; ch.ds.txFrq = 0;
	digModesUseChannel(&ch); CHECK(digModesTxFrq() == 3, "on a channel of its own mode", "%d", digModesTxFrq());
	digModesSetTxFrq(4); digModesUseChannel(NULL); CHECK(digModesTxFrq() == 4, "set there", "%d", digModesTxFrq());
	return simEnd();
}
