// Copyright (C) 2026 TA8BMO
// Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
// A QR code (ISO/IEC 18004), bytes, error correction M, versions 1 to 10: enough for an address of 200 letters. qr(text) gives an
// array of rows of true (dark) and false.
'use strict';
function qr(text) {
  const ECC = [10, 16, 26, 18, 24, 16, 18, 22, 22, 26], BLOCKS = [1, 1, 1, 2, 2, 4, 4, 4, 5, 5], data = new TextEncoder().encode(text);
  const raw = (v) => { let n = (16 * v + 128) * v + 64; if (v >= 2) { const a = Math.floor(v / 7) + 2; n -= (25 * a - 10) * a - 55; if (v >= 7) n -= 36; } return Math.floor(n / 8); };
  let v = 1; for (; v <= 10; v++) if (4 + (v < 10 ? 8 : 16) + 8 * data.length <= 8 * (raw(v) - ECC[v - 1] * BLOCKS[v - 1])) break;
  if (v > 10) throw new RangeError('too long for the code');
  const nb = BLOCKS[v - 1], ne = ECC[v - 1], total = raw(v), room = total - ne * nb, bits = [];
  const put = (x, n) => { for (let i = n - 1; i >= 0; i--) bits.push((x >> i) & 1); };
  put(4, 4); put(data.length, v < 10 ? 8 : 16); for (const b of data) put(b, 8);
  put(0, Math.min(4, room * 8 - bits.length)); while (bits.length % 8) bits.push(0);
  for (let p = 0xEC; bits.length < room * 8; p ^= 0xEC ^ 0x11) put(p, 8);
  const cw = []; for (let i = 0; i < bits.length; i += 8) cw.push(bits.slice(i, i + 8).reduce((a, b) => a * 2 + b, 0));
  // Reed-Solomon over GF(256), 0x11D
  const mul = (a, b) => { let r = 0; for (let i = 7; i >= 0; i--) { r = (r << 1) ^ ((r >> 7) * 0x11D); if ((b >> i) & 1) r ^= a; } return r; };
  const gen = Array(ne).fill(0); gen[ne - 1] = 1; for (let i = 0, root = 1; i < ne; i++, root = mul(root, 2)) for (let j = 0; j < ne; j++) { gen[j] = mul(gen[j], root); if (j + 1 < ne) gen[j] ^= gen[j + 1]; }
  const blocks = [], small = nb - (total % nb), len = Math.floor(total / nb);
  for (let i = 0, k = 0; i < nb; i++) {
    const d = cw.slice(k, k + len - ne + (i < small ? 0 : 1)); k += d.length; const e = Array(ne).fill(0);
    for (const b of d) { const f = b ^ e.shift(); e.push(0); gen.forEach((g, j) => { e[j] ^= mul(g, f); }); }
    blocks.push([d, e]);
  }
  const out = []; for (let i = 0; i <= len - ne; i++) for (const [d] of blocks) if (i < d.length) out.push(d[i]); for (let i = 0; i < ne; i++) for (const [, e] of blocks) out.push(e[i]);
  // the drawing
  const n = 17 + 4 * v, m = Array.from({ length: n }, () => Array(n).fill(false)), fix = Array.from({ length: n }, () => Array(n).fill(false));
  const set = (x, y, d) => { m[y][x] = !!d; fix[y][x] = true; };
  for (let i = 0; i < n; i++) { set(6, i, i % 2 === 0); set(i, 6, i % 2 === 0); }
  for (const [cx, cy] of [[3, 3], [n - 4, 3], [3, n - 4]]) for (let dy = -4; dy <= 4; dy++) for (let dx = -4; dx <= 4; dx++) { const x = cx + dx, y = cy + dy, r = Math.max(Math.abs(dx), Math.abs(dy)); if (x >= 0 && x < n && y >= 0 && y < n) set(x, y, r !== 2 && r !== 4); }
  if (v > 1) {
    const c = Math.floor(v / 7) + 2, step = Math.ceil((v * 4 + 4) / (c * 2 - 2)) * 2, pos = [6]; for (let p = n - 7; pos.length < c; p -= step) pos.splice(1, 0, p);
    pos.forEach((a, i) => pos.forEach((b, j) => { if ((i === 0 && j === 0) || (i === 0 && j === c - 1) || (i === c - 1 && j === 0)) return; for (let dy = -2; dy <= 2; dy++) for (let dx = -2; dx <= 2; dx++) set(a + dx, b + dy, Math.max(Math.abs(dx), Math.abs(dy)) !== 1); }));
  }
  const format = (mask) => {
    let r = mask; for (let i = 0; i < 10; i++) r = (r << 1) ^ ((r >> 9) * 0x537); const b = ((mask << 10) | r) ^ 0x5412, bit = (i) => (b >> i) & 1; // M is 00
    for (let i = 0; i <= 5; i++) set(8, i, bit(i)); set(8, 7, bit(6)); set(8, 8, bit(7)); set(7, 8, bit(8)); for (let i = 9; i < 15; i++) set(14 - i, 8, bit(i));
    for (let i = 0; i < 8; i++) set(n - 1 - i, 8, bit(i)); for (let i = 8; i < 15; i++) set(8, n - 15 + i, bit(i)); set(8, n - 8, true);
  };
  format(0);
  if (v >= 7) { let r = v; for (let i = 0; i < 12; i++) r = (r << 1) ^ ((r >> 11) * 0x1F25); const b = (v << 12) | r; for (let i = 0; i < 18; i++) { const a = n - 11 + (i % 3), c = Math.floor(i / 3); set(a, c, (b >> i) & 1); set(c, a, (b >> i) & 1); } }
  for (let right = n - 1, i = 0; right >= 1; right -= 2) { if (right === 6) right = 5; for (let k = 0; k < n; k++) for (let j = 0; j < 2; j++) { const x = right - j, y = ((right + 1) & 2) === 0 ? n - 1 - k : k; if (!fix[y][x] && i < out.length * 8) { m[y][x] = ((out[i >> 3] >> (7 - (i & 7))) & 1) === 1; i++; } } }
  const MASK = [(x, y) => (x + y) % 2, (x, y) => y % 2, (x) => x % 3, (x, y) => (x + y) % 3, (x, y) => (Math.floor(x / 3) + Math.floor(y / 2)) % 2, (x, y) => ((x * y) % 2) + ((x * y) % 3), (x, y) => (((x * y) % 2) + ((x * y) % 3)) % 2, (x, y) => (((x + y) % 2) + ((x * y) % 3)) % 2];
  const flip = (k) => { for (let y = 0; y < n; y++) for (let x = 0; x < n; x++) if (!fix[y][x] && MASK[k](x, y) === 0) m[y][x] = !m[y][x]; };
  const bad = () => {
    let p = 0, dark = 0; const lines = [...m, ...m.map((_, i) => m.map((r) => r[i]))];
    for (const l of lines) { let run = 1; for (let i = 1; i <= n; i++) { if (i < n && l[i] === l[i - 1]) run++; else { if (run >= 5) p += run - 2; run = 1; } } const s = l.map(Number).join(''); for (const f of ['10111010000', '00001011101']) for (let i = s.indexOf(f); i >= 0; i = s.indexOf(f, i + 1)) p += 40; }
    for (let y = 0; y < n; y++) for (let x = 0; x < n; x++) { if (m[y][x]) dark++; if (x && y && m[y][x] === m[y - 1][x] && m[y][x] === m[y][x - 1] && m[y][x] === m[y - 1][x - 1]) p += 3; }
    return p + 10 * Math.floor(Math.abs(dark * 20 - n * n * 10) / (n * n));
  };
  let best = 0, least = Infinity; for (let k = 0; k < 8; k++) { format(k); flip(k); const p = bad(); if (p < least) { least = p; best = k; } flip(k); }
  format(best); flip(best);
  return m;
}
function qrSvg(text) { const m = qr(text), n = m.length; return `<svg viewBox="-4 -4 ${n + 8} ${n + 8}" role="img" shape-rendering="crispEdges"><path d="${m.map((r, y) => r.map((d, x) => (d ? `M${x} ${y}h1v1h-1z` : '')).join('')).join('')}"/></svg>`; }
if (typeof module !== 'undefined') module.exports = { qr, qrSvg };
