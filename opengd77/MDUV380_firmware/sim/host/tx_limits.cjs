// Run with node tx_limits.cjs [gcc path] [application folder].
// Listening from 360 MHz (GitHub issue #19): the firmware's own band table, its transmit checks and the two functions
// that switch the PA on, compiled for the PC. No setting may let the PA come on between 360 and 380 MHz, and nothing
// changes from 380 MHz up. Also that every check before a transmission uses trxMayTransmit().
const fs = require('node:fs'), path = require('node:path');
const {execFileSync} = require('node:child_process');
const app = process.argv[3] || path.resolve(__dirname, '../../application');
const out = fs.mkdtempSync(path.join(require('node:os').tmpdir(), 'tx-limits-'));
const rd = f => fs.readFileSync(path.join(app, f), 'latin1').replace(/\r/g, '');
const trx = rd('source/functions/trx.c'), hw = rd('source/hardware/radioHardwareInterface.c'), trxH = rd('include/functions/trx.h');
function fn(src, name) {
  const s = src.search(new RegExp('^(?:bool|void|uint32_t) ' + name + '\\([^;{}]*\\)\\n\\{', 'm')), e = src.indexOf('\n}', s);
  if (s < 0 || e < 0) throw Error(name);
  return src.slice(s, e + 2);
}
const tables = [...trx.matchAll(/^(?:const )?frequency(?:Hardware)?Band_t \w+\[RADIO_BANDS_TOTAL_NUM\] = *\{[\s\S]*?^\};/gm)].map(m => m[0]);
const hwTable = tables.filter(t => t.includes('RADIO_HARDWARE')).pop();
const others = ['DEFAULT_USER_FREQUENCY_BANDS', 'USER_FREQUENCY_BANDS'].map(n => {
  const t = tables.filter(x => new RegExp('\\b' + n + '\\[').test(x)).pop(); if (!t) throw Error(n); return t;
});
fs.writeFileSync(path.join(out, 'under_test.h'),
  trxH.match(/^#define UHF_[RT]X_MIN_FREQ.*$/gm).join('\n') + '\n' + trxH.match(/typedef struct\s*\{[^}]*\} frequencyHardwareBand_t;/)[0] + '\n' +
  trxH.match(/typedef struct\s*\{[^}]*\} frequencyBand_t;/)[0] + '\n' + trxH.match(/enum RADIO_FREQUENCY_BAND_NAMES.*;/)[0] + '\n' +
  'bool trxCheckFrequencyInAmateurBand(uint32_t frequency);\n' + [hwTable, ...others].join('\n') + '\n' +
  ['trxGetBandFromFrequency', 'trxFrequencyIsRxOnly', 'trxMayTransmit', 'trxCheckFrequencyInAmateurBand'].map(n => fn(trx, n)).join('\n') + '\n' +
  fn(hw, 'radioSetTx') + '\n' + fn(hw, 'radioFastTx'));
