// Run with node ab_turns.cjs [gcc path] [uiAbMode.c].
// The firmware's own A/B turn-taking (uiAbTick and what decides in it), compiled for the PC against a model of one DMR
// receiver: how much of an over is lost when it begins at any moment after the last one, or after a key (issue #15).
const fs = require('node:fs');
const path = require('node:path');
const {execFileSync} = require('node:child_process');
const out = fs.mkdtempSync(path.join(require('node:os').tmpdir(), 'ab-turns-'));
const ab = fs.readFileSync(process.argv[3] || path.resolve(__dirname, '../../application/source/user_interface/uiAbMode.c'), 'utf8').replace(/\r/g, '');
function extract(name, need = true) {
  const start = ab.search(new RegExp('^(?:static )?(?:void|bool) ' + name + '\\([^;{}]*\\)\\n\\{', 'm'));
  if (start < 0 && !need) return '';
  const end = ab.indexOf('\n}', start);
  if (start < 0 || end < 0) throw Error(name);
  return ab.slice(start, end + 2);
}
fs.writeFileSync(path.join(out, 'ab_defines.h'), ab.match(/^#define AB_(?:\w+_MS|DWELL\w*|QUIET_LOOKS|IDLE_SKIPS)\s.*$/gm).join('\n') + '\n' +
  ab.match(/^static const uint8_t AB_HANG_SECONDS.*$/m)[0] + '\n' +
  ab.match(/typedef enum\s*\{\s*AB_SEARCH[^}]*\} abState_t;/)[0]);
fs.writeFileSync(path.join(out, 'ab_under_test.h'),
  ['abStopped', 'abState', 'abCarrier'].map(n => extract(n)).concat(extract('abWaitOver', false), extract('uiAbTick')).join('\n'));
const exe = path.join(out, 'ab_turns.exe');
execFileSync(process.argv[2] || 'gcc', ['-std=gnu11', '-O1', '-Wall', '-I', out, path.join(__dirname, 'ab_turns.c'), '-o', exe], {stdio: 'inherit'});
execFileSync(exe, [], {stdio: 'inherit'});
