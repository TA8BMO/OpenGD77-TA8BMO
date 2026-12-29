// Web CPS page, phase 0: connect, show the radio info, read the codeplug and save it
// as a .g77 file the official OpenGD77 CPS opens. Nothing is written to the radio.
'use strict';

const CPS_TEXT = {
  tr: {
    replaceAsk: 'Kaydedilmemiş değişiklikler var. Devam ederseniz silinirler. Devam edilsin mi?',
    phase: 'Telsize yazmadan önce her seferinde otomatik yedek alınır. Kalibrasyon alanına hiçbir zaman yazılmaz.',
    noSerial: 'Bu tarayıcı telsize bağlanamıyor (Web Serial yok). Bilgisayarda Chrome veya Edge kullanın.',
    c1: 'Telsizi normal şekilde açın (yükleme modunda değil).',
    c2: 'Programlama kablosunu takın. Windows\'ta sürücü gerekmez.',
    c3: 'Açık olan resmi CPS veya başka bir program varsa kapatın; telsizi aynı anda yalnızca bir program kullanabilir.',
    c4: '"Telsizi bağla"ya basın, listeden telsizi seçip "Bağlan" deyin.',
    txWarning: 'Kablo takılıyken telsizle yayın yapmayın (PTT\'ye basmayın).',
    connectBtn: 'Telsizi bağla',
    disconnectBtn: 'Bağlantıyı kes',
    connecting: 'Bağlanıyor…',
    connected: '✓ Bağlandı',
    model: 'Model', build: 'Firmware derleme tarihi', revision: 'Sürüm (git)', flash: 'Flash çipi',
    readBtn: 'Kodplug\'ı oku',
    reading: 'Okunuyor… %{p}',
    readDone: '✓ Okundu ({n} bayt). Yedeği indirin ve saklayın.',
    saveBtn: 'Yedeği indir (.g77)',
    callsign: 'Çağrı adı', dmrId: 'DMR ID', channels: 'Kanal', zones: 'Bölge', contacts: 'Kişi',
    openHint: 'Bir .g77 dosyası seçin; özeti gösterilir ve düzenleyicide açılır. Dosya bilgisayarınızdan çıkmaz.',
    openBtn: 'Dosya seç',
    badFile: 'Bu dosya 128 KB\'lık bir OpenGD77 kodplug dosyası değil ({n} bayt).',
    fileBroken: 'Kodplug okunamadı; dosya bozuk olabilir. Telsize yazılmaz.',
    fileBadChannel: 'Frekansı geçersiz kanal var (100–600 MHz dışında ya da boş). Telsize yazılmaz; önce bu kanalları düzeltin ya da silin.',
    fileBadContact: 'DMR ID\'si geçersiz kişi var. Telsize yazılmaz; önce bu kişileri düzeltin ya da silin.',
    fileNotMduv: 'Bu dosyada uyumlu OpenGD77 kodplug imzası yok (MD-760P). Dosya açılabilir ve kaydedilebilir, ancak telsize yazılmaz.',
    fileBlank: 'Bu dosya boş (bütün baytlar aynı). Açılmadı.',
    restoreOtherLink: 'Geri yükleme yalnızca yedeğin alındığı bağlantıda yapılır. Yedek dosyası İndirilenler\'de: "Dosya aç" ile açıp yazabilirsiniz.',
    backupInFile: 'Yazmadan önce alınan yedek İndirilenler\'de: {name}. Geri dönmek için "Dosya aç" ile açıp telsize yazın.',
    legacyZonesWrite: 'Bu kodplug eski 16 kanallı bölge biçiminde. Web CPS bu biçimi yazmaz: önce resmî OpenGD77 CPS\'te açıp kaydedin.',
    zonesConverted: 'Bu kodplugdaki bölgeler eski 16 kanallı biçimdeydi; burada 80 kanallı yeni biçime çevrildi. Düzenleyip kaydedebilir veya telsize yazabilirsiniz. Özgün dosyanızı saklayın.',
    legacyZonesOpen: 'Eski 16 kanallı bölge biçimi ve 68\'den büyük numaralı bölge var, yeni biçime sığmıyor: kodplug yalnızca görüntüleniyor, düzenleme ve telsize yazma kapalı. Önce resmî OpenGD77 CPS ile açıp kaydedin.',
    writeNoChannels: 'Bu kodplug\'da hiç kanal yok. Yine de telsize yazılsın mı?',
    err_noWebSerial: 'Bu tarayıcı Web Serial desteklemiyor. Chrome veya Edge kullanın.',
    err_noPortChosen: 'Telsiz seçilmedi. Listede görünmüyorsa: telsiz açık mı, kablo takılı mı, telsiz yükleme modunda değil mi?',
    err_openFailed: 'Telsizin bağlantı noktası açılamadı. Resmi CPS ya da başka bir program açıksa kapatıp tekrar deneyin.',
    err_timeout: 'Telsiz cevap vermedi. Kabloyu çıkarıp takın, telsizi kapatıp açın ve tekrar bağlanın.',
    err_disconnected: 'Bağlantı koptu.',
    err_readRefused: 'Telsiz okuma isteğini reddetti.',
    err_readEmpty: 'Telsiz boş cevap verdi.',
    err_badRadioInfo: 'Telsiz bilgisi okunamadı; telsizde OpenGD77 firmware\'i olmayabilir.',
    err_wrongRadio: 'Desteklenen MD-UV380/390, DM-1701 veya MD-2017 modeli bulunamadı ({name}). Uyumlu TA8BMO firmware kullandığınızdan emin olun.',
    err_unknown: 'Beklenmeyen hata: {msg}',
    err_writeRefused: 'Telsiz yazma isteğini reddetti.',
    err_calibrationGuard: 'Kalibrasyon alanına yazma engellendi.',
    err_badImage: 'Yazılacak kodplug geçersiz.',
    writeHint: 'Düzenleyicideki kodplug telsize yazılır. Önce telsiz baştan okunur ve yedek bilgisayara indirilir; sonra yazılır, geri okunup karşılaştırılır. Her şey tutarsa telsiz kaydedip yeniden başlar. Kalibrasyon alanına hiçbir zaman yazılmaz.',
    writeWarn: 'Yazma sürerken kabloyu çıkarmayın, telsizi kapatmayın, PTT\'ye basmayın.',
    writeBtn: 'Telsize yaz',
    writeNeedsRadio: 'Önce telsizi bağlayın.',
    writeNeedsChannelModes: 'Bu kodplug All Mode kanalları içeriyor. Önce kanal başına mod desteği olan TA8BMO firmware’ini telsize yükleyin.',
    channelModes: 'Kanal başına modlar', channelModesYes: 'Destekleniyor', channelModesNo: 'Firmware güncellemesi gerekli',
    writeNeedsCodeplug: 'Önce kodplug\'ı okuyun ya da bir .g77 dosyası açın.',
    writeConfirm: 'Düzenleyicideki kodplug telsize yazılacak.\n\n1. Telsizdeki mevcut kodplug okunup yedek olarak indirilecek.\n2. Yeni kodplug yazılacak ve geri okunarak doğrulanacak.\n3. Telsiz kaydedip yeniden başlayacak.\n\nYazma sürerken kabloyu çıkarmayın. Devam edilsin mi?',
    wBackup: 'Yedek okunuyor… %{p}',
    wWriting: 'Yazılıyor… %{p}',
    wVerifying: 'Doğrulanıyor… %{p}',
    wBackupSaved: 'Yedek indirildi: {name}',
    wBackupKept: 'Önceki deneme yarım kaldığı için ilk yedek korunuyor: {name}',
    wRetried: '({n} sektör telsiz reddettiği için baştan gönderildi.)',
    writeDone: '✓ Yazıldı ve doğrulandı. Telsiz kaydedip yeniden başlıyor; bağlantı kapanacak. Yedeğiniz: {name}',
    modeMismatch: 'Kanal {n} için mod veya ayarlar uyuşmuyor. İşlem durduruldu.',
    writeVerifyFail: 'Doğrulama tutmadı: {n} bayt farklı (ilki dosyada 0x{at}). Telsiz yeniden başlatılmadı. Yedeği geri yazabilirsiniz.',
    writeFailed: 'Yazma yarıda kaldı: {msg} Telsiz yeniden başlatılmadı. Bağlantı duruyorsa yedeği geri yazabilirsiniz.',
    restoreBtn: 'Yedeği telsize geri yaz',
    restoreConfirm: 'Yazmadan önce alınan yedek telsize geri yazılacak. Devam edilsin mi?',
    restoreDone: '✓ Yedek geri yazıldı ve doğrulandı. Telsiz yeniden başlıyor.',
  },
  en: {
    replaceAsk: 'There are unsaved changes. They will be lost if you go on. Continue?',
    phase: 'A backup is taken automatically before every write. The calibration area is never written.',
    noSerial: 'This browser cannot reach the radio (no Web Serial). Use Chrome or Edge on a computer.',
    c1: 'Turn the radio on normally (not in loader mode).',
    c2: 'Plug in the programming cable. No driver is needed on Windows.',
    c3: 'Close the official CPS or any other program using the radio; only one program can use it at a time.',
    c4: 'Press "Connect radio", pick the radio in the list and press "Connect".',
    txWarning: 'Do not transmit (press PTT) while the cable is plugged in.',
    connectBtn: 'Connect radio',
    disconnectBtn: 'Disconnect',
    connecting: 'Connecting…',
    connected: '✓ Connected',
    model: 'Model', build: 'Firmware build date', revision: 'Revision (git)', flash: 'Flash chip',
    readBtn: 'Read codeplug',
    reading: 'Reading… {p}%',
    readDone: '✓ Read ({n} bytes). Download the backup and keep it.',
    saveBtn: 'Download backup (.g77)',
    callsign: 'Callsign', dmrId: 'DMR ID', channels: 'Channels', zones: 'Zones', contacts: 'Contacts',
    openHint: 'Pick a .g77 file to see its summary and open it in the editor. The file does not leave your computer.',
    openBtn: 'Choose file',
    badFile: 'This is not a 128 KB OpenGD77 codeplug file ({n} bytes).',
    fileBroken: 'The codeplug could not be read; the file may be damaged. It is not written to the radio.',
    fileBadChannel: 'There are channels with an invalid frequency (empty or outside 100–600 MHz). Nothing is written to the radio until they are corrected or deleted.',
    fileBadContact: 'There are contacts with an invalid DMR ID. Nothing is written to the radio until they are corrected or deleted.',
    fileNotMduv: 'This file has no compatible OpenGD77 codeplug signature (MD-760P). It can be opened and saved, but not written to a radio.',
    fileBlank: 'This file is blank (every byte the same). Not opened.',
    restoreOtherLink: 'A backup is restored only over the connection it was read on. The backup file is in Downloads: open it with "Open file" and write it.',
    backupInFile: 'The backup taken before writing is in Downloads: {name}. To go back, open it with "Open file" and write it to the radio.',
    legacyZonesWrite: 'This codeplug uses the old 16-channel zone layout. The Web CPS does not write it: open and save it in the official OpenGD77 CPS first.',
    zonesConverted: 'The zones of this codeplug were in the old 16-channel layout; they were converted here to the new 80-channel one. You can edit it, save it or write it to the radio. Keep your original file.',
    legacyZonesOpen: 'Old 16-channel zone layout with a zone numbered above 68, which does not fit the new layout: the codeplug is shown read-only; editing and writing to the radio are off. Open and save it in the official OpenGD77 CPS first.',
    writeNoChannels: 'This codeplug has no channels. Write it to the radio anyway?',
    err_noWebSerial: 'This browser has no Web Serial. Use Chrome or Edge.',
    err_noPortChosen: 'No radio chosen. If it is not in the list: is it on, is the cable in, is it out of loader mode?',
    err_openFailed: 'The radio\'s port could not be opened. Close the official CPS or any other program and try again.',
    err_timeout: 'The radio did not answer. Replug the cable, power-cycle the radio and connect again.',
    err_disconnected: 'The connection was lost.',
    err_readRefused: 'The radio refused the read.',
    err_readEmpty: 'The radio sent an empty answer.',
    err_badRadioInfo: 'Could not read the radio info; the radio may not run OpenGD77.',
    err_wrongRadio: 'Unsupported radio ({name}). Use an MD-UV380/390, DM-1701 or MD-2017 running compatible TA8BMO firmware.',
    err_unknown: 'Unexpected error: {msg}',
    err_writeRefused: 'The radio refused the write.',
    err_calibrationGuard: 'Writing to the calibration area was blocked.',
    err_badImage: 'The codeplug to write is not valid.',
    writeHint: 'The codeplug in the editor is written to the radio. First the radio is read again and a backup is downloaded; then it is written, read back and compared. If everything matches, the radio saves and restarts. The calibration area is never written.',
    writeWarn: 'While writing: do not unplug the cable, do not turn the radio off, do not press PTT.',
    writeBtn: 'Write to radio',
    writeNeedsRadio: 'Connect the radio first.',
    writeNeedsChannelModes: 'This codeplug contains All Mode channels. Install the TA8BMO firmware with per-channel mode support first.',
    channelModes: 'Per-channel modes', channelModesYes: 'Supported', channelModesNo: 'Firmware update required',
    writeNeedsCodeplug: 'Read the codeplug or open a .g77 file first.',
    writeConfirm: 'The codeplug in the editor will be written to the radio.\n\n1. The radio\'s current codeplug is read and downloaded as a backup.\n2. The new codeplug is written and read back to verify.\n3. The radio saves and restarts.\n\nDo not unplug the cable while writing. Continue?',
    wBackup: 'Reading the backup… {p}%',
    wWriting: 'Writing… {p}%',
    wVerifying: 'Verifying… {p}%',
    wBackupSaved: 'Backup downloaded: {name}',
    wBackupKept: 'An earlier attempt did not finish, so the first backup is kept: {name}',
    wRetried: '({n} sectors were sent again after the radio refused them.)',
    writeDone: '✓ Written and verified. The radio saves and restarts; the connection will close. Your backup: {name}',
    modeMismatch: 'Mode or settings mismatch on channel {n}. Operation stopped.',
    writeVerifyFail: 'Verification failed: {n} bytes differ (first at file offset 0x{at}). The radio was not restarted. You can write the backup back.',
    writeFailed: 'Writing stopped: {msg} The radio was not restarted. If the connection is still up, you can write the backup back.',
    restoreBtn: 'Write the backup back to the radio',
    restoreConfirm: 'The backup taken before writing will be written back to the radio. Continue?',
    restoreDone: '✓ Backup written back and verified. The radio restarts.',
  },
};