fs.writeFileSync(path.join(out, 't.c'), `
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#define PLATFORM_MDUV380
#define FREQUENCY_OUT_OF_BAND UINT32_MAX
#define UNUSED_PARAMETER(x) (void)(x)
enum { BAND_LIMITS_NONE, BAND_LIMITS_ON_LEGACY_DEFAULT, BAND_LIMITS_FROM_CPS };
enum { RADIO_MODE_NONE, RADIO_MODE_ANALOG, RADIO_MODE_DIGITAL };
enum { P_NONE, PA1, PA2, PSEL, PRX };
#define PA_EN_1_GPIO_Port 0
#define PA_EN_2_GPIO_Port 0
#define PA_SEL_SW_GPIO_Port 0
#define R5_V_SW_GPIO_Port 0
#define R5_U_SW_GPIO_Port 0
#define PA_EN_1_Pin PA1
#define PA_EN_2_Pin PA2
#define PA_SEL_SW_Pin PSEL
#define R5_V_SW_Pin PRX
#define R5_U_SW_Pin PRX
#define GPIO_PIN_SET 1
#define GPIO_PIN_RESET 0
#define AT1846_VOICE_CHANNEL_MIC 0
static int pin[5], txReg;
static void HAL_GPIO_WritePin(int port, int p, int v) { (void)port; pin[p] = v; }
static void radioWriteReg2byte(int r, int h, int l) { (void)h; if (r == 0x30) txReg = ((l & 0x40) != 0); }
static void HRC6000SetFMTx(void) {} static void HRC6000SetDMR(void) {}
static void trxSelectVoiceChannel(int c) { (void)c; } static void trxSetMicGainFM(int g) { (void)g; }
static int mode; static int trxGetMode(void) { return mode; }
static struct { uint8_t txFreqLimited, micGainFM; } nonVolatileSettings;
static struct { uint32_t currentTxFrequency; bool currentBandWidthIs25kHz; } dev, *currentRadioDevice = &dev;
static bool trxIsTransmitting;
#include "under_test.h"
int main(void)
{
	int bad = 0; unsigned n = 0;
	// The owner's own limits as wide as they go: they may not open it either
	USER_FREQUENCY_BANDS[RADIO_BAND_VHF].minFreq = 12700000; USER_FREQUENCY_BANDS[RADIO_BAND_VHF].maxFreq = 17800000;
	USER_FREQUENCY_BANDS[RADIO_BAND_UHF].minFreq = 36000000; USER_FREQUENCY_BANDS[RADIO_BAND_UHF].maxFreq = 56400000;
	for (uint32_t f = 35900000; f <= 56500000; f += 250)
	{
		bool rx = (trxGetBandFromFrequency(f) == RADIO_BAND_UHF), rxWant = (f >= 36000000 && f <= 56400000);
		bool low = (f >= 36000000 && f < 38000000);
		bad += (rx != rxWant);
		for (int lim = BAND_LIMITS_NONE; lim <= BAND_LIMITS_FROM_CPS; lim++)
		{
			nonVolatileSettings.txFreqLimited = lim; dev.currentTxFrequency = f;
			bool may = trxMayTransmit(f);
			if (low && may) bad++;
			if (!low && rx && lim != BAND_LIMITS_ON_LEGACY_DEFAULT && !may) bad++;
			dev.currentTxFrequency = 43350000;            // a listening channel with the transmitter still tuned elsewhere
			if (low && trxMayTransmit(f)) bad++;
			dev.currentTxFrequency = f;                   // reversed repeater or talkaround onto it
			if (low && trxMayTransmit(43350000)) bad++;
			for (mode = RADIO_MODE_ANALOG; mode <= RADIO_MODE_DIGITAL; mode++)
			{
				for (int how = 0; how < 2; how++)
				{
					pin[PA1] = pin[PA2] = txReg = 0;
					if (how) radioFastTx(true); else radioSetTx(RADIO_BAND_UHF);
					bool on = pin[PA1] || pin[PA2] || txReg;
					if (rx && on != !low) bad++;
					n++;
					radioFastTx(false); if (pin[PA1] || pin[PA2]) bad++;
				}
			}
		}
	}
	printf("[%s] tx_limits: PA off from 360 to 380 MHz with every limit setting, unchanged above - %d wrong of %u\\n", bad ? "FAIL" : "PASS", bad, n);
	return bad != 0;
}
`);
const exe = path.join(out, 't.exe');
execFileSync(process.argv[2] || 'gcc', ['-std=gnu11', '-O1', '-Wall', '-I', out, path.join(out, 't.c'), '-o', exe], {stdio: 'inherit'});
let rc = 0;
try { execFileSync(exe, [], {stdio: 'inherit'}); } catch { rc = 1; }
// No check that lets "no limits" by on its own, and the PA pins set nowhere else
const files = fs.readdirSync(path.join(app, 'source'), {recursive: true}).filter(f => f.endsWith('.c'));
const skips = [], pins = [];
for (const f of files) rd(path.join('source', f)).split('\n').forEach((l, i) => {
  if (/BAND_LIMITS_NONE\)\s*(\|\||&&)/.test(l)) skips.push(f + ':' + (i + 1));
  if (/PA_EN_[12]_Pin, GPIO_PIN_SET/.test(l)) pins.push(f);
});
const ok = skips.length === 0 && pins.length === 4 && pins.every(f => f.endsWith('radioHardwareInterface.c'));
console.log(`[${ok ? 'PASS' : 'FAIL'}] tx_limits: no check skipped without limits (${skips.join(' ') || 'none'}), the PA switched on in ${new Set(pins).size} file`);
process.exit(rc || !ok ? 1 : 0);
