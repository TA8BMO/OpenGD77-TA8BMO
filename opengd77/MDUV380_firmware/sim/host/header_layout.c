// See header_layout.cjs. Text cells are taken without their last, always empty, column.
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#define PLATFORM_MDUV380
#define PLATFORM_VARIANT_UV380_PLUS_10W
#define HAS_GPS
#define HAS_COLOURS
#define AB_HI_CODE
#define DISPLAY_SIZE_X 160
#define DISPLAY_Y_POS_HEADER 2
#define DISPLAY_Y_POS_BAR 10
#define SCREEN_LINE_BUFFER_SIZE 22
#define CLAMP(x, low, high)  (((x) > (high)) ? (high) : (((x) < (low)) ? (low) : (x)))
#define SAFE_MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
enum { RADIO_MODE_NONE, RADIO_MODE_ANALOG, RADIO_MODE_DIGITAL };
typedef enum { FONT_SIZE_1, FONT_SIZE_1_BOLD, FONT_SIZE_2 } ucFont_t;
enum { TEXT_ALIGN_LEFT, TEXT_ALIGN_CENTER, TEXT_ALIGN_RIGHT };
enum { HOTSPOT_TYPE_OFF, HOTSPOT_TYPE_MMDVM };
enum { GPS_MODE_OFF, GPS_MODE_ON };
#define GPS_STATUS_HAS_FIX 1
enum { APRS_BEACONING_MODE_OFF, APRS_BEACONING_MODE_PTT };
enum { USB_MODE_CPS, USB_MODE_HOTSPOT };
enum { ANALOG_FILTER_NONE, ANALOG_FILTER_CSS };
enum { DMR_DESTINATION_FILTER_NONE, DMR_DESTINATION_FILTER_TG };
#define CODEPLUG_CSS_TONE_NONE 0xFFFF
#define CSS_TYPE_DCS 2
#define INFO_ON_SCREEN_TS 1
#define INFO_ON_SCREEN_PWR 2
#define INFO_ON_SCREEN_BOTH 3
#define CODEPLUG_CONTACT_FLAG_NO_TS_OVERRIDE 1
#define CHANNEL_FLAG_FORCE_DMO 1
#define DMR_CC_FILTER_PATTERN 1
#define DMR_TS_FILTER_PATTERN 2
#define BIT_BATTERY_VOLTAGE_IN_HEADER 1
#define THEME_ITEM_FG_HEADER_TEXT 0
#define THEME_ITEM_BG_HEADER_TEXT 0
#define VFO_SWEEP_NUM_SAMPLES 160
#define VFO_SWEEP_PIXELS_PER_STEP 4
enum { AB_LOCK = 1 };
#define AB_RED 0
#define AB_GREEN 0
#define AB_CYAN 0
#define AB_AMBER 0
#define AB_GREY 0
#define AB_ORANGE 0
enum { VOICE_RECORDER_STATUS_OK };
typedef struct { uint8_t chMode, libreDMR_Power, aprsConfigIndex; uint16_t rxTone, txTone; bool dmo; } struct_codeplugChannel_t;
static struct_codeplugChannel_t ch, *currentChannelData = &ch;
static struct { bool talkaround, dmrDisabled; struct { bool active, toneActive; int sweepStepSizeIndex; } Scan; } uiDataGlobal;
static struct { uint8_t hotspotType, gps, apo, dmrDestinationFilter, dmrCcTsFilter, extendedInfosOnScreen, txPowerLevel; uint32_t overrideTG; } nonVolatileSettings;
static struct { uint8_t Status; } gpsData;
static struct { bool isEnabled; } monitorModeData;
static struct { uint8_t reserve1; } currentContactData;
static struct { const char *ts, *gps; } language = { "TS", "GPS" }, *currentLanguage = &language;
static struct { bool running, vfo; int state; uint8_t sel, cur; } ab;
static const int VFO_SWEEP_SCAN_RANGE_SAMPLE_STEP_TABLE[] = { 78, 156, 312, 625, 1250, 2500, 5000 };
static const char *POWER_LEVELS[] = { "50", "250", "500", "750", "1", "2", "3", "5", "10", "+W-" };
static const char *POWER_LEVEL_UNITS[] = { "mW", "mW", "mW", "mW", "W", "W", "W", "W", "W", "" };
static bool trxTransmissionEnabled;
static int settingsUsbMode, dmrMonitorCapturedTS = -1;
// What the run below sets
static int power, kind, percent, lang, ccNum, code, newScr, volt;
static bool wide, filterOff, cw, rec, recNow, rx, saved, aprsOff, range, manTs;
static uint32_t ticks;