const CPS_FEATURE_CHANNEL_MODES = 0x8000;

// The language chosen last. Read here, before editor.js applies it: with 'en' until the page was ready, every visit went back to English.
function keptLang() {
  try { return localStorage.getItem('flasherLang') || 'en'; } catch (e) { return 'en'; }
}

const cps = { lang: keptLang(), link: null, info: null, image: null, imageName: '', busy: false, backup: null, backupName: '' };

const $ = (id) => document.getElementById(id);

function t(key, vars) {
  let s = (CPS_TEXT[cps.lang] && CPS_TEXT[cps.lang][key]) || CPS_TEXT.tr[key] || key;
  if (vars) for (const k of Object.keys(vars)) s = s.replace('{' + k + '}', vars[k]);
  return s;
}

function errorText(e) {
  if (e && e.code && CPS_TEXT.tr['err_' + e.code]) return t('err_' + e.code, e.vars) + (e.detail ? ' [' + e.detail + ']' : '');
  if (e && e.told) return e.message;
  return t('err_unknown', { msg: (e && e.message) || String(e) });
}

function banner(el, kind, text) {
  el.hidden = !text;
  el.className = 'banner' + (kind ? ' ' + kind : '');
  el.textContent = text || '';
}

// ---- Radio info ----

function formatBuild(s) {
  if (!/^\d{14}$/.test(s)) return s;
  return s.slice(0, 4) + '-' + s.slice(4, 6) + '-' + s.slice(6, 8) + ' ' + s.slice(8, 10) + ':' + s.slice(10, 12);
}

