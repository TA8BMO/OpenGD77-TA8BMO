// The editor's tools for putting things in order: channels, zones, contacts and TG lists moved to another number, copied and
// pasted (into another .g77 file too), added to a zone or a TG list from the table, and the two-pane window for the members of a
// zone or a list. A number that changes is changed everywhere it is used.
'use strict';

Object.assign(CPS_TEXT.tr, {
  arCopy: 'Kopyala', arPaste: 'Yapıştır ({n})', arUp: 'Bir yukarı', arDown: 'Bir aşağı', arMove: 'Şu numaraya taşı', arMoveNo: 'Yeni numara',
  arMoveHint: 'Taşımak için tablo numaraya göre sıralı ve süzgeçsiz olmalı.', arToZone: 'Bölgeye ekle…', arToTgList: 'TG listesine ekle…', arNewZone: '+ Yeni bölge', arNewTgList: '+ Yeni TG listesi',
  arCopied: '{n} kayıt kopyalandı. Yapıştır düğmesi (Ctrl+V) bunların kopyasını ekler; başka bir .g77 dosyası açıp oraya da yapıştırabilirsin.',
  arPasted: '{n} kayıt yapıştırıldı.', arMoved: '{n} kayıt taşındı. Bölgelerdeki ve ayarlardaki numaraları da değişti.', arAdded: '{n} kayıt “{name}” içine eklendi.', arAlready: 'Seçilenlerin hepsi zaten “{name}” içinde.',
  arFull: '{n} kayıt için yer yok.', arListFull: '“{name}” doldu: {n} kayıt eklenmedi (en çok {max}).', arLost: '{n} kanalın kişi, TG listesi ya da APRS profili bu kodpluga sığmadı, boş bırakıldı.', arNoRoom: 'Yer yok, hiçbir şey değişmedi.',
  arUndo: 'Geri al', arUndone: 'Geri alındı.', arBadNumber: '1 ile {max} arasında bir numara yaz.', arAll: 'Bütün kayıtlar', arFind: 'Ara', arAddPicked: 'Seçilenleri ekle', arRemovePicked: 'Seçilenleri çıkar', arAdd: 'Ekle', arTake: 'Çıkar', arDrag: 'Sürükleyip yerini değiştir',
  arInZone: 'Bölgedekiler', arInList: 'Listedekiler', arSort: 'Sırala…', arSortName: 'Ada göre', arSortNumber: 'Numaraya göre', arSortFreq: 'Frekansa göre', arSortId: 'ID’ye göre', arNone: 'Boş', arPaneHint: 'Telsizde bu sırayla görünür.',
});
Object.assign(CPS_TEXT.en, {
  arCopy: 'Copy', arPaste: 'Paste ({n})', arUp: 'One up', arDown: 'One down', arMove: 'Move to number', arMoveNo: 'New number',
  arMoveHint: 'To move, sort the table by number and clear the filters.', arToZone: 'Add to a zone…', arToTgList: 'Add to a TG list…', arNewZone: '+ New zone', arNewTgList: '+ New TG list',
  arCopied: '{n} records copied. The Paste button (Ctrl+V) adds copies of them; you can also open another .g77 file and paste them there.',
  arPasted: '{n} records pasted.', arMoved: '{n} records moved. Their numbers in the zones and settings were changed as well.', arAdded: '{n} records added to “{name}”.', arAlready: 'All of these are in “{name}” already.',
  arFull: 'No room for {n} records.', arListFull: '“{name}” is full: {n} records were not added ({max} at most).', arLost: 'The contact, TG list or APRS profile of {n} channels did not fit in this codeplug and was left empty.', arNoRoom: 'No room, nothing was changed.',
  arUndo: 'Undo', arUndone: 'Undone.', arBadNumber: 'Type a number from 1 to {max}.', arAll: 'All records', arFind: 'Search', arAddPicked: 'Add the selected', arRemovePicked: 'Remove the selected', arAdd: 'Add', arTake: 'Remove', arDrag: 'Drag to another place',
  arInZone: 'In the zone', arInList: 'In the list', arSort: 'Sort…', arSortName: 'By name', arSortNumber: 'By number', arSortFreq: 'By frequency', arSortId: 'By ID', arNone: 'Empty', arPaneHint: 'The radio shows them in this order.',
});

