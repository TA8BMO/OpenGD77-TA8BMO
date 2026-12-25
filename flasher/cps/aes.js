// The "DMR AES" page: the four AES-256 keys of the TA8BMO v2.1 firmware (dmrAes.c), written straight to the radio. They are no part of
// the codeplug here: no .g77, no backup and no CSV has them, and a key that is in the radio is never shown, only its check code. Which
// key a channel uses is the channel's own setting (model.js, ch.aes).
'use strict';

Object.assign(CPS_TEXT.tr, {
  aesTitle: 'DMR AES',
  aesHint: 'DMR konuşmasını AES-256 ile şifreler. Anahtarı burada telsize yazın, sonra DMR kanalının ayarlarından seçin. Karşıdaki telsizde de aynı numara ve aynı anahtar olmalı.',
  aesLaw: 'Şifreli yayın birçok ülkede amatör bantlarda yasaktır. Bulunduğunuz yerde ve kullandığınız frekansta izinli olduğundan emin olun; kullanım sorumluluğu size aittir.',
  aesTest: 'Bu özellik henüz iki gerçek telsiz arasında denenmedi. Güvenmeden önce kendi telsizlerinizle deneyin.',
  aesFile: 'Anahtarlar .g77 dosyasına, yedeğe ve CSV’ye yazılmaz, hiçbir yere gönderilmez. Sayfa kapanınca burada yazdıklarınız silinir; anahtarı kendiniz saklayın.',
  aesPlace: 'Anahtar', aesNumber: 'Numara (1-255)', aesKey: 'Anahtar (64 hane, 0-9 ve A-F)', aesRandom: 'Rastgele üret', aesDelete: 'Telsizden sil',
  aesCount: '{n}/64 hane', aesCheck: 'Kontrol kodu: {v}. Aynı anahtarı taşıyan telsizlerde aynıdır.', aesBadDigit: 'Yalnız 0-9 ve A-F kullanılabilir.',
  aesRead: 'Telsizdekileri göster', aesWrite: 'Telsize yaz', aesInRadio: 'Telsizde: numara {id}, kontrol kodu {v}', aesFree: 'Telsizde: boş', aesShown: 'Telsizdeki anahtarların kendisi gösterilmez, yalnız numarası ve kontrol kodu.',
  aesNothing: 'Yazılacak bir şey yok: bir anahtar girin ya da silinecek olanı işaretleyin.', aesNeedNumber: 'Anahtar {n}: 1 ile 255 arasında bir numara gerekli.', aesNeedKey: 'Anahtar {n}: 64 hane gerekli.', aesTwice: 'Anahtar {n}: {id} numarası başka bir anahtarda da var.',
  aesConfirm: 'Anahtarlar telsize yazılsın mı? Boş bıraktığınız anahtarlar telsizde olduğu gibi kalır. Telsiz sonunda yeniden başlar.',
  aesConfirmDelete: 'Silinecek anahtar: {n}. Silinen anahtar geri getirilemez. Telsize yazılsın mı? Telsiz sonunda yeniden başlar.',
  aesDone: 'Yazıldı ve doğrulandı. Telsiz yeniden başlıyor, bağlantı kapanacak. İkinci telsize de yazmak için onu bağlayıp yeniden “Telsize yaz” deyin.',
  fAes: 'AES anahtarı', aesNone: 'Kapalı', aesSlot: 'Anahtar {n}', fAesHint: 'v2.1 gerekir. Anahtar telsizde yoksa bu kanal yayın yapmaz. Anahtarlar “DMR AES” sayfasında yazılır.', fAesAll: 'Yalnız DMR cevapları şifrelenir; FM ve öteki modlar şifresiz gider.',
  writeNeedsAes: '{n}. kanalda AES seçili, ama bu telsizin yazılımı AES’i tanımıyor; kanal şifresiz yayın yapardı. Telsizi v2.1’e güncelleyin ya da kanalda AES’i kapatın.',
});
Object.assign(CPS_TEXT.en, {
  aesTitle: 'DMR AES',
  aesHint: 'Encrypts DMR voice with AES-256. Write the key to the radio here, then choose it in the settings of a DMR channel. The other radio needs the same number and the same key.',
  aesLaw: 'Encrypted transmissions are illegal on the amateur bands in many countries. Make sure they are allowed where you are and on the frequency you use; you are responsible for how you use this.',
  aesTest: 'This has not been tried between two real radios yet. Test it with your own radios before you rely on it.',
  aesFile: 'The keys are not written to the .g77 file, the backup or the CSV, and they are not sent anywhere. What you type here is gone when the page closes; keep the key yourself.',
  aesPlace: 'Key', aesNumber: 'Number (1-255)', aesKey: 'Key (64 digits, 0-9 and A-F)', aesRandom: 'Make a random one', aesDelete: 'Delete from the radio',
  aesCount: '{n}/64 digits', aesCheck: 'Check code: {v}. The same on every radio with this key.', aesBadDigit: 'Only 0-9 and A-F can be used.',
  aesRead: 'Show what the radio has', aesWrite: 'Write to radio', aesInRadio: 'In the radio: number {id}, check code {v}', aesFree: 'In the radio: empty', aesShown: 'The keys in the radio are not shown, only their numbers and check codes.',
  aesNothing: 'Nothing to write: enter a key, or tick one to delete.', aesNeedNumber: 'Key {n}: a number from 1 to 255 is needed.', aesNeedKey: 'Key {n}: 64 digits are needed.', aesTwice: 'Key {n}: number {id} is used by another key too.',
  aesConfirm: 'Write the keys to the radio? Those you left empty stay as they are in the radio. The radio restarts at the end.',
  aesConfirmDelete: 'To be deleted: key {n}. A deleted key cannot be brought back. Write to the radio? The radio restarts at the end.',
  aesDone: 'Written and verified. The radio is restarting and the connection will close. For a second radio, connect it and press “Write to radio” again.',
  fAes: 'AES key', aesNone: 'Off', aesSlot: 'Key {n}', fAesHint: 'Needs v2.1. Without that key in the radio this channel does not transmit. Keys are written on the “DMR AES” page.', fAesAll: 'Only answers in DMR are encrypted; FM and the other modes go out in clear.',
  writeNeedsAes: 'Channel {n} has AES chosen, but the firmware of this radio does not know AES and would transmit in clear. Update the radio to v2.1, or turn AES off in the channel.',
});

