// The "Colours" tab of the editor: the user's own colours for the TA8BMO screens (v2.1 and later). The radio's screens have over
// two hundred colours; they go by family (firmware uiPalette.h), and every shade of a family follows the colour chosen for it.
// colShown() and colMix() are the radio's own sums (uiPalette.c, uiModern.c), so the pictures here are what the radio shows.
'use strict';

const PALETTE = {
  TYPE: 0x54410002, LENGTH: 80,
  KEYS: ['ground', 'panel', 'band', 'text', 'faint', 'blue', 'yellow', 'orange', 'red', 'green', 'violet', 'pink'],
  BRIGHT: [0, 0x24, 0x3F, 0xFF, 0xBD, 0xFF, 0xFF, 0xFF, 0xFF, 0xD1, 0xFF, 0xFF],
  DARK: [0x000000, 0x0B1424, 0x14233F, 0xFFFFFF, 0x9AA6BD, 0x4FD8FF, 0xFFC857, 0xFF9F40, 0xFF4A3D, 0x3BD16F, 0xC9A7FF, 0xFF7FB0], // what they are without a choice
};
// Sets ready to use: for dark screens and for light ones, a colour for each family (null: as it is)
const PALETTE_SETS = [
  ['colSetNight', [0x000000, 0x1C0300, 0x300600, 0xFF5A40, 0xA83020, 0xFF4028, 0xFF6A30, 0xFF5020, 0xFF2010, 0xE04A28, 0xE04040, 0xFF5050], null],
  ['colSetAmber', [0x000000, 0x1E1400, 0x3A2600, 0xFFD070, 0xB08838, 0xFFB020, 0xFFE08A, 0xFF9420, 0xFF5A20, 0xD8C040, 0xE8B070, 0xFFA060], null],
  ['colSetGreen', [0x000000, 0x04180A, 0x0A3016, 0xC8FFD0, 0x6CAA78, 0x40FF70, 0xE0FF70, 0xB8E040, 0xFF6040, 0x30D860, 0x80E8C0, 0xA0FFB0], null],
  ['colSetContrast', [0x000000, 0x101010, 0x303030, 0xFFFFFF, 0xE0E0E0, 0x00E0FF, 0xFFFF00, 0xFFB000, 0xFF4040, 0x00FF60, 0xE0B0FF, 0xFFA0D0],
    [0xFFFFFF, 0xF0F0F0, 0xD0D0D0, 0x000000, 0x303030, 0x0040A0, 0x6A4A00, 0x8A3A00, 0xB00000, 0x005A20, 0x50208A, 0x90104A]],
  ['colSetViolet', [0x05020C, 0x160C2A, 0x2A1850, 0xFFFFFF, 0xA99CC8, 0xB08CFF, 0xFFD070, 0xFF9A60, 0xFF5070, 0x50E0A0, 0xE090FF, 0xFF80C8], null],
  ['colSetPaper', null, [0xFFF6E4, 0xF2E6CC, 0xE4D2AC, 0x2A1C08, 0x6A583C, 0x1C5A78, 0x7A5400, 0x9A4600, 0xA02014, 0x2C6A20, 0x5A3A80, 0x90305A]],
];