function fillFacts(dl, rows) {
  dl.innerHTML = '';
  for (const [k, v] of rows) {
    const dt = document.createElement('dt'); dt.textContent = k;
    const dd = document.createElement('dd'); dd.textContent = v;
    dl.append(dt, dd);
  }
}

function renderInfo() {
  const box = $('radioInfo');
  box.hidden = !cps.info;
  if (!cps.info) { box.innerHTML = ''; return; }
  fillFacts(box, [
    [t('model'), cps.info.radioName],
    [t('build'), formatBuild(cps.info.buildDateTime)],
    [t('revision'), cps.info.gitRevision || '-'],
    [t('channelModes'), t(supportsChannelModes(cps.info) ? 'channelModesYes' : 'channelModesNo')],
    [t('flash'), '0x' + cps.info.flashId.toString(16).toUpperCase()],
  ]);
}

function setConnected(on) {
  // While reading or writing, the editor and file opening are locked: the result loaded at the
  // end can then never overwrite edits made meanwhile.
  for (const id of ['editor', 'general', 'openBtn', 'startFileBtn', 'fileInput', 'saveBtn', 'edSaveBtn', 'edCsv']) { const e = $(id); if (e) e.inert = cps.busy; }
  $('editor')?.classList.toggle('locked', cps.busy);
  $('connectBtn').hidden = on;
  $('disconnectBtn').hidden = !on;
  $('disconnectBtn').disabled = cps.busy;
  $('readBtn').disabled = !on || cps.busy;
  $('writeBtn').disabled = !on || cps.busy;
  renderInfo();
  refreshExtras();
  if (typeof shellState === 'function') shellState();
}

