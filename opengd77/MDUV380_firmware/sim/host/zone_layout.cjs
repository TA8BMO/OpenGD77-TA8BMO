// TA8BMO simulation: how the radio and the Web CPS tell the 16-channel zones from the 80-channel ones (codeplug.c
// codeplugInitChannelsPerZone(), taken out of the source and compiled here; cps/model.js).
//   node zone_layout.cjs <gcc> <folder of the Web CPS's cps/, may be left out>
'use strict';
const fs = require('fs'), path = require('path'), os = require('os'), vm = require('vm');
const { execFileSync } = require('child_process');
const gcc = process.argv[2], cps = process.argv[3];
let bad = 0;
const T = (name, ok) => { if (!ok) bad++; console.log((ok ? '[PASS] zones: ' : '[FAIL] zones: ') + name); };

// ---- codeplugs
const LIST = 0x8030, USED = 0x8010;
const blank = () => {
  const i = new Uint8Array(0x20000).fill(0xFF);
  for (let k = 0; k < 7; k++) i[k] = 'MD-760P'.charCodeAt(k);
  i.fill(0, 0x3780, 0x3790);
  for (let b = 0; b < 7; b++) { const h = 0xB1B0 + b * (128 * 56 + 16); i.fill(0, h, h + 16); }
  i.fill(0, USED, USED + 32);
  return i;
};
const put = (img, slot, name, list, perZone) => {
  const at = LIST + slot * (16 + 2 * perZone);
  img.fill(0xFF, at, at + 16);
  for (let k = 0; k < name.length; k++) img[at + k] = name.charCodeAt(k);
  for (let k = 0; k < perZone; k++) { const n = list[k] || 0; img[at + 16 + 2 * k] = n & 255; img[at + 17 + 2 * k] = n >> 8; }
  img[USED + (slot >> 3)] |= 1 << (slot & 7);
};
const make = (slots, perZone, then) => {
  const img = blank();
  for (const s of slots) put(img, s, 'Zone' + (s + 1), [s + 1, s + 2, s + 3], perZone);
  if (then) then(img);
  return img;
};
const cases = [
  ['80 channels, zones 1-3', make([0, 1, 2], 80), 80],
  ['16 channels, zones 1-5', make([0, 1, 2, 3, 4], 16), 16],
  ['16 channels, only zone 1', make([0], 16), 16],
  ['80 channels, zone 1 deleted and blanked (0xFF)', make([1, 2], 80), 80],
  ['80 channels, only zone 7, the rest blank', make([6], 80), 80],
  ['80 channels, zones 2-40', make(Array.from({ length: 39 }, (_, i) => i + 1), 80), 80],
  ['16 channels, zone 1 deleted', make([1, 2, 3, 4, 5, 6], 16), 16],
  ['no zone at all, blank', blank(), 80],
  ['every in-use bit set, no zone there', make([], 80, (i) => i.fill(0xFF, USED, USED + 32)), 80],
];

// ---- the radio's own code
const src = fs.readFileSync(path.join(__dirname, '../../application/source/functions/codeplug.c'), 'latin1').replace(/\r/g, '');
const a = src.indexOf('static bool codeplugZoneSlotLooksValid('), b = src.indexOf('static uint32_t codeplugGetOpenGD77CustomDataStartAddressForType', a);
const body = src.slice(a, b).replace(/__attribute__\(\(section[^\n]*\n/g, '');
const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'zones-'));
const define = (name) => {
  const m = src.match(new RegExp('(?:#define\\s+|\\b)' + name + '\\s*=?\\s*(0x[0-9A-Fa-f]+|\\d+)'));
  if (!m) throw Error(name);
  return '#define ' + name + ' ' + m[1] + '\n';
};
fs.writeFileSync(path.join(dir, 'z.c'), `#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#define CODEPLUG_CHANNELS_MAX 1024
#define CODEPLUG_ZONES_MAX 68
${define('CODEPLUG_ADDR_EX_ZONE_LIST')}${define('CODEPLUG_ADDR_EX_ZONE_INUSE_PACKED_DATA')}${define('CODEPLUG_EX_ZONE_INUSE_PACKED_DATA_SIZE')}
typedef struct { char name[16]; uint16_t channels[80]; int a, b, c; } struct_codeplugZone_t;
static uint8_t mem[0x20000]; static int codeplugChannelsPerZone = 16;
static bool EEPROM_Read(int at, uint8_t *to, int n) { memcpy(to, mem + at, n); return true; }
${body}
int main(int n, char **v) { FILE *f = fopen(v[1], "rb"); fread(mem, 1, sizeof mem, f); codeplugInitChannelsPerZone(); printf("%d", codeplugChannelsPerZone); return 0; }
`);
const exe = path.join(dir, 'z.exe');
execFileSync(gcc, ['-std=gnu11', '-O1', '-w', '-o', exe, path.join(dir, 'z.c')]);
for (const [name, img, want] of cases) {
  fs.writeFileSync(path.join(dir, 'i.bin'), img);
  const got = Number(execFileSync(exe, [path.join(dir, 'i.bin')]).toString());
  T('radio: ' + name + ' -> ' + got, got === want);
}

// ---- the Web CPS
if (cps && fs.existsSync(path.join(cps, 'model.js'))) {
  let js = 'const AREA = { FLASH: 1, EEPROM: 2 }; class LinkError extends Error {}\n';
  for (const f of ['codeplug.js', 'model.js']) js += fs.readFileSync(path.join(cps, f), 'utf8').replace("'use strict';", '') + '\n';
  const c = { console, TextDecoder, TextEncoder };
  vm.createContext(c);
  vm.runInContext(js + 'this.Codeplug = Codeplug;', c);
  const open = (img) => new c.Codeplug(img);
  for (const [name, img, want] of cases) {
    const cp = open(img);
    T('Web CPS: ' + name, cp.zonesConverted === (want === 16) && !cp.legacyZones);
    const again = open(cp.toImage());
    const same = [...cp.zones.values()].every((z) => again.zones.get(z.number)?.name === z.name && again.zones.get(z.number).channels.join() === z.channels.join());
    T('  saved and opened again: 80 channels, the same zones', !again.legacyZones && !again.zonesConverted && again.zones.size === cp.zones.size && same);
  }
  const cp = open(cases[0][1]);
  cp.deleteZone(1);
  const img = cp.toImage();
  T('Web CPS: zone 1 deleted, the layout byte is not 0xFF', img[0x806F] <= 4);
  T('  and zone 2 is as it was', open(img).zones.get(2).channels.join() === '2,3,4');
  const far = make([0, 70], 16);
  T('Web CPS: a 16-channel codeplug with a zone past 68 stays read-only', open(far).legacyZones === true);
}
fs.rmSync(dir, { recursive: true, force: true });
process.exit(bad ? 1 : 0);