Object.assign(CPS_TEXT.tr, {
  tabColours: 'Renkler', colIntro: 'Telsizin yeni ekranlarının renkleri (TA8BMO v2.1 ve sonrası). Bir renk seçince o ailenin bütün tonları ona uyar; resimler telsizin göstereceği gibi değişir. Kaydetmek için telsize yaz ya da .g77 indir.',
  colWhich: 'Hangi ekran', colDark: 'Koyu ekran', colLight: 'Açık ekran', colWhichHint: 'Telsizde Ekran sayfasındaki renk düzeni ve gece/gündüz ayarı ikisinden birini gösterir. Her birinin renkleri ayrıdır. A/B ekranı her zaman koyu ekranın renklerini kullanır.',
  colSets: 'Hazır takımlar', colSetNight: 'Gece kırmızısı', colSetAmber: 'Kehribar', colSetGreen: 'Yeşil ekran', colSetContrast: 'Yüksek karşıtlık', colSetViolet: 'Mor', colSetPaper: 'Kâğıt',
  colReset: 'Bu ekranı ilk hâline döndür', colOwn: 'Kendi rengi', colStandard: 'Standart',
  col_ground: 'Zemin', col_panel: 'Kutu içi', col_band: 'Başlık şeridi ve çerçeveler', col_text: 'Yazı', col_faint: 'Soluk yazı', col_blue: 'Mavi (başlık, seçili satır)', col_yellow: 'Sarı (değerler)', col_orange: 'Turuncu', col_red: 'Kırmızı (gönderme, uyarı)', col_green: 'Yeşil (sinyal, açık)', col_violet: 'Mor', col_pink: 'Pembe',
  colHard: 'Bu renkler zeminden zor ayrılır: {v}', colFull: 'Kodplugun açılış resmi alanı dolu, renklere yer kalmadı. Açılış resmini ya da sesini kaldır.',
  colSave: 'Renkleri dosyaya kaydet', colOpen: 'Dosyadan aç', colBadFile: 'Bu dosya bir renk dosyası değil.', colOpened: 'Renkler dosyadan alındı.',
  colShots: ['A/B ekranı', 'Menü', 'Ayar sayfası', 'VFO'], colOnce: 'Resimler telsizin ekranından alınmıştır; adlar ve frekanslar örnektir.',
});
Object.assign(CPS_TEXT.en, {
  tabColours: 'Colours', colIntro: 'The colours of the radio’s new screens (TA8BMO v2.1 and later). Choose one and every shade of that family follows it; the pictures change as the radio will show them. Write to the radio or save the .g77 to keep them.',
  colWhich: 'Which screen', colDark: 'Dark screen', colLight: 'Light screen', colWhichHint: 'The colour mode on the radio’s Display page and its day/night setting show one of the two. Each has its own colours. The A/B screen always uses the dark screen’s colours.',
  colSets: 'Ready sets', colSetNight: 'Night red', colSetAmber: 'Amber', colSetGreen: 'Green screen', colSetContrast: 'High contrast', colSetViolet: 'Violet', colSetPaper: 'Paper',
  colReset: 'Put this screen back as it was', colOwn: 'A colour of its own', colStandard: 'Standard',
  col_ground: 'Background', col_panel: 'Inside of boxes', col_band: 'Title band and frames', col_text: 'Text', col_faint: 'Faint text', col_blue: 'Blue (titles, chosen row)', col_yellow: 'Yellow (values)', col_orange: 'Orange', col_red: 'Red (transmitting, warnings)', col_green: 'Green (signal, on)', col_violet: 'Violet', col_pink: 'Pink',
  colHard: 'Hard to tell from the background: {v}', colFull: 'The codeplug’s space for the start picture is full, so the colours do not fit. Remove the start picture or tune.',
  colSave: 'Save the colours to a file', colOpen: 'Open from a file', colBadFile: 'This file is not a colour file.', colOpened: 'The colours were taken from the file.',
  colShots: ['A/B screen', 'Menu', 'Settings page', 'VFO'], colOnce: 'The pictures are from the radio’s own screen; names and frequencies are examples.',
});

