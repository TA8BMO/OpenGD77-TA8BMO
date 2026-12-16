// Run with node header_layout.cjs [gcc path].
// The firmware's own header drawing code (uiUtilityRenderHeader, uiAbDrawHeader), compiled for the PC and called with
// every combination of what can stand there: no text may cover another one or leave the screen.
const fs = require('node:fs');
const path = require('node:path');
const {execFileSync} = require('node:child_process');
const out = fs.mkdtempSync(path.join(require('node:os').tmpdir(), 'header-'));
const read = f => fs.readFileSync(path.resolve(__dirname, '../../application/source/user_interface', f), 'utf8').replace(/\r/g, '');
const util = read('uiUtilities.c'), ab = read('uiAbMode.c');
function extract(src, re) {
  const start = src.search(re), end = src.indexOf('\n}', start);
  if (start < 0 || end < 0) throw Error(String(re));
  return src.slice(start, end + 2);
}
fs.writeFileSync(path.join(out, 'header_under_test.h'), [
  extract(util, /^static void headerSetColour\(/m),
  '#define HEADER_TEXT_COLOURS  0xC8D2E6U, 0x203050U',
  extract(util, /^void uiUtilityRenderHeader\(/m),
  extract(ab, /^AB_HI_CODE void uiAbDrawHeader\(void\)\n\{/m),
].join('\n'));
const exe = path.join(out, 'header_layout.exe');
execFileSync(process.argv[2] || 'gcc', ['-std=gnu11', '-O1', '-Wno-format-truncation', '-I', out, path.join(__dirname, 'header_layout.c'), '-o', exe], {stdio: 'inherit'});
execFileSync(exe, [], {stdio: 'inherit'});