const AR_MAX = { channels: M.CH_MAX, zones: M.ZONE_MAX, contacts: M.CONTACT_MAX, tgLists: M.TGL_MAX };

// Moving --------------------------------------------------------------------------------------------------------------------

// The records change places among the numbers in use, so nothing runs out of numbers and no gap moves. target: a number, or
// 'up' / 'down' for one place. Returns old number → new number for all of them, or null when nothing would change
function arrangeOrder(numbers, picked, target) {
  const slots = [...numbers].sort((a, b) => a - b), chosen = new Set(picked);
  let order = slots.slice();
  if (target === 'up' || target === 'down') {
    if (target === 'down') order.reverse();
    for (let i = 1; i < order.length; i++) if (chosen.has(order[i]) && !chosen.has(order[i - 1])) [order[i - 1], order[i]] = [order[i], order[i - 1]];
    if (target === 'down') order.reverse();
  } else {
    const block = slots.filter((n) => chosen.has(n)), rest = slots.filter((n) => !chosen.has(n));
    let at = slots.findIndex((n) => n >= target);
    at = Math.min(at < 0 ? slots.length : at, rest.length);
    order = [...rest.slice(0, at), ...block, ...rest.slice(at)];
  }
  return order.every((n, i) => n === slots[i]) ? null : new Map(order.map((n, i) => [n, slots[i]]));
}

function renumber(cp, kind, map) {
  const to = (n) => map.get(n) ?? n;
  const list = (item, key) => { if (item[key].some((n) => to(n) !== n)) { item[key] = item[key].map(to); item.dirty = true; } };
  const items = [...cp[kind].values()];
  for (const item of items) if (to(item.number) !== item.number) { item.number = to(item.number); item.dirty = true; }
  cp[kind] = new Map(items.sort((a, b) => a.number - b.number).map((item) => [item.number, item]));
  if (kind === 'channels') {
    for (const z of cp.zones.values()) list(z, 'channels');
    cp.repointChannels(to);
  } else if (kind === 'contacts') {
    for (const l of cp.tgLists.values()) list(l, 'contacts');
    for (const ch of cp.channels.values()) if (ch.contact && to(ch.contact) !== ch.contact) { ch.contact = to(ch.contact); ch.dirty = true; }
    cp.repointVfo('contact', to);
  } else if (kind === 'tgLists') {
    for (const ch of cp.channels.values()) if (ch.tgList && to(ch.tgList) !== ch.tgList) { ch.tgList = to(ch.tgList); ch.dirty = true; }
    cp.repointVfo('tgList', to);
  }
}

// Copying -------------------------------------------------------------------------------------------------------------------

const arChannelKey = (c) => [c.name, c.rxHz, c.txHz, c.mode].join('|');
const arContactKey = (c) => c.id + '|' + c.callType;

// A copy with its bytes up to date, and copies of what it points to: it can be pasted when the codeplug it came from is gone
function takeCopy(cp, kind, item) {
  const c = { ...item, raw: item.raw.slice() };
  const all = (map, numbers, k) => numbers.map((n) => map.get(n)).filter(Boolean).map((x) => takeCopy(cp, k, x));
  if (kind === 'channels') {
    c.modeSettings = { ...item.modeSettings };
    if (item.dirty) encodeChannel(c);
    c.links = { contact: all(cp.contacts, [c.contact], 'contacts')[0], tgList: all(cp.tgLists, [c.tgList], 'tgLists')[0] };
    const profile = cp.aprsProfiles.get(c.aprsConfigIndex);
    if (profile) { const p = { ...profile, raw: profile.raw.slice() }; if (profile.dirty) encodeAprsProfile(p); c.links.aprs = p; }
  } else if (kind === 'contacts') { if (item.dirty) encodeContact(c); } else c.links = kind === 'zones' ? all(cp.channels, item.channels, 'channels') : all(cp.contacts, item.contacts, 'contacts');
  return c;
}

