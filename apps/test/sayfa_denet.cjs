// Copyright (C) 2026 TA8BMO
// Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
// The two pages: scripts that can be read, words in both languages, no element asked for that is not there.
const fs = require('fs'); let bad = 0;
for (const f of ['telefon.html', 'pencere.html']) {
  const h = fs.readFileSync(__dirname + '/../kaynak/web/' + f, 'utf8'), s = h.match(/<script>([\s\S]*)<\/script>/)[1]; new Function(s);
  const M = new Function(s.match(/const M = \{[\s\S]*?\n\};/)[0] + ';return M')(), k = (o) => Object.keys(o), one = k(M.tr).filter((x) => !(x in M.en)).concat(k(M.en).filter((x) => !(x in M.tr)));
  const unknown = [...h.matchAll(/data-[ta]="(\w+)"/g)].map((m) => m[1]).filter((x) => !(x in M.tr)), ids = new Set([...h.matchAll(/id="(\w+)"/g)].map((m) => m[1])), none = [...s.matchAll(/\$\('(\w+)'\)/g)].map((m) => m[1]).filter((i) => !ids.has(i));
  const ok = !one.length && !unknown.length && !none.length; if (!ok) bad++; console.log(ok ? '[PASS]' : '[FAIL]', f, one.join(), unknown.join(), none.join());
}
process.exit(bad);