async function connect() {
  if (cps.busy) return;
  cps.busy = true;
  banner($('connectStatus'), '', t('connecting'));
  forgetBackup();
  let link = null;
  try {
    const port = await RadioLink.request();
    link = new RadioLink(port);
    await link.open();
    await link.command(254); // ping; also stops the GPS NMEA stream, which would mix with the replies
    const info = await link.radioInfo();
    if (![6, 8, 9, 10].includes(info.radioType)) {
      const e = new LinkError('wrongRadio'); e.vars = { name: info.radioName }; throw e;
    }
    cps.link = link;
    cps.info = info;
    const powerModel = $('edPowerModel');
    if (powerModel) {
      // A radio from before v2.1 does not say which of the two it is: then what was chosen on the page stays
      powerModel.value = [8, 10].includes(info.radioType) ? 'DM1701' : supportsNewSettings(info) ? ((info.features & CPS_FEATURE_10W) ? '10W' : '5W') :
        powerModel.value === '5W' ? '5W' : '10W';
      powerModel.dispatchEvent(new Event('change'));
    }
    banner($('connectStatus'), 'ok', t('connected'));
  } catch (e) {
    if (link) await link.close();
    cps.link = null; cps.info = null;
    banner($('connectStatus'), 'error', errorText(e));
  } finally {
    cps.busy = false;
    setConnected(!!cps.link);
  }
}

