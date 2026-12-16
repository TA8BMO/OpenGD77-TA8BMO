// Home page: texts in Turkish and English, language shared with the other pages.
'use strict';

const LANDING_TEXT = {
  tr: {
    announce: '{v} yayında: All Mode, MD-UV390 Plus 10W ve MD-UV390 / MD-UV380 5W, yedi menü dili · <b>Sürüm notları →</b>',
    pill: 'TYT MD-UV390 / MD-UV380 için',
    heroTitle: 'Tek telsizde <em>yedi mod</em>.',
    lead: 'OpenGD77 tabanlı TA8BMO All Mode: DMR ve FM\'in yanında APRS, 5-Ton, P25, NXDN, YSF, M17 ve D-STAR. Menü dilini siz seçersiniz, kurulum tarayıcıdan.',
    dot1: 'Ücretsiz; yalnızca programlama kablosu gerekir',
    dot2: 'Bilgisayarda Chrome veya Edge ile yüklenir; Windows\'ta bir kez sürücü kurulur',
    dot3: 'Kodplug\'ı tarayıcıdan okuyup yazan Web CPS',
    ctaFlash: 'Firmware yükle',
    ctaFeatures: 'Tüm özellikler →',
    edTitle: 'Hangi sürümü yükleyeyim?',
    edLead: 'Yeni kuruluma All Mode v2.0.1 önerilir. İki sürüm de 10W ve 5W için ayrı dosyadır; yükleyicide modelinizi seçersiniz.',
    amTag: 'Önerilen',
    amText: 'Her şey tek firmware\'de: DMR, FM, APRS ve 5-Ton\'un yanında P25, NXDN, YSF, M17, D-STAR, A/B çift dinleme, P25 trunk dinleme, band scope, Yakın Sinyal ve telefondan Link. Menü dilini yüklerken seçersiniz.',
    amBtn: 'All Mode v2.0.1 yükle',
    clName: 'Klasik v1.2',
    clTag: 'Önceki sürüm',
    clText: 'DMR, FM, APRS, 5-Ton ANI, mors ve tilki avı; beş dil tek dosyada. Dijital modlar, A/B ve Link yok. Eski sürüme dönmek isteyenler için.',
    clBtn: 'Yükleyicide v1.2\'yi seçin',
    cmpFeature: 'Özellik',
    cmp1: 'DMR ve FM',
    cmp2: 'APRS ve GPS',
    cmp3: '5-Ton ANI, mors, tilki avı',
    cmp4: 'P25, NXDN, YSF, M17, D-STAR',
    cmp5: 'A/B çift dinleme',
    cmp6: 'Band scope, Yakın Sinyal, Link',
    cmp7: 'Menü dili', cmp7a: 'Yüklerken seçilir', cmp7c: 'Beşi tek dosyada',
    phTitle: 'Telsiziniz cebinizde',
    phText: 'Telsiz evde bilgisayara bağlıyken telefondan dinleyin, ekranını görün, konuşun. Android uygulaması var; iPhone\'da Safari\'den çalışır. Evin dışından Tailscale ile, port açmadan.',
    phBtn: 'Telefon kurulumu',
    starTitle: 'Beğendiyseniz bir yıldız verin',
    starText: 'GitHub\'daki yıldızlar projeyi başka amatörlerin bulmasını sağlar. Hata ya da öneri için GitHub\'da bir konu (issue) açabilirsiniz.',
    starBtn: '⭐ GitHub\'da yıldız ver',
    shotTitle: 'Ekrandan görüntüler',
    shotLead: 'Firmware\'in kendisinden alındı (İngilizce menü). Menü görünümünü Ekran ayarlarından seçersiniz: Kadran, Skala ya da Tuşlar.',
    shot1: 'A/B: iki frekans birden', shot2: 'Menü: Kadran', shot3: 'Menü: Skala', shot4: 'Menü: Tuşlar', shot5: 'Ekran ayarları',
    featTitle: 'Neler yapabilir',
    ft1: 'Dijital modlar', fp1: 'P25, NXDN, YSF, M17 ve D-STAR alma ve gönderme; P25 trunk dinleme.',
    ft2: 'A/B çift dinleme', fp2: 'İki kanalı ya da iki frekansı sırayla dinler, ikisini ekranda birden gösterir. Son konuşan istasyon ekranda kalır.',
    ft3: 'APRS ve GPS', fp3: 'Konum gönderme, duyulan istasyonlar listesi, mesafe, yön ve pusula.',
    ft4: 'Araçlar', fp4: '5-Ton çağrı ve ANI, mors gönderme ve çözme, tilki avı, RX kayıt, röle ton testi.',
    ft5: 'Band scope ve Yakın Sinyal', fp5: 'Bandı tarayıp hareketi gösterir; Yakın Sinyal çevredeki en güçlü yayını bulur.',
    ft6: 'Telefondan Link', fp6: 'Telsiz bilgisayara bağlıyken telefondan dinleyin, ekranını görün, konuşun. Android uygulaması ve iPhone için web.',
    fp7: 'Kanal, bölge ve kişi düzenleme; CSV; otomatik yedekle telsize yazma.',
    ft8: 'Menü dilini siz seçin', fp8: 'Yüklerken Türkçe, İngilizce, İspanyolca, Rusça, Almanca, Fransızca ya da Portekizce. Başka dile geçince kanallarınız silinmez.',
    stepsTitle: 'Üç adımda kurulum',
    st1: 'Yükleme moduna alın', sp1: 'Telsizi kapatın, kabloyu takın, PTT ile üst yan tuşa basılı tutarak açın.',
    st2: 'Sürüm, model ve dil', sp2: 'Sürümü, telsizinizin modelini (10W ya da 5W) ve menü dilini seçin.',
    st3: 'Yükle\'ye basın', sp3: 'DMR ses dosyası hazır gelir, başka bir şey seçmezsiniz.',
    radiosTitle: 'Desteklenen telsizler',
    supported: 'Destekleniyor',
    modelWarn: '10W dosyasını 5W\'a, 5W dosyasını 10W\'a yüklemeyin.',
    supportText: 'Yazılım ücretsiz ve hep ücretsiz kalacak. İşinize yaradıysa bir kahve ısmarlayabilirsiniz; bağış bir hediyedir, karşılığında lisans, destek ya da garanti verilmez.',
  },
  en: {
    announce: '{v} is out: All Mode, MD-UV390 Plus 10W and MD-UV390 / MD-UV380 5W, seven menu languages · <b>Release notes →</b>',
    pill: 'For the TYT MD-UV390 / MD-UV380',
    heroTitle: '<em>Seven modes</em> on one radio.',
    lead: 'TA8BMO All Mode, based on OpenGD77: APRS, 5-Tone, P25, NXDN, YSF, M17 and D-STAR next to DMR and FM. You pick the menu language, and install from the browser.',
    dot1: 'Free; only the programming cable is needed',
    dot2: 'Flashes from a computer in Chrome or Edge; Windows needs a one-time driver step',
    dot3: 'Web CPS reads and writes the codeplug in the browser',
    ctaFlash: 'Flash firmware',
    ctaFeatures: 'All features →',
    edTitle: 'Which version should I flash?',
    edLead: 'All Mode v2.0.1 is recommended for a new install. Both versions come as separate files for the 10W and the 5W; you pick your model in the loader.',
    amTag: 'Recommended',
    amText: 'Everything in one firmware: P25, NXDN, YSF, M17 and D-STAR next to DMR, FM, APRS and 5-Tone, plus A/B dual watch, P25 trunk listening, band scope, Near Signal and Link from your phone. You pick the menu language when you flash.',
    amBtn: 'Flash All Mode v2.0.1',
    clName: 'Classic v1.2',
    clTag: 'Previous version',
    clText: 'DMR, FM, APRS, 5-Tone ANI, Morse and fox hunt; five languages in one file. No digital modes, A/B or Link. For going back to the old version.',
    clBtn: 'Pick v1.2 in the loader',
    cmpFeature: 'Feature',
    cmp1: 'DMR and FM',
    cmp2: 'APRS and GPS',
    cmp3: '5-Tone ANI, Morse, fox hunt',
    cmp4: 'P25, NXDN, YSF, M17, D-STAR',
    cmp5: 'A/B dual watch',
    cmp6: 'Band scope, Near Signal, Link',
    cmp7: 'Menu language', cmp7a: 'Picked when flashing', cmp7c: 'All five in one file',
    phTitle: 'Your radio in your pocket',
    phText: 'With the radio on a PC at home, listen, see its screen and talk from your phone. There is an Android app; on iPhone it runs in Safari. From away, over Tailscale, with no port forwarding.',
    phBtn: 'Phone setup',
    starTitle: 'Like it? Give it a star',
    starText: 'Stars on GitHub help other hams find the project. For bugs or ideas, open an issue on GitHub.',
    starBtn: '⭐ Star on GitHub',
    shotTitle: 'Screenshots',
    shotLead: 'Taken from the firmware itself (English menus). You pick the menu look in the display options: Dial, Scale or Keypad.',
    shot1: 'A/B: two frequencies at once', shot2: 'Menu: Dial', shot3: 'Menu: Scale', shot4: 'Menu: Keypad', shot5: 'Display options',
    featTitle: 'What it can do',
    ft1: 'Digital modes', fp1: 'P25, NXDN, YSF, M17 and D-STAR, receive and transmit; P25 trunk listening.',
    ft2: 'A/B dual watch', fp2: 'Listens to two channels or frequencies in turn and shows both on screen. The last station heard stays on it.',
    ft3: 'APRS and GPS', fp3: 'Position beacons, list of stations heard, distance, bearing and compass.',
    ft4: 'Tools', fp4: '5-Tone calls and ANI, Morse sending and decoding, fox hunt, RX recorder, repeater tone test.',
    ft5: 'Band scope and Near Signal', fp5: 'Sweeps the band to show activity; Near Signal finds the strongest transmission nearby.',
    ft6: 'Link from your phone', fp6: 'With the radio on a PC, listen, see its screen and talk from your phone. Android app, and the web on iPhone.',
    fp7: 'Edit channels, zones and contacts; CSV; write to the radio with an automatic backup.',
    ft8: 'Pick the menu language', fp8: 'Turkish, English, Spanish, Russian, German, French or Portuguese, chosen when you flash. Switching keeps your channels.',
    stepsTitle: 'Install in three steps',
    st1: 'Enter update mode', sp1: 'Turn the radio off, plug in the cable, then hold PTT and the top side key while turning it on.',
    st2: 'Version, model, language', sp2: 'Choose the version, your radio\'s model (10W or 5W) and the menu language.',
    st3: 'Press Flash', sp3: 'The DMR audio file is already included; nothing else to choose.',
    radiosTitle: 'Supported radios',
    supported: 'Supported',
    modelWarn: 'Never flash the 10W file on a 5W radio, or the 5W file on a 10W radio.',
    supportText: 'The firmware is free and will stay free. If it helps you, you can buy me a coffee; a donation is a gift and comes with no licence, support or warranty.',
  },
};

