// Page logic: version list, model choice, donor kept in the browser, dry run and flashing.

const TEXT = {
  tr: {
    title: 'Web Firmware Yükleyici',
    pageLead: 'Sürümü ve modeli seçin, telsizi bağlayın, tek tuşla yükleyin. DMR ses dosyası hazır gelir.',
    noWebUsb: 'Bu tarayıcı WebUSB desteklemiyor. Lütfen bilgisayarda Google Chrome veya Microsoft Edge kullanın.',
    versionTitle: 'Firmware sürümü',
    versionLoading: 'Sürümler yükleniyor…',
    versionLatest: 'en yeni',
    versionStable: 'Kararlı sürümler',
    versionTrial: 'Deneme sürümleri',
    trialShow: 'Deneme sürümlerini de göster',
    trialWarn: 'Bu bir deneme sürümü: yeni özellikler herkese açılmadan önce denensin diye burada. Hatalar olabilir. Beğenmezseniz listeden kararlı sürümü seçip aynı yolla geri yükleyebilirsiniz.',
    versionPublished: 'Yayın tarihi: {date} · ',
    versionNotes: 'sürüm notları',
    versionLoadFailed: 'Sürüm listesi alınamadı. Sayfayı yenileyin.',
    modelTitle: 'Telsiz modeli',
    model10WHint: 'Plus, 10 W çıkış',
    model5WHint: 'Standart, 5 W çıkış',
    modelDm1701Hint: 'Retevis RT84 ile aynı telsiz',
    dmTestBody: '<strong>DM-1701 / RT84 yükleme modu:</strong> telsizi kapatın, PTT ile hemen üstündeki tuşu (SK1) birlikte basılı tutarak açın.',
    modelWarning: 'Bir modelin dosyasını asla diğer modele yüklemeyin. Telsizinizin kutusundan veya arka etiketinden modeli kontrol edin. Sayfa, dosyanın içinde model adını da ayrıca denetler.',
    donorIncluded: 'DMR ses kodeği için gereken MD-9600 donör dosyası (MD9600-CSV(2571V5)-V26.45.bin) sayfada hazır gelir ve otomatik eklenir.',
    dfuTitle: 'Telsizi yükleme (DFU) moduna alın',
    dfuStep1: 'Telsizi kapatın.',
    dfuStep2: 'Programlama kablosunu telsize ve bilgisayara takın.',
    dfuStep3: 'PTT ile üst yan tuşu birlikte basılı tutarken telsizi açın.',
    dfuStep4: 'Ekran boş kalır: telsiz yükleme modundadır. Tuşları bırakın.',
    dfuStep5: '"Telsizi bağla"ya basın. Açılan listede telsizi seçip "Bağlan"a tıklayın. Yükleme modunda telsiz COM port olarak değil, USB aygıtı (0483:DF11) olarak görünür.',
    connectBtn: 'Telsizi bağla',
    connectOk: '✓ Telsiz bağlandı ve hazır ({name}, USB {id}).',
    connectNotReady: 'Telsiz bağlandı ama hazır yanıtı vermedi. Telsizi kapatıp yeniden yükleme moduna alın ve tekrar bağlayın.',
    connectLost: 'Telsizle bağlantı koptu. Kabloyu ve yükleme modunu kontrol edip tekrar bağlayın.',
    needConnect: 'Önce "Telsizi bağla" ile bağlantıyı kurun.',
    txWarning: 'Programlama kablosu takılıyken asla yayın (TX) yapmayın.',
    winTitle: 'Windows kullanıyorsanız (bir kerelik sürücü ayarı)',
    winBody: 'Windows\'ta tarayıcı telsize ancak <strong>WinUSB</strong> sürücüsüyle ulaşabilir; bu ayar bilgisayar başına bir kez yapılır. Telsiz yükleme modunda ve takılıyken <a href="windows/TA8BMO_Driver_Setup.cmd" download><strong>TA8BMO_Driver_Setup.cmd</strong></a> dosyasını indirip çift tıklayın, izin isteğine "Evet" deyin ve <strong>1</strong>\'i seçin. Araç yalnızca telsize (USB <code>0483:DF11</code>) dokunur ve Windows\'un kendi WinUSB sürücüsünü kullanır. Tarayıcı veya Windows dosya için uyarı gösterirse "Koru" / "Yine de çalıştır" deyin. Eski masaüstü yükleyicisine dönmek için aynı aracı açıp <strong>2</strong>\'yi seçin. Linux ve macOS\'ta bu adım gerekmez.',
    flashTitle: 'Yükle',
    confirmModel: 'Seçtiğim modelin telsizimle aynı olduğunu kontrol ettim.',
    flashBtn: 'Firmware\'i yükle',
    dryRunBtn: 'Deneme: imajı indir (yüklemeden)',
    dryRunHint: 'Deneme modu telsize dokunmaz; telsize gidecek şifreli imajı dosya olarak indirir. Resmi yükleyicinin çıktısıyla karşılaştırmak için kullanın.',
    customBtn: 'Kendi dosyamı seç…',
    customClear: 'Listeye dön',
    customHint: 'İsterseniz kendi derlediğiniz ya da başka bir yerden aldığınız OpenGD77 tabanlı MD-UV380 / MD-UV390 dosyasını (ham .bin) yükleyebilirsiniz. Dosya sizin bilgisayarınızda kalır, hiçbir yere gönderilmez. Dosyanın içindeki model adı yine denetlenir, TYT\'nin orijinal firmware\'i reddedilir; ama dosyanın başka bir işe yarayıp yaramadığını sayfa bilemez, sorumluluk sizdedir.',
    customChosen: 'Kendi dosyanız seçildi: {name} ({size} bayt)\nSHA-256: {hash}\nSürüm listesi yerine bu dosya yüklenecek. Telsiz modelini 2. adımda seçin.',
    err_customRead: 'Dosya okunamadı.',
    needVersion: 'Önce bir sürüm seçin.',
    needModel: 'Önce telsiz modelini seçin.',
    needLang: 'Önce telsizin menü dilini seçin.',
    noFileForModel: 'Bu sürümde seçtiğiniz model ve dil için dosya yok. Başka bir sürüm ya da dil seçin.',
    langTitle: 'Telsizin menü dili',
    langHint: 'Telsizin menüleri ve dahili kılavuzu bu dilde olur. Dili sonra değiştirmek için firmware\'i diğer dille yeniden yüklersiniz; kodplug\'ınız (kanallar, kişiler) silinmez.',
    editionAllMode: 'All Mode',
    editionClassic: 'Klasik',
    needConfirm: 'Modeli kontrol ettiğinizi onaylayın.',
    downloading: 'Firmware indiriliyor…',
    building: 'İmaj hazırlanıyor…',
    connecting: 'Telsize bağlanılıyor…',
    erasing: 'Siliniyor: {done}/{total} bölüm',
    writing: 'Yazılıyor: {pct}%',
    dryRunDone: 'Deneme imajı indirildi: {name} ({size} bayt)\nSHA-256: {hash}',
    flashDone: 'Tamamlandı. Kabloyu çıkarabilir ve telsizi kapatıp açabilirsiniz. Ekran karanlık kalırsa yanlış model seçilmiştir: göndermeyin (PTT), doğru modeli seçip yeniden yükleyin.',
    leaveWarning: 'Yükleme sürüyor. Sayfadan çıkmayın.',
    err_donorHash: 'Donör dosyası bozuk indi (SHA-256 eşleşmedi). Sayfayı yenileyip tekrar deneyin.',
    err_officialFirmware: 'Bu dosya TYT\'nin orijinal firmware\'i, yüklenemez.',
    err_firmwareTooSmall: 'Firmware dosyası beklenenden küçük.',
    err_firmwareTooLarge: 'Firmware dosyası telsizin belleğine sığmıyor.',
    err_modelMismatch: 'Dosyanın içindeki model adı seçtiğiniz modelle uyuşmuyor. Yükleme durduruldu.',
    err_firmwareHash: 'İndirilen firmware bozuk (SHA-256 eşleşmedi). Sayfayı yenileyip tekrar deneyin.',
    err_download: 'Firmware indirilemedi. İnternet bağlantınızı kontrol edin.',
    err_noDevice: 'Telsiz seçilmedi. Telsiz yükleme modunda mı ve kablo takılı mı?',
    err_access: 'Telsize erişilemedi. Windows\'ta telsizin sürücüsü WinUSB olmalı: 3. adımdaki "Windows kullanıyorsanız" bölümünden TA8BMO_Driver_Setup.cmd aracını çalıştırın. Başka bir yükleyici programın açık olmadığından da emin olun.',
    err_notTytBootloader: 'Bağlanan aygıt TYT yükleme modunda değil ({detail}). Yükleme yapılmadı.',
    err_dfuFailed: 'Telsiz komutu reddetti: {detail}. Telsizi kapatıp yeniden yükleme moduna alın ve tekrar deneyin.',
    err_unknown: 'Beklenmeyen hata: {detail}',
    supportDone: 'Telsiziniz hazır. Beğendiyseniz GitHub\'da bir yıldız ya da bir kahve, sonraki sürüme en büyük destek olur.',
    supportText: 'Yazılım ücretsiz ve hep ücretsiz kalacak. İşinize yaradıysa bir kahve ısmarlayabilirsiniz; bağış bir hediyedir, karşılığında lisans, destek ya da garanti verilmez.',
    footer: 'TA8BMO All Mode (OpenGD77 tabanlı) · <a href="https://github.com/TA8BMO/OpenGD77-TA8BMO">GitHub</a> · Kendi sorumluluğunuzda kullanın.'
  },
  en: {
    title: 'Web Firmware Loader',
    pageLead: 'Pick the version and model, connect the radio, flash with one button. The DMR audio file is already included.',
    noWebUsb: 'This browser does not support WebUSB. Please use Google Chrome or Microsoft Edge on a computer.',
    versionTitle: 'Firmware version',
    versionLoading: 'Loading versions…',
    versionLatest: 'latest',
    versionStable: 'Stable versions',
    versionTrial: 'Trial versions',
    trialShow: 'Show trial versions too',
    trialWarn: 'This is a trial version, here so that new features can be tried before everybody gets them. It may have errors. If you do not like it, choose the stable version in the list and flash it the same way.',
    versionPublished: 'Released: {date} · ',
    versionNotes: 'release notes',
    versionLoadFailed: 'Could not load the version list. Reload the page.',
    modelTitle: 'Radio model',
    model10WHint: 'Plus, 10 W output',
    model5WHint: 'Standard, 5 W output',
    modelDm1701Hint: 'The same radio as the Retevis RT84',
    dmTestBody: '<strong>DM-1701 / RT84 loader mode:</strong> switch the radio off, then hold PTT and the key just above it (SK1) while switching it on.',
    modelWarning: 'Never flash one model\'s file onto the other model. Check the model on the box or the label on the back of your radio. The page also checks the model name inside the file.',
    donorIncluded: 'The MD-9600 donor file needed for the DMR voice codec (MD9600-CSV(2571V5)-V26.45.bin) is included and added automatically.',
    dfuTitle: 'Put the radio in loader (DFU) mode',
    dfuStep1: 'Turn the radio off.',
    dfuStep2: 'Connect the programming cable to the radio and the computer.',
    dfuStep3: 'Hold PTT and the top side key together while turning the radio on.',
    dfuStep4: 'The screen stays blank: the radio is in loader mode. Release the keys.',
    dfuStep5: 'Press "Connect radio", pick the radio in the list and click "Connect". In loader mode the radio shows up as a USB device (0483:DF11), not as a COM port.',
    connectBtn: 'Connect radio',
    connectOk: '✓ Radio connected and ready ({name}, USB {id}).',
    connectNotReady: 'The radio is connected but did not report ready. Turn it off, put it back in loader mode and connect again.',
    connectLost: 'Connection to the radio was lost. Check the cable and loader mode, then connect again.',
    needConnect: 'Connect first with "Connect radio".',
    txWarning: 'Never transmit while the programming cable is connected.',
    winTitle: 'If you use Windows (one-time driver setup)',
    winBody: 'On Windows the browser can only reach the radio through the <strong>WinUSB</strong> driver; this is set once per computer. With the radio in loader mode and connected, download <a href="windows/TA8BMO_Driver_Setup.cmd" download><strong>TA8BMO_Driver_Setup.cmd</strong></a>, double-click it, answer "Yes" to the permission prompt and choose <strong>1</strong>. The tool only touches the radio (USB <code>0483:DF11</code>) and uses Windows\' own WinUSB driver. If the browser or Windows warns about the file, choose "Keep" / "Run anyway". To go back to the desktop loader, run the same tool and choose <strong>2</strong>. Linux and macOS do not need this step.',
    flashTitle: 'Flash',
    confirmModel: 'I have checked that the selected model matches my radio.',
    flashBtn: 'Flash firmware',
    dryRunBtn: 'Dry run: download image (no flashing)',
    dryRunHint: 'Dry run does not touch the radio; it downloads the encrypted image that would be sent to it. Use it to compare with the official loader\'s output.',
    customBtn: 'Choose my own file…',
    customClear: 'Back to the list',
    customHint: 'You can also flash your own OpenGD77-based MD-UV380 / MD-UV390 file (a raw .bin), built by you or from somewhere else. The file stays on your computer and is not uploaded. The model name inside the file is still checked and TYT\'s original firmware is refused, but the page cannot know whether the file is any good: that is your responsibility.',
    customChosen: 'Your own file is selected: {name} ({size} bytes)\nSHA-256: {hash}\nThis file is flashed instead of a version from the list. Choose the radio model in step 2.',
    err_customRead: 'The file could not be read.',
    needVersion: 'Choose a version first.',
    needModel: 'Choose the radio model first.',
    needLang: 'Choose the radio menu language first.',
    noFileForModel: 'This version has no file for the chosen model and language. Choose another version or language.',
    langTitle: 'Radio menu language',
    langHint: 'The radio\'s menus and built-in manual will be in this language. To change it later, flash the firmware again in the other language; your codeplug (channels, contacts) is kept.',
    editionAllMode: 'All Mode',
    editionClassic: 'Classic',
    needConfirm: 'Confirm that you checked the model.',
    downloading: 'Downloading firmware…',
    building: 'Preparing image…',
    connecting: 'Connecting to the radio…',
    erasing: 'Erasing: {done}/{total} sectors',
    writing: 'Writing: {pct}%',
    dryRunDone: 'Dry-run image downloaded: {name} ({size} bytes)\nSHA-256: {hash}',
    flashDone: 'Done. You can unplug the cable and power-cycle the radio. If the screen stays dark, the wrong model was chosen: do not transmit (PTT), choose the right one and load again.',
    leaveWarning: 'Flashing in progress. Do not leave the page.',
    err_donorHash: 'The donor file arrived corrupt (SHA-256 mismatch). Reload the page and try again.',
    err_officialFirmware: 'This file is TYT\'s original firmware and cannot be flashed here.',
    err_firmwareTooSmall: 'The firmware file is smaller than expected.',
    err_firmwareTooLarge: 'The firmware file does not fit in the radio\'s flash.',
    err_modelMismatch: 'The model name inside the file does not match the selected model. Flashing stopped.',
    err_firmwareHash: 'The downloaded firmware is corrupt (SHA-256 mismatch). Reload the page and try again.',
    err_download: 'Could not download the firmware. Check your internet connection.',
    err_noDevice: 'No radio selected. Is the radio in loader mode and the cable connected?',
    err_access: 'Could not access the radio. On Windows the radio\'s driver must be WinUSB: run the TA8BMO_Driver_Setup.cmd tool from "If you use Windows" in step 3. Also make sure no other loader program is open.',
    err_notTytBootloader: 'The connected device is not in TYT loader mode ({detail}). Nothing was flashed.',
    err_dfuFailed: 'The radio rejected a command: {detail}. Turn it off, put it back in loader mode and try again.',
    err_unknown: 'Unexpected error: {detail}',
    supportDone: 'Your radio is ready. If you like it, a star on GitHub or a coffee is the best help for the next version.',
    supportText: 'The firmware is free and always will be. If it has been useful, you can buy me a coffee; a donation is a gift and buys no license, support or warranty.',
    footer: 'TA8BMO All Mode (based on OpenGD77) · <a href="https://github.com/TA8BMO/OpenGD77-TA8BMO">GitHub</a> · Use at your own risk.'
  }
};