// dmrAes.c aesRecord_t: the mark, four times a number and 32 bytes, two spare bytes, the checksum
const AES = { AT: 0x62D4, LENGTH: 140, SLOTS: 4, KEY: 32, MAGIC: 'AES1', CRC: 138, POLYNOMIAL: 0x5935 };

// [{ id, key }] of the four places; id 0: free. Without a good record the radio has none
function aesDecode(rec) {
  const good = String.fromCharCode(...rec.subarray(0, 4)) === AES.MAGIC && (rec[AES.CRC] | (rec[AES.CRC + 1] << 8)) === crc16(rec.subarray(0, AES.CRC), AES.POLYNOMIAL);
  return Array.from({ length: AES.SLOTS }, (_, i) => {
    const at = 4 + i * (1 + AES.KEY);
    return good && rec[at] ? { id: rec[at], key: rec.slice(at + 1, at + 1 + AES.KEY) } : { id: 0, key: new Uint8Array(AES.KEY) };
  });
}

function aesEncode(slots) {
  const rec = new Uint8Array(AES.LENGTH);
  for (let i = 0; i < 4; i++) rec[i] = AES.MAGIC.charCodeAt(i);
  slots.forEach((s, i) => { if (s.id) { rec[4 + i * (1 + AES.KEY)] = s.id; rec.set(s.key, 5 + i * (1 + AES.KEY)); } });
  const crc = crc16(rec.subarray(0, AES.CRC), AES.POLYNOMIAL);
  rec[AES.CRC] = crc & 0xFF; rec[AES.CRC + 1] = crc >> 8;
  return rec;
}