function freeName(map, name) {
  const used = new Set([...map.values()].map((x) => x.name));
  for (let k = 2, n = name; ; k++) { if (!used.has(n)) return n; const end = ' ' + k; n = name.slice(0, 16 - end.length).trimEnd() + end; }
}
// The record of this codeplug that is the same as the copy, under its own number first
function sameRecord(map, copy, key) {
  const own = map.get(copy.number);
  if (own && key(own) === key(copy)) return own.number;
  for (const x of map.values()) if (key(x) === key(copy)) return x.number;
  return 0;
}

function pasteContact(cp, c, always) {
  const same = always ? 0 : sameRecord(cp.contacts, c, arContactKey);
  if (same) return same;
  const n = cp.freeNumber(cp.contacts, M.CONTACT_MAX);
  if (!n) return 0;
  cp.contacts.set(n, Object.assign(decodeContact(c.raw.slice(), n), { name: always ? freeName(cp.contacts, c.name) : c.name, dirty: true }));
  cp.removed.contacts.delete(n);
  return n;
}
function pasteTgList(cp, l, always) {
  const same = always ? 0 : sameRecord(cp.tgLists, l, (x) => x.name);
  if (same) return same;
  const n = cp.freeNumber(cp.tgLists, M.TGL_MAX);
  if (!n) return 0;
  const contacts = [...new Set(l.links.map((c) => pasteContact(cp, c)).filter(Boolean))];
  cp.tgLists.set(n, { number: n, raw: new Uint8Array(M.TGL_SIZE), name: freeName(cp.tgLists, l.name), contacts, dirty: true });
  cp.removed.tgLists.delete(n);
  return n;
}
function pasteAprs(cp, p) {
  const same = sameRecord(cp.aprsProfiles, p, (x) => x.name + '|' + x.ssid);
  const n = cp.aprsProfiles.size + 1;
  if (same || n > M.APRS_MAX) return same;
  cp.saveAprsProfile(decodeAprsProfile(p.raw.slice(), n));
  return n;
}
function pasteChannel(cp, c, notes) {
  const n = cp.freeNumber(cp.channels, M.CH_MAX);
  if (!n) return 0;
  const ch = decodeChannel(c.raw.slice(), n), links = c.links;
  ch.name = freeName(cp.channels, c.name);
  ch.contact = links.contact ? pasteContact(cp, links.contact) : 0;
  ch.tgList = links.tgList ? pasteTgList(cp, links.tgList) : 0;
  ch.aprsConfigIndex = links.aprs ? pasteAprs(cp, links.aprs) : 0;
  if ((links.contact && !ch.contact) || (links.tgList && !ch.tgList) || (links.aprs && !ch.aprsConfigIndex)) notes.lost++;
  ch.dirty = true;
  cp.channels.set(n, ch); cp.removed.channels.delete(n);
  return n;
}
function pasteZone(cp, z, notes) {
  const n = cp.freeNumber(cp.zones, M.ZONE_MAX);
  if (!n) return 0;
  const channels = [];
  for (const c of z.links) {
    const at = sameRecord(cp.channels, c, arChannelKey) || pasteChannel(cp, c, notes);
    if (!at) notes.full++; else if (!channels.includes(at)) channels.push(at);
  }
  cp.zones.set(n, { number: n, raw: new Uint8Array(M.ZONE_SIZE), name: freeName(cp.zones, z.name), channels, dirty: true });
  cp.removed.zones.delete(n);
  return n;
}
// Returns the new numbers; notes.full: how many had no room, notes.lost: channels that lost a contact, a TG list or a profile
function pasteCopies(cp, kind, copies, notes) {
  const put = { channels: pasteChannel, zones: pasteZone, contacts: (p, c) => pasteContact(p, c, true), tgLists: (p, l) => pasteTgList(p, l, true) }[kind];
  const out = [];
  for (const c of copies) { const n = put(cp, c, notes); if (n) out.push(n); else notes.full++; }
  return out;
}
// Members put at the end of a zone or a TG list. Returns how many were added; notes.listFull: how many did not fit
function addMembers(cp, kind, number, members, notes) {
  const item = cp[kind].get(number), key = kind === 'zones' ? 'channels' : 'contacts', max = kind === 'zones' ? M.ZONE_CH_MAX : M.TGL_CONTACT_MAX;
  const fresh = members.filter((n) => !item[key].includes(n)), fit = fresh.slice(0, Math.max(0, max - item[key].length));
  if (fit.length) { item[key] = [...item[key], ...fit]; item.dirty = true; }
  notes.listFull = fresh.length - fit.length;
  return fit.length;
}

