// The frame of the Web CPS: the menu on the left, which page is open, and the bar at the top. The pages themselves are made elsewhere
// (editor.js, newset.js, colours.js, extras.js, radiomem.js). Loaded last.
'use strict';

Object.assign(CPS_TEXT.tr, {
  barRead: 'Telsizden oku', barOpen: 'Dosya aç', msgClose: 'Kapat', sidePick: 'Sayfa',
  grpCodeplug: 'Kodplug', grpSettings: 'Ayarlar', grpRadio: 'Telsizin belleği',
  viewGeneral: 'Kimlik ve özet', toolRpt: 'Yakındaki röleler', toolLog: 'Çağrı kaydı', toolClock: 'Saat ve ekran',
  stateOff: 'Telsiz bağlı değil', stateBusy: 'Telsizle çalışılıyor…',
  startTitle: 'Kodplug düzenle', startLead: 'Kanalları, bölgeleri ve kişileri burada düzenleyin, sonra telsize yazın.',
  startRadio: 'Telsizden oku', startFile: 'Dosyadan aç', startDrop: 'Dosyayı bu sayfaya sürükleyip bırakabilirsiniz.',
  genFile: 'Açık kodplug', genRadio: 'Bağlı telsiz', genBackup: 'Kodplug\'ın okunduğu ya da açıldığı andaki hâli; düzenlemeleriniz içinde değildir.',
});
Object.assign(CPS_TEXT.en, {
  barRead: 'Read from radio', barOpen: 'Open file', msgClose: 'Close', sidePick: 'Page',
  grpCodeplug: 'Codeplug', grpSettings: 'Settings', grpRadio: 'In the radio',
  viewGeneral: 'Identity and summary', toolRpt: 'Repeaters nearby', toolLog: 'Call log', toolClock: 'Clock and screen',
  stateOff: 'No radio connected', stateBusy: 'Working with the radio…',
  startTitle: 'Edit a codeplug', startLead: 'Edit channels, zones and contacts here, then write them to the radio.',
  startRadio: 'Read from the radio', startFile: 'Open a file', startDrop: 'You can also drop the file on this page.',
  genFile: 'Open codeplug', genRadio: 'Connected radio', genBackup: 'The codeplug as it was read or opened, without your changes.',
});

const shell = { view: 'start' }; // 'start', a table or settings page of the editor (data-tab), or a page of its own (data-tool)
const sideButtons = () => [...document.querySelectorAll('.side button')];
const sideName = (b) => b.dataset.tab || b.dataset.tool;

function showView(name) {
  shell.view = name;
  const tab = !!document.querySelector('.side [data-tab="' + name + '"]');
  const page = tab ? 'editor' : name === 'start' || name === 'general' ? name : 'tools';
  document.querySelectorAll('.view').forEach((v) => { v.hidden = v.dataset.view !== page; });
  document.querySelectorAll('[data-tool-page]').forEach((s) => { s.hidden = s.dataset.toolPage !== name; });
  shellState();
  document.querySelector('.shell > main').scrollTop = 0;
  window.scrollTo(0, 0);
}

// What is open, what can be done now, and the one button that is the next step
function shellState() {
  const open = !!ed.cp, changed = open && ed.cp.dirty;
  for (const b of sideButtons()) {
    b.disabled = !open && !(b.dataset.tool && b.dataset.tool !== 'general');
    if (sideName(b) === shell.view) b.setAttribute('aria-current', 'page'); else b.removeAttribute('aria-current');
  }
  const pick = $('sidePick');
  for (const o of pick.options) o.disabled = !o.value || document.querySelector('.side button[data-tab="' + o.value + '"],.side button[data-tool="' + o.value + '"]').disabled;
  pick.value = shell.view === 'start' ? '' : shell.view;
  const heading = document.querySelector('.side [data-tool="' + shell.view + '"] [data-i18n]');
  if (heading) $('toolHeading').textContent = heading.textContent;

  $('radioState').textContent = cps.busy ? t('stateBusy') : cps.info ? cps.info.radioName : t('stateOff');
  $('radioState').className = 'radio-state' + (cps.busy ? ' busy' : cps.info ? ' on' : '');
  const next = !$('restoreBtn').hidden ? 'restoreBtn' : !cps.link ? (open && !changed ? '' : 'connectBtn') : !open ? 'readBtn' : changed ? 'writeBtn' : '';
  for (const id of ['connectBtn', 'readBtn', 'writeBtn', 'restoreBtn']) $(id).className = id === next ? 'primary' : 'secondary';
  $('startRadioBtn').textContent = t(cps.link ? 'barRead' : 'connectBtn');
  $('startRadioBtn').disabled = cps.busy || $('connectBtn').disabled;
  $('noRadio').hidden = !!cps.info;
  for (const id of ['edSaveBtn', 'edCsv', 'edDirty']) $(id).hidden = !open;
}

// A codeplug was read or opened
function shellLoaded() {
  if (shell.view === 'start') showView(ed.tab); else shellState();
}

function shellTexts() {
  document.querySelectorAll('[data-i18n-label]').forEach((e) => { e.setAttribute('aria-label', t(e.dataset.i18nLabel)); });
  $('sidePick').replaceChildren(el('option', { value: '', text: t('startTitle') }), ...[...document.querySelectorAll('.side section')].map((s) =>
    el('optgroup', { label: s.querySelector('h2').textContent }, ...[...s.querySelectorAll('button')].map((b) => el('option', { value: sideName(b), text: b.querySelector('[data-i18n]').textContent })))));
  shellState();
}

(function () {
  for (const b of sideButtons()) {
    if (b.dataset.tool) b.prepend(icon(b.dataset.tool));
    b.addEventListener('click', () => showView(sideName(b))); // after editor.js, which draws a tab's page
  }
  $('sidePick').addEventListener('change', (e) => sideButtons().find((b) => sideName(b) === e.target.value)?.click());
  $('startRadioBtn').addEventListener('click', () => $(cps.link ? 'readBtn' : 'connectBtn').click());
  $('startFileBtn').addEventListener('click', () => $('openBtn').click());
  document.querySelectorAll('.msg-close').forEach((b) => b.addEventListener('click', () => banner(b.previousElementSibling, '', '')));

  // A .g77 dropped anywhere on the page, as if chosen with "Open file". What is not saved is asked about first.
  document.addEventListener('dragover', (e) => { if (e.dataTransfer?.types.includes('Files')) e.preventDefault(); });
  document.addEventListener('drop', (e) => {
    if (!e.dataTransfer?.types.includes('Files') || e.target.closest('input[type=file]')) return;
    e.preventDefault();
    const file = e.dataTransfer.files[0];
    if (file && !cps.busy && !$('editDialog').open && mayReplace()) openFile(file);
  });
  shellTexts();
  showView('start');
})();
