// Home page: texts in Turkish and English, language shared with the other pages.
'use strict';

const LANDING_TEXT = {
  tr: {
    fp9: 'Bilgisayar programı ve Android uygulaması yeni sürümü haber verir; yazılım dosyasını saklar, telsize internetsiz de yükler.',
    ft9: 'Kendi kendini yenileyen programlar',
    fp8: 'Kanalları, bölgeleri, kişileri, renkleri ve SSTV resimlerini tarayıcıda düzenleyin. Her yazmadan önce yedek alır.',
    ft8: 'Web CPS',
    fp7: 'SK1, SK2 ve kırmızı tuşa istediğiniz işi verin. İlk açılışta kısa bir tanıtım, menüde Yardım var.',
    ft7: 'Kendi kısayollarınız',
    appAlt: 'Bilgisayardaki TA8BMO programı ve telefondaki TA8BMO Link: telsizin ekranı ikisinde de görünüyor',
    dlMore: 'Ayrıntılar ve sorular',
    dlNote: 'Ücretsiz. Windows 10/11 ve Android 7 ve üstü. Uzaktan yayın için amatör telsiz belgesi ve dış anten gerekir.',
    dlApk: 'Android için indir (APK)',
    dlPc: 'Windows için indir',
    ap3: 'Ekrandaki tuş ya da telefonun ses kısma tuşu PTT olur. iPhone\'da aynı kod tarayıcıda açılır.',
    at3: 'Basın, konuşun',
    ap2: '"Telefonu bağla"ya basın, çıkan QR kodu Android uygulamasıyla okutun. Hesap, modem ayarı ve port açma gerekmez.',
    at2: 'Kodu okutun',
    ap1: 'Tek dosya, kurulum yok. Telsizi programlama kablosuyla takmanız yeter.',
    at1: 'Bilgisayar programını açın',
    appLead: 'Telsizi bilgisayara takın, ekrandaki kodu telefonla okutun. Evden uzaktayken de dinler, telsizin ekranını görür, tuşlarına basar ve konuşursunuz.',
    appTitle: 'Telsiziniz telefonunuzda',
    ctaApps: 'Telefondan kullan',
    announce: 'Son sürüm {v}, {d}. Neler değişti?',
    heroTitle: 'Telsizinizle yedi modda konuşun',
    lead: 'OpenGD77 tabanlı ücretsiz telsiz yazılımı. Tarayıcıdan yüklenir; menüsü Türkçe, istenirse sekiz dilde daha.',
    ctaFlash: 'Firmware yükle',
    starText: 'Hedefimiz 1.000 yıldız. Yıldız vermek ücretsizdir, GitHub hesabı yeter; projeyi başka amatörlerin bulmasını sağlar.',
    shot2: 'Kadran', shot3: 'Skala', shot4: 'Tuş takımı', 
    featTitle: 'Menüyü siz seçin',
    ft1: 'Dijital modlar', fp1: 'P25, NXDN, YSF, M17 ve D-STAR alma ve gönderme. "ALL" modu gelen modu kendisi bulur, aynı modda yanıtlarsınız.',
    ft2: 'A/B çift dinleme', fp2: 'İki kanalı ya da iki frekansı sırayla dinler, ikisini ekranda birden gösterir. Artık P25, YSF, NXDN, M17 ve D-STAR kanallarıyla da çalışır.',
    ft3: 'APRS ve GPS', fp3: 'Otomatik konum gönderme, yakındaki istasyonlar, mesaj kutusu ve tekrarlayıcı (digipeater). Bilgisayar programıyla iGate.',
    ft4: 'SSTV', fp4: 'Uzay istasyonundan ve amatörlerden gelen resimleri çözer, galeriye kaydeder, isterseniz geri gönderir. Doppler\'i kendisi izler.',
    ft5: 'DMR SMS', fp5: 'Telsizden kısa mesaj yazın, gelen kutusunu okuyun. DMR kanalında * tuşu yazma ekranını açar.',
    ft6: 'Araçlar', fp6: 'Yeni tilki avı ekranı, band scope, Yakın Sinyal, yakındaki röleler, DMR bulucu, 5-Ton, DTMF, mors ve RX kayıt.',
    stepsTitle: 'Üç adımda kurulum',
    st1: 'Yükleme moduna alın', sp1: 'Telsizi kapatın, kabloyu takın, PTT ile üst yan tuşa basılı tutarak açın.',
    st2: 'Sürüm, model ve dil', sp2: 'Sürümü, telsizinizin modelini ve menü dilini seçin.',
    st3: 'Yükle\'ye basın', sp3: 'DMR ses dosyası hazır gelir, başka bir şey seçmezsiniz.',
    radiosTitle: 'Desteklenen telsizler',
    modelWarn: 'Her modelin dosyası ayrıdır. Başka modelin dosyasını yüklemeyin.',
    ctaCps: 'Kodplug düzenle',
    need: 'Programlama kablosu ve bilgisayarda Chrome ya da Edge gerekir. Windows\'ta bir kez sürücü kurulur.',
    trial: 'Deneme aşamasında',
    relAll: 'Tüm sürümler',
    shotAlt: 'TA8BMO yüklü el telsizi; ekranda A ve B frekansları',
    featLead: 'Aynı menünün üç görünümü var. Beğendiğinizi telsizden seçersiniz, menü dilini de yüklerken: dokuz dil hazır.',
    starTitle: '1.000 yıldıza {n} kaldı',
    starTitleNo: 'GitHub\'da yıldız verin',
    starBtn: 'GitHub\'da yıldız ver',
    coffeeTitle: 'Kahve ısmarlayın',
    coffeeText: 'Bu yazılım ücretsiz ve öyle kalacak. İşinize yaradıysa bir kahveyle yeni sürümlere destek olabilirsiniz.',
    coffeeBtn: 'Kahve ısmarla',
    coffeeNote: 'Bağış bir hediyedir; karşılığında lisans, destek ya da garanti verilmez.',
    footIssues: 'Hata bildir',
  },
  en: {
    fp9: 'The PC program and the Android app tell you about new versions. The PC program keeps the firmware file and can load it without internet.',
    ft9: 'Programs that update themselves',
    fp8: 'Edit channels, zones, contacts, colours and SSTV pictures in the browser. It makes a backup before every write.',
    ft8: 'Web CPS',
    fp7: 'Give SK1, SK2 and the red key the job you want. A short introduction at first start, and Help in the menu.',
    ft7: 'Your own shortcuts',
    appAlt: 'The TA8BMO program on a PC and TA8BMO Link on a phone, both showing the radio\'s screen',
    dlMore: 'Details and questions',
    dlNote: 'Free. Windows 10/11, and Android 7 or newer. Transmitting remotely needs an amateur licence and an outdoor antenna.',
    dlApk: 'Download for Android (APK)',
    dlPc: 'Download for Windows',
    ap3: 'The button on the screen or the phone\'s volume-down key is your PTT. On an iPhone the same code opens in the browser.',
    at3: 'Press and talk',
    ap2: 'Press "Connect a phone" and scan the QR code with the Android app. No account, no router settings, no port forwarding.',
    at2: 'Scan the code',
    ap1: 'One file, nothing to install. Plug the radio in with its programming cable.',
    at1: 'Open the PC program',
    appLead: 'Plug the radio into your PC and scan the code on the screen. From anywhere you listen, see the radio\'s screen, press its keys and talk.',
    appTitle: 'Your radio, on your phone',
    ctaApps: 'Use it from your phone',
    announce: 'Latest version {v}, {d}. What changed?',
    heroTitle: 'Talk in seven modes from one handheld',
    lead: 'Free radio firmware based on OpenGD77. It installs from your browser and speaks nine menu languages.',
    ctaFlash: 'Flash firmware',
    starText: 'The goal is 1,000 stars. A star is free, all it takes is a GitHub account, and it helps other hams find the project.',
    shot2: 'Dial', shot3: 'Scale', shot4: 'Keypad', 
    featTitle: 'Pick your menu',
    ft1: 'Digital modes', fp1: 'P25, NXDN, YSF, M17 and D-STAR, receive and transmit. "ALL" mode finds the mode by itself and you answer in it.',
    ft2: 'A/B dual watch', fp2: 'Listens to two channels or frequencies in turn and shows both on screen. Now with P25, YSF, NXDN, M17 and D-STAR channels too.',
    ft3: 'APRS and GPS', fp3: 'Automatic beacons, stations nearby, a message box and a digipeater. With the PC program, an iGate.',
    ft4: 'SSTV', fp4: 'Decodes pictures from the space station and other hams, keeps them in a gallery and can send them again. Follows the Doppler shift by itself.',
    ft5: 'DMR SMS', fp5: 'Write text messages on the radio and read your inbox. On a DMR channel the * key opens the page to write one.',
    ft6: 'Tools', fp6: 'New fox hunt screen, band scope, Near Signal, repeaters nearby, DMR finder, 5-Tone, DTMF, Morse and RX recorder.',
    stepsTitle: 'Install in three steps',
    st1: 'Enter update mode', sp1: 'Turn the radio off, plug in the cable, then hold PTT and the top side key while turning it on.',
    st2: 'Version, model, language', sp2: 'Choose the version, your radio\'s model and the menu language.',
    st3: 'Press Flash', sp3: 'The DMR audio file is already included; nothing else to choose.',
    radiosTitle: 'Supported radios',
    modelWarn: 'Each model has its own file. Never flash another model\'s file.',
    ctaCps: 'Edit codeplug',
    need: 'You need the programming cable and a computer with Chrome or Edge. Windows needs a one-time driver step.',
    trial: 'In trial',
    relAll: 'All releases',
    shotAlt: 'A handheld radio running TA8BMO, with frequencies A and B on its screen',
    featLead: 'The same menu comes in three looks. You choose one on the radio, and the menu language when you flash.',
    starTitle: '{n} stars to go until 1,000',
    starTitleNo: 'Star it on GitHub',
    starBtn: 'Star on GitHub',
    coffeeTitle: 'Buy me a coffee',
    coffeeText: 'This firmware is free and will stay free. If it is useful to you, a coffee supports the next versions.',
    coffeeBtn: 'Buy me a coffee',
    coffeeNote: 'A donation is a gift and comes with no licence, support or warranty.',
    footIssues: 'Report a bug',
  },
};