// The one-click restore belongs to one connection. The backup file stays in Downloads.
function forgetBackup() {
  const had = !!cps.backup;
  cps.backup = null; cps.backupLink = null;
  $('restoreBtn').hidden = true;
  if (had && cps.backupName) banner($('writeStatus'), 'warn', t('backupInFile', { name: cps.backupName }));
}

async function disconnect() {
  if (cps.busy) return;
  forgetBackup();
  if (cps.link) await cps.link.close();
  cps.link = null; cps.info = null;
  banner($('connectStatus'), '', '');
  setConnected(false);
}

// ---- Writing ----

function progressTo(key) {
  return (done, total) => {
    const p = Math.floor(done * 100 / total);
    $('wProgressBar').style.width = p + '%';
    $('wProgressText').textContent = t(key, { p });
  };
}

function stamp() {
  const d = new Date(), p2 = (n) => String(n).padStart(2, '0');
  return d.getFullYear() + p2(d.getMonth() + 1) + p2(d.getDate()) + '-' + p2(d.getHours()) + p2(d.getMinutes()) + p2(d.getSeconds());
}

// Write `image`, read it back and compare. Returns the differing offsets ([] = verified).
function modeMismatch(cp, image) {
  const decoded = new Codeplug(image);
  for (const ch of cp.channels.values()) {
    const saved = decoded.channels.get(ch.number);
    if (!saved || saved.mode !== ch.mode || (ch.mode >= 2 &&
        (saved.rxOnly !== ch.rxOnly || Object.entries(ch.modeSettings).some(([k, v]) => saved.modeSettings[k] !== v)))) {
      return ch.number;
    }
  }
  return 0;
}