const colParts = (c) => [(c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF];
const colHex = (c) => '#' + c.toString(16).padStart(6, '0');

// The radio's own sums ------------------------------------------------------------------------------------------------------

function colFamily(c) {
  const [r, g, b] = colParts(c), hi = Math.max(r, g, b), d = hi - Math.min(r, g, b);
  if (hi < 0x18) return 0;
  if (hi < 0x60) return d > 0x20 && b !== hi ? -1 : hi < 0x2C ? 1 : 2;
  if (d < 0x34) return hi < 0xC0 ? 4 : 3;
  let hue = hi === r ? Math.trunc(60 * (g - b) / d) : hi === g ? 120 + Math.trunc(60 * (b - r) / d) : 240 + Math.trunc(60 * (r - g) / d);
  if (hue < 0) hue += 360;
  return hue < 14 ? 8 : hue < 33 ? 7 : hue < 66 ? 6 : hue < 170 ? 9 : hue < 236 ? 5 : hue < 300 ? 10 : hue < 345 ? 11 : 8;
}

// set: a colour or null for each family
function colShown(set, onDark, otherwise, dark) {
  const f = colFamily(onDark);
  if (f < 0 || set[f] == null) return otherwise;
  const hi = Math.max(...colParts(onDark)), top = PALETTE.BRIGHT[f];
  return colParts(set[f]).reduce((c, v) => {
    if (f !== 0 && (hi < top || f < 3)) {
      v = Math.min(255, Math.trunc((dark ? v : 255 - v) * hi / top));
      if (!dark) v = 255 - v;
    }
    return c * 256 + v;
  }, 0);
}
function colOnLight(c) {
  const p = colParts(c), add = 255 - Math.max(...p) - Math.min(...p);
  return p.reduce((n, v) => n * 256 + v + add, 0);
}
const colMix = (a, b, k) => [16, 8, 0].reduce((n, s) => n * 256 + Math.trunc((((a >> s) & 0xFF) * k + ((b >> s) & 0xFF) * (16 - k)) / 16), 0);

// One colour of a picture (colourpics.js): [on a dark screen, on a light one, and with a mix: the other two and the share]
function colOfPicture(set, dark, [a, aLight, b, bLight, k]) {
  const any = set.some((c) => c != null);
  if (b == null) return colShown(set, a, dark ? a : aLight, dark);
  if (any) return colMix(colShown(set, a, dark ? a : aLight, dark), colShown(set, b, dark ? b : bLight, dark), k);
  return dark ? colMix(a, b, k) : colOnLight(colMix(a, b, k));
}

// In the codeplug -----------------------------------------------------------------------------------------------------------

const colNone = () => PALETTE.KEYS.map(() => null);
function readPalette(cp) {
  const rec = cp.customData.get(PALETTE.TYPE), out = [colNone(), colNone()];
  if (!rec || rec.length !== PALETTE.LENGTH || rec[0] !== 1 || rec[1] !== PALETTE.KEYS.length) return out;
  out.forEach((set, s) => set.forEach((_, f) => {
    if ((rec[2 + s * 2] | (rec[3 + s * 2] << 8)) >> f & 1) { const at = 6 + (s * PALETTE.KEYS.length + f) * 3; set[f] = rec[at] << 16 | rec[at + 1] << 8 | rec[at + 2]; }
  }));
  return out;
}
// false: no room for it
function writePalette(cp, sets) {
  if (!sets.some((set) => set.some((c) => c != null))) {
    if (cp.customData.delete(PALETTE.TYPE)) cp.customDirty = true;
    return true;
  }
  if (!cp.customDataFits(PALETTE.TYPE, PALETTE.LENGTH)) return false;
  const rec = new Uint8Array(PALETTE.LENGTH);
  rec[0] = 1; rec[1] = PALETTE.KEYS.length;
  sets.forEach((set, s) => set.forEach((c, f) => {
    if (c == null) return;
    rec[2 + s * 2 + (f >> 3)] |= 1 << (f & 7);
    rec.set(colParts(c), 6 + (s * PALETTE.KEYS.length + f) * 3);
  }));
  cp.setCustomData(PALETTE.TYPE, rec);
  return true;
}
const paletteFile = (sets) => JSON.stringify({ type: 'TA8BMO colours', version: 1, ...Object.fromEntries(['dark', 'light'].map((name, s) => [name, Object.fromEntries(PALETTE.KEYS.flatMap((k, f) => (sets[s][f] == null ? [] : [[k, colHex(sets[s][f])]])))])) }, null, 2);
function paletteFromFile(text) {
  let o; try { o = JSON.parse(text); } catch { return null; }
  if (!o || o.type !== 'TA8BMO colours' || o.version !== 1 || [o.dark, o.light].some((x) => x != null && typeof x !== 'object')) return null;
  const sets = ['dark', 'light'].map((name) => PALETTE.KEYS.map((k) => (o[name] && k in o[name] ? (/^#[0-9a-f]{6}$/i.test(o[name][k]) ? parseInt(o[name][k].slice(1), 16) : NaN) : null)));
  return sets.flat().some(Number.isNaN) ? null : sets;
}

// How well one stands out from the other: 1 not at all, 21 black on white (WCAG)
function colContrast(a, b) {
  const l = (c) => colParts(c).map((v) => (v / 255 <= 0.04045 ? v / 255 / 12.92 : ((v / 255 + 0.055) / 1.055) ** 2.4)).reduce((n, v, i) => n + v * [0.2126, 0.7152, 0.0722][i], 0);
  const [x, y] = [l(a), l(b)].sort((p, q) => q - p);
  return (x + 0.05) / (y + 0.05);
}

// The page ------------------------------------------------------------------------------------------------------------------

let colSide = 0; // 0 dark, 1 light: kept while the page is open
const colPictures = new Map();
function colPicture(url) { // the numbers of a picture's colours, one a dot
  if (!colPictures.has(url)) colPictures.set(url, new Promise((ok, bad) => {
    const img = new Image();
    img.onload = () => {
      const c = el('canvas', { width: img.width, height: img.height }), x = c.getContext('2d', { willReadFrequently: true });
      x.drawImage(img, 0, 0);
      const d = x.getImageData(0, 0, img.width, img.height).data, out = new Uint8Array(d.length / 4);
      for (let i = 0; i < out.length; i++) out[i] = Math.round(d[i * 4] / 4);
      ok({ width: img.width, height: img.height, dots: out });
    };
    img.onerror = bad; img.src = url;
  }));
  return colPictures.get(url);
}

function renderColours() {
  const sets = readPalette(ed.cp), status = el('p', { class: 'banner', hidden: true, 'aria-live': 'polite' });
  const standard = (f) => (colSide ? colOnLight(PALETTE.DARK[f]) : PALETTE.DARK[f]);
  const shots = COLOUR_PICTURES.map((p, i) => ({ p, canvas: el('canvas', { width: 160, height: 128, role: 'img', 'aria-label': t('colShots')[i] }) }));
  const rows = [], sides = [];

  const paint = () => {
    const set = sets[colSide], dark = !colSide;
    for (const { p, canvas } of shots) {
      const same = p.length < 2, side = p[same ? 0 : colSide]; // the A/B screen has the dark colours on both
      colPicture(side.url).then((pic) => {
        if (set !== sets[colSide]) return; // the other screen was chosen meanwhile
        const rgb = side.colours.map((c) => colParts(colOfPicture(same ? sets[0] : set, same || dark, c))), x = canvas.getContext('2d'), d = x.createImageData(pic.width, pic.height);
        pic.dots.forEach((n, i) => { const c = rgb[n] || [255, 0, 255]; d.data.set([c[0], c[1], c[2], 255], i * 4); });
        x.putImageData(d, 0, 0);
      });
    }
    rows.forEach((r, f) => { r.input.value = colHex(set[f] ?? standard(f)); r.back.hidden = set[f] == null; r.node.classList.toggle('own', set[f] != null); });
    sides.forEach((b, s) => b.setAttribute('aria-pressed', String(s === colSide)));
    const ground = set[0] ?? standard(0), hard = PALETTE.KEYS.map((k, f) => [k, f]).filter(([, f]) => f > 2 && (set[f] != null || set[0] != null) && colContrast(set[f] ?? standard(f), ground) < 3);
    banner(status, hard.length ? 'warn' : '', hard.length ? t('colHard', { v: hard.map(([k]) => t('col_' + k)).join(', ') }) : '');
  };
  const keep = () => {
    endBulkUndo();
    const ok = writePalette(ed.cp, sets);
    markDirty(); paint();
    if (!ok) banner(status, 'error', t('colFull'));
  };

  PALETTE.KEYS.forEach((key, f) => {
    const input = el('input', { type: 'color', 'data-colour': key }), back = el('button', { type: 'button', class: 'mini', text: t('colStandard'), onclick: () => { sets[colSide][f] = null; keep(); input.focus(); } });
    input.addEventListener('input', () => { sets[colSide][f] = parseInt(input.value.slice(1), 16); keep(); });
    rows[f] = { input, back, node: el('div', { class: 'col-row' }, el('label', {}, input, el('span', { text: t('col_' + key) })), back) };
  });
  ['colDark', 'colLight'].forEach((k, s) => { sides[s] = el('button', { type: 'button', class: 'mini', text: t(k), onclick: () => { colSide = s; drawSets(); paint(); } }); });

  const ready = el('div', { class: 'col-buttons' });
  const drawSets = () => ready.replaceChildren(...PALETTE_SETS.filter((s) => s[1 + colSide]).map((s) => el('button', { type: 'button', class: 'mini col-set', onclick: () => { sets[colSide] = [...s[1 + colSide]]; keep(); } },
    el('i', { style: 'background:linear-gradient(90deg,' + [0, 2, 5, 6, 3].map((f, i) => colHex(s[1 + colSide][f]) + ' ' + i * 20 + '% ' + (i + 1) * 20 + '%').join(',') + ')' }), el('span', { text: t(s[0]) }))));
  drawSets();

  const file = el('input', { type: 'file', accept: '.json,application/json', hidden: true });
  file.addEventListener('change', async () => {
    const got = file.files[0] && paletteFromFile(await file.files[0].text());
    file.value = '';
    if (!got) { banner(status, 'error', t('colBadFile')); return; }
    got.forEach((set, s) => { sets[s] = set; });
    keep();
    if (status.hidden) banner(status, 'ok', t('colOpened'));
  });

  const old = el('p', { class: 'banner warn', text: t('nsOld'), hidden: !(cps.link && cps.info && !(cps.info.features & CPS_FEATURE_NEW_SETTINGS)) });
  const page = el('div', { class: 'col-page' },
    el('p', { class: 'hint col-intro', text: t('colIntro') }), old,
    el('section', { class: 'radio-card col-choose' },
      el('h3', { text: t('colWhich') }), el('div', { class: 'col-buttons', role: 'group', 'aria-label': t('colWhich') }, ...sides), el('p', { class: 'hint', text: t('colWhichHint') }),
      el('h3', { text: t('colSets') }), ready,
      el('div', { class: 'col-rows' }, ...rows.map((r) => r.node)), status,
      el('div', { class: 'col-buttons' },
        el('button', { type: 'button', class: 'mini', text: t('colReset'), onclick: () => { sets[colSide] = colNone(); keep(); } }),
        el('button', { type: 'button', class: 'mini', text: t('colSave'), onclick: () => downloadBytes(new TextEncoder().encode(paletteFile(sets)), 'ta8bmo_colours.json', 'application/json') }),
        el('button', { type: 'button', class: 'mini', text: t('colOpen'), onclick: () => file.click() }), file)),
    el('div', { class: 'col-shots' }, ...shots.map(({ canvas }, i) => el('figure', {}, canvas, el('figcaption', { text: t('colShots')[i] }))), el('p', { class: 'hint', text: t('colOnce') })));
  paint();
  return page;
}