// The callsign a D-STAR channel's name has for the repeater, as the radio finds it (rfDstar.c dstar_rpt_call()): the first word of
// 4 to 7 letters and digits, with a digit, that ends with a letter
function dstarCallInName(name) {
  return name.split(/[^A-Za-z0-9]+/).map((w) => w.toUpperCase()).find((w) => w.length >= 4 && w.length <= 7 && /\d/.test(w) && /[A-Z]$/.test(w)) || '';
}

// On the page ---------------------------------------------------------------------------------------------------------------

let arClip = null; // { kind, items }: kept when another file is opened

// Done in a copy of the codeplug, so the one before it stays whole for the undo. work(copy): { select, text, warn } or null: nothing
function arrangeChange(work) {
  const before = ed.cp, after = new Codeplug(before.toImage()), done = work(after), box = $('bulkStatus');
  if (!done) return;
  banner($('csvStatus'), '', ''); // an undo of an earlier import would drop this change
  if (!done.select) { banner(box, 'warn', done.text); return; }
  ed.cp = after;
  ed.selected = new Set(done.select);
  banner(box, done.warn ? 'warn' : 'ok', [done.text, done.warn].filter(Boolean).join('\n'));
  const undo = el('button', { type: 'button', class: 'secondary', text: t('arUndo') });
  undo.addEventListener('click', () => { ed.cp = before; ed.selected.clear(); banner(box, '', t('arUndone')); editorRender(); });
  box.append(document.createElement('br'), undo);
  editorRender();
}
const arWarnings = (notes, name, max) => [notes.full ? t('arFull', { n: notes.full }) : '', notes.lost ? t('arLost', { n: notes.lost }) : '', notes.listFull ? t('arListFull', { n: notes.listFull, name, max }) : ''].filter(Boolean).join('\n');
const arPicked = () => [...ed.selected].filter((n) => ed.cp[ed.tab].has(n)).sort((a, b) => a - b);