const aesDigits = (text) => text.replace(/[\s:.-]/g, '').toUpperCase();
function aesKeyOf(text) {
  const d = aesDigits(text);
  return /^[0-9A-F]{64}$/.test(d) ? Uint8Array.from(d.match(/../g), (h) => parseInt(h, 16)) : null;
}

// What was typed, over what the radio has: a place left empty stays. The rules are the radio's own page's (uiDmrAes.c kaMayKeep())
function aesMerge(slots, typed) {
  const out = slots.map((s) => ({ ...s }));
  typed.forEach((f, i) => {
    const number = f.number.trim();
    if (f.remove) { out[i] = { id: 0, key: new Uint8Array(AES.KEY) }; return; }
    if (!number && !aesDigits(f.key)) return;
    if (!/^\d{1,3}$/.test(number) || Number(number) < 1 || Number(number) > 255) throw toldError(t('aesNeedNumber', { n: i + 1 }));
    const key = aesDigits(f.key) ? aesKeyOf(f.key) : slots[i].id ? slots[i].key : null; // only the number: the radio's key gets it
    if (!key) throw toldError(t('aesNeedKey', { n: i + 1 }));
    out[i] = { id: Number(number), key };
  });
  out.forEach((s, i) => { if (s.id && out.findIndex((o) => o.id === s.id) < i) throw toldError(t('aesTwice', { n: i + 1, id: s.id })); });
  return out;
}

// dmrAesCheck(): the first 24 bits of a block of zeros
async function aesCheckCode(key) {
  const k = await crypto.subtle.importKey('raw', key, 'AES-CBC', false, ['encrypt']);
  const block = new Uint8Array(await crypto.subtle.encrypt({ name: 'AES-CBC', iv: new Uint8Array(16) }, k, new Uint8Array(16)));
  return [...block.subarray(0, 3)].map((b) => b.toString(16).padStart(2, '0')).join('').toUpperCase();
}

const aesRead = async (link) => aesDecode(await link.read(AREA.EEPROM, AES.AT, AES.LENGTH));

// The radio keeps the rest of the sector itself
async function aesWrite(link, typed) {
  const rec = aesEncode(aesMerge(await aesRead(link), typed));
  await withRadioHeld(link, async () => {
    await link.prepareSector(Math.floor(AES.AT / 4096));
    for (let pos = 0; pos < rec.length; pos += WRITE_CHUNK) await link.sendData(AES.AT + pos, rec.subarray(pos, pos + WRITE_CHUNK));
    await link.writeSector();
    const back = await link.read(AREA.EEPROM, AES.AT, AES.LENGTH), bad = rec.findIndex((v, i) => v !== back[i]);
    if (bad >= 0) throw toldError(t('memVerify', { at: (AES.AT + bad).toString(16) }));
  });
}

// The first channel that would talk in clear on a radio without AES; 0: none
const aesFirstChannel = (cp) => [...cp.channels.values()].find((c) => c.aes)?.number || 0;

const aesPage = [];
function aesShow(f) {
  const d = aesDigits(f.key.value), key = aesKeyOf(f.key.value), wrong = /[^0-9A-F]/.test(d);
  f.note.textContent = !d ? '' : wrong ? t('aesBadDigit') : t('aesCount', { n: d.length });
  f.note.classList.toggle('warn-text', wrong || d.length > 64);
  if (key) aesCheckCode(key).then((v) => { if (aesDigits(f.key.value) === d) f.note.textContent = t('aesCheck', { v }); }, () => {});
}
function aesUnmark(f) { f.remove.checked = false; f.number.disabled = f.key.disabled = false; }