const $ = id => document.getElementById(id);
const DONOR_PATH = 'donor/MD9600-CSV-2571V5-V26.45.bin';
const state = { lang: 'en', releases: [], trials: [], donor: null, dfu: null, connectMsg: null, radioLang: null, custom: null };

function t(key, vars = {}) {
  const s = TEXT[state.lang][key] ?? TEXT.tr[key] ?? key;
  return s.replace(/\{(\w+)\}/g, (m, k) => (k in vars ? vars[k] : m));
}

function setLang(lang) {
  state.lang = lang;
  document.documentElement.lang = lang;
  try { localStorage.setItem('flasherLang', lang); } catch (e) { /* not stored */ }
  document.querySelectorAll('[data-i18n]').forEach(el => { el.textContent = t(el.dataset.i18n); });
  document.querySelectorAll('[data-i18n-html]').forEach(el => { el.innerHTML = t(el.dataset.i18nHtml); });
  if (state.releases.length) renderVersions();
  document.querySelectorAll('[data-lang]').forEach(b => b.setAttribute('aria-pressed', String(b.dataset.lang === lang)));
  document.title = lang === 'tr' ? 'TA8BMO Firmware Yükleyici' : 'TA8BMO Firmware Loader';
  // Old messages were written in the other language.
  $('result').hidden = true;
  $('progressWrap').hidden = true;
  renderVersions();
  renderCustom();
  renderConnect();
}

