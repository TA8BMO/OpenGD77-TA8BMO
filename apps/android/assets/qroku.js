// Copyright (C) 2026 TA8BMO
// Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
// Reads the codes that qr.js of the computer's application makes: bytes, error correction M, versions 1 to 10.
// qrOku(rgba, width, height) gives the text or null. The error correction decides: a wrong reading gives null, not a wrong text.
'use strict';
const qrOku = (() => {
  const ECC = [10, 16, 26, 18, 24, 16, 18, 22, 22, 26], BLOCKS = [1, 1, 1, 2, 2, 4, 4, 4, 5, 5];
  const EXP = new Uint8Array(512), LOG = new Uint8Array(256); for (let i = 0, x = 1; i < 255; i++) { EXP[i] = EXP[i + 255] = x; LOG[x] = i; x = (x << 1) ^ ((x >> 7) * 0x11D); }
  const mul = (a, b) => (a && b ? EXP[LOG[a] + LOG[b]] : 0), inv = (a) => EXP[255 - LOG[a]];
  const rawWords = (v) => { let n = (16 * v + 128) * v + 64; if (v >= 2) { const a = Math.floor(v / 7) + 2; n -= (25 * a - 10) * a - 55; if (v >= 7) n -= 36; } return Math.floor(n / 8); };
  const alignAt = (v) => { if (v < 2) return []; const c = Math.floor(v / 7) + 2, n = 17 + 4 * v, step = Math.ceil((v * 4 + 4) / (c * 2 - 2)) * 2, pos = [6]; for (let p = n - 7; pos.length < c; p -= step) pos.splice(1, 0, p); return pos; };

  // dark or light against the surroundings, so that a shadow over half of the code does no harm
  function binarize(d, w, h) {
    const g = new Uint8Array(w * h), sum = new Uint32Array((w + 1) * (h + 1)), out = new Uint8Array(w * h);
    for (let i = 0; i < w * h; i++) g[i] = (d[i * 4] * 77 + d[i * 4 + 1] * 151 + d[i * 4 + 2] * 28) >> 8;
    for (let y = 0; y < h; y++) for (let x = 0, r = 0; x < w; x++) { r += g[y * w + x]; sum[(y + 1) * (w + 1) + x + 1] = sum[y * (w + 1) + x + 1] + r; }
    const k = Math.max(12, Math.min(w, h) >> 3);
    for (let y = 0; y < h; y++) {
      const y0 = Math.max(0, y - k), y1 = Math.min(h, y + k + 1);
      for (let x = 0; x < w; x++) { const x0 = Math.max(0, x - k), x1 = Math.min(w, x + k + 1), s = sum[y1 * (w + 1) + x1] - sum[y0 * (w + 1) + x1] - sum[y1 * (w + 1) + x0] + sum[y0 * (w + 1) + x0]; out[y * w + x] = g[y * w + x] * (x1 - x0) * (y1 - y0) < s * 0.93 ? 1 : 0; }
    }
    return out;
  }

  // the three corner marks: dark-light-dark-light-dark as 1:1:3:1:1, across, down and across again
  function marks(b, w, h) {
    const found = [];
    const good = (r) => { const m = (r[0] + r[1] + r[2] + r[3] + r[4]) / 7, t = m * 0.7; return m >= 1 && Math.abs(r[0] - m) < t && Math.abs(r[1] - m) < t && Math.abs(r[2] - 3 * m) < 3 * t && Math.abs(r[3] - m) < t && Math.abs(r[4] - m) < t; };
    const through = (x, y, dx, dy, most) => {
      const at = (i) => { const X = x + dx * i, Y = y + dy * i; return X >= 0 && Y >= 0 && X < w && Y < h ? b[Y * w + X] : -1; };
      if (at(0) !== 1) return null; const r = [0, 0, 0, 0, 0]; let i = 0, j = 1;
      while (at(-i) === 1) { r[2]++; i++; } while (at(-i) === 0 && r[1] < most) { r[1]++; i++; } while (at(-i) === 1 && r[0] < most) { r[0]++; i++; }
      while (at(j) === 1) { r[2]++; j++; } while (at(j) === 0 && r[3] < most) { r[3]++; j++; } while (at(j) === 1 && r[4] < most) { r[4]++; j++; }
      return good(r) ? { c: (j - r[4] - r[3]) - r[2] / 2 - 0.5, m: (r[0] + r[1] + r[2] + r[3] + r[4]) / 7 } : null;
    };
    for (let y = 1; y < h; y += 2) {
      let r = [0, 0, 0, 0, 0], last = 0;
      for (let x = 0; x <= w; x++) {
        const v = x < w ? b[y * w + x] : 0; if (v === last && x < w) { r[4]++; continue; }
        if (last === 1 && good(r)) {
          const X = Math.round(x - r[4] - r[3] - r[2] / 2 - 0.5), most = r[2] * 2, a = through(X, y, 0, 1, most);
          if (a) {
            const Y = Math.round(y + a.c), c = through(X, Y, 1, 0, most);
            if (c) {
              const p = { x: X + c.c, y: y + a.c, m: (a.m + c.m) / 2, n: 1 }, o = found.find((q) => Math.hypot(q.x - p.x, q.y - p.y) < q.m * 2.5);
              if (o) { o.x = (o.x * o.n + p.x) / (o.n + 1); o.y = (o.y * o.n + p.y) / (o.n + 1); o.m = (o.m * o.n + p.m) / (o.n + 1); o.n++; } else found.push(p);
            }
          }
        }
        r = [r[1], r[2], r[3], r[4], 1]; last = v;
      }
    }
    return found.sort((p, q) => q.n - p.n).slice(0, 10);
  }

  // from the code's squares to the picture's points, by four pairs of points
  function map4(s, d) {
    const A = []; for (let i = 0; i < 4; i++) { const [x, y] = s[i], [u, v] = d[i]; A.push([x, y, 1, 0, 0, 0, -u * x, -u * y, u], [0, 0, 0, x, y, 1, -v * x, -v * y, v]); }
    for (let c = 0; c < 8; c++) {
      let p = c; for (let r = c + 1; r < 8; r++) if (Math.abs(A[r][c]) > Math.abs(A[p][c])) p = r; if (Math.abs(A[p][c]) < 1e-9) return null; [A[c], A[p]] = [A[p], A[c]];
      for (let r = 0; r < 8; r++) if (r !== c) { const f = A[r][c] / A[c][c]; if (f) for (let k = c; k < 9; k++) A[r][k] -= f * A[c][k]; }
    }
    const t = A.map((r, i) => r[8] / r[i]);
    return (x, y) => { const z = t[6] * x + t[7] * y + 1; return [(t[0] * x + t[1] * y + t[2]) / z, (t[3] * x + t[4] * y + t[5]) / z]; };
  }

  function correct(w, ne) { // Reed-Solomon; false: more wrong than can be put right
    const n = w.length, S = []; let any = false; for (let i = 0; i < ne; i++) { let s = 0; for (const c of w) s = mul(s, EXP[i]) ^ c; S.push(s); any = any || s !== 0; }
    if (!any) return true;
    let C = [1], B = [1], L = 0, m = 1, bb = 1;
    for (let k = 0; k < ne; k++) {
      let d = S[k]; for (let i = 1; i <= L; i++) d ^= mul(C[i] || 0, S[k - i]);
      if (!d) { m++; continue; }
      const T = C.slice(), f = mul(d, inv(bb)); for (let i = 0; i < B.length; i++) { while (C.length <= i + m) C.push(0); C[i + m] ^= mul(f, B[i]); }
      if (2 * L <= k) { L = k + 1 - L; B = T; bb = d; m = 1; } else m++;
    }
    if (L * 2 > ne) return false;
    const O = Array(ne).fill(0); for (let i = 0; i < ne; i++) for (let j = 0; j <= Math.min(i, L); j++) O[i] ^= mul(S[i - j], C[j] || 0);
    let hit = 0;
    for (let p = 0; p < n; p++) {
      const Xi = EXP[(255 - p) % 255]; let v = 0, x = 1; for (let i = 0; i <= L; i++) { v ^= mul(C[i] || 0, x); x = mul(x, Xi); } if (v) continue;
      let o = 0, dv = 0; x = 1; for (let i = 0; i < ne; i++) { o ^= mul(O[i], x); if (i % 2 === 0) dv ^= mul(C[i + 1] || 0, x); x = mul(x, Xi); } if (!dv) return false;
      w[n - 1 - p] ^= mul(EXP[p % 255], mul(o, inv(dv))); hit++;
    }
    if (hit !== L) return false;
    for (let i = 0; i < ne; i++) { let s = 0; for (const c of w) s = mul(s, EXP[i]) ^ c; if (s) return false; }
    return true;
  }

  const FORMAT = []; for (let k = 0; k < 8; k++) { let r = k; for (let i = 0; i < 10; i++) r = (r << 1) ^ ((r >> 9) * 0x537); FORMAT.push(((k << 10) | r) ^ 0x5412); } // M is 00
  const bitsOf = (x) => { let n = 0; while (x) { x &= x - 1; n++; } return n; };
  const MASK = [(x, y) => (x + y) % 2, (x, y) => y % 2, (x) => x % 3, (x, y) => (x + y) % 3, (x, y) => (Math.floor(x / 3) + Math.floor(y / 2)) % 2, (x, y) => ((x * y) % 2) + ((x * y) % 3), (x, y) => (((x * y) % 2) + ((x * y) % 3)) % 2, (x, y) => (((x + y) % 2) + ((x * y) % 3)) % 2];

  function read(m, v) {
    const n = m.length, at = (x, y) => m[y][x]; let a = 0, b = 0;
    for (let i = 0; i <= 5; i++) a |= at(8, i) << i; a |= (at(8, 7) << 6) | (at(8, 8) << 7) | (at(7, 8) << 8); for (let i = 9; i < 15; i++) a |= at(14 - i, 8) << i;
    for (let i = 0; i < 8; i++) b |= at(n - 1 - i, 8) << i; for (let i = 8; i < 15; i++) b |= at(8, n - 15 + i) << i;
    let mask = -1, least = 4; FORMAT.forEach((f, k) => { const e = Math.min(bitsOf(f ^ a), bitsOf(f ^ b)); if (e < least) { least = e; mask = k; } }); if (mask < 0) return null;
    const fix = Array.from({ length: n }, () => new Uint8Array(n)), box = (x0, y0, x1, y1) => { for (let y = Math.max(0, y0); y <= Math.min(n - 1, y1); y++) for (let x = Math.max(0, x0); x <= Math.min(n - 1, x1); x++) fix[y][x] = 1; };
    box(0, 0, 8, 8); box(n - 8, 0, n - 1, 8); box(0, n - 8, 8, n - 1); box(6, 0, 6, n - 1); box(0, 6, n - 1, 6); if (v >= 7) { box(n - 11, 0, n - 9, 5); box(0, n - 11, 5, n - 9); }
    const pos = alignAt(v), c = pos.length; pos.forEach((p, i) => pos.forEach((q, j) => { if (!((i === 0 && j === 0) || (i === 0 && j === c - 1) || (i === c - 1 && j === 0))) box(p - 2, q - 2, p + 2, q + 2); }));
    const total = rawWords(v), cw = new Uint8Array(total); let k = 0;
    for (let right = n - 1; right >= 1; right -= 2) { if (right === 6) right = 5; for (let i = 0; i < n; i++) for (let j = 0; j < 2; j++) { const x = right - j, y = ((right + 1) & 2) === 0 ? n - 1 - i : i; if (!fix[y][x] && k < total * 8) { cw[k >> 3] |= (at(x, y) ^ (MASK[mask](x, y) === 0 ? 1 : 0)) << (7 - (k & 7)); k++; } } }
    const nb = BLOCKS[v - 1], ne = ECC[v - 1], small = nb - (total % nb), len = Math.floor(total / nb), bl = Array.from({ length: nb }, () => []); k = 0;
    for (let i = 0; i <= len - ne; i++) for (let j = 0; j < nb; j++) if (i < len - ne || j >= small) bl[j].push(cw[k++]); for (let i = 0; i < ne; i++) for (let j = 0; j < nb; j++) bl[j].push(cw[k++]);
    const data = []; for (const w of bl) { if (!correct(w, ne)) return null; data.push(...w.slice(0, w.length - ne)); }
    let q = 0; const take = (nn) => { let x = 0; for (let i = 0; i < nn; i++, q++) x = (x << 1) | ((data[q >> 3] >> (7 - (q & 7))) & 1); return x; };
    if (take(4) !== 4) return null; const l = take(v < 10 ? 8 : 16); if (l * 8 + q > data.length * 8) return null;
    const s = new Uint8Array(l); for (let i = 0; i < l; i++) s[i] = take(8); try { return new TextDecoder('utf-8', { fatal: true }).decode(s); } catch (e) { return null; }
  }

  return (d, w, h) => {
    const b = binarize(d, w, h), f = marks(b, w, h), sets = [], px = (x, y) => { x = Math.round(x); y = Math.round(y); return x >= 0 && y >= 0 && x < w && y < h ? b[y * w + x] : 0; };
    for (let i = 0; i < f.length; i++) for (let j = i + 1; j < f.length; j++) for (let k = j + 1; k < f.length; k++) {
      let t = [f[i], f[j], f[k]]; const ms = t.map((p) => p.m); if (Math.max(...ms) > 2.2 * Math.min(...ms)) continue;
      const D = (p, q) => Math.hypot(p.x - q.x, p.y - q.y), ds = [D(t[1], t[2]), D(t[0], t[2]), D(t[0], t[1])], c = ds.indexOf(Math.max(...ds)), [p, q] = [0, 1, 2].filter((x) => x !== c).map((x) => t[x]), o = t[c], a = D(o, p), e = D(o, q);
      const off = Math.abs(a - e) / Math.max(a, e) + Math.abs(ds[c] - Math.hypot(a, e)) / ds[c]; if (off > 0.9) continue;
      const cross = (p.x - o.x) * (q.y - o.y) - (p.y - o.y) * (q.x - o.x); sets.push({ off, o, r: cross > 0 ? p : q, u: cross > 0 ? q : p, size: (a + e) / 2 / ((ms[0] + ms[1] + ms[2]) / 3) + 7 });
    }
    sets.sort((p, q) => p.off - q.off);
    for (const { o, r, u, size } of sets.slice(0, 4)) {
      const vs = []; for (let v = 1; v <= 10; v++) { const n = 17 + 4 * v; if (n > size * 0.8 && n < size * 1.6) vs.push([Math.abs(n - size * 1.08), v]); } vs.sort((p, q) => p[0] - q[0]);
      for (const [, v] of vs) {
        const n = 17 + 4 * v, e = n - 7, X = [(r.x - o.x) / e, (r.y - o.y) / e], Y = [(u.x - o.x) / e, (u.y - o.y) / e], flat = (x, y) => [o.x + X[0] * (x - 3) + Y[0] * (y - 3), o.y + X[1] * (x - 3) + Y[1] * (y - 3)];
        let last = [];
        if (v >= 2) { // the small mark near the fourth corner says how the picture leans
          for (let dy = -9; dy <= 9; dy += 0.5) for (let dx = -9; dx <= 9; dx += 0.5) { let s = 0; for (let y = -2; y <= 2; y++) for (let x = -2; x <= 2; x++) { const [a, c] = flat(n - 7 + dx + x, n - 7 + dy + y); s += px(a, c) === (Math.max(Math.abs(x), Math.abs(y)) !== 1 ? 1 : 0) ? 1 : 0; } if (s >= 20) last.push([s, dx, dy]); }
          const by = (k) => last.slice().sort((p, q) => q[0] - Math.hypot(q[1], q[2]) * k - p[0] + Math.hypot(p[1], p[2]) * k); // the near ones first, then the well-shaped ones farther out
          last = [...by(0.35).slice(0, 6), ...by(0.05).slice(0, 8)];
        }
        const tries = last.map(([, dx, dy]) => [[n - 7, n - 7], flat(n - 7 + dx, n - 7 + dy)]); tries.push([[n - 4, n - 4], flat(n - 4, n - 4)]);
        for (const [s, t] of tries) {
          const to = map4([[3, 3], [n - 4, 3], [3, n - 4], s], [[o.x, o.y], [r.x, r.y], [u.x, u.y], t]); if (!to) continue;
          const m = [], step = 0.22; let timing = 0;
          for (let y = 0; y < n; y++) { const row = new Uint8Array(n); for (let x = 0; x < n; x++) { let c = 0; for (const [i, j] of [[0, 0], [-step, 0], [step, 0], [0, -step], [0, step]]) { const [a, g] = to(x + i, y + j); c += px(a, g); } row[x] = c >= 3 ? 1 : 0; } m.push(row); }
          for (let i = 8; i < n - 8; i++) timing += (m[6][i] === 1 - (i & 1)) + (m[i][6] === 1 - (i & 1)); if (timing < (n - 16) * 2 * 0.75) continue;
          const text = read(m, v); if (text !== null) return text;
        }
      }
    }
    return null;
  };
})();
if (typeof module !== 'undefined') module.exports = { qrOku };
