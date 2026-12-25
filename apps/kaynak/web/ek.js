// Copyright (C) 2026 TA8BMO
// Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
// In front of the site's pages when they are inside the application: the radio's port is asked back from the phone link before the
// page opens it, and given back when the page closes it. The pages themselves are the site's, unchanged.
(() => {
  'use strict';
  const yap = (ne, veri) => fetch('/yap/' + ne, { method: 'POST', keepalive: true, headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(veri || {}) });
  let open = 0;
  async function birak() {
    const r = await yap('birak');
    if (!r.ok) throw new DOMException(document.documentElement.lang === 'tr' || localStorage.getItem('flasherLang') === 'tr' ? 'Telefondan yayın yapılıyor. Bitince yeniden dene.' : 'A phone is transmitting. Try again when it has ended.', 'InvalidStateError');
  }
  const al = () => { if (!open) yap('al'); };
  if (window.Serial && window.SerialPort) {
    const { requestPort } = Serial.prototype, { open: ac, close: kapat } = SerialPort.prototype;
    Serial.prototype.requestPort = async function (...a) { await birak(); try { return await requestPort.apply(this, a); } catch (e) { al(); throw e; } };
    SerialPort.prototype.open = async function (...a) {
      await birak();
      for (let i = 0; ; i++) {
        try { const r = await ac.apply(this, a); open++; return r; }
        catch (e) { if (e.name !== 'NetworkError' || i >= 5) { al(); throw e; } await new Promise((k) => setTimeout(k, 300)); } // Windows lets a port go a moment late
      }
    };
    SerialPort.prototype.close = async function (...a) { try { return await kapat.apply(this, a); } finally { if (open) { open--; al(); } } };
  }
  // "Take the radio back" in the phone section: as the page's own Disconnect, and not in the middle of a read or a write
  window.ta8bmoBirak = () => {
    try { if (typeof cps !== 'undefined') { if (cps.busy) return false; if (cps.link) { disconnect(); return true; } } } catch (e) { /* a page without a radio */ }
    yap('al', { bekle: 0 }); return true;
  };
  // Links that lead out open in the user's own browser; the driver helper starts from here, there is nothing to download
  document.addEventListener('click', (e) => {
    const a = e.target.closest && e.target.closest('a[href]'); if (!a) return; const u = a.getAttribute('href');
    if (/^\s*javascript:/i.test(u)) { e.preventDefault(); return; }
    if (/TA8BMO_Driver_Setup\.cmd/.test(u)) { e.preventDefault(); yap('surucu'); } else if (/^https:/.test(u)) { e.preventDefault(); yap('git', { u }); }
  }, true);
  // The loader: a button that keeps the chosen firmware on this computer, for a day without internet
  addEventListener('DOMContentLoaded', () => {
    const f = document.getElementById('flashBtn'); if (!f || typeof prepareImage !== 'function') return;
    const tr = localStorage.getItem('flasherLang') === 'tr', b = document.createElement('button'), p = document.createElement('p'); b.type = 'button'; b.className = 'secondary'; b.id = 'saklaBtn'; b.textContent = tr ? 'İnternetsiz kullanım için sakla' : 'Keep for use without internet'; p.className = 'hint';
    const durum = () => yap('depo').then((r) => r.json()).then((d) => { p.textContent = (tr ? 'Yüklediğin ya da sakladığın sürümler bu bilgisayarda kalır; internet yokken de buradan yüklenir. ' : 'The versions you load or keep stay on this computer and can be loaded from here without internet. ')
      + (d.donor ? (tr ? 'Bu bilgisayar kendi dosyanı internetsiz yüklemeye de hazır.' : 'This computer is ready to load your own file without internet, too.') : (tr ? 'Kendi dosyanı internetsiz yükleyebilmek için bu programın bir kez internete bağlı çalışması gerekir (ses kodeği bir kez iner).' : 'To load your own file without internet, this program has to have run with internet once (the voice codec is fetched once).')); }, () => {});
    durum(); let nabiz = null; const eskiBusy = window.setBusy; // the program does not renew itself while the radio is being written
    window.setBusy = (v) => { clearInterval(nabiz); yap('mesgul', { v: !!v }); if (v) nabiz = setInterval(() => yap('mesgul', { v: true }), 30000); eskiBusy(v); };
    f.parentElement.append(b); f.parentElement.after(p);
    b.addEventListener('click', async () => { const m = missingStep(false); if (m) return showResult('warn', t(m)); setBusy(true); b.disabled = true; try { await prepareImage(); durum(); showResult('ok', tr ? 'Bu sürüm artık internetsiz de yüklenebilir.' : 'This version can now be loaded without internet.'); } catch (e) { showError(e); } finally { document.getElementById('progressWrap').hidden = true; setBusy(false); b.disabled = false; } });
  });
  addEventListener('pagehide', () => { if (open) { open = 0; yap('al'); } });
})();
