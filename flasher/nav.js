// Shared site header: translates the navigation links and follows the
// language buttons that each page already handles (same localStorage key).
'use strict';

(function () {
  const NAV_TEXT = {
    tr: { navLoader: 'Firmware yükle', navCps: 'Web CPS', navPhone: 'Uygulamalar', navGuide: 'Kılavuz', navStar: 'Yıldız ver', navCoffee: 'Kahve ısmarla' },
    en: { navLoader: 'Flash firmware', navCps: 'Web CPS', navPhone: 'Apps', navGuide: 'Guide', navStar: 'Star', navCoffee: 'Buy me a coffee' },
  };
  function apply(lang) {
    const t = NAV_TEXT[lang] || NAV_TEXT.en;
    document.querySelectorAll('[data-nav]').forEach((e) => { e.textContent = t[e.dataset.nav] || ''; });
    document.querySelectorAll('[data-nav-label]').forEach((e) => { e.setAttribute('aria-label', t[e.dataset.navLabel]); });
  }
  let lang = 'en';
  try { lang = localStorage.getItem('flasherLang') || 'en'; } catch (e) { /* default */ }
  apply(lang);
  document.querySelectorAll('[data-lang]').forEach((b) => b.addEventListener('click', () => apply(b.dataset.lang)));

  // How many stars the project has. GitHub answers 60 such questions an hour per visitor, so one answer serves for half an hour.
  function stars(n) {
    window.siteStars = n;
    document.querySelectorAll('[data-stars]').forEach((e) => { e.textContent = n; });
    document.dispatchEvent(new Event('sitestars'));
  }
  let kept = null;
  try { kept = JSON.parse(sessionStorage.getItem('siteStars')); } catch (e) { /* none */ }
  if (kept && Date.now() - kept.at < 1800000) { stars(kept.n); return; }
  fetch('https://api.github.com/repos/TA8BMO/OpenGD77-TA8BMO')
    .then((r) => (r.ok ? r.json() : null))
    .then((j) => {
      if (!j || !(j.stargazers_count > 0)) return;
      stars(j.stargazers_count);
      try { sessionStorage.setItem('siteStars', JSON.stringify({ n: j.stargazers_count, at: Date.now() })); } catch (e) { /* not kept */ }
    })
    .catch(() => { /* the button stands without a number */ });
})();