typedef struct { int x0, x1; char t[24]; } item_t;
static item_t items[40];
static int n, bad, kinds;
static long runs;
static char seen[200][96];
static const char *where = "";
static void problem(const char *what, const item_t *a, const item_t *b)
{
	char s[96];
	snprintf(s, sizeof(s), "%s: %s \"%s\" %s%s%s", where, what, a->t, b ? "/ \"" : "", b ? b->t : "", b ? "\"" : "");
	bad++;
	for (int i = 0; i < kinds; i++) if (!strcmp(seen[i], s)) return;
	if (kinds < 200) strcpy(seen[kinds++], s);
}
static void put(int x0, int x1, const char *t)
{
	item_t it = { x0, x1 };
	snprintf(it.t, sizeof(it.t), "%s", t);
	if (x0 < 0 || x1 > DISPLAY_SIZE_X - 1) problem("off the screen", &it, NULL);
	for (int i = 0; i < n; i++) if (x0 <= items[i].x1 && items[i].x0 <= x1) problem("overlap", &items[i], &it);
	items[n++] = it;
}
static int displayPrintCore(int16_t x, int16_t y, const char *s, ucFont_t f, int align, bool inv)
{
	int w = (int) strlen(s) * (f == FONT_SIZE_2 ? 8 : 6);
	if (align == TEXT_ALIGN_RIGHT) x = DISPLAY_SIZE_X - w;
	if (w) put(x, x + w - 2, s);
	return 0;
}
// A box is drawn before the text it belongs to: it may not reach over a text that is already there.
static void displayFillRect(int16_t x, int16_t y, int16_t w, int16_t h, bool inv)
{
	if (inv || y >= DISPLAY_Y_POS_BAR) return;
	item_t it = { x, x + w - 1, "box" };
	for (int i = 0; i < n; i++) if (it.x0 <= items[i].x1 && items[i].x0 <= it.x1) problem("overlap", &items[i], &it);
}
static void displayDrawRect(int x, int y, int w, int h, bool i) {}
static void uiUtilityDrawGpsIcon(int16_t cx, int16_t cy) { if (nonVolatileSettings.gps) put(cx - 4, cx + 4, "(gps)"); }
static void abFill(int x, int y, int w, int h, uint32_t c) { if (x == 139) put(139, 157, "(battery)"); }
static void abText(int16_t x, int16_t y, const char *s, ucFont_t f, uint32_t c) { displayPrintCore(x, y, s, f, TEXT_ALIGN_LEFT, false); }
static void abRound(int16_t x, int16_t y, int16_t w, int16_t h, uint32_t c) { if (w >= 6) put(x, x + w - 1, "(rec)"); }
static const char *abLetter(uint8_t s) { return s ? "B" : "A"; }
#define LANG7(tr, en, es, ru, de, fr, pt) ((const char *[]){ tr, en, es, ru, de, fr, pt }[lang])