let latestRelease = null;

function landingSetLang(lang) {
  const t = LANDING_TEXT[lang] ? LANDING_TEXT[lang] : LANDING_TEXT.en;
  document.documentElement.lang = lang;
  document.querySelectorAll('[data-i18n]').forEach((e) => { e.textContent = t[e.dataset.i18n] || ''; });
  document.querySelectorAll('[data-i18n-html]').forEach((e) => { e.innerHTML = t[e.dataset.i18nHtml] || ''; });
  document.querySelectorAll('[data-lang]').forEach((b) => b.setAttribute('aria-pressed', String(b.dataset.lang === lang)));
  const ann = document.getElementById('announce');
  if (latestRelease) {
    const span = document.createElement('span');
    span.textContent = latestRelease.tag;
    ann.innerHTML = t.announce.replace('{v}', span.innerHTML);
    ann.href = latestRelease.url;
    ann.hidden = false;
  }
  try { localStorage.setItem('flasherLang', lang); } catch (e) { /* not stored */ }
}

let currentLang = 'en';
try { currentLang = localStorage.getItem('flasherLang') || 'en'; } catch (e) { /* default */ }

document.querySelectorAll('[data-lang]').forEach((b) => b.addEventListener('click', () => {
  currentLang = b.dataset.lang;
  landingSetLang(currentLang);
}));
landingSetLang(currentLang);

// Latest release for the announcement strip and the edition card.
fetch('firmware/index.json', { cache: 'no-cache' })
  .then((r) => (r.ok ? r.json() : null))
  .then((j) => {
    if (!j || !j.releases || !j.releases.length) return;
    // Only an All Mode release (v2.0 on) is announced as one: before v2.0 is out, the strip stays hidden.
    latestRelease = j.releases.find((r) => parseFloat(String(r.tag).replace(/^v/i, '')) >= 2) || null;
    if (!latestRelease) return;
    const v = document.getElementById('amVersion');
    if (v) v.textContent = latestRelease.tag;
    landingSetLang(currentLang);
  })
  .catch(() => { /* strip stays hidden */ });

// Hero radio: show the real screens one after another (not when the user asks for less motion).
(function () {
  const imgs = document.querySelectorAll('.radio .screen.real img');
  if (imgs.length < 2 || (window.matchMedia && window.matchMedia('(prefers-reduced-motion: reduce)').matches)) return;
  let i = 0;
  setInterval(() => {
    imgs[i].classList.remove('on');
    i = (i + 1) % imgs.length;
    imgs[i].classList.add('on');
  }, 3500);
})();