async function writeAndVerify(link, image, expected, restore) {
  const map = codeplugWriteMap(image, supportsNewSettings(cps.info), restore);
  cps.retries = await writeCodeplug(link, image, progressTo('wWriting'), map);
  const back = await readCodeplug(link, progressTo('wVerifying'), supportsNewSettings(cps.info));
  const bad = compareForVerify(image, back, map).concat(await verifyVfos(link, image));
  const mismatch = expected && modeMismatch(expected, back);
  if (mismatch) throw toldError(t('modeMismatch', { n: mismatch }));
  return bad;
}

function supportsChannelModes(info) {
  return !!(info && (info.features & CPS_FEATURE_CHANNEL_MODES));
}

// The records of v2.1: read and written only on a radio that has them
function supportsNewSettings(info) {
  return !!(info && (info.features & CPS_FEATURE_NEW_SETTINGS));
}

function codeplugNeedsChannelModes(cp) {
  return [...cp.channels.values()].some((channel) => channel.mode >= 2);
}

async function writeRadio(restore) {
  const status = $('writeStatus');
  if (!cps.link) { banner(status, 'error', t('writeNeedsRadio')); return; }
  const editorCodeplug = (typeof ed !== 'undefined') ? ed.cp : null;
  if (!restore && editorCodeplug && !supportsChannelModes(cps.info) && codeplugNeedsChannelModes(editorCodeplug)) {
    banner(status, 'error', t('writeNeedsChannelModes'));
    return;
  }
  const encrypted = !restore && editorCodeplug && !supportsNewSettings(cps.info) ? aesFirstChannel(editorCodeplug) : 0;
  if (encrypted) { banner(status, 'error', t('writeNeedsAes', { n: encrypted })); return; }
  // A backup is written back only to the radio it was read from, in the same connection.
  if (restore && (!cps.backup || cps.backupLink !== cps.link)) { forgetBackup(); banner(status, 'error', t('restoreOtherLink')); return; }
  const image = restore ? cps.backup : editorCodeplug?.toImage();
  if (!image) { banner(status, 'error', t('writeNeedsCodeplug')); return; }
  const problem = codeplugProblem(image, !restore);
  if (problem) { banner(status, 'error', t(problem, { n: image.length })); if (!restore && editorCodeplug) explainBad(status, problem); return; }
  if (!restore && editorCodeplug && editorCodeplug.legacyZones) { banner(status, 'error', t('legacyZonesWrite')); return; }
  if (!restore && editorCodeplug && !editorCodeplug.channels.size && !window.confirm(t('writeNoChannels'))) return;
  const expected = restore ? null : editorCodeplug;
  const mismatch = expected && modeMismatch(expected, image);
  if (mismatch) { banner(status, 'error', t('modeMismatch', { n: mismatch })); return; }
  if (cps.busy || !window.confirm(t(restore ? 'restoreConfirm' : 'writeConfirm'))) return;
  cps.busy = true;
  setConnected(true);
  const link = cps.link;
  $('writeBtn').disabled = true;
  $('restoreBtn').hidden = true;
  $('wProgressWrap').hidden = false;
  oldNews();
  let finished = false;
  try {
    await link.command(0);    // CPS screen
    await link.command(1);
    await link.command(3);
    await link.command(6, 4); // red LED
    await link.command(6, 2); // radio saves its current settings/VFOs into the codeplug first (as the official CPS)
    if (!restore && cps.backup && cps.backupLink === link) {
      // An earlier write on this link failed: the radio may now hold a half-written codeplug.
      // The first backup stays the one to go back to; it is not replaced by a new read.
      banner(status, '', t('wBackupKept', { name: cps.backupName }));
    } else if (!restore) {
      // A fresh backup of what is in the radio right now, downloaded before anything is written.
      const backup = await readCodeplug(link, progressTo('wBackup'), supportsNewSettings(cps.info));
      cps.backup = backup;
      cps.backupLink = link;
      cps.backupName = 'backup_before_write_' + stamp() + '.g77';
      downloadFile(backup, cps.backupName);
      banner(status, '', t('wBackupSaved', { name: cps.backupName }));
    }
    const bad = await writeAndVerify(link, image, expected, restore);
    if (bad.length) {
      banner(status, 'error', t('writeVerifyFail', { n: bad.length, at: bad[0].toString(16) }));
    } else {
      await link.command(6, 0); // save and restart; the radio drops the USB link
      finished = true;
      banner(status, 'ok', (restore ? t('restoreDone') : t('writeDone', { name: cps.backupName })) + (cps.retries ? '\n' + t('wRetried', { n: cps.retries }) : ''));
      if (!restore && typeof editorLoad === 'function') { cps.image = image; editorLoad(image); }
    }
  } catch (e) {
    banner(status, 'error', t('writeFailed', { msg: errorText(e) }) + '\n' + $('wProgressText').textContent);
  } finally {
    $('wProgressWrap').hidden = true;
    cps.busy = false;
    $('restoreBtn').hidden = finished || !cps.backup;
    if (finished) {
      await link.close();
      cps.link = null; cps.info = null;
      banner($('connectStatus'), '', '');
    } else {
      try { await link.command(5); } catch (e) { /* the radio may be gone */ }
    }
    setConnected(!!cps.link);
  }
}