function arCopyPicked() {
  const numbers = arPicked();
  if (!numbers.length || ed.cp.legacyZones) return;
  arClip = { kind: ed.tab, items: numbers.map((n) => takeCopy(ed.cp, ed.tab, ed.cp[ed.tab].get(n))) };
  banner($('bulkStatus'), 'ok', t('arCopied', { n: numbers.length }));
  renderTable();
}
function arPaste() {
  if (!arClip || arClip.kind !== ed.tab || ed.cp.legacyZones) return;
  const zone = ed.tab === 'channels' ? Number($('edZone').value) : 0;
  arrangeChange((cp) => {
    const notes = { full: 0, lost: 0, listFull: 0 }, select = pasteCopies(cp, arClip.kind, arClip.items, notes);
    if (!select.length) return { text: t('arNoRoom') };
    if (zone && cp.zones.has(zone)) addMembers(cp, 'zones', zone, select, notes);
    return { select, text: t('arPasted', { n: select.length }), warn: arWarnings(notes, zone && cp.zones.get(zone)?.name, M.ZONE_CH_MAX) };
  });
}
function arMoveTo(target) {
  const kind = ed.tab, numbers = arPicked();
  if (!numbers.length || ed.cp.legacyZones) return;
  if (typeof target === 'number' && !(Number.isInteger(target) && target >= 1 && target <= AR_MAX[kind])) { banner($('bulkStatus'), 'error', t('arBadNumber', { max: AR_MAX[kind] })); return; }
  const map = arrangeOrder(ed.cp[kind].keys(), numbers, target);
  if (map) arrangeChange((cp) => { renumber(cp, kind, map); return { select: numbers.map((n) => map.get(n)), text: t('arMoved', { n: numbers.length }) }; });
}
function arAddTo(value) {
  const kind = ed.tab === 'channels' ? 'zones' : 'tgLists', numbers = arPicked();
  if (!value || !numbers.length) return;
  arrangeChange((cp) => {
    const item = value === 'new' ? (kind === 'zones' ? cp.addZone() : cp.addTgList()) : cp[kind].get(Number(value)), notes = {};
    if (!item) return { text: t('arNoRoom') };
    if (value === 'new') item.name = freeName(new Map([...cp[kind]].filter(([n]) => n !== item.number)), item.name);
    const n = addMembers(cp, kind, item.number, numbers, notes), warn = arWarnings(notes, item.name, kind === 'zones' ? M.ZONE_CH_MAX : M.TGL_CONTACT_MAX);
    return n ? { select: numbers, text: t('arAdded', { n, name: item.name }), warn } : { text: warn || t('arAlready', { name: item.name }) };
  });
}

// The buttons after "Delete" in the bar over the table; updateBulk() shows them while something is selected
function arrangeButtons() {
  const number = el('input', { type: 'number', min: '1', max: String(AR_MAX[ed.tab]), 'aria-label': t('arMoveNo'), placeholder: 'No' });
  const button = (text, onclick, more) => el('button', { type: 'button', class: 'secondary', text, onclick, ...more });
  number.addEventListener('keydown', (e) => { if (e.key === 'Enter') { e.preventDefault(); arMoveTo(Number(number.value)); } });
  const inOrder = ed.sort === 0 && ed.direction > 0 && ed.shown.length === ed.cp[ed.tab].size;
  const move = inOrder ? [button('▲', () => arMoveTo('up'), { title: t('arUp'), 'aria-label': t('arUp') }), button('▼', () => arMoveTo('down'), { title: t('arDown'), 'aria-label': t('arDown') }),
    number, button(t('arMove'), () => arMoveTo(Number(number.value)))] : [el('small', { class: 'hint', text: t('arMoveHint') })];
  const parts = [button(t('arCopy'), arCopyPicked), el('span', { class: 'ar-move' }, ...move)];
  if (ed.tab === 'channels' || ed.tab === 'contacts') {
    const zones = ed.tab === 'channels';
    const to = select([['', t(zones ? 'arToZone' : 'arToTgList')], ...[...ed.cp[zones ? 'zones' : 'tgLists'].values()].map((z) => [z.number, z.name]), ['new', t(zones ? 'arNewZone' : 'arNewTgList')]], '');
    to.setAttribute('aria-label', t(zones ? 'arToZone' : 'arToTgList'));
    to.addEventListener('change', () => { const v = to.value; to.value = ''; arAddTo(v); });
    parts.push(to);
  }
  const box = el('span', { id: 'arPicked', class: 'ar-tools' }, ...parts);
  return [box, arClip && arClip.kind === ed.tab ? button(t('arPaste', { n: arClip.items.length }), arPaste, { id: 'arPaste' }) : null];
}

document.addEventListener('keydown', (e) => {
  if (!(e.ctrlKey || e.metaKey) || e.altKey || e.shiftKey || !ed.cp || $('viewEditor').hidden || $('editDialog').open || !AR_MAX[ed.tab]) return;
  if (e.target.matches('input:not([type=checkbox]),textarea,select,[contenteditable]')) return;
  const key = e.key.toLowerCase();
  if (key === 'c' && arPicked().length && getSelection().isCollapsed) { e.preventDefault(); arCopyPicked(); }
  if (key === 'v' && arClip && arClip.kind === ed.tab) { e.preventDefault(); arPaste(); }
});

