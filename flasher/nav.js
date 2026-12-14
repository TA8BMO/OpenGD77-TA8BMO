// Shared site header: translates the navigation links and follows the
// language buttons that each page already handles (same localStorage key).
'use strict';

(function () {
  const NAV_TEXT = {
    tr: { navHome: 'Ana sayfa', navFeatures: 'Özellikler', navEditions: 'Sürümler', navLoader: 'Yükleyici', navCps: 'Web CPS', navPhone: 'Telefon', navGuide: 'Kılavuz' },
    en: { navHome: 'Home', navFeatures: 'Features', navEditions: 'Editions', navLoader: 'Loader', navCps: 'Web CPS', navPhone: 'Phone app', navGuide: 'Guide' },
  };
  function apply(lang) {
    const t = NAV_TEXT[lang] || NAV_TEXT.en;
    document.querySelectorAll('[data-nav]').forEach((e) => { e.textContent = t[e.dataset.nav] || ''; });
  }
  let lang = 'en';
  try { lang = localStorage.getItem('flasherLang') || 'en'; } catch (e) { /* default */ }
  apply(lang);
  document.querySelectorAll('[data-lang]').forEach((b) => b.addEventListener('click', () => apply(b.dataset.lang)));
})();