function downloadFile(bytes, name) {
  const url = URL.createObjectURL(new Blob([bytes], { type: 'application/octet-stream' }));
  const a = document.createElement('a');
  a.href = url; a.download = name;
  document.body.appendChild(a); a.click(); a.remove();
  setTimeout(() => URL.revokeObjectURL(url), 10000);
}

// ---- Reading ----

async function readRadio() {
  if (!cps.link || cps.busy) return;
  cps.busy = true;
  setConnected(true);
  const link = cps.link;
  $('progressWrap').hidden = false;
  $('progressBar').style.width = '0%';
  oldNews();
  try {
    await link.command(0); // CPS screen on the radio
    await link.command(1); // clear it
    await link.command(3); // show it
    const image = await readCodeplug(link, (done, total) => {
      const p = Math.floor(done * 100 / total);
      $('progressBar').style.width = p + '%';
      $('progressText').textContent = t('reading', { p });
    }, supportsNewSettings(cps.info));
    cps.image = image;
    cps.imageName = backupName(image);
    banner($('readStatus'), 'ok', t('readDone', { n: image.length }));
    await showSummary();
    if (typeof editorLoad === 'function') editorLoad(image);
  } catch (e) {
    banner($('readStatus'), 'error', errorText(e));
  } finally {
    try { await link.command(5); await link.command(7); } catch (e) { /* the radio may be gone */ }
    $('progressWrap').hidden = true;
    cps.busy = false;
    setConnected(!!cps.link);
  }
}

function backupName(image) {
  const d = new Date();
  const p2 = (n) => String(n).padStart(2, '0');
  const call = (summarizeCodeplug(image).callsign || 'radio').replace(/[^A-Za-z0-9]/g, '') || 'radio';
  return 'codeplug_' + call + '_' + d.getFullYear() + p2(d.getMonth() + 1) + p2(d.getDate()) + '-' + p2(d.getHours()) + p2(d.getMinutes()) + '.g77';
}

async function sha256Hex(bytes) {
  const h = await crypto.subtle.digest('SHA-256', bytes);
  return Array.from(new Uint8Array(h), (b) => b.toString(16).padStart(2, '0')).join('');
}

async function showSummary() {
  const box = $('summary');
  box.hidden = !cps.image;
  if (!cps.image) return;
  const s = summarizeCodeplug(cps.image);
  fillFacts($('summaryFacts'), [
    [t('callsign'), s.callsign || '-'], [t('dmrId'), s.dmrId || '-'],
    [t('channels'), s.channels.length], [t('zones'), s.zones], [t('contacts'), s.contacts],
  ]);
  $('summaryName').textContent = cps.imageName;
  $('summaryHash').textContent = 'SHA-256 ' + await sha256Hex(cps.image);
}

