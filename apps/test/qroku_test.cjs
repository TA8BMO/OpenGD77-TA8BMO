// Copyright (C) 2026 TA8BMO
// Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
// Codes as a phone's camera sees them on a screen: turned, leaning, small, blurred, noisy, with a shadow. Read by qroku.js.
const { qr } = require('../kaynak/web/qr.js'), { qrOku } = require('../android/assets/qroku.js');
let seed = 12345; const R = () => (seed = (seed * 16807) % 2147483647) / 2147483647, N = () => Math.sqrt(-2 * Math.log(R() + 1e-9)) * Math.cos(6.2832 * R());
const A = 'abcdefghijklmnopqrstuvwxyz', word = (n) => Array.from({ length: n }, () => A[Math.floor(R() * 26)]).join('');
function shot(m, W, H, { fill, turn, lean, blur, noise, shade, dark }) {
  const n = m.length, s = Math.min(W, H) * fill / (n + 8), c = Math.cos(turn), z = Math.sin(turn), lx = (R() - 0.5) * 2 * lean / (n * s), ly = (R() - 0.5) * 2 * lean / (n * s), ox = W / 2 + N() * 8, oy = H / 2 + N() * 8;
  const g = new Float32Array(W * H);
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) { let a = 0; for (const [i, j] of [[0.25, 0.25], [0.75, 0.25], [0.25, 0.75], [0.75, 0.75]]) { const X = x + i - ox, Y = y + j - oy, k = 1 + lx * X + ly * Y, u = (X * c + Y * z) / k / s + n / 2, v = (-X * z + Y * c) / k / s + n / 2, d = u >= 0 && v >= 0 && u < n && v < n && m[Math.floor(v)][Math.floor(u)], card = u > -4 && v > -4 && u < n + 4 && v < n + 4; a += d ? dark : card ? 235 : 45 + 25 * Math.sin(X / 40); } g[y * W + x] = a / 4; }
  const k = Math.ceil(blur * 2), w = []; let sum = 0; for (let i = -k; i <= k; i++) { const q = blur ? Math.exp(-i * i / (2 * blur * blur)) : 1; w.push(q); sum += q; }
  const pass = (src, dx, dy) => { const o = new Float32Array(W * H); for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) { let a = 0; for (let i = -k; i <= k; i++) a += w[i + k] * src[Math.min(H - 1, Math.max(0, y + i * dy)) * W + Math.min(W - 1, Math.max(0, x + i * dx))]; o[y * W + x] = a / sum; } return o; };
  const f = blur ? pass(pass(g, 1, 0), 0, 1) : g, out = new Uint8ClampedArray(W * H * 4);
  for (let i = 0; i < W * H; i++) { const p = f[i] * (1 - shade * (i % W) / W) + N() * noise; out[i * 4] = out[i * 4 + 1] = out[i * 4 + 2] = p; out[i * 4 + 3] = 255; }
  return out;
}
const KINDS = [['straight', { fill: 0.8, turn: 0.02, lean: 0.02, blur: 0.5, noise: 4, shade: 0, dark: 20 }, 1], ['turned any way', { fill: 0.62, turn: -1, lean: 0.1, blur: 0.8, noise: 6, shade: 0.2, dark: 25 }, 1], ['leaning, half in shadow', { fill: 0.7, turn: 0.3, lean: 0.35, blur: 0.8, noise: 8, shade: 0.5, dark: 30 }, 0.9], ['far away', { fill: 0.42, turn: 0.15, lean: 0.1, blur: 0.6, noise: 6, shade: 0.2, dark: 25 }, 1], ['shaky and noisy', { fill: 0.75, turn: 0.2, lean: 0.15, blur: 2.2, noise: 14, shade: 0.3, dark: 40 }, 1]];
let bad = 0, wrong = 0, t = 0, count = 0;
for (const [name, k, least] of KINDS) {
  let ok = 0, first = 0; const n = 14;
  for (let i = 0; i < n; i++) {
    const text = `https://${word(4 + Math.floor(R() * 8))}-${word(4 + Math.floor(R() * 8))}-${word(5)}-${word(3 + Math.floor(R() * 9))}.trycloudflare.com/#k=${word(22)}`, m = qr(text);
    for (let j = 0; j < 5; j++) { // the application looks about eight times a second, at a hand that is never still
      const p = shot(m, 480, 480, { ...k, turn: k.turn < 0 ? R() * 6.28 : (R() - 0.5) * 2 * k.turn }), t0 = process.hrtime.bigint(), got = qrOku(p, 480, 480);
      t += Number(process.hrtime.bigint() - t0) / 1e6; count++; if (got === text) { ok++; if (!j) first++; break; } if (got !== null) wrong++;
    }
  }
  const pass = ok / n >= least; if (!pass) bad++; console.log(`[${pass ? 'PASS' : 'FAIL'}] ${name}: ${ok} of ${n} read within five pictures, ${first} at the first`);
}
let ghosts = 0; for (let i = 0; i < 20; i++) { const p = new Uint8ClampedArray(480 * 480 * 4).map((_, j) => (R() > 0.5 ? 220 : 30)); if (qrOku(p, 480, 480) !== null) ghosts++; }
for (const len of [10, 30, 60, 100, 150, 210]) { const s = word(len); if (qrOku(shot(qr(s), 480, 480, { ...KINDS[0][1], blur: 0.3 }), 480, 480) !== s) { bad++; console.log('[FAIL] length', len); } }
console.log(`[${wrong || ghosts ? 'FAIL' : 'PASS'}] wrong texts ${wrong}, texts out of nothing ${ghosts}; ${(t / count).toFixed(0)} ms a picture`); process.exit(bad || wrong || ghosts ? 1 : 0);