static void displaySetForegroundAndBackgroundColours(uint16_t f, uint16_t b) {}
static void displayGetForegroundAndBackgroundColours(uint16_t *f, uint16_t *b) { *f = *b = 0; }
static uint16_t uiUtilityScreenColour(uint32_t d, uint32_t l) { return 0; }
static void displayThemeApply(int a, int b) {}
static void displayThemeResetToDefault(void) {}
static void uiUtilityDrawRSSIBarGraph(void) {}
static void uiUtilityDrawDMRMicLevelBarGraph(void) {}
static void uiUtilityDrawFMMicLevelBarGraph(void) {}
static uint32_t ticksGetMillis(void) { return ticks += 2000; }
static bool uiAbScreenActive(void) { return false; }
static bool uiUtilityNewScreen(void) { return newScr; }
static uint8_t trxGetPowerLevel(void) { return power; }
static int trxGetMode(void) { return ch.chMode; }
static bool trxGetBandwidthIs25kHz(void) { return wide; }
static int trxGetAnalogFilterLevel(void) { return filterOff ? ANALOG_FILTER_NONE : ANALOG_FILTER_CSS; }
static int trxGetDMRTimeSlot(void) { return 1; }
static int trxGetDMRColourCode(void) { return ccNum; }
static bool batteryIsLowWarning(void) { return false; }
static void getBatteryVoltage(int *v, int *m) { *v = 8; *m = 4; }
static int getBatteryPercentage(void) { return percent; }
static bool settingsIsOptionBitSet(int b) { return volt; }
static int aprsBeaconingGetMode(void) { return aprsOff ? APRS_BEACONING_MODE_OFF : APRS_BEACONING_MODE_PTT; }
static bool aprsBeaconingIsSuspended(void) { return false; }
static int codeplugGetCSSType(uint16_t t) { return t & 0x8000 ? CSS_TYPE_DCS : 1; }
static bool codeplugChannelGetFlag(struct_codeplugChannel_t *c, int f) { return c->dmo; }
static bool tsIsContactHasBeenOverriddenFromCurrentChannel(void) { return manTs; }
static int tsGetManualOverrideFromCurrentChannel(void) { return manTs; }
static const char *getPowerLevel(uint8_t l) { return POWER_LEVELS[l]; }
static const char *getPowerLevelUnit(uint8_t l) { return POWER_LEVEL_UNITS[l]; }
static bool p25ModeIsOn(void) { return kind != 0; }
static bool c4fmModeIsOn(void) { return kind == 2; }
static bool nxdnModeIsOn(void) { return kind == 3; }
static bool m17ModeIsOn(void) { return kind == 4; }
static bool dstarModeIsOn(void) { return kind == 5; }
static unsigned c4fmModeDgid(void) { return code ? 99 : 0; }
static unsigned nxdnModeRan(void) { return code ? 63 : 1; }
static unsigned m17ModeCan(void) { return code ? 15 : 0; }
static unsigned p25ModeNac(void) { return 0x293; }
static bool abStopped(int s) { return false; }
static bool abStillRx(void) { return rx; }
static uint8_t abProgrammedMode(uint8_t s) { return saved ? 2 + code : 0; }
static bool abDigitalOn(void) { return kind != 0; }
static struct_codeplugChannel_t *abChannel(uint8_t s) { return &ch; }
static bool abRangeScan(void) { return range; }
typedef struct { const char *name; } abDigital_t;
static bool abDigital(abDigital_t *d)
{
	static const char *const names[] = { "", "P25", "YSF", "NXDN", "M17", "DSTAR" };
	d->name = names[kind];
	return kind != 0;
}
static bool morseDecodeHasTextForCurrentChannel(void) { return cw; }
static bool voiceRecorderGetEnabled(void) { return rec; }
static int voiceRecorderGetStatus(void) { return VOICE_RECORDER_STATUS_OK; }
static bool voiceRecorderIsRecording(void) { return recNow; }

void uiAbDrawHeader(void);
#include "header_under_test.h"

static void draw(bool dw, bool sweep) { n = 0; runs++; uiUtilityRenderHeader(dw, sweep); }

