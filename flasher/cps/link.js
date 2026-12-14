// USB serial link to an OpenGD77 radio running normally (not in DFU mode), over Web Serial.
// The protocol is the firmware's CPS protocol (application/source/usb/usb_com.c):
//   'R' area addr32 len16 -> 'R' len16 data, or '-'
//   'X' 1|2|3 ...         -> 'X' n, or '-'      (flash sector write, used from phase 2 on)
//   'C' n [sub]           -> '-'
'use strict';

const RADIO_USB_FILTER = { usbVendorId: 0x1FC9, usbProductId: 0x0094 };

const AREA = { FLASH: 1, EEPROM: 2, DISPLAY: 6, RADIO_INFO: 9 };

const RADIO_TYPES = {
  0: 'GD-77', 1: 'GD-77S', 2: 'DM-1801', 3: 'RD-5R', 4: 'DM-1801A', 5: 'MD-9600',
  6: 'MD-UV380 / MD-UV390', 7: 'MD-380 / MD-390', 8: 'DM-1701', 9: 'MD-2017', 10: 'DM-1701 (RGB)',
};

const SERIAL_BUFFER = 1 << 20; // 1 MiB: a whole read + write session is about 150 KB

class LinkError extends Error {
  constructor(code, detail) {
    super(code + (detail ? ': ' + detail : ''));
    this.code = code;
    this.detail = detail || '';
  }
}

class RadioLink {
  constructor(port) {
    this.port = port;
    this.reader = null;
    this.writer = null;
    this.rx = new Uint8Array(0);
    this.waiter = null;
    this.closed = false;
    this.chunk = 32;
    this.written = 0; // bytes written since the port was opened
    this.gen = 0;
  }

  static async request() {
    if (!('serial' in navigator)) throw new LinkError('noWebSerial');
    try {
      return await navigator.serial.requestPort({ filters: [RADIO_USB_FILTER] });
    } catch (e) {
      throw new LinkError('noPortChosen', e.message);
    }
  }

  async open() {
    try {
      await this.port.open({ baudRate: 115200, bufferSize: SERIAL_BUFFER });
    } catch (e) {
      throw new LinkError('openFailed', e.message);
    }
    this.writer = this.port.writable.getWriter();
    this.reader = this.port.readable.getReader();
    this.written = 0;
    this.closed = false;
    this.pump(++this.gen);
  }

  // Chrome passes what we write through a ring buffer of SERIAL_BUFFER bytes; a message that wraps
  // around its end reaches the radio as two USB transfers, and the radio (which ends a request at
  // the first short packet) would take it as two requests. Reopening the port starts the ring again.
  async reopen() {
    const gen = this.gen;
    try { await this.reader.cancel(); this.reader.releaseLock(); } catch (e) { /* already gone */ }
    try { this.writer.releaseLock(); } catch (e) { /* already gone */ }
    try { await this.port.close(); } catch (e) { /* already closed */ }
    if (gen !== this.gen) return;
    await this.open();
  }

  async pump(gen) {
    try {
      for (;;) {
        const { value, done } = await this.reader.read();
        if (done) break;
        if (value && value.length) {
          const joined = new Uint8Array(this.rx.length + value.length);
          joined.set(this.rx);
          joined.set(value, this.rx.length);
          this.rx = joined;
          if (this.waiter) this.waiter();
        }
      }
    } catch (e) {
      // the port went away; anyone waiting is told below
    }
    if (gen !== this.gen) return; // a reopen replaced this reader
    this.closed = true;
    if (this.waiter) this.waiter();
  }

  // Wait until `test(rxBuffer)` returns a byte count (the reply is complete) or time runs out.
  async waitFor(test, ms) {
    const end = Date.now() + ms;
    for (;;) {
      const n = test(this.rx);
      if (n > 0) {
        const reply = this.rx.slice(0, n);
        this.rx = this.rx.slice(n);
        return reply;
      }
      if (this.closed) throw new LinkError('disconnected');
      const left = end - Date.now();
      if (left <= 0) throw new LinkError('timeout');
      await new Promise((resolve) => {
        const t = setTimeout(() => { this.waiter = null; resolve(); }, left);
        this.waiter = () => { clearTimeout(t); this.waiter = null; resolve(); };
      });
    }
  }

  async send(bytes) {
    if ((this.written % SERIAL_BUFFER) + bytes.length > SERIAL_BUFFER) await this.reopen();
    this.rx = new Uint8Array(0); // a late reply to an earlier request must not be taken for this one
    await this.writer.write(bytes);
    this.written += bytes.length;
  }

  // 'C' command; the radio always answers with one '-'.
  async command(n, sub) {
    const msg = (sub === undefined) ? Uint8Array.of(0x43, n) : Uint8Array.of(0x43, n, sub);
    await this.send(msg);
    await this.waitFor((b) => (b.length >= 1 ? 1 : 0), 1500);
  }

  async setUtcClock() {
    const message = Uint8Array.of(0x43, 6, 7, 0, 0, 0, 0);
    new DataView(message.buffer).setUint32(3, Math.floor(Date.now() / 1000), true);
    await this.send(message);
    const reply = await this.waitFor(bytes => bytes.length ? 1 : 0, 1500);
    if (reply[0] !== 0x2D) throw new LinkError('readRefused', 'RTC');
  }