let currentLang = 'en';
try { currentLang = localStorage.getItem('flasherLang') || 'en'; } catch (e) { /* default */ }
let latestRelease = null;
const STAR_GOAL = 1000;

// The stars so far, on a tuning scale from 0 to the goal
function renderStars(stars) {
  const t = LANDING_TEXT[currentLang] || LANDING_TEXT.en;
  const known = stars > 0 && stars < STAR_GOAL;
  document.getElementById('starTitle').textContent = known ? t.starTitle.replace('{n}', (STAR_GOAL - stars).toLocaleString(currentLang)) : t.starTitleNo;
  const scale = document.getElementById('starScale');
  scale.style.display = known ? '' : 'none';
  if (!known) return;
  const x = (n) => (5 + n * 630 / STAR_GOAL).toFixed(1);
  const step = STAR_GOAL / 100;
  let out = '';
  for (let n = 0; n <= STAR_GOAL; n += step) {
    const long = n % (10 * step) === 0;
    out += `<line${n <= stars ? ' class="on"' : ''} x1="${x(n)}" x2="${x(n)}" y1="14" y2="${long ? 38 : 28}"/>`;
    if (n % (20 * step) === 0) out += `<text x="${x(n)}" y="58">${n}</text>`;
  }
  scale.innerHTML = out + `<path d="M${x(stars)} 13l-6-11h12z"/>`;
}

