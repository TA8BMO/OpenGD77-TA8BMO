// Run with node channel_modes.cjs <Web CPS flasher/cps directory> [gcc path].
// Exercise the production mode handlers with RF, flash and menu dependencies stubbed.
const fs = require('node:fs');
const path = require('node:path');
const {execFileSync} = require('node:child_process');
const out = fs.mkdtempSync(path.join(require('node:os').tmpdir(), 'ab-modes-'));
const read = f => fs.readFileSync(path.resolve(__dirname, '../../application/source', f + '.c'), 'utf8');
const ab = read('user_interface/uiAbMode');
const dig = read('functions/p25RxTest');
const cp = read('functions/codeplug');
function extract(src, name) {
  const start = src.search(new RegExp('^(?:static )?(?:void|bool|uint8_t) '+name+'[(][^;{}]*\\)\\s*[{]', 'm'));
  const end = src.indexOf('\n}', start);
  if (start < 0 || end < 0) throw Error(name);
  return src.slice(start, end + 2);
}
const rows = JSON.parse(execFileSync(process.execPath, ['-e', fs.readFileSync(path.join(__dirname, 'channel_web_fixture.cjs'), 'utf8')], {cwd:process.argv[2], encoding:'utf8'}));
const channel = read('user_interface/uiChannelMode');
const red = channel.match(/if \(uiAbEnabled\(\)\) \/\/ Short Red[^]*?return;\s*}/);
if (!red) throw Error('Short Red handler missing');
const capture = ab.match(/if \(\(ab.cur == ab.sel\) && abDigitalOn\(\)[^]*?\n\s*}/);
if (!capture) throw Error('Manual capture missing');
const header = readHeader();
function readHeader(){
  return fs.readFileSync(path.resolve(__dirname,'../../application/include/functions/codeplug.h'),'utf8');
}
const record = header.match(/typedef struct\s*\{\s*char name\[16\];\s*uint32_t rxFreq;[^]*?} struct_codeplugChannel_t;/);
fs.writeFileSync(path.join(out,'channel_record.h'),record[0]);
const details=read('user_interface/menuChannelDetails');
const save = extract(details, 'saveChanges');
const detailsPlain = details.replace(/UM_CODE __attribute__\(\(noinline\)\) /g, '').replace(/\r/g, '');
const shortcut = channel.match(/uint8_t mode = codeplugChannelDigitalMode\(currentChannelData\);[^]*?digModeChannelSetMode\(currentChannelData, \(mode \+ 1u\) % 7u\);/);
if (!shortcut) throw Error('Memory channel shortcut missing');
const parts = [
  extract(cp,'codeplugChannelDigitalMode'),
  extract(cp,'codeplugChannelClearDigitalMode'),
  ...['digModeVfoMode','digModeVfoSetMode','digModeStopUnless','digModeChannelEncode','digModeChannelSetMode','digModeChannelPrepare','digModeChannelStart'].map(n=>extract(dig,n)),
  ...['abDigitalOn','abProgrammedMode','abLeaveManualDigital','abNeedsSelectedReceiver','abTransmitting','abMayRun'].map(n=>extract(ab,n)),
  'static void abCapture(void){Side *s=&ab.side[ab.sel];s->ch=channelScreenChannelData;if(abIsVfo(ab.sel))return;'+capture[0]+'}',
  'static void uiChannelModeLoadChannelData(bool found,bool announce){assert(found);int n=abIsVfo(ab.sel)?-1:ab.sel+1;uiDataGlobal.currentSelectedChannelNumber=n;if(codeplugChannelDigitalMode(currentChannelData)==0)digModeStopUnless(abIsVfo(ab.sel)?digModeVfoMode(currentChannelData):0);digModeChannelPrepare(currentChannelData,n);digModeChannelStart();}',
  details.match(/enum \{ DETAILS_MODE_FM[^\n]*/)[0].trim(),
  ...['detailsOnVfo','detailsVfoKeepMode','menuChannelDetailsRememberMode','menuChannelDetailsApplyMode','menuChannelDetailsRestoreVfoMode'].map(n=>extract(detailsPlain,n)),
  save,
  'static void switchMode(void){'+shortcut[0]+' uiChannelModeLoadChannelData(true,false);}',
  extract(ab,'abSelect'), extract(ab,'uiAbToggle'),
  'static void shortRed(void){uiEvent_t event={0};uiEvent_t *ev=&event;'+red[0]+' goneVfo++;}',
  'static const uint8_t rows[7][56]='+JSON.stringify(rows).replaceAll('[','{').replaceAll(']','}')+';'
];
fs.writeFileSync(path.join(out,'channel_modes_under_test.h'),parts.join('\n'));
const exe=path.join(out,'channel_modes.exe');
execFileSync(process.argv[3] || 'gcc',['-O1','-I',out,path.join(__dirname,'channel_modes.c'),'-o',exe],{stdio:'inherit'});
execFileSync(exe,[],{stdio:'inherit'});