function buildAes() {
  const text = (tag, key, attrs) => el(tag, Object.assign({ 'data-i18n': key }, attrs));
  const places = Array.from({ length: AES.SLOTS }, (_, i) => {
    const f = { number: el('input', { inputmode: 'numeric', maxlength: '3', autocomplete: 'off', id: 'aesNumber' + (i + 1) }),
      key: el('textarea', { rows: '2', autocomplete: 'off', autocapitalize: 'characters', spellcheck: 'false', class: 'aes-key', id: 'aesKey' + (i + 1) }),
      remove: el('input', { type: 'checkbox', id: 'aesDelete' + (i + 1) }), note: el('p', { class: 'hint', 'aria-live': 'polite' }), radio: el('p', { class: 'hint' }) };
    aesPage.push(f);
    f.key.addEventListener('input', () => aesShow(f));
    f.remove.addEventListener('change', () => { f.number.disabled = f.key.disabled = f.remove.checked; });
    return el('section', { class: 'radio-card' }, el('h3', {}, text('span', 'aesPlace'), ' ' + (i + 1)), f.radio,
      el('label', { class: 'field' }, text('span', 'aesNumber'), f.number), el('label', { class: 'field' }, text('span', 'aesKey'), f.key), f.note,
      text('button', 'aesRandom', { type: 'button', class: 'mini', onclick: () => {
        aesUnmark(f);
        f.key.value = [...crypto.getRandomValues(new Uint8Array(AES.KEY))].map((b) => b.toString(16).padStart(2, '0')).join('').toUpperCase().match(/.{8}/g).join(' ');
        aesShow(f);
      } }),
      el('label', { class: 'check' }, f.remove, text('span', 'aesDelete')));
  });
  const status = el('p', { id: 'aesStatus', class: 'banner', hidden: true, 'aria-live': 'polite' });
  document.querySelector('.extras-grid').append(el('section', { 'data-tool-page': 'aes', class: 'mem-wide' },
    text('p', 'aesHint', { class: 'hint' }), text('p', 'aesLaw', { class: 'banner warn' }), text('p', 'aesTest', { class: 'hint' }), el('div', { class: 'aes-grid' }, ...places), text('p', 'aesFile', { class: 'hint' }),
    el('div', { class: 'actions' }, text('button', 'aesWrite', { type: 'button', id: 'aesWrite', class: 'secondary', 'data-mem': '1' }), text('button', 'aesRead', { type: 'button', id: 'aesRead', class: 'secondary', 'data-mem': '1' })),
    text('p', 'memNeeds', { class: 'hint mem-needs' }), status));

  $('aesRead').addEventListener('click', () => runExtraRadio(status, async (link) => {
    const slots = await aesRead(link);
    for (let i = 0; i < slots.length; i++) aesPage[i].radio.textContent = slots[i].id ? t('aesInRadio', { id: slots[i].id, v: await aesCheckCode(slots[i].key) }) : t('aesFree');
    banner(status, 'ok', t('aesShown'));
  }));
  $('aesWrite').addEventListener('click', () => {
    const typed = aesPage.map((f) => ({ number: f.number.value, key: f.key.value, remove: f.remove.checked }));
    const gone = typed.flatMap((f, i) => (f.remove ? [i + 1] : []));
    if (!typed.some((f) => f.remove || f.number.trim() || aesDigits(f.key))) { banner(status, 'warn', t('aesNothing')); return; }
    if (!window.confirm(gone.length ? t('aesConfirmDelete', { n: gone.join(', ') }) : t('aesConfirm'))) return;
    runExtraRadio(status, async (link) => {
      await aesWrite(link, typed);
      await link.command(6, 0); // save and restart: the radio takes its keys from the flash when it starts
      await link.close();
      cps.link = null; cps.info = null;
      banner($('connectStatus'), '', '');
      for (const f of aesPage) { f.radio.textContent = ''; aesUnmark(f); } // not carried over to the next radio
      banner(status, 'ok', t('aesDone'));
    });
  });
}

// setLang() asks for it, through memoryTexts()
function aesTexts() {
  banner($('aesStatus'), '', '');
  for (const f of aesPage) { f.radio.textContent = ''; aesShow(f); }
}
buildAes();