// ---- Donor, served with the site and checked before use ----

async function getDonor() {
  if (state.donor) return state.donor;
  let bytes;
  try {
    const res = await fetch(DONOR_PATH);
    if (!res.ok) throw new Error(res.status);
    bytes = new Uint8Array(await res.arrayBuffer());
  } catch (e) {
    throw new ImageError('download');
  }
  await checkDonor(bytes);
  state.donor = bytes;
  return bytes;
}

// ---- Versions ----

async function loadVersions() {
  $('versionInfo').textContent = t('versionLoading');
  try {
    const res = await fetch('firmware/index.json', { cache: 'no-cache' });
    if (!res.ok) throw new Error(res.status);
    const list = await res.json();
    state.releases = list.releases;
    state.trials = list.trials || [];
  } catch (e) {
    state.releases = [];
    state.trials = [];
  }
  // yukleyici.html#deneme: a link for the people who try them
  if (/^#(deneme|trial)$/.test(location.hash) && state.trials.length) $('trialShow').checked = true;
  renderVersions();
}

function renderVersions() {
  const sel = $('version');
  const prev = sel.value;
  const trials = $('trialShow').checked ? state.trials : [];
  $('trialPick').hidden = state.trials.length === 0;
  sel.textContent = '';
  const add = (box, rel, note) => {
    const opt = document.createElement('option');
    opt.value = rel.tag;
    const edition = parseInt(rel.tag.replace(/^v/, ''), 10) >= 2 ? t('editionAllMode') : t('editionClassic');
    opt.textContent = `${rel.tag} · ${edition}${note}`;
    box.appendChild(opt);
  };
  const group = label => {
    if (!trials.length) return sel;
    const box = document.createElement('optgroup');
    box.label = label;
    return sel.appendChild(box);
  };
  const stable = group(t('versionStable'));
  state.releases.forEach((rel, i) => add(stable, rel, i === 0 ? ` (${t('versionLatest')})` : ''));
  if (trials.length) {
    const box = group(t('versionTrial'));
    trials.forEach(rel => add(box, rel, ''));
  }
  if (prev && [...state.releases, ...trials].some(r => r.tag === prev)) sel.value = prev;
  renderVersionInfo();
  renderLangs();
  renderCustom();
}

// v2.0 on: one file per model and menu language ("10W:TR"); the older releases have
// one file per model, with every language in it.
const RADIO_LANGS = [['TR', 'Türkçe'], ['EN', 'English'], ['ES', 'Español'], ['RU', 'Русский'], ['DE', 'Deutsch'], ['FR', 'Français'], ['PT', 'Português (BR)'], ['PL', 'Polski'], ['IT', 'Italiano']];
// Whether a release has DM-1701 files (from v2.0.6 on).
const releaseHasDm1701 = rel => !!rel && Object.keys(rel.assets).some(k => k.startsWith('DM1701'));
const releaseLangs = rel => (rel && rel.languages) || [];
const selectedRadioLang = () => document.querySelector('input[name="radioLang"]:checked')?.value;

function renderLangs() {
  const langs = state.custom ? [] : releaseLangs(selectedRelease());
  const box = $('langs');
  const prev = selectedRadioLang() || state.radioLang;
  $('langPick').hidden = langs.length === 0;
  box.textContent = '';
  RADIO_LANGS.filter(([code]) => langs.includes(code)).forEach(([code, name]) => {
    const label = document.createElement('label');
    label.className = 'model';
    const input = document.createElement('input');
    input.type = 'radio';
    input.name = 'radioLang';
    input.value = code;
    const strong = document.createElement('strong');
    strong.textContent = name;
    const span = document.createElement('span');
    span.appendChild(strong);
    label.append(input, span);
    box.appendChild(label);
  });
  const want = (prev && langs.includes(prev)) ? prev : (state.lang === 'en' ? 'EN' : 'TR');
  const pick = box.querySelector(`input[value="${want}"]`);
  if (pick) pick.checked = true;
}

function assetFor(rel, model) {
  return releaseLangs(rel).length ? rel.assets[`${model}:${selectedRadioLang()}`] : rel.assets[model];
}

function renderVersionInfo() {
  const info = $('versionInfo');
  const rel = selectedRelease();
  $('trialWarn').hidden = !!state.custom || !state.trials.includes(rel);
  if (!rel) {
    info.textContent = t('versionLoadFailed');
    return;
  }
  info.textContent = t('versionPublished', { date: new Date(rel.published).toLocaleDateString(state.lang) });
  const a = document.createElement('a');
  a.href = rel.url;
  a.target = '_blank';
  a.rel = 'noopener';
  a.textContent = t('versionNotes');
  info.appendChild(a);
}

const selectedRelease = () => [...state.releases, ...state.trials].find(r => r.tag === $('version').value);
const selectedModel = () => document.querySelector('input[name="model"]:checked')?.value;

// ---- The user's own file ----

function renderCustom() {
  const c = state.custom;
  $('customInfo').hidden = !c;
  $('customClear').hidden = !c;
  if (c) $('customInfo').textContent = t('customChosen', { name: c.name, size: c.bytes.length, hash: c.hash });
  $('versionInfo').hidden = !!c;
  if (c) $('trialWarn').hidden = true;
  // The DM-1701: with the user's own file, or when the chosen version has DM-1701 files.
  $('modelDm1701').hidden = !(c || releaseHasDm1701(selectedRelease()));
  const dm = document.querySelector('input[name="model"][value="DM1701"]');
  if (!c && dm.checked) dm.checked = false;
}

function clearCustom() {
  state.custom = null;
  $('customFile').value = '';
  renderCustom();
}

async function onCustomFile() {
  const file = $('customFile').files[0];
  if (!file) return;
  $('result').hidden = true;
  try {
    // A flash image is about 1 MB; refuse anything absurd before reading it.
    if (file.size > FLASH_CAPACITY) throw new ImageError('firmwareTooLarge');
    const bytes = new Uint8Array(await file.arrayBuffer());
    state.custom = { name: file.name, bytes, hash: await sha256Hex(bytes) };
    $('confirmModel').checked = false;
    renderCustom();
    renderLangs();
  } catch (e) {
    clearCustom();
    showError(e instanceof ImageError ? e : new ImageError('customRead'));
  }
}

// ---- Flash / dry run ----

function showResult(kind, text) {
  const el = $('result');
  el.hidden = false;
  el.className = `banner ${kind}`;
  el.style.whiteSpace = 'pre-line';
  el.textContent = text;
}

function errorText(e) {
  if (e && e.name === 'NotFoundError') return t('err_noDevice');
  if (e && (e.name === 'SecurityError' || e.name === 'NetworkError')) return t('err_access');
  const key = `err_${e && e.code}`;
  if (TEXT.tr[key]) return t(key, { detail: e.detail || '' });
  return t('err_unknown', { detail: (e && e.message) || String(e) });
}

function showError(e) {
  console.error(e);
  showResult('error', errorText(e));
}

function progress(text, fraction) {
  $('progressWrap').hidden = false;
  $('progressText').textContent = text;
  $('progressBar').style.width = `${Math.round(fraction * 100)}%`;
}

function missingStep(forFlash) {
  if (!state.custom && !selectedRelease()) return 'needVersion';
  if (!selectedModel()) return 'needModel';
  if (!state.custom && releaseLangs(selectedRelease()).length && !selectedRadioLang()) return 'needLang';
  if (!state.custom && !assetFor(selectedRelease(), selectedModel())) return 'noFileForModel';
  if (forFlash && !state.dfu) return 'needConnect';
  if (forFlash && !$('confirmModel').checked) return 'needConfirm';
  return null;
}

// ---- Connection, checked before anything is flashed ----

// render() builds the text, so it can be redrawn when the language changes.
function showConnect(kind, render) {
  state.connectMsg = render ? { kind, render } : null;
  renderConnect();
}

function renderConnect() {
  const el = $('connectStatus');
  const msg = state.connectMsg;
  el.hidden = !msg;
  el.className = `banner ${msg ? msg.kind : ''}`;
  el.textContent = msg ? msg.render() : '';
}

async function dropConnection() {
  if (state.dfu) await state.dfu.close();
  state.dfu = null;
}

async function runConnect() {
  $('result').hidden = true;
  setBusy(true);
  try {
    await dropConnection();
    const dfu = await TytDfu.request();
    showConnect('warn', () => t('connecting'));
    await dfu.open();
    if (!dfu.ready) {
      await dfu.close();
      showConnect('error', () => t('connectNotReady'));
      return;
    }
    state.dfu = dfu;
    const dev = dfu.device;
    const hex = n => n.toString(16).padStart(4, '0').toUpperCase();
    const vars = { name: dev.manufacturerName || dev.productName || '?', id: `${hex(dev.vendorId)}:${hex(dev.productId)}` };
    showConnect('ok', () => t('connectOk', vars));
  } catch (e) {
    console.error(e);
    showConnect('error', () => errorText(e));
  } finally {
    setBusy(false);
  }
}

function onUsbDisconnect(e) {
  if (state.dfu && e.device === state.dfu.device) {
    state.dfu = null;
    showConnect('error', () => t('connectLost'));
  }
}

// Downloads the chosen firmware and returns { image, rel, model }.
async function prepareImage() {
  const rel = selectedRelease();
  const model = selectedModel();
  let fw;
  if (state.custom) {
    // The user's own file: no list entry, no published hash to compare with.
    fw = state.custom.bytes;
  } else {
    const asset = assetFor(rel, model);
    progress(t('downloading'), 0);
    try {
      const res = await fetch(asset.path);
      if (!res.ok) throw new Error(res.status);
      fw = new Uint8Array(await res.arrayBuffer());
    } catch (e) {
      throw new ImageError('download');
    }
    if ((await sha256Hex(fw)) !== asset.sha256) throw new ImageError('firmwareHash');
  }
  const donor = await getDonor();

  progress(t('building'), 0);
  checkFirmware(fw, model);
  return { image: buildImage(fw, donor, model), rel, model };
}

async function runDryRun() {
  const missing = missingStep(false);
  if (missing) return showResult('warn', t(missing));
  $('result').hidden = true;
  setBusy(true);
  try {
    const { image, rel, model } = await prepareImage();
    const lang = !state.custom && releaseLangs(rel).length ? `_${selectedRadioLang()}` : '';
    const radio = model === 'DM1701' ? 'DM-1701' : `MD-UV390_${model}`;
    const name = state.custom
      ? `${state.custom.name.replace(/\.bin$/i, '')}_${radio}_dfu_image.bin`
      : `TA8BMO_${rel.tag}_${radio}${lang}_dfu_image.bin`;
    const url = URL.createObjectURL(new Blob([image], { type: 'application/octet-stream' }));
    const a = document.createElement('a');
    a.href = url;
    a.download = name;
    document.body.appendChild(a);
    a.click();
    a.remove();
    setTimeout(() => URL.revokeObjectURL(url), 10000);
    $('progressWrap').hidden = true;
    showResult('ok', t('dryRunDone', { name, size: image.length, hash: await sha256Hex(image) }));
  } catch (e) {
    $('progressWrap').hidden = true;
    showError(e);
  } finally {
    setBusy(false);
  }
}

async function runFlash() {
  const missing = missingStep(true);
  if (missing) return showResult('warn', t(missing));
  $('result').hidden = true;
  setBusy(true);
  try {
    const { image } = await prepareImage();
    window.addEventListener('beforeunload', blockUnload);
    await state.dfu.flash(image, (phase, done, total) => {
      if (phase === 'erase') progress(t('erasing', { done, total }), 0.05 * done / total);
      else progress(t('writing', { pct: Math.floor(100 * done / total) }), 0.05 + 0.95 * done / total);
    });
    showResult('ok', t('flashDone'));
    $('supportLine').dataset.i18n = 'supportDone';
    $('supportLine').textContent = t('supportDone');
  } catch (e) {
    showError(e);
  } finally {
    window.removeEventListener('beforeunload', blockUnload);
    // The radio leaves DFU after flashing (or must be put back after a failure): connect again next time.
    await dropConnection();
    showConnect('', null);
    setBusy(false);
  }
}

function blockUnload(e) {
  e.preventDefault();
  e.returnValue = t('leaveWarning');
}

function setBusy(busy) {
  $('flashBtn').disabled = busy || !('usb' in navigator);
  $('connectBtn').disabled = busy || !('usb' in navigator);
  $('dryRunBtn').disabled = busy;
  $('version').disabled = busy;
  $('customBtn').disabled = busy;
  $('customClear').disabled = busy;
  document.querySelectorAll('input[name="model"], input[name="radioLang"], #confirmModel').forEach(el => { el.disabled = busy; });
}

// ---- Start ----

function init() {
  let lang = 'en';
  try { lang = localStorage.getItem('flasherLang') || 'en'; } catch (e) { /* default */ }
  if (!TEXT[lang]) lang = 'en';

  document.querySelectorAll('[data-lang]').forEach(b => b.addEventListener('click', () => setLang(b.dataset.lang)));
  $('version').addEventListener('change', () => { clearCustom(); renderVersionInfo(); renderLangs(); });
  $('trialShow').addEventListener('change', renderVersions);
  $('customBtn').addEventListener('click', () => $('customFile').click());
  $('customFile').addEventListener('change', onCustomFile);
  $('customClear').addEventListener('click', () => { clearCustom(); renderVersionInfo(); renderLangs(); });
  $('connectBtn').addEventListener('click', runConnect);
  $('flashBtn').addEventListener('click', runFlash);
  if ('usb' in navigator) navigator.usb.addEventListener('disconnect', onUsbDisconnect);
  $('dryRunBtn').addEventListener('click', runDryRun);
  // Switching model means the model has to be confirmed again.
  document.querySelectorAll('input[name="model"]').forEach(r => r.addEventListener('change', () => { $('confirmModel').checked = false; $('dmTest').hidden = r.value !== 'DM1701'; }));
  // Remember the menu language, so it survives a look at an older version.
  $('langs').addEventListener('change', () => { state.radioLang = selectedRadioLang(); });

  $('noWebUsb').hidden = 'usb' in navigator;
  $('winHelp').open = /Windows/.test(navigator.userAgent);
  setLang(lang);
  setBusy(false);
  loadVersions();
}

init();
