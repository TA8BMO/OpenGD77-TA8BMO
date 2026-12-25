// The "v2.1" tab of the editor: the settings the TA8BMO firmware has since v2.1 (key shortcuts, automatic APRS, the digipeater,
// microphone gains, priority scan, battery, net reminders). Values in ed.cp.extra (model.js readNewSettings/writeNewSettings).
'use strict';

Object.assign(CPS_TEXT.tr, {
  tabFeatures: 'v2.1 ayarları',
  nsIntro: 'Bu sayfadaki ayarlar TA8BMO v2.1 ve sonrası içindir. Değişiklikler hemen kodpluga işlenir; telsize yazınca ya da .g77 indirince saklanır.',
  nsOld: 'Bağlı telsizin yazılımı bu ayarları tanımıyor: kodplug yazılır, bu sayfadaki değişiklikler telsize gönderilmez. Önce telsizi v2.1’e güncelle.',
  nsReset: 'Varsayılana dön', nsBad: 'Bu değer olmaz: {v}',
  nsKeys: 'Kısayol tuşları', nsKeysHint: 'Kanal ve VFO ekranında bu tuşların ne yapacağını seçer. "Standart": tuş her zamanki işini yapar.',
  nsSlots: ['SK1 kısa', 'SK1 uzun', 'SK2 kısa', 'Kırmızı kısa', 'Kırmızı uzun'],
  nsActs: ['Standart', 'A/B tarafını değiştir', 'A/B aç/kapat', 'VFO ↔ kanal', 'APRS konumu gönder', 'Otomatik APRS aç/kapat', 'Gece/gündüz renkleri', 'Hızlı menü', 'Son duyulanlar', 'Tarama', 'Tuş kilidi', 'DMR Monitör', 'Hızlı panel', 'Yakındaki röleler', 'GPS aç/kapat'],
  nsAuto: 'Otomatik APRS', nsOn: 'Açık', nsFreq: 'Frekans (MHz)', nsInterval: 'Gönderme aralığı', nsFreqBusy: 'APRS frekansı doluysa', nsChanBusy: 'Dinlenen kanalda konuşma varsa',
  nsWaitMax: 'En fazla bekleme', nsPosition: 'Konum', nsProfile: 'APRS profili', nsPower: 'Güç',
  nsBusy: ['Bekle', 'Bu seferi atla', 'Yine de gönder'], nsPositions: ['Yalnız GPS', 'GPS, yoksa sabit konum', 'Sabit konum'], nsProfileOwn: 'Telsizin hazır profili', nsPowerRadio: 'Telsizde ayarlı güç',
  nsAutoHint: 'Telsiz seçilen aralıkta kendi konumunu gönderir. USB kablosu takılıyken (Link kapalıysa) ve hotspot modunda göndermez.',
  nsMinutes: '{n} dk', nsHours: '{n} sa', nsSeconds: '{n} sn',
  nsDigi: 'APRS tekrarlayıcı', nsDigiHint: 'Duyduğu APRS paketlerini yeniden gönderir. Yalnız telsizde Araçlar > APRS tekrarlayıcı sayfası açık ve başlatılmışken çalışır; burada yalnız ayarları yapılır. Bulunduğun ülkede izin gerekebilir.',
  nsSsid: 'SSID', nsPath: 'Hangi yolu tekrarlasın', nsPaths: ['Yalnız WIDE1-1 (önerilen)', 'WIDE1-1 ve WIDE2'], nsDistance: 'En fazla uzaklık', nsNoLimit: 'Sınırsız', nsNoPosition: 'Konumu olmayan paketler',
  nsNoPositions: ['Tekrarlama', 'Tekrarla'], nsPerHour: 'Saatte en çok gönderim', nsList: 'Çağrı adı listesi', nsLists: ['Kullanma', 'Yalnız bunları tekrarla', 'Bunları tekrarlama'],
  nsCalls: 'Listedeki çağrı adları', nsCallsHint: 'En çok 8 tane, virgülle ayır. SSID yazmazsan o çağrı adının hepsi sayılır (örnek: TA1ABC, TA1XYZ-9).',
  nsBeacon: 'Kendi beacon’ı', nsNone: 'Yok', nsBeaconPosition: 'Beacon konumu', nsSymbol: 'Beacon sembolü', nsBeaconWay: 'Beacon yolu', nsBeaconWays: ['Doğrudan', 'WIDE2-1 üzerinden'],
  nsComment: 'Beacon açıklaması (en çok 32 harf)', nsSymbols: ['Tekrarlayıcı', 'Röle', 'Ev', 'Çadır', 'Geçit', 'Araba', 'Kişi', 'Tekne'],
  nsMic: 'Mikrofon kazancı', nsMicHint: 'Her sayısal modun kendi mikrofon seviyesi. "DMR ile aynı": telsizin DMR mikrofon ayarını kullanır.', nsMicSame: 'DMR ile aynı', nsMicNormal: 'Normal seviye',
  nsTg: 'Seçilen konuşma grubu', nsTgMode: '# ile ya da düğmeyle seçilen TG', nsTgs: ['Kalıcı (kanala yazılır)', 'Geçici (kanal değişince unutulur)'],
  nsPrio: 'Öncelikli tarama', nsPrioChannel: 'Öncelikli kanal', nsPrioEvery: 'Bakma sıklığı', nsPrioTalk: 'FM konuşma dinlenirken de bak', nsPrioHint: 'Tarama sırasında bu kanala ara ara bakılır; sinyal varsa oraya geçilir.',
  nsPrioNear: 'Öncelikli kanal: konumuna en yakın kanal (bulunamazsa yukarıdaki)', nsPrioRoam: 'Yol alırken daha yakın kanala kendisi geçsin (aynı bölge, aynı mod)', nsPrioNearHint: 'Son ikisi için kanallarda konum yazılı, telsizde GPS açık ya da konum girilmiş olmalı.',
  nsModes: 'VFO: P25', nsNac: 'P25 NAC (onaltılık, 000–FFF)', nsNacHint: 'Boş: otomatik, duyulan NAC kullanılır. Kanalların NAC’ı kanalın kendi sayfasındadır.', nsNacBad: 'NAC 000 ile FFF arasında olmalı: {v}', nsNacAuto: 'otomatik',
  nsBattery: 'Pil', nsWarn: 'Düşük pil uyarısı', nsStretch: 'Pil azalınca otomatik APRS’i seyrekleştir', nsPercent: '%{n}', nsScreenUp: 'DM-1701: resmi yukarı kaydır', nsRows: '{n} satır',
  nsNet: 'Çevrim hatırlatıcıları', nsNetHint: 'Saat, telsizin kendi saatine göredir. Telsizin saati ayarlı olmalı.', nsNetNo: '{n}. hatırlatıcı', nsDay: 'Gün', nsTime: 'Saat', nsBefore: 'Önceden haber ver', nsGo: 'Kanala kendisi geçsin', nsChannel: 'Kanal',
  nsDays: ['Her gün', 'Pazartesi', 'Salı', 'Çarşamba', 'Perşembe', 'Cuma', 'Cumartesi', 'Pazar'], nsAtTime: 'Tam saatinde', nsNoChannel: 'Kanal seçilmedi',
  nsNeedChannel: '{n}. hatırlatıcı için bir kanal seç.', nsTooManyCalls: 'Listeye en çok 8 çağrı adı girer.', nsBadCall: 'Çağrı adı anlaşılmadı: {v}',
});
Object.assign(CPS_TEXT.en, {
  tabFeatures: 'v2.1 settings',
  nsIntro: 'The settings on this page are for TA8BMO v2.1 and later. A change goes into the codeplug at once; it is kept when you write to the radio or save the .g77.',
  nsOld: 'The firmware of the connected radio does not know these settings: the codeplug is written, the changes on this page are not sent. Update the radio to v2.1 first.',
  nsReset: 'Back to defaults', nsBad: 'This value cannot be used: {v}',
  nsKeys: 'Key shortcuts', nsKeysHint: 'What these keys do on the channel and VFO screens. "Standard": the key does what it always did.',
  nsSlots: ['SK1 short', 'SK1 long', 'SK2 short', 'Red short', 'Red long'],
  nsActs: ['Standard', 'Change the A/B side', 'A/B on/off', 'VFO ↔ channel', 'Send APRS position', 'Automatic APRS on/off', 'Night/day colours', 'Quick menu', 'Last heard', 'Scan', 'Key lock', 'DMR Monitor', 'Quick panel', 'Repeaters nearby', 'GPS on/off'],
  nsAuto: 'Automatic APRS', nsOn: 'On', nsFreq: 'Frequency (MHz)', nsInterval: 'Interval', nsFreqBusy: 'APRS frequency busy', nsChanBusy: 'Somebody talking on the channel',
  nsWaitMax: 'Longest wait', nsPosition: 'Position', nsProfile: 'APRS profile', nsPower: 'Power',
  nsBusy: ['Wait', 'Skip this one', 'Send anyway'], nsPositions: ['GPS only', 'GPS, else the fixed position', 'Fixed position'], nsProfileOwn: 'The radio’s built-in profile', nsPowerRadio: 'What the radio is set to',
  nsAutoHint: 'The radio sends its position at this interval. Not while the USB cable is in (unless Link is on) and not in hotspot mode.',
  nsMinutes: '{n} min', nsHours: '{n} h', nsSeconds: '{n} s',
  nsDigi: 'APRS digipeater', nsDigiHint: 'Sends the APRS packets it hears again. It works only while Tools > APRS digipeater is open and started on the radio; here are just its settings. Your country may require a permit.',
  nsSsid: 'SSID', nsPath: 'Paths it repeats', nsPaths: ['WIDE1-1 only (recommended)', 'WIDE1-1 and WIDE2'], nsDistance: 'Longest distance', nsNoLimit: 'No limit', nsNoPosition: 'Packets without a position',
  nsNoPositions: ['Do not repeat', 'Repeat'], nsPerHour: 'Transmissions an hour, at most', nsList: 'Callsign list', nsLists: ['Not used', 'Repeat only these', 'Repeat all but these'],
  nsCalls: 'Callsigns in the list', nsCallsHint: '8 at most, separated by commas. Without an SSID it means every SSID of that callsign (for example: TA1ABC, TA1XYZ-9).',
  nsBeacon: 'Its own beacon', nsNone: 'None', nsBeaconPosition: 'Beacon position', nsSymbol: 'Beacon symbol', nsBeaconWay: 'Beacon path', nsBeaconWays: ['Direct', 'Via WIDE2-1'],
  nsComment: 'Beacon comment (32 characters at most)', nsSymbols: ['Digipeater', 'Repeater', 'House', 'Tent', 'Gateway', 'Car', 'Person', 'Boat'],
  nsMic: 'Microphone gain', nsMicHint: 'Each digital mode has a microphone level of its own. "As DMR": the radio’s DMR microphone setting.', nsMicSame: 'As DMR', nsMicNormal: 'Normal level',
  nsTg: 'The talkgroup chosen', nsTgMode: 'A TG chosen with # or the knob', nsTgs: ['Kept (written to the channel)', 'Temporary (until the channel changes)'],
  nsPrio: 'Priority scan', nsPrioChannel: 'Priority channel', nsPrioEvery: 'How often it looks', nsPrioTalk: 'Also while listening to an FM conversation', nsPrioHint: 'While scanning, the radio looks at this channel now and then and goes there when it has a signal.',
  nsPrioNear: 'Priority channel: the one nearest to you (the one above if there is none)', nsPrioRoam: 'Change to a nearer channel by itself on the move (same zone, same mode)', nsPrioNearHint: 'These two need positions in the channels, and GPS on or a position set in the radio.',
  nsModes: 'VFO: P25', nsNac: 'P25 NAC (hexadecimal, 000–FFF)', nsNacHint: 'Empty: automatic, the NAC heard is used. The NAC of a channel is on the page of that channel.', nsNacBad: 'The NAC must be between 000 and FFF: {v}', nsNacAuto: 'automatic',
  nsBattery: 'Battery', nsWarn: 'Low battery message', nsStretch: 'Automatic APRS less often on a low battery', nsPercent: '{n} %', nsScreenUp: 'DM-1701: move the picture up', nsRows: '{n} rows',
  nsNet: 'Net reminders', nsNetHint: 'The time is the one the radio’s own clock shows. That clock must be set.', nsNetNo: 'Reminder {n}', nsDay: 'Day', nsTime: 'Time', nsBefore: 'Tell me before', nsGo: 'Go to the channel by itself', nsChannel: 'Channel',
  nsDays: ['Every day', 'Monday', 'Tuesday', 'Wednesday', 'Thursday', 'Friday', 'Saturday', 'Sunday'], nsAtTime: 'At the time itself', nsNoChannel: 'No channel chosen',
  nsNeedChannel: 'Choose a channel for reminder {n}.', nsTooManyCalls: 'The list takes 8 callsigns.', nsBadCall: 'Callsign not understood: {v}',
});