int main(void)
{
	static const int PCT[] = { 0, 9, 10, 99, 100 };
	static const uint16_t TONE[] = { CODEPLUG_CSS_TONE_NONE, 885, 0x8023 };

	for (newScr = 0; newScr < 2; newScr++)
	for (nonVolatileSettings.gps = 0; nonVolatileSettings.gps < 2; nonVolatileSettings.gps++)
	for (volt = 0; volt < 2; volt++)
	for (int p = 0; p < 5; p++)
	for (power = 0; power < 10; power++)
	for (int o = 0; o < 8; o++)
	{
		percent = PCT[p];
		uiDataGlobal.talkaround = o & 1;
		uiDataGlobal.Scan.active = (o >> 1) & 1;
		trxTransmissionEnabled = (o >> 2) & 1;
		ch.chMode = RADIO_MODE_ANALOG;
		kind = 0;
		where = newScr ? "FM" : "FM, classic";
		for (int i = 0; i < 16; i++) for (int r = 0; r < 3; r++) for (int t = 0; t < 3; t++)
		{
			wide = i & 1; ch.aprsConfigIndex = (i >> 1) & 1; filterOff = (i >> 2) & 1; aprsOff = (i >> 3) & 1;
			ch.rxTone = TONE[r]; ch.txTone = TONE[t];
			draw(false, false);
		}
		where = "dual watch"; draw(true, false);
		where = "sweep"; for (uiDataGlobal.Scan.sweepStepSizeIndex = 0; uiDataGlobal.Scan.sweepStepSizeIndex < 7; uiDataGlobal.Scan.sweepStepSizeIndex++) draw(false, true);
		ch.chMode = RADIO_MODE_DIGITAL;
		where = newScr ? "DMR" : "DMR, classic";
		for (int i = 0; i < 64; i++) for (ccNum = 0; ccNum < 16; ccNum += 5)
		{
			ch.dmo = i & 1; nonVolatileSettings.dmrCcTsFilter = (i >> 1) & 3; nonVolatileSettings.dmrDestinationFilter = (i >> 3) & 1;
			manTs = (i >> 4) & 1; nonVolatileSettings.extendedInfosOnScreen = (i >> 5) ? 3 : 0;
			draw(false, false);
		}
		where = "dual watch DMR"; draw(true, false);
		where = newScr ? "All Mode" : "All Mode, classic";
		for (kind = 1; kind < 6; kind++) for (code = 0; code < 2; code++) draw(false, false);
		kind = 0;
	}
	uiDataGlobal.Scan.active = false;

	for (nonVolatileSettings.gps = 0; nonVolatileSettings.gps < 2; nonVolatileSettings.gps++)
	for (int p = 0; p < 5; p++)
	for (power = 0; power < 10; power++)
	for (lang = 0; lang < 7; lang++)
	for (int i = 0; i < 256; i++)
	{
		percent = PCT[p];
		nonVolatileSettings.txPowerLevel = power;
		trxTransmissionEnabled = i & 1; rx = (i >> 1) & 1; uiDataGlobal.Scan.active = (i >> 2) & 1; rec = (i >> 3) & 1;
		recNow = (i >> 4) & 1; ab.vfo = (i >> 5) & 1; ab.sel = ab.cur = (i >> 6) & 1; cw = (i >> 7) & 1; range = true;
		where = "A/B FM"; ch.chMode = RADIO_MODE_ANALOG; saved = false; kind = 0;
		n = 0; runs++; uiAbDrawHeader();
		where = "A/B digital"; ch.chMode = RADIO_MODE_DIGITAL;
		for (kind = 0; kind < 6; kind++) { n = 0; runs++; uiAbDrawHeader(); }
		where = "A/B mode not started"; kind = 0; saved = true;
		for (code = 0; code < 5; code++) { n = 0; runs++; uiAbDrawHeader(); }
	}
	for (int i = 0; i < kinds; i++) printf("  %s\n", seen[i]);
	printf("%s header layout: %ld headers drawn, %d with texts over each other (%d kinds)\n", bad ? "[FAIL]" : "PASS", runs, bad, kinds);
	return bad ? 1 : 0;
}
