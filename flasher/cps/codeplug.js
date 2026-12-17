// The codeplug as the official OpenGD77 CPS keeps it: one 128 KB image (.g77 file),
// read from and written to the radio in the same pieces, at the same places.
// Map for the STM32 radios (MD-UV380/390), from the official CPS's read/write sequence.
'use strict';

const CODEPLUG_SIZE = 0x20000;
const STM32_FLASH_OFFSET = 0x20000;

// [file offset, length, radio area, radio address]
const CODEPLUG_MAP = [
  [0x00080, 0x06000 - 0x00080, AREA.FLASH, 0x00080],                 // general settings .. zones of the "EEPROM"
  [0x06000, 74, AREA.EEPROM, 0x06000],                               // last used channel in each zone (LUCZ)
  [0x07500, 0x0B000 - 0x07500, AREA.FLASH, 0x07500],                 // boot settings, VFOs, extended zones
  [0x0B000, 0x1EE60 - 0x0B000, AREA.FLASH, 0x7B000 + STM32_FLASH_OFFSET], // channels 129+, contacts, TG lists
  [0x1EE60, CODEPLUG_SIZE - 0x1EE60, AREA.FLASH, STM32_FLASH_OFFSET], // custom data: boot image, themes, satellites
];

// The TA8BMO firmware's D-STAR repeater callsign setting (digModes.h digDstarRpt_t, DST Rptr in the radio's menu). The
// official CPS does not use this place, so a .g77 can carry it. Read with the codeplug; written only when the image has
// a valid record, else the radio keeps its own.
const DSTAR_RPT = { AT: 0x6120, LENGTH: 16, MAGIC: 0x31525444 }; // "DTR1", call[8], mode, spare, CRC16
const DSTAR_RPT_PIECE = [DSTAR_RPT.AT, DSTAR_RPT.LENGTH, AREA.EEPROM, DSTAR_RPT.AT];
const CODEPLUG_READ_MAP = [...CODEPLUG_MAP.slice(0, 2), DSTAR_RPT_PIECE, ...CODEPLUG_MAP.slice(2)]; // same 4 KB sector as LUCZ

