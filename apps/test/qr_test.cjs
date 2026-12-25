// Copyright (C) 2026 TA8BMO
// Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
// Every version from 1 to 10 is drawn here and read by a decoder that is not ours (quirc, in ffmpeg).
const { qr } = require('../kaynak/web/qr.js'), fs = require('fs'), { execFileSync } = require('child_process'), os = require('os'), path = require('path');
const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'qr-')); let bad = 0; const seen = new Set();
const L = 'https://ta8bmo.github.io/OpenGD77-TA8BMO/baglan.html#k=Zm9vYmFyMTIzNDU2Nzg5MA_-';
for (const len of [5, 14, 20, 26, 40, 60, 83, 84, 100, 120, 150, 178, 210]) {
  const s = (L + L + L).slice(0, len), m = qr(s), k = 6, n = (m.length + 8) * k, b = Buffer.alloc(n * n, 255); seen.add((m.length - 17) / 4);
  m.forEach((r, y) => r.forEach((d, x) => { if (d) for (let i = 0; i < k; i++) b.fill(0, ((y + 4) * k + i) * n + (x + 4) * k, ((y + 4) * k + i) * n + (x + 5) * k); }));
  const f = path.join(dir, len + '.pgm'); fs.writeFileSync(f, Buffer.concat([Buffer.from(`P5\n${n} ${n}\n255\n`), b]));
  const o = execFileSync('ffmpeg', ['-hide_banner', '-loglevel', 'info', '-i', path.basename(f), '-vf', 'format=gray,quirc,metadata=print:file=-', '-f', 'null', '-'], { cwd: dir, encoding: 'utf8', stdio: ['ignore', 'pipe', 'ignore'] });
  const got = (/lavfi\.quirc\.0\.payload=(.*)/.exec(o) || [])[1]; if (got === undefined || got.trim() !== s) { bad++; console.log('BAD', len, got); }
}
console.log(bad ? 'FAIL' : 'PASS', 'qr: versions', [...seen].join(' ')); process.exit(bad ? 1 : 0);
