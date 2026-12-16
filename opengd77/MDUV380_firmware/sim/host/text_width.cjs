// Run with node text_width.cjs.
// Every text written in the code in seven languages (LANG7, CZ, APRS_TR, LOG_TR, TF) or two (UM_T) must fit where it is
// drawn: displayPrintCore() silently cuts what does not fit on the 160 pixel screen, and a message box holds 19 letters.
// A %d counts as two figures, so a text with numbers is checked for its usual length and not for its longest one.
const fs = require('node:fs');
const path = require('node:path');
const root = path.resolve(__dirname, '../../application/source');
const SCREEN = 160, MESSAGE = 19;
const FONT = {'1': 6, '1_BOLD': 6, '2': 8, '3': 8, '4': 16};
const FITS = new Set(['umTextFit', 'umCentreFit', 'umWarning', 'umMessage', 'umConfirm']); // these shorten or shrink it themselves

function args(s, i) { // the arguments of the call whose "(" is at i, and where it ends
  const out = [];
  let depth = 0, quote = '', cur = '';
  for (; i < s.length; i++) {
    const c = s[i];
    if (quote) {
      cur += c;
      if (c === '\\') cur += s[++i];
      else if (c === quote) quote = '';
    } else if (c === '"' || c === "'") { quote = c; cur += c; }
    else if (c === '(') { if (depth++) cur += c; }
    else if (c === ')') { if (--depth === 0) { out.push(cur.trim()); return {out, end: i}; } cur += c; }
    else if (c === ',' && depth === 1) { out.push(cur.trim()); cur = ''; }
    else cur += c;
  }
  return {out, end: i};
}
const length = t => t.replace(/"\s*"/g, '').slice(1, -1)
  .replace(/\\x[0-9a-fA-F]{2}|\\[0-7]{1,3}|\\./g, 'x').replace(/%%/g, '%').replace(/%[0-9.]*[a-z]/g, '00').length;

let texts = 0, failed = 0;
for (const dir of ['', 'functions', 'user_interface']) {
  for (const f of fs.readdirSync(path.join(root, dir)).filter(n => n.endsWith('.c'))) {
    const s = fs.readFileSync(path.join(root, dir, f), 'latin1').replace(/\r/g, '');
    for (const m of s.matchAll(/\b(\w+)\(\s*"/g)) {
      const open = m.index + m[1].length;
      const {out} = args(s, open);
      if (!((out.length === 7) || (m[1] === 'UM_T' && out.length === 2)) || !out.every(a => /^"[^]*"$/.test(a))) continue;
      // the drawing call around it: the nearest one whose brackets are still open here
      let call = (m[1] === 'czNotify') ? {name: 'uiNotificationShow', open} : null, depth = 0;
      for (let i = m.index - 1; !call && i > 0 && !/[;{}]/.test(s[i]); i--) {
        if (s[i] === ')') depth++;
        else if (s[i] === '(' && depth-- === 0) {
          depth = 0;
          const name = /(\w+)$/.exec(s.slice(Math.max(0, i - 40), i));
          if (name && /^(displayPrint\w*|um[A-Z]\w*|uiNotificationShow)$/.test(name[1]) && name[1] !== 'UM_T') { call = {name: name[1], open: i}; break; }
        }
      }
      if (!call || FITS.has(call.name)) continue;
      const a = args(s, call.open).out;
      const font = /FONT_SIZE_(\w+)/.exec(a.join(' '));
      let room;
      if (call.name === 'uiNotificationShow') room = MESSAGE;
      else if (!font || !FONT[font[1]]) continue;
      else {
        const left = /^(displayPrintAt|umText)$/.test(call.name) && /^\d+$/.test(a[0]) ? Number(a[0]) : 0;
        room = Math.floor((SCREEN - left) / FONT[font[1]]);
      }
      out.forEach((t, k) => {
        texts++;
        if (length(t) > room) {
          failed++;
          console.log(`  ${f}:${s.slice(0, m.index).split('\n').length} language ${k + 1}: ${t} is ${length(t)} letters, ${room} fit`);
        }
      });
    }
  }
}
if (texts < 500) { console.log(`  only ${texts} texts found: the test no longer sees the code`); failed++; }
console.log(`${failed ? '[FAIL]' : '[PASS]'} text_width: ${texts} texts drawn on the screen, ${failed} do not fit`);
process.exitCode = failed ? 1 : 0;