function crc16Ccitt(bytes) {
  let crc = 0xFFFF;
  for (const b of bytes) {
    crc ^= b << 8;
    for (let i = 0; i < 8; i++) crc = ((crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1) & 0xFFFF;
  }
  return crc;
}

// { mode: 0 own callsign / 1 channel name / 2 call, call }, or null when the image has no valid record
function readDstarRpt(image) {
  const rec = image.slice(DSTAR_RPT.AT, DSTAR_RPT.AT + DSTAR_RPT.LENGTH);
  const dv = new DataView(rec.buffer);
  if (dv.getUint32(0, true) !== DSTAR_RPT.MAGIC || dv.getUint16(14, true) !== crc16Ccitt(rec.subarray(0, 14)) || rec[12] > 2 || rec[11] !== 0) return null;
  let call = '';
  for (let i = 4; i < 11 && rec[i]; i++) call += String.fromCharCode(rec[i]);
  return { mode: rec[12], call };
}

function writeDstarRpt(image, rpt) {
  const rec = new Uint8Array(DSTAR_RPT.LENGTH), dv = new DataView(rec.buffer);
  dv.setUint32(0, DSTAR_RPT.MAGIC, true);
  for (let i = 0; i < Math.min(rpt.call.length, 7); i++) rec[4 + i] = rpt.call.charCodeAt(i);
  rec[12] = rpt.mode;
  dv.setUint16(14, crc16Ccitt(rec.subarray(0, 14)), true);
  image.set(rec, DSTAR_RPT.AT);
}

function codeplugWriteMap(image) { return readDstarRpt(image) ? CODEPLUG_READ_MAP : CODEPLUG_MAP; }

const mapTotal = (map) => map.reduce((n, m) => n + m[1], 0);

async function readCodeplug(link, progress) {
  const image = new Uint8Array(CODEPLUG_SIZE).fill(0xFF);
  let done = 0;
  const total = mapTotal(CODEPLUG_READ_MAP);
  for (const [offset, length, area, address] of CODEPLUG_READ_MAP) {
    const data = await link.read(area, address, length, (n) => {
      done += n;
      if (progress) progress(done, total);
    });
    image.set(data, offset);
  }
  if (!readDstarRpt(image)) image.fill(0xFF, DSTAR_RPT.AT, DSTAR_RPT.AT + DSTAR_RPT.LENGTH); // never set on this radio
  // The official CPS writes this signature at the start of its files (bytes not read from the radio).
  for (let i = 0; i < 7; i++) image[i] = 'MD-760P'.charCodeAt(i);
  return image;
}

// ---- Writing: the same pieces, to the same places, as the official CPS ----
// On the MD-UV380 the "EEPROM" is flash at the same address, so every piece goes through the
// flash sector commands. Nothing outside CODEPLUG_MAP is ever sent; the calibration sector
// (0x10000) is refused here and in link.prepareSector.

const CALIBRATION_START = 0x10000, CALIBRATION_END = 0x11000;
const WRITE_CHUNK = 48;
const WRITE_ATTEMPTS = 4;

async function writeCodeplug(link, image, progress) {
  if (image.length !== CODEPLUG_SIZE) throw new LinkError('badImage');
  const map = codeplugWriteMap(image), total = mapTotal(map);
  for (const [, length, , address] of map) {
    if (address < CALIBRATION_END && (address + length) > CALIBRATION_START) throw new LinkError('calibrationGuard');
  }
  // Group the pieces by 4 KB sector. A transfer never crosses a sector boundary: the radio holds one
  // sector at a time. Each data message fits in one USB packet (8 + 48 < 64 bytes).
  const sectors = [];
  for (const [offset, length, , address] of map) {
    let pos = 0;
    while (pos < length) {
      const addr = address + pos;
      const s = Math.floor(addr / 4096);
      const n = Math.min(WRITE_CHUNK, length - pos, ((s + 1) * 4096) - addr);
      if (!sectors.length || sectors[sectors.length - 1].s !== s) sectors.push({ s, pieces: [] });
      sectors[sectors.length - 1].pieces.push([addr, offset + pos, n]);
      pos += n;
    }
  }
  // Flash changes only at the "write sector" step, so a sector whose transfer was refused is sent
  // again from the start: the radio re-reads the sector and nothing half-sent is ever written.
  let done = 0, retries = 0;
  for (const { s, pieces } of sectors) {
    for (let attempt = 1; ; attempt++) {
      let sent = 0;
      try {
        await link.prepareSector(s);
        for (const [addr, off, n] of pieces) {
          await link.sendData(addr, image.subarray(off, off + n));
          sent += n;
          if (progress) progress(done + sent, total);
        }
        await link.writeSector();
        done += sent;
        break;
      } catch (e) {
        if ((e.code !== 'writeRefused' && e.code !== 'timeout') || attempt >= WRITE_ATTEMPTS) throw e;
        retries++;
        console.warn('Web CPS: sector 0x' + s.toString(16) + ' sent again (' + e.message + ')');
        await link.drain(500);
      }
    }
  }
  return retries;
}

// Bytes a read-back may legitimately show differently: the radio never overwrites its
// QuickKeys, and a read of the VFO area returns the live VFOs.
const VFO_START = 0x7590, VFO_LENGTH = 2 * 56;
const VERIFY_SKIP = [[0x7524, 0x7538], [VFO_START, VFO_START + VFO_LENGTH]];

// A read that covers both VFOs returns the live ones; a read of one VFO alone returns what is stored.
// So the VFOs are checked here, one at a time. Returns the differing offsets.
async function verifyVfos(link, written) {
  const bad = [];
  for (let at = VFO_START; at < VFO_START + VFO_LENGTH; at += 56) {
    const back = await link.read(AREA.FLASH, at, 56);
    for (let i = 0; i < 56; i++) if (back[i] !== written[at + i]) bad.push(at + i);
  }
  return bad;
}

// What stops a write: the radio cannot use these
const hzIsBad = (hz) => !(hz >= 100e6 && hz <= 600e6);
const channelIsBad = (ch) => hzIsBad(ch.rxHz) || hzIsBad(ch.txHz);
const contactIsBad = (c) => !(c.id >= 1 && c.id <= 16777215);

// What a .g77 file must look like before it is written to a radio. Returns a text key, or '' when fine.
// deep: also decode it and check every channel in use (both frequencies 100-600 MHz) and every
// contact (DMR ID 1-16777215). A backup read from the radio is restored without the deep check.
function codeplugProblem(image, deep = true) {
  if (image.length !== CODEPLUG_SIZE) return 'badFile';
  const first = image[0x80];
  let same = true;
  for (let i = 0x80; i < CODEPLUG_SIZE && same; i++) same = image[i] === first;
  if (same) return 'fileBlank';
  for (let i = 0; i < 7; i++) if (image[i] !== 'MD-760P'.charCodeAt(i)) return 'fileNotMduv';
  if (deep && typeof Codeplug === 'function') {
    let cp;
    try { cp = new Codeplug(image); } catch (e) { return 'fileBroken'; }
    for (const ch of cp.channels.values()) if (channelIsBad(ch)) return 'fileBadChannel';
    for (const c of cp.contacts.values()) if (contactIsBad(c)) return 'fileBadContact';
  }
  return '';
}

// Returns the file offsets that differ (empty = verified).
function compareForVerify(written, readBack) {
  const bad = [];
  for (const [offset, length] of codeplugWriteMap(written)) {
    for (let i = offset; i < offset + length; i++) {
      if (written[i] === readBack[i]) continue;
      if (VERIFY_SKIP.some(([a, b]) => i >= a && i < b)) continue;
      bad.push(i);
    }
  }
  return bad;
}

// ---- Reading the image (a summary now; the editor builds on it) ----

const CP = {
  CALLSIGN: 0x00E0,
  DMR_ID: 0x00E8,
  CHANNEL_HEADER_BANK0: 0x3780,            // 16-byte in-use bitmap, then 128 channels
  CHANNEL_HEADER_FLASH: 0x7B1B0 - 0x70000, // banks 1..7, in the file
  CHANNEL_SIZE: 56,
  CHANNELS_PER_BANK: 128,
  ZONE_INUSE: 0x8010,
  CONTACTS: 0x87620 - 0x70000,
  CONTACT_SIZE: 24,
  CONTACTS_MAX: 1024,
};

function cpText(image, offset, length) {
  let s = '';
  for (let i = 0; i < length; i++) {
    const c = image[offset + i];
    if (c === 0x00 || c === 0xFF) break;
    s += String.fromCharCode(c);
  }
  return s;
}

// Big-endian BCD bytes to a number; null if a nibble is not a digit.
function bcdToInt(bytes) {
  let n = 0;
  for (const b of bytes) {
    const hi = b >> 4, lo = b & 0x0F;
    if (hi > 9 || lo > 9) return null;
    n = (n * 100) + (hi * 10) + lo;
  }
  return n;
}

function channelBankHeader(bank) {
  return (bank === 0) ? CP.CHANNEL_HEADER_BANK0
    : CP.CHANNEL_HEADER_FLASH + ((bank - 1) * ((CP.CHANNELS_PER_BANK * CP.CHANNEL_SIZE) + 16));
}

function listChannels(image) {
  const out = [];
  for (let bank = 0; bank < 8; bank++) {
    const head = channelBankHeader(bank);
    for (let i = 0; i < CP.CHANNELS_PER_BANK; i++) {
      if (!(image[head + (i >> 3)] & (1 << (i & 7)))) continue;
      const at = head + 16 + (i * CP.CHANNEL_SIZE);
      // rxFreq: little-endian 32-bit BCD, in 10 Hz units
      const rx = bcdToInt([image[at + 19], image[at + 18], image[at + 17], image[at + 16]]);
      out.push({ number: (bank * CP.CHANNELS_PER_BANK) + i + 1, name: cpText(image, at, 16), rxHz: rx === null ? null : rx * 10 });
    }
  }
  return out;
}

function countZones(image) {
  let n = 0;
  for (let i = 0; i < 32; i++) {
    for (let b = image[CP.ZONE_INUSE + i]; b; b &= b - 1) n++;
  }
  return n;
}

function countContacts(image) {
  let n = 0;
  for (let i = 0; i < CP.CONTACTS_MAX; i++) {
    if (image[CP.CONTACTS + (i * CP.CONTACT_SIZE)] !== 0xFF) n++;
  }
  return n;
}

function summarizeCodeplug(image) {
  return {
    callsign: cpText(image, CP.CALLSIGN, 8),
    dmrId: bcdToInt(Array.from(image.subarray(CP.DMR_ID, CP.DMR_ID + 4))),
    channels: listChannels(image),
    zones: countZones(image),
    contacts: countContacts(image),
  };
}