function saveBackup() {
  if (!cps.image) return;
  const url = URL.createObjectURL(new Blob([cps.image], { type: 'application/octet-stream' }));
  const a = document.createElement('a');
  a.href = url;
  a.download = cps.imageName;
  document.body.appendChild(a);
  a.click();
  a.remove();
  setTimeout(() => URL.revokeObjectURL(url), 10000);
}

// Reading the radio or opening a file takes the place of what is being edited
function mayReplace() {
  return !(typeof ed !== 'undefined' && ed.cp && ed.cp.dirty) || window.confirm(t('replaceAsk'));
}

// What the last read, write or file said does not belong to the next one
function oldNews(keep) {
  for (const id of ['readStatus', 'writeStatus', 'openStatus']) if (id !== keep) banner($(id), '', '');
}

async function openFile(file) {
  const bytes = new Uint8Array(await file.arrayBuffer());
  const problem = codeplugProblem(bytes);
  if (problem === 'badFile' || problem === 'fileBlank') {
    banner($('openStatus'), 'error', t(problem, { n: bytes.length }));
    return;
  }
  // Opened, but it can only be looked at and saved: writing refuses it (see writeRadio).
  banner($('openStatus'), problem ? 'warn' : '', problem ? t(problem) : '');
  cps.image = bytes;
  cps.imageName = file.name;
  oldNews('openStatus');
  await showSummary();
  if (typeof editorLoad === 'function') { editorLoad(bytes); if (problem) explainBad($('openStatus'), problem); }
}

// ---- Language ----

function setLang(lang) {
  cps.lang = CPS_TEXT[lang] ? lang : 'en';
  document.documentElement.lang = cps.lang;
  document.querySelectorAll('[data-i18n]').forEach((e) => { e.textContent = t(e.dataset.i18n); });
  document.querySelectorAll('[data-lang]').forEach((b) => b.setAttribute('aria-pressed', String(b.dataset.lang === cps.lang)));
  try { localStorage.setItem('flasherLang', cps.lang); } catch (e) { /* not stored */ }
  // Messages already on screen were written in the old language.
  if (cps.link) banner($('connectStatus'), 'ok', t('connected')); else banner($('connectStatus'), '', '');
  banner($('readStatus'), '', '');
  banner($('openStatus'), '', '');
  renderInfo();
  showSummary();
  if (typeof editorRefresh === 'function') editorRefresh();
  if (typeof memoryTexts === 'function') memoryTexts();
  if (typeof shellTexts === 'function') shellTexts();
}

function init() {
  initExtras();
  document.querySelectorAll('[data-lang]').forEach((b) => b.addEventListener('click', () => setLang(b.dataset.lang)));
  $('connectBtn').addEventListener('click', connect);
  $('disconnectBtn').addEventListener('click', disconnect);
  $('readBtn').addEventListener('click', () => { if (mayReplace()) readRadio(); });
  $('writeBtn').addEventListener('click', () => writeRadio(false));
  $('restoreBtn').addEventListener('click', () => writeRadio(true));
  $('saveBtn').addEventListener('click', saveBackup);
  $('openBtn').addEventListener('click', () => { if (mayReplace()) $('fileInput').click(); });
  $('fileInput').addEventListener('change', (e) => { if (e.target.files[0]) openFile(e.target.files[0]); e.target.value = ''; });
  if ('serial' in navigator) {
    navigator.serial.addEventListener('disconnect', (e) => {
      if (cps.link && e.target === cps.link.port) {
        cps.link.closed = true;
        cps.link = null; cps.info = null;
        forgetBackup();
        banner($('connectStatus'), 'error', t('err_disconnected'));
        setConnected(false);
      }
    });
  } else {
    $('noSerial').hidden = false;
    $('connectBtn').disabled = true;
  }
  setLang(keptLang());
  setConnected(false);
}

document.addEventListener('DOMContentLoaded', init);