const NS = {
  AUTO_MINUTES: [10, 30, 60, 120, 180, 360, 720, 1440], AUTO_WAITS: [30, 60, 120, 300], SYMBOLS: ['/#', '/r', '/-', '/;', '/&', '/>', '/[', '/Y'],
  DISTANCES: [0, 5, 10, 25, 50, 100], BEACONS: [0, 10, 15, 30, 60], PER_HOUR: [60, 120, 240, 0], EVERY: [1, 2, 3, 5, 10], BEFORE: [0, 5, 10, 15],
  MIC: [['P25', 0], ['YSF', 1], ['NXDN', 2], ['M17', 3], ['D-STAR', 4]], MIC_ZERO: 5, MIC_STEP_DB: [3, 3, 3, 3, 1], // settings.h SETTINGS_DMR_MIC_ZERO; the steps as the radio's sound page shows them
};
const nsInBand = (hz) => (hz >= 136e6 && hz <= 174e6) || (hz >= 400e6 && hz <= 480e6);
const nsTime = (minutes) => (minutes % 60 || minutes < 60 ? t('nsMinutes', { n: minutes }) : t('nsHours', { n: minutes / 60 }));

// Callsigns typed in a line, as the radio keeps them: [list, ''], or null and what is wrong
function nsParseCalls(text) {
  const list = [];
  for (const c of text.toUpperCase().split(/[\s,;]+/).filter(Boolean)) {
    const m = /^([A-Z0-9]{3,6})(?:-(\d{1,2}))?$/.exec(c);
    if (!m || Number(m[2] || 0) > 15) return [null, t('nsBadCall', { v: c })];
    const call = m[1] + (Number(m[2] || 0) ? '-' + Number(m[2]) : '');
    if (!list.includes(call)) list.push(call);
  }
  return list.length > DIGI_CALLS ? [null, t('nsTooManyCalls')] : [list, ''];
}

