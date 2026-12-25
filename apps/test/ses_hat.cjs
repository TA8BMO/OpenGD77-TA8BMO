// Copyright (C) 2026 TA8BMO
// Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
// The phone's Tampon on the lines ses_hat.py sends in; and the two filters.
const kod = require('../kaynak/web/ses.js'); const { Tampon, Suzgec } = new Function(kod + ';return { Tampon, Suzgec }')();
const d = JSON.parse(require('fs').readFileSync(0, 'utf8')), out = {}, F = d.frames.map((f) => Uint8Array.from(f));
for (const [name, runs] of Object.entries(d.lines)) out[name] = runs.map((arr) => {
  const t = new Tampon(), played = [], late = []; let k = 0;
  for (let n = 0; n < d.sec * 50 + 100; n++) { const now = 1007 + n * 20; for (; k < arr.length && arr[k][0] + 1000 <= now; k++) for (let q = arr[k][1]; q >= arr[k][2]; q--) t.put(q, F[q], arr[k][0] + 1000, q === arr[k][1]);
    const x = t.get(now); played.push([now - 1000, x ? 1 : null]); if (t.next !== null && x) late.push([now - 1000, now - 1000 - (t.next - 1) * 20]); }
  return { played, late };
});
const amp = (from, to, f) => { const s = new Suzgec(from, to), x = Float64Array.from({ length: from }, (_, i) => Math.sin(2 * Math.PI * f * i / from)); s.push(x); let p = 0, n = 0; while (s.can()) { const v = s.one(); if (++n > 500) p += v * v; } return Math.sqrt(2 * p / (n - 500)); };
out.filter = { up1k: amp(8000, 48000, 1000), up3k: amp(8000, 48000, 3000), down1k: amp(48000, 8000, 1000), down3k: amp(48000, 8000, 3000), down6k: amp(48000, 8000, 6000), down441: amp(44100, 8000, 1000) };
process.stdout.write(JSON.stringify(out));
