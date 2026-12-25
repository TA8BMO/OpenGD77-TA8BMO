// Copyright (C) 2026 TA8BMO
// Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
// The phone's copy of ses.py (read there what it does), and the two workers of the sound thread: "cal" plays, "cap" takes the microphone.
// A string, because it goes to the sound thread as a file of its own; telefon.html and test/ses_hat.cjs use the same one.
const SES_KODU = String.raw`
const FRAME = 160, MS = 20, DEC = new Float32Array(256);
for (let i = 0; i < 256; i++) { const u = ~i & 255, v = (((u & 15) << 3) + 0x84) << ((u & 0x70) >> 4); DEC[i] = (u & 0x80) ? 0x84 - v : v - 0x84; }
function kodla(s) { s = Math.trunc(s); let g = 0; if (s < 0) { s = -s; g = 0x80; } s = Math.min(s, 32635) + 0x84; const e = 24 - Math.clz32(s); return ~(g | (e << 4) | ((s >> (e + 3)) & 15)) & 255; }
class Gecikme {
  constructor(least, most) { this.least = least; this.most = most; this.reset(); }
  reset(start = 60) { this.bins = new Float64Array(60); this.bins[Math.min(59, Math.floor(start / MS))] = 0.5; this.sum = 0.5; this.base = this.before = this.now5 = null; this.turn = 0; this.target = Math.max(this.least, start + MS); }
  anew(late, now) { if (this.base !== null && late - this.base > 300) { this.base = this.before = this.now5 = late; this.turn = now; } }
  note(late, now) {
    if (this.base !== null && !(late - this.base > -2000 && late - this.base < 8000)) this.reset(this.target - MS);
    if (this.base === null) { this.base = this.before = this.now5 = late; this.turn = now; }
    if (now - this.turn > 5000) { this.before = this.now5; this.now5 = late; this.turn = now; }
    this.now5 = Math.min(this.now5, late); this.base = Math.min(this.before, this.now5);
    if (late - this.base > this.most + 100) return;
    const n = Math.min(59, Math.floor((late - this.base) / MS)), b = this.bins, add = this.sum > 0.999 ? 0.005 : 0.03; let sum = 0;
    for (let i = 0; i < 60; i++) sum += (b[i] = b[i] * 0.995 + (i === n ? add : 0)); this.sum = sum;
    let got = 0, i = 0; for (; i < 59; i++) if ((got += b[i]) >= 0.975 * sum) break;
    this.target = Math.min(this.most, Math.max(this.least, (i + 1) * MS + 10));
  }
}
class Tampon {
  constructor(least = 40, most = 900) { this.late = new Gecikme(least, most); this.lost = this.shortened = this.dropped = 0; this.clear(); }
  clear() { this.wait = new Map(); this.next = null; this.playing = false; this.out = []; this.hist = new Array(320).fill(0); this.gone = 0; this.rest = 0; }
  min() { let m = null; for (const k of this.wait.keys()) if (m === null || k < m) m = k; return m; }
  put(idx, frame, now, first = true) {
    if (first) { if (this.next === null && !this.wait.size) this.late.anew(now - idx * MS, now); this.late.note(now - idx * MS, now); }
    if ((this.next !== null && idx < this.next && idx > this.next - 500) || this.wait.has(idx)) return;
    if (this.next !== null && idx <= this.next - 500) { this.next = null; this.playing = false; this.wait.clear(); }
    this.wait.set(idx, frame); if (this.wait.size > 400) this.wait.delete(this.min());
  }
  lag(now) { if (this.late.base === null) return this.late.target; return now - this.next * MS - this.late.base + this.out.length / 8; }
  pcm(n) { const f = this.wait.get(n); this.wait.delete(n); this.next = n + 1; this.gone = 0; const x = new Array(FRAME); for (let i = 0; i < FRAME; i++) x[i] = DEC[f[i]]; return x; }
  period(x, at = 0) {
    let ea = 1, best = -1, lag = 80; for (let i = 0; i < 80; i++) ea += x[at + i] * x[at + i];
    for (let l = 40; l <= 160 && at + l + 80 <= x.length; l += 4) { let c = 0, e = 1; for (let i = 0; i < 80; i++) { const v = x[at + l + i]; c += x[at + i] * v; e += v * v; } c /= Math.sqrt(ea * e); if (c > best) { best = c; lag = l; } }
    return [lag, best, ea / 80];
  }
  hide() {
    const h = this.hist, [lag, like] = this.period(h.slice().reverse()), g = Math.min(3, this.gone++); let k = [1, 0.6, 0.25, 0][g], k2 = [0.6, 0.25, 0, 0][g]; if (like < 0.3) { k *= 0.6; k2 *= 0.6; }
    const x = new Array(FRAME), from = h.length - lag; for (let i = 0; i < FRAME; i++) x[i] = h[from + i % lag] * (k + (k2 - k) * i / FRAME); return x;
  }
  join(x, y, n = 40) { const z = y.slice(); for (let i = 0; i < n; i++) z[i] = x[i] + (y[i] - x[i]) * i / n; return z; }
  get(now) {
    while (this.out.length < FRAME) if (!this.more(now)) { if (!this.out.length) return null; while (this.out.length < FRAME) this.out.push(0); }
    const x = this.out.splice(0, FRAME); this.hist = this.hist.concat(x).slice(-320); return x;
  }
  more(now) {
    const w = this.wait;
    if (!this.playing) { const f = this.min(); if (f === null || this.late.base === null || now < f * MS + this.late.base + this.late.target) return false; this.playing = true; this.next = f; this.rest = 0; this.out.push(...this.join(new Array(40).fill(0), this.pcm(f))); return true; }
    this.rest = Math.max(0, this.rest - 1); const target = this.late.target, excess = this.lag(now) - target;
    if (w.has(this.next)) {
      if (excess > 1500) {
        const to = Math.floor((now - this.late.base - target) / MS); let n = null; for (const k of w.keys()) if (k >= to && (n === null || k < n)) n = k;
        if (n !== null) { const old = this.hide(); for (const k of [...w.keys()]) if (k < n) { w.delete(k); this.dropped++; } this.out.push(...this.join(old, this.pcm(n))); return true; }
      }
      const cover = this.gone ? this.hide() : null; let x = this.pcm(this.next); if (cover) x = this.join(cover, x);
      if (excess > 25 && this.rest === 0 && w.has(this.next)) {
        x = x.concat(this.pcm(this.next)); const [lag, like, power] = this.period(x, 20);
        if (like > 0.55 || power < 2500 || excess > 150) { x = x.slice(0, 20).concat(this.join(x.slice(20, 60), x.slice(20 + lag))); this.shortened += lag; }
        this.rest = excess > 120 ? 1 : 3;
      }
      this.out.push(...x); return true;
    }
    const later = this.min();
    if (later !== null) { if (later - this.next > 25) { this.playing = false; return false; } this.lost++; this.out.push(...this.hide()); this.next++; return true; }
    if (this.gone < 3) { this.out.push(...this.hide()); return true; }
    this.playing = false; this.gone = 0; return false;
  }
}
// from one rate to the other: a windowed sinc, cut a little under 4 kHz
class Suzgec {
  constructor(from, to) { this.step = from / to; this.cut = Math.min(1, to / from) * 0.92; this.half = Math.ceil(8 / this.cut); this.x = new Float64Array(this.half * 2).fill(0); this.at = this.half; this.tab = [];
    for (let p = 0; p <= 64; p++) { const c = new Float64Array(this.half * 2); let sum = 0; for (let i = 0; i < c.length; i++) { const d = i - this.half + 1 - p / 64, w = Math.abs(d) >= this.half ? 0 : 0.5 + 0.5 * Math.cos(Math.PI * d / this.half); sum += (c[i] = w * (d === 0 ? this.cut : Math.sin(Math.PI * d * this.cut) / (Math.PI * d))); } this.tab.push(c.map((v) => v / sum)); } }
  // y: what is to be filled, more(): the next piece of input, or null
  push(part) { const n = new Float64Array(this.x.length + part.length); n.set(this.x); n.set(part, this.x.length); this.x = n; }
  can() { return Math.floor(this.at) + this.half < this.x.length; }
  one() { const i = Math.floor(this.at), c = this.tab[Math.round((this.at - i) * 64)], from = i - this.half + 1; let v = 0; for (let k = 0; k < c.length; k++) v += c[k] * this.x[from + k]; this.at += this.step; return v; }
  trim() { const cut = Math.floor(this.at) - this.half; if (cut > 256) { this.x = this.x.slice(cut); this.at -= cut; } }
}
if (typeof registerProcessor === 'function') {
  registerProcessor('cal', class extends AudioWorkletProcessor {
    constructor() { super(); this.t = new Tampon(); this.s = new Suzgec(8000, sampleRate); this.sus = false; this.say = 0; this.yok = 0;
      this.port.onmessage = ({ data: m }) => { if (m.f) { const now = currentTime * 1000; m.f.forEach((f, k) => this.t.put(m.n - k, f, now, k === 0)); } if ('sus' in m) { this.sus = m.sus; this.t.clear(); } if (m.yeni) this.t.late.reset(); }; }
    process(_, [o]) {
      const y = o[0], now = currentTime * 1000;
      for (let i = 0; i < y.length; i++) {
        while (!this.s.can()) { const x = this.sus ? null : this.t.get(now); if (x) this.yok = 0; this.s.push(x || new Float64Array(FRAME)); }
        y[i] = this.s.one() / 32768;
      }
      this.s.trim(); for (let c = 1; c < o.length; c++) o[c].set(y);
      if (++this.say % 375 === 0) this.port.postMessage({ hedef: this.t.late.target, kayip: this.t.lost });
      return true;
    }
  });
  registerProcessor('cap', class extends AudioWorkletProcessor {
    constructor() { super(); this.s = new Suzgec(sampleRate, 8000); this.on = false; this.k = 1; this.out = []; this.n = 0; this.port.onmessage = ({ data: m }) => { if ('on' in m) { this.on = m.on; if (m.on) { this.out = []; this.n = Math.max(this.n, Math.round(currentTime * 50)); } else this.port.postMessage({ bitti: this.n - 1 }); } if ('k' in m) this.k = m.k; }; }
    process([i]) {
      if (!i || !i[0]) return true; this.s.push(i[0]);
      while (this.s.can()) { const v = this.s.one() * this.k * 32767; if (!this.on) continue; this.out.push(kodla(Math.max(-32768, Math.min(32767, v)))); if (this.out.length === FRAME) { this.port.postMessage({ n: this.n++, f: new Uint8Array(this.out) }); this.out = []; } }
      this.s.trim(); return true;
    }
  });
}
`;
if (typeof module !== 'undefined') module.exports = SES_KODU;