// A DM-1701 starts with its picture moved up (batteryTime.c), the other radios do not
const NS_DM1701_UP = 3;
const nsDefault = (key, f) => (key === 'battery' && f[0] === 'screenUp' && (cps.info ? [8, 10].includes(cps.info.radioType) : ed.powerModel === 'DM1701') ? NS_DM1701_UP : f[3]);

function renderNewSettings() {
  const x = ed.cp.extra;
  if (!x.battery.stored && !ed.cp.extraDirty.has('battery')) for (const f of NEW_SETTINGS_FIELDS.battery) x.battery[f[0]] = nsDefault('battery', f);
  const status = el('p', { class: 'banner', hidden: true, 'aria-live': 'polite' });
  const say = (text) => banner(status, text ? 'error' : '', text);
  // A control's value goes into the codeplug when it changes
  const put = (key, name, value) => {
    const f = NEW_SETTINGS_FIELDS[key].find((d) => d[0] === name);
    if (!newSettingOk(key, f, value)) { say(t('nsBad', { v: value })); return false; }
    x[key][name] = value; ed.cp.extraDirty.add(key); endBulkUndo(); say(''); markDirty();
    return true;
  };
  const pick = (label, key, name, options, hint) => {
    const s = select(options, x[key][name]);
    s.dataset.ns = key + '.' + name;
    s.addEventListener('change', () => put(key, name, Number(s.value)));
    return field(label, s, hint);
  };
  const tick = (label, key, name) => {
    const c = check(label, x[key][name]);
    c.box.dataset.ns = key + '.' + name;
    c.box.addEventListener('change', () => put(key, name, c.box.checked ? 1 : 0));
    return c.node;
  };
  const frequency = (key) => {
    const i = el('input', { inputmode: 'decimal', autocomplete: 'off', value: (x[key].freq / 1e5).toFixed(5), 'data-ns': key + '.freq' });
    i.addEventListener('change', () => {
      const v = /^\s*\d{3}(?:[.,]\d{1,5})?\s*$/.test(i.value) ? Math.round(Number(i.value.trim().replace(',', '.')) * 1e5) : NaN;
      if (!(v >= 10000000 && v <= 60000000)) { say(t('eFreq')); i.value = (x[key].freq / 1e5).toFixed(5); return; }
      if (put(key, 'freq', v)) { i.value = (v / 1e5).toFixed(5); if (!nsInBand(v * 10)) banner(status, 'warn', t('wBand')); }
    });
    return field('nsFreq', i);
  };
  const nacText = () => (x.modes.p25Nac === 0xFFFF ? '' : x.modes.p25Nac.toString(16).toUpperCase().padStart(3, '0'));
  const nac = el('input', { maxlength: '3', autocomplete: 'off', value: nacText(), placeholder: t('nsNacAuto'), 'data-ns': 'modes.p25Nac' });
  nac.addEventListener('change', () => {
    const v = nac.value.trim();
    if (!/^[0-9a-f]{0,3}$/i.test(v)) { say(t('nsNacBad', { v })); nac.value = nacText(); return; }
    if (put('modes', 'p25Nac', v ? parseInt(v, 16) : 0xFFFF)) nac.value = nacText();
  });
  const names = (list) => list.map((text, i) => [i, text]);
  const powers = [[0, t('nsPowerRadio')], ...POWER_LABELS[ed.powerModel].slice(0, 9).map((l, i) => [i + 1, l])];
  const channels = [[0, t('nsNoChannel')], ...[...ed.cp.channels.values()].sort((a, b) => a.number - b.number).map((c) => [c.number, c.number + ' · ' + c.name + ' · ' + mhz(c.rxHz)])];
  const channelPick = (label, key, name) => {
    const n = x[key][name];
    return pick(label, key, name, n && !ed.cp.channels.has(n) ? [...channels, [n, '#' + n + ' ?']] : channels);
  };
  const card = (title, key, hint, ...rows) => el('section', { class: 'radio-card' }, el('h3', { text: t(title) }), hint ? el('p', { class: 'hint', text: t(hint) }) : null, ...rows,
    el('button', { type: 'button', class: 'mini ns-reset', text: t('nsReset'), onclick: () => {
      for (const f of NEW_SETTINGS_FIELDS[key]) x[key][f[0]] = nsDefault(key, f);
      ed.cp.extraDirty.add(key);
      endBulkUndo(); editorRender();
    } }));
  const pair = (...kids) => el('div', { class: 'grid2' }, ...kids);

  const calls = el('input', { autocomplete: 'off', value: range(DIGI_CALLS, (i) => [x.digi['call' + i]]).filter(Boolean).join(', '), placeholder: 'TA1ABC, TA1XYZ-9', 'data-ns': 'digi.calls' });
  calls.addEventListener('change', () => {
    const [list, problem] = nsParseCalls(calls.value);
    if (!list) { say(problem); return; }
    for (let i = 0; i < DIGI_CALLS; i++) x.digi['call' + i] = list[i] || '';
    calls.value = list.join(', '); ed.cp.extraDirty.add('digi'); endBulkUndo(); say(''); markDirty();
  });
  const comment = el('input', { maxlength: '32', autocomplete: 'off', value: x.digi.comment, 'data-ns': 'digi.comment' });
  comment.addEventListener('change', () => { comment.value = cleanName(comment.value, 32).replace(/[^ -~]/g, ''); put('digi', 'comment', comment.value); });

  const micOptions = (i) => [[0xFF, t(i === 4 ? 'nsMicNormal' : 'nsMicSame')],
    ...range(16, (v) => { const db = (v - NS.MIC_ZERO) * NS.MIC_STEP_DB[i]; return [[v, (db > 0 ? '+' : '') + db + ' dB']]; })];

  const reminders = range(NET_REMINDERS, (i) => {
    const time = el('input', { type: 'time', required: true, value: String(x.net['hour' + i]).padStart(2, '0') + ':' + String(x.net['minute' + i]).padStart(2, '0'), 'data-ns': 'net.time' + i });
    time.addEventListener('change', () => {
      const m = /^(\d{2}):(\d{2})/.exec(time.value);
      if (m) { put('net', 'hour' + i, +m[1]); put('net', 'minute' + i, +m[2]); }
    });
    const on = tick('nsOn', 'net', 'on' + i);
    on.querySelector('input').addEventListener('change', (e) => { if (e.target.checked && !x.net['channel' + i]) banner(status, 'warn', t('nsNeedChannel', { n: i + 1 })); });
    return [el('section', { class: 'radio-vfo' }, el('h4', { text: t('nsNetNo', { n: i + 1 }) }), on,
      pair(pick('nsDay', 'net', 'day' + i, names(t('nsDays'))), field('nsTime', time), channelPick('nsChannel', 'net', 'channel' + i),
        pick('nsBefore', 'net', 'before' + i, NS.BEFORE.map((m, n) => [n, m ? t('nsMinutes', { n: m }) : t('nsAtTime')]))),
      tick('nsGo', 'net', 'go' + i))];
  });

  const old = cps.info && !supportsNewSettings(cps.info);
  return el('div', { class: 'radio-grid ns-grid' },
    el('p', { class: old ? 'banner warn ns-wide' : 'hint ns-wide', text: t(old ? 'nsOld' : 'nsIntro') }),
    el('div', { class: 'ns-column' },
      card('nsKeys', 'keys', 'nsKeysHint', pair(...range(KEY_SLOTS, (i) => [pick(t('nsSlots')[i], 'keys', 'act' + i, names(t('nsActs')))]))),
      card('nsAuto', 'auto', 'nsAutoHint', tick('nsOn', 'auto', 'on'), pair(frequency('auto'),
        pick('nsInterval', 'auto', 'interval', NS.AUTO_MINUTES.map((m, i) => [i, nsTime(m)])),
        pick('nsFreqBusy', 'auto', 'freqBusy', names(t('nsBusy'))), pick('nsChanBusy', 'auto', 'chanBusy', names(t('nsBusy').slice(0, 2))),
        pick('nsWaitMax', 'auto', 'maxWait', NS.AUTO_WAITS.map((s, i) => [i, s < 60 ? t('nsSeconds', { n: s }) : t('nsMinutes', { n: s / 60 })])),
        pick('nsPosition', 'auto', 'position', names(t('nsPositions'))),
        pick('nsProfile', 'auto', 'profile', [[0, t('nsProfileOwn')], ...range(8, (i) => [[i + 1, (i + 1) + ' · ' + (ed.cp.aprsProfiles.get(i + 1)?.name || t('nsNone'))]])]),
        pick('nsPower', 'auto', 'power', powers))),
      card('nsPrio', 'priority', 'nsPrioHint', pair(channelPick('nsPrioChannel', 'priority', 'channel'), pick('nsPrioEvery', 'priority', 'every', NS.EVERY.map((s, i) => [i, t('nsSeconds', { n: s })]))),
        tick('nsPrioTalk', 'priority', 'inTalk'), tick('nsPrioNear', 'priority', 'nearest'), tick('nsPrioRoam', 'priority', 'roam'), el('p', { class: 'hint', text: t('nsPrioNearHint') })),
      card('nsModes', 'modes', '', field('nsNac', nac, t('nsNacHint'))),
      card('nsMic', 'mic', 'nsMicHint', pair(...NS.MIC.map(([name, i]) => pick(name, 'mic', 'gain' + i, micOptions(i))))),
      card('nsTg', 'keep', '', pick('nsTgMode', 'keep', 'temporary', names(t('nsTgs'))))),
    el('div', { class: 'ns-column' },
      card('nsDigi', 'digi', 'nsDigiHint', pair(frequency('digi'), pick('nsPower', 'digi', 'power', powers),
        pick('nsSsid', 'digi', 'ssid', range(16, (i) => [[i, String(i)]])), pick('nsPath', 'digi', 'path', names(t('nsPaths'))),
        pick('nsDistance', 'digi', 'distance', NS.DISTANCES.map((km, i) => [i, km ? km + ' km' : t('nsNoLimit')])), pick('nsNoPosition', 'digi', 'noPosition', names(t('nsNoPositions'))),
        pick('nsPerHour', 'digi', 'perHour', NS.PER_HOUR.map((n, i) => [i, n ? String(n) : t('nsNoLimit')])), pick('nsList', 'digi', 'listMode', names(t('nsLists')))),
        field('nsCalls', calls, t('nsCallsHint')),
        pair(pick('nsBeacon', 'digi', 'beacon', NS.BEACONS.map((m, i) => [i, m ? t('nsMinutes', { n: m }) : t('nsNone')])), pick('nsBeaconPosition', 'digi', 'position', names(t('nsPositions'))),
          pick('nsSymbol', 'digi', 'symbol', t('nsSymbols').map((n, i) => [i, n + ' (' + NS.SYMBOLS[i] + ')'])), pick('nsBeaconWay', 'digi', 'beaconWide', names(t('nsBeaconWays')))),
        field('nsComment', comment)),
      card('nsNet', 'net', 'nsNetHint', ...reminders),
      card('nsBattery', 'battery', '', pair(pick('nsWarn', 'battery', 'warnAt', [[0, t('off')], ...[20, 30, 40, 50].map((p) => [p, t('nsPercent', { n: p })])]),
        pick('nsScreenUp', 'battery', 'screenUp', range(9, (i) => [[i, i ? t('nsRows', { n: i }) : t('off')]]))), tick('nsStretch', 'battery', 'stretch'))),
    el('footer', { class: 'radio-actions' }, status));
}