// The members of a zone (channels, 80) or a TG list (contacts, 32): all records on the left, the members in their order on the right
function membersPanes(source, start, max, isZone) {
  let members = start.slice(), dragged = null, last = null;
  const picked = [new Set(), new Set()]; // left: numbers, right: numbers
  const fold = (s) => s.toLowerCase().replace(/[ıİ]/g, 'i').normalize('NFD').replace(/[̀-ͯ]/g, '').replace(/,/g, '.');
  const label = (n) => { const v = source.get(n); return v ? [v.name, isZone ? (v.mode ? CHANNEL_MODES[v.mode] : 'FM') + ' · ' + mhz(v.rxHz) : String(v.id)] : ['#' + n, '?']; };
  const find = el('input', { type: 'search', autocomplete: 'off', placeholder: t('arFind'), 'aria-label': t('arFind') });
  const left = el('ul', { class: 'pane-list' }), right = el('ol', { class: 'pane-list' });
  const count = el('b'), addPicked = el('button', { type: 'button', class: 'secondary' }), removePicked = el('button', { type: 'button', class: 'secondary' });
  const sort = select([['', t('arSort')], ['name', t('arSortName')], ['number', t('arSortNumber')], ['value', t(isZone ? 'arSortFreq' : 'arSortId')]], '');
  sort.setAttribute('aria-label', t('arSort'));

  const add = (numbers, at = members.length) => {
    const fresh = numbers.filter((n) => !members.includes(n)).slice(0, max - members.length);
    members.splice(at, 0, ...fresh);
    picked[0].clear(); draw();
  };
  const take = (numbers) => { members = members.filter((n) => !numbers.includes(n)); picked[1].clear(); draw(); };
  const shift = (i, by) => { const j = i + by; if (j < 0 || j >= members.length) return; [members[i], members[j]] = [members[j], members[i]]; draw(); right.children[j]?.querySelector(by < 0 ? '.up' : '.down').focus(); };
  const pick = (side, numbers, n, e) => {
    const from = e.shiftKey && last?.side === side ? numbers.indexOf(last.n) : -1, to = numbers.indexOf(n), on = e.target.checked;
    for (const x of from < 0 ? [n] : numbers.slice(Math.min(from, to), Math.max(from, to) + 1)) { if (on) picked[side].add(x); else picked[side].delete(x); }
    last = { side, n };
    marks();
  };
  const row = (side, n, i, numbers) => {
    const [name, more] = label(n), box = el('input', { type: 'checkbox', 'data-n': String(n), onclick: (e) => pick(side, numbers, n, e) });
    const mini = (text, title, cls, onclick) => el('button', { type: 'button', class: 'mini ' + cls, text, title, 'aria-label': title + ' · ' + name, onclick });
    const li = el('li', { draggable: 'true', title: side ? t('arDrag') : null }, el('label', null, box, el('span', { class: 'grow' }, el('b', { text: name }), el('small', { text: more }))),
      ...(side ? [mini('▲', t('up'), 'up', () => shift(i, -1)), mini('▼', t('down'), 'down', () => shift(i, 1)), mini('✕', t('arTake'), 'out', () => take([n]))] : [mini('+', t('arAdd'), 'in', () => add([n]))]));
    if (!side) li.addEventListener('dblclick', (e) => { if (!e.target.closest('button,input')) add([n]); });
    li.addEventListener('dragstart', (e) => { dragged = { side, numbers: picked[side].has(n) ? numbers.filter((x) => picked[side].has(x)) : [n] }; e.dataTransfer.effectAllowed = 'move'; e.dataTransfer.setData('text/plain', name); });
    li.addEventListener('dragend', () => { dragged = null; mark(null); });
    return li;
  };
  const mark = (li) => { for (const x of right.children) x.classList.toggle('drop', x === li); };
  const drop = (e, i) => {
    if (!dragged) return;
    e.preventDefault(); e.stopPropagation();
    const { side, numbers } = dragged; dragged = null; mark(null);
    if (side) {
      const before = members.slice(0, i).filter((n) => !numbers.includes(n)).length, rest = members.filter((n) => !numbers.includes(n));
      members = [...rest.slice(0, before), ...numbers, ...rest.slice(before)]; draw();
    } else add(numbers, i);
  };
  right.addEventListener('dragover', (e) => { if (dragged) { e.preventDefault(); mark(e.target.closest('li')); } });
  right.addEventListener('drop', (e) => { const li = e.target.closest('li'); drop(e, li && right.contains(li) ? [...right.children].indexOf(li) : members.length); });
  left.addEventListener('dragover', (e) => { if (dragged?.side) e.preventDefault(); });
  left.addEventListener('drop', (e) => { if (dragged?.side) { e.preventDefault(); const { numbers } = dragged; dragged = null; take(numbers); } });

  const marks = () => {
    [[left, 0], [right, 1]].forEach(([ul, side]) => ul.querySelectorAll('[data-n]').forEach((b) => { b.checked = picked[side].has(Number(b.dataset.n)); b.closest('li').classList.toggle('on', b.checked); }));
    addPicked.textContent = t('arAddPicked') + (picked[0].size ? ' (' + picked[0].size + ')' : ''); addPicked.disabled = !picked[0].size || members.length >= max;
    removePicked.textContent = t('arRemovePicked') + (picked[1].size ? ' (' + picked[1].size + ')' : ''); removePicked.disabled = !picked[1].size;
    count.textContent = members.length + ' / ' + max; count.className = members.length >= max ? 'full' : '';
  };
  const draw = () => {
    const q = fold(find.value.trim()), inside = new Set(members), place = [left.scrollTop, right.scrollTop];
    const free = [...source.values()].filter((v) => !inside.has(v.number) && (!q || fold(v.number + ' ' + label(v.number).join(' ')).includes(q))).sort((a, b) => a.number - b.number).map((v) => v.number);
    for (const n of picked[0]) if (!free.includes(n)) picked[0].delete(n);
    for (const n of picked[1]) if (!inside.has(n)) picked[1].delete(n);
    const none = () => el('li', { class: 'none', text: t('arNone') });
    left.replaceChildren(...(free.length ? free.map((n, i) => row(0, n, i, free)) : [none()]));
    right.replaceChildren(...(members.length ? members.map((n, i) => row(1, n, i, members)) : [none()]));
    if (members.length >= max) left.querySelectorAll('.in').forEach((b) => { b.disabled = true; });
    [left.scrollTop, right.scrollTop] = place;
    marks();
  };
  find.addEventListener('input', draw);
  find.addEventListener('keydown', (e) => { if (e.key === 'Enter') e.preventDefault(); }); // it would close the window
  addPicked.addEventListener('click', () => add([...source.keys()].sort((a, b) => a - b).filter((n) => picked[0].has(n))));
  removePicked.addEventListener('click', () => take([...picked[1]]));
  sort.addEventListener('change', () => {
    const by = sort.value; sort.value = '';
    if (!by) return;
    const value = (n) => { const v = source.get(n) || {}; return by === 'name' ? v.name || '' : by === 'number' ? n : (isZone ? v.rxHz : v.id) || 0; }, words = new Intl.Collator(cps.lang, { numeric: true, sensitivity: 'base' });
    members = members.map((n, i) => [n, i]).sort(([a, i], [b, j]) => (by === 'name' ? words.compare(value(a), value(b)) : value(a) - value(b)) || i - j).map(([n]) => n);
    draw();
  });
  draw();
  const node = el('div', { class: 'panes' },
    el('section', { class: 'pane' }, el('header', null, el('span', { text: t('arAll') }), find), left, el('footer', null, addPicked)),
    el('section', { class: 'pane' }, el('header', null, el('span', { text: t(isZone ? 'arInZone' : 'arInList') }), count, sort), right, el('footer', null, removePicked, el('small', { class: 'hint', text: t('arPaneHint') }))));
  return { node, read: () => members };
}