  async readBlock(area, address, length) {
    const msg = Uint8Array.of(0x52, area, (address >>> 24) & 0xFF, (address >>> 16) & 0xFF,
      (address >>> 8) & 0xFF, address & 0xFF, (length >>> 8) & 0xFF, length & 0xFF);
    await this.send(msg);
    const reply = await this.waitFor((b) => {
      if (!b.length) return 0;
      if (b[0] !== 0x52) return b.length; // '-' or anything else: refused
      if (b.length < 3) return 0;
      const n = (b[1] << 8) | b[2];
      return (b.length >= n + 3) ? n + 3 : 0;
    }, 3000);
    if (reply[0] !== 0x52) throw new LinkError('readRefused', area + ':0x' + address.toString(16));
    return reply.slice(3);
  }

  // Read `length` bytes from `address`, in transfers the radio accepts.
  async read(area, address, length, onBytes) {
    const out = new Uint8Array(length);
    let done = 0;
    while (done < length) {
      const want = Math.min(this.chunk, length - done);
      const data = await this.readBlock(area, address + done, want);
      if (!data.length) throw new LinkError('readEmpty', '0x' + (address + done).toString(16));
      const n = Math.min(data.length, length - done);
      out.set(data.subarray(0, n), done);
      done += n;
      if (onBytes) onBytes(n);
    }
    return out;
  }

  // ---- flash writing ('X' command). The radio keeps one 4 KB sector in RAM: prepare reads it,
  // data patches it, write erases the sector and writes it back. ----

  async writeCmd(msg, sub, ms) {
    await this.send(msg);
    let reply;
    try {
      reply = await this.waitFor((b) => (b.length >= 1 && b[0] !== 0x58) ? b.length : ((b.length >= 2) ? 2 : 0), ms);
    } catch (e) {
      if (e.code === 'timeout') e.detail = this.writeWhere(msg, sub, 'timeout');
      throw e;
    }
    if (reply[0] !== 0x58 || reply[1] !== sub) {
      const hex = Array.from(reply.slice(0, 16), (x) => x.toString(16).padStart(2, '0')).join(' ');
      throw new LinkError('writeRefused', this.writeWhere(msg, sub, hex));
    }
  }

  // Which write step failed, for the error message: X1 sector / X2 address+length / X3, and the reply.
  writeWhere(msg, sub, got) {
    let at = '';
    if (sub === 1) at = ' sector 0x' + ((msg[2] << 16) | (msg[3] << 8) | msg[4]).toString(16);
    if (sub === 2) at = ' 0x' + (((msg[2] << 24) | (msg[3] << 16) | (msg[4] << 8) | msg[5]) >>> 0).toString(16) + '+' + ((msg[6] << 8) | msg[7]);
    return 'X' + sub + at + ' -> ' + got;
  }

  // Let late replies arrive, then throw them away.
  async drain(ms) {
    await new Promise((r) => setTimeout(r, ms));
    this.rx = new Uint8Array(0);
  }

  async prepareSector(sector) {
    if (sector === 0x10) throw new LinkError('calibrationGuard'); // 0x10000: calibration, never written
    const msg = Uint8Array.of(0x58, 1, (sector >> 16) & 0xFF, (sector >> 8) & 0xFF, sector & 0xFF);
    try {
      await this.writeCmd(msg, 1, 3000);
    } catch (e) {
      // After an interrupted write the radio may still hold a prepared sector: it refuses this
      // prepare and drops that sector (usb_com.c sets sector = -1), so the second try works.
      if (e.code !== 'writeRefused') throw e;
      await this.writeCmd(msg, 1, 3000);
    }
  }

  async sendData(address, data) {
    const msg = new Uint8Array(8 + data.length);
    msg.set([0x58, 2, (address >>> 24) & 0xFF, (address >>> 16) & 0xFF, (address >>> 8) & 0xFF, address & 0xFF,
      (data.length >> 8) & 0xFF, data.length & 0xFF]);
    msg.set(data, 8);
    await this.writeCmd(msg, 2, 3000);
  }

  async writeSector() {
    await this.writeCmd(Uint8Array.of(0x58, 3), 3, 8000); // erase + 16 pages
  }

  async radioInfo() {
    const b = await this.readBlock(AREA.RADIO_INFO, 0, 0);
    if (b.length < 46) throw new LinkError('badRadioInfo', 'length ' + b.length);
    const dv = new DataView(b.buffer, b.byteOffset, b.byteLength);
    const text = (from, len) => {
      let s = '';
      for (let i = from; i < from + len && b[i]; i++) s += String.fromCharCode(b[i]);
      return s;
    };
    const info = {
      structVersion: dv.getUint32(0, true),
      radioType: dv.getUint32(4, true),
      gitRevision: text(8, 16),
      buildDateTime: text(24, 16),
      flashId: dv.getUint32(40, true),
      features: dv.getUint16(44, true),
    };
    info.radioName = RADIO_TYPES[info.radioType] || ('#' + info.radioType);
    // Radios built after 2021-10-02 take 1024-byte transfers (as the official CPS does).
    this.chunk = (parseInt(info.buildDateTime.slice(0, 8), 10) > 20211002) ? 1024 : 32;
    return info;
  }

  async close() {
    try { if (this.reader) { await this.reader.cancel(); this.reader.releaseLock(); } } catch (e) { /* already gone */ }
    try { if (this.writer) { this.writer.releaseLock(); } } catch (e) { /* already gone */ }
    try { await this.port.close(); } catch (e) { /* already closed */ }
    this.closed = true;
  }
}