function landingSetLang(lang) {
  const t = LANDING_TEXT[lang] ? LANDING_TEXT[lang] : LANDING_TEXT.en;
  document.documentElement.lang = lang;
  document.querySelectorAll('[data-i18n]').forEach((e) => { e.textContent = t[e.dataset.i18n] || ''; });
  document.querySelectorAll('[data-i18n-alt]').forEach((e) => { e.alt = t[e.dataset.i18nAlt] || ''; });
  document.querySelectorAll('[data-lang]').forEach((b) => b.setAttribute('aria-pressed', String(b.dataset.lang === lang)));
  const ann = document.getElementById('announce');
  if (latestRelease) {
    const date = new Date(latestRelease.published).toLocaleDateString(lang, { day: 'numeric', month: 'long', year: 'numeric' });
    const [before, after] = t.announce.replace('{v}', latestRelease.tag).replace('{d}', date).split('. ');
    const link = document.createElement('a');
    link.href = latestRelease.url; link.target = '_blank'; link.rel = 'noopener'; link.textContent = after;
    ann.replaceChildren(before + '. ', link);
    ann.hidden = false;
  }
  renderStars(window.siteStars);
  try { localStorage.setItem('flasherLang', lang); } catch (e) { /* not stored */ }
}

document.querySelectorAll('[data-lang]').forEach((b) => b.addEventListener('click', () => {
  currentLang = b.dataset.lang;
  landingSetLang(currentLang);
}));
landingSetLang(currentLang);

// Latest release for the line under the buttons.
fetch('firmware/index.json', { cache: 'no-cache' })
  .then((r) => (r.ok ? r.json() : null))
  .then((j) => {
    if (!j || !j.releases || !j.releases.length) return;
    // Only an All Mode release (v2.0 on) is announced as one: before v2.0 is out, the line stays hidden.
    latestRelease = j.releases.find((r) => parseFloat(String(r.tag).replace(/^v/i, '')) >= 2) || null;
    if (!latestRelease) return;
    landingSetLang(currentLang);
  })
  .catch(() => { /* line stays hidden */ });

document.addEventListener('sitestars', () => renderStars(window.siteStars));
