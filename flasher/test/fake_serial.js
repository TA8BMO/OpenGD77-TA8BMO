// Test helper for cps.html: a fake radio behind navigator.serial, answering the firmware's
// CPS protocol (usb_com.c) from a 16 MB fake SPI flash. Load it in the page's console, then
// use the page as usual. Not part of the site (test/ is left out of the build).
// window.fakeRadio.log lists every request; window.fakeRadio.expected() builds the .g77
// the page should produce, straight from the fake flash, with the official CPS's numbers.
(() => {
  'use strict';
  const flash = new Uint8Array(16 * 1024 * 1024).fill(0xFF);
  let seed = 12345;
  const rnd = () => { seed = (seed * 1103515245 + 12345) >>> 0; return seed >>> 24; };
  // Random bytes over the codeplug areas, so a wrong offset shows up in the comparison
  for (const [a, n] of [[0x80, 0x5F80], [0x6000, 74], [0x7500, 0x3B00], [0x9B000, 0x13E60], [0x20000, 0x11A0]]) {
    for (let i = 0; i < n; i++) flash[a + i] = rnd();
  }
  const put = (addr, bytes) => flash.set(bytes, addr);
  const ascii = (s, len) => { const b = new Uint8Array(len).fill(0xFF); for (let i = 0; i < s.length; i++) b[i] = s.charCodeAt(i); return b; };
  const freq = (tenHz) => { const v = parseInt(String(tenHz).padStart(8, '0'), 16); return Uint8Array.of(v & 0xFF, (v >> 8) & 0xFF, (v >> 16) & 0xFF, (v >>> 24) & 0xFF); };
  put(0xE0, ascii('TA8BMO', 8));
  put(0xE8, Uint8Array.of(0x02, 0x86, 0x01, 0x23)); // DMR ID 2860123
  // Channel bank 0: channels 1..3
  put(0x3780, new Uint8Array(16)); flash[0x3780] = 0x07;
  [['SIMPLEX', 14550000], ['KATRAD VHF', 14577500], ['PMR 1', 44600625]].forEach(([n, f], i) => {
    put(0x3790 + i * 56, ascii(n, 16)); put(0x3790 + i * 56 + 16, freq(f));
  });
  // Bank 1: channel 129; banks 2..7 empty
  for (let bank = 1; bank < 8; bank++) put(0x9B1B0 + (bank - 1) * (128 * 56 + 16), new Uint8Array(16));
  flash[0x9B1B0] = 0x01;
  put(0x9B1C0, ascii('ROLE R0', 16)); put(0x9B1C0 + 16, freq(14560000));
  put(0x8010, new Uint8Array(32)); flash[0x8010] = 0x07; // 3 zones
  for (let i = 0; i < 1024; i++) flash[0xA7620 + i * 24] = 0xFF; // contacts empty...
  put(0xA7620, ascii('TG 286', 16)); put(0xA7620 + 24, ascii('TA8BMO', 16)); // ...but two

  const info = new Uint8Array(46);
  const dv = new DataView(info.buffer);
  dv.setUint32(0, 3, true); dv.setUint32(4, window.fakeRadioType || 6, true);
  info.set(ascii('6ba2dc7', 16).map((b) => (b === 0xFF ? 0 : b)), 8);
  info.set(ascii('20261212143000', 16).map((b) => (b === 0xFF ? 0 : b)), 24);
  dv.setUint32(40, 0x4018EF, true);

  const log = [];
  let readCb = null;
  const pending = [];
  const deliver = (bytes) => {
    for (let i = 0; i < bytes.length; i += 64) pending.push(bytes.slice(i, i + 64)); // in pieces, as USB does
    if (readCb) { const cb = readCb; readCb = null; cb(); }
  };

  function handle(req) {
    const c = String.fromCharCode(req[0]);
    if (c === 'C') { log.push('C' + req[1] + (req.length > 2 ? '/' + req[2] : '')); deliver(Uint8Array.of(0x2D)); return; }
    if (c === 'R') {
      const area = req[1];
      const addr = ((req[2] << 24) | (req[3] << 16) | (req[4] << 8) | req[5]) >>> 0;
      let len = (req[6] << 8) | req[7];
      log.push('R' + area + ':' + addr.toString(16) + '+' + len);
      let data;
      if (area === 9) data = info;
      else if (area === 1 || area === 2) {
        len = Math.min(len, 1533);
        data = flash.slice(addr, addr + len);
        // As the firmware: a read covering both VFOs returns the live ones.
        if (addr <= 0x7590 && addr + len >= 0x7590 + 112) data.set(liveVfo, 0x7590 - addr);
      } else { deliver(Uint8Array.of(0x2D)); return; }
      const out = new Uint8Array(3 + data.length);
      out[0] = 0x52; out[1] = data.length >> 8; out[2] = data.length & 0xFF; out.set(data, 3);
      deliver(out);
      return;
    }
    if (c === 'X') { // as usb_com.c cpsHandleWriteCommand
      const sub = req[1];
      let ok = false;
      writes.count++;
      // A stray '-' sent ahead of the real reply (as the radio's "busy" answer would be).
      if (window.fakeStrayEvery && sub === 2 && writes.count % window.fakeStrayEvery === 0) { writes.strays = (writes.strays || 0) + 1; deliver(Uint8Array.of(0x2D)); }
      if (window.fakeFailAfterWrites && writes.count > window.fakeFailAfterWrites) { log.push('X' + sub + ' FAIL'); sector = -1; deliver(Uint8Array.of(0x2D)); return; }
      if (sub === 1 && sector === -1) {
        sector = (req[2] << 16) | (req[3] << 8) | req[4];
        log.push('X1:' + sector.toString(16));
        if (sector * 4096 === 0x10000) writes.calibrationTouched = true;
        sectorBuf.set(flash.subarray(sector * 4096, sector * 4096 + 4096));
        ok = true;
      } else if (sub === 2 && sector >= 0) {
        const addr = ((req[2] << 24) | (req[3] << 16) | (req[4] << 8) | req[5]) >>> 0;
        const len = (req[6] << 8) | req[7];
        for (let i = 0; i < len; i++) {
          const a = addr + i;
          if (a >= 0x7524 && a < 0x7538) continue; // QuickKeys are never overwritten
          if (Math.floor(a / 4096) === sector) sectorBuf[a % 4096] = req[8 + i];
        }
        ok = true;
      } else if (sub === 3 && sector >= 0) {
        flash.set(sectorBuf, sector * 4096);
        writes.sectors.push(sector);
        sector = -1;
        ok = true;
      }
      if (!ok) sector = -1;
      deliver(ok ? Uint8Array.of(0x58, sub) : Uint8Array.of(0x2D));
      return;
    }
    log.push('?' + c);
    deliver(Uint8Array.of(0x2D));
  }
  let sector = -1;
  const sectorBuf = new Uint8Array(4096);
  const writes = { count: 0, sectors: [], calibrationTouched: false };
  const ring = { size: 255, pos: 0, splits: 0 };
  const liveVfo = new Uint8Array(112).fill(0x5A); // live VFOs differ from what is in flash

  const port = {
    async open(opts) { ring.size = (opts && opts.bufferSize) || 255; ring.pos = 0; },
    async close() {},
    // As Chrome on Windows: writes pass through a ring buffer of bufferSize bytes, and a write that
    // wraps around its end reaches the radio as two USB transfers. The radio then handles the first
    // part as a short request (missing bytes are zeros) and answers the rest with '-'.
    writable: { getWriter: () => ({ write: async (b) => {
      const m = new Uint8Array(b);
      const room = ring.size - ring.pos;
      ring.pos = (ring.pos + m.length) % ring.size;
      if (m.length > room) {
        ring.splits++;
        const first = new Uint8Array(m.length); first.set(m.subarray(0, room));
        setTimeout(() => { deliver(Uint8Array.of(0x2D)); handle(first); }, 2); // the "busy" answer comes first
      } else {
        setTimeout(() => handle(m), 2);
      }
    }, releaseLock() {} }) },
    readable: {
      getReader: () => ({
        read: () => new Promise((resolve) => {
          const go = () => resolve({ value: pending.shift(), done: false });
          if (pending.length) go(); else readCb = go;
        }),
        cancel: async () => { if (readCb) { const cb = readCb; readCb = null; cb(); } },
        releaseLock() {},
      }),
    },
  };
  const serial = new EventTarget();
  serial.requestPort = async () => port;
  Object.defineProperty(navigator, 'serial', { value: serial, configurable: true });

  window.fakeRadio = {
    flash, log, port, writes, ring,
    unplug() { const e = new Event('disconnect'); Object.defineProperty(e, 'target', { value: port }); serial.dispatchEvent(e); },
    expected() {
      // 24576 = 0x6000, 29952 = 0x7500, 45056 = 0xB000, 503808 = 0x7B000, 126560 = 0x1EE60, 131072 = 0x20000
      const img = new Uint8Array(131072).fill(0xFF); img.set([77,68,45,55,54,48,80], 0);
      for (const [off, n, addr] of [[128, 24576 - 128, 128], [24576, 74, 24576], [29952, 45056 - 29952, 29952],
        [45056, 126560 - 45056, 503808 + 131072], [126560, 131072 - 126560, 131072]]) {
        img.set(flash.subarray(addr, addr + n), off);
      }
      return img;
    },
  };
})();
