(() => {
  const find = selector => document.querySelector(selector);
  const display = find('#display');
  const preview = display.src;
  const start = find('#simStart');
  const status = find('#simStatus');
  const panel = find('.radio');
  const info = find('.sim-info');
  const dialog = find('#closeup');
  const home = find('#home');
  const long = find('#longPress');
  const chord = find('#combine');
  const end = find('#simEnd');
  const ptt = panel.querySelector('[data-key="PTT"]');
  const storage = 'ta8bmo-live-radio';
  let id = null;
  let version = 0;
  let timer;
  let sending = false;
  let ready = false;
  let modifier = '';
  let inputCount = 0;
  let held = null;
  const statusText = value => { if (status.textContent !== value) status.textContent = value; };
  const pressed = button => button.getAttribute('aria-pressed') === 'true';
  const toggle = (button, value) => button.setAttribute('aria-pressed', String(value));
  const letters = ['', 'ABC', 'DEF', 'GHI', 'JKL', 'MNO', 'PQRS', 'TUV', 'WXYZ', '', '', ''];
  [...'123456789*0#'].forEach((symbol, i) => {
    const button = document.createElement('button');
    button.dataset.key = ({ '*': 'STAR', '#': 'HASH' })[symbol] || symbol;
    button.textContent = symbol;
    const sub = document.createElement('sub');
    sub.textContent = letters[i];
    button.append(sub);
    find('.keypad').append(button);
  });
  const buttons = Array.from(panel.querySelectorAll('[data-key]'));
  function setReady(value) {
    ready = value;
    panel.setAttribute('aria-busy', String(Boolean(id) && !value));
    for (const button of [...buttons, long, chord]) button.disabled = !value;
  }
  function clearChord() {
    modifier = '';
    toggle(chord, false);
    for (const button of buttons) {
      if (['SK1','SK2'].includes(button.dataset.key)) button.removeAttribute('aria-pressed');
    }
  }
  function hint() {
    if (modifier) return modifier + ' basılı. İkinci tuşu seç.';
    if (pressed(chord)) return 'Yan tuşu seç (SK1 veya SK2).';
    if (pressed(long)) return 'Uzun basılacak tuşu seç.';
    if (pressed(ptt)) return 'PTT basılı. Bırakmak için tekrar dokun.';
    return 'Menüye yeşil tuşla gir. Ayarı kadranla değiştir.';
  }
  const endpoint = (sid, op) => '/api/radio/' + sid + '/' + op;
  const post = url => fetch(url, { method: 'POST', headers: { 'X-Radio-Panel': '1' } });
  function reset(message) {
    clearTimeout(timer);
    id = null;
    sessionStorage.removeItem(storage);
    version = 0;
    sending = false;
    setReady(false);
    clearChord();
    toggle(ptt, false);
    toggle(long, false);
    display.src = preview;
    display.alt = 'MD-UV390 Plus VFO ekranı';
    find('#fullKeys').hidden = find('.sim-tools').hidden = true;
    start.hidden = false;
    start.disabled = false;
    statusText(message);
  }
  async function poll(sid) {
    if (id !== sid) return;
    if (document.hidden) {
      timer = setTimeout(() => poll(sid), 1500);
      return;
    }
    const observed = inputCount;
    try {
      const response = await fetch(endpoint(sid, 'state'));
      if (id !== sid) return;
      if (response.status === 404) return reset('Oturum sona erdi. Yeni bir telsiz başlatabilirsin.');
      if (!response.ok) throw new Error();
      const state = await response.json();
      if (id !== sid) return;
      if (state.phase === 'error') {
        post(endpoint(sid, 'end')).catch(() => {});
        return reset('Firmware başlatılamadı. Yeniden deneyebilirsin.');
      }
      if (state.version !== version && state.version > 0) {
        display.src = endpoint(sid, 'screen') + '?v=' + state.version;
        display.alt = 'Çalışan firmware’in LCD ekranı';
        version = state.version;
      }
      if (!sending && observed === inputCount) {
        toggle(ptt, Boolean(state.ptt));
        setReady(['ready','tick'].includes(state.phase));
        statusText(ready ? hint() : state.phase === 'boot' ? 'Firmware açılıyor. İlk açılış yaklaşık iki dakika sürer.' : 'Tuş işleniyor…');
      }
    } catch {
      if (id !== sid) return;
      setReady(false);
      statusText('Bağlantı bekleniyor…');
    }
    if (id === sid) timer = setTimeout(() => poll(sid), document.hidden ? 3000 : 600);
  }
  function attach(sid) {
    id = sid;
    sessionStorage.setItem(storage, sid);
    start.hidden = true;
    find('#fullKeys').hidden = find('.sim-tools').hidden = false;
    setReady(false);
    statusText('Sanal telsiz açılıyor…');
    poll(sid);
  }
  async function open() {
    if (location.protocol === 'file:') {
      location.assign('http://127.0.0.1:8776/#telsiz');
      return;
    }
    start.disabled = true;
    try {
      const response = await post('/api/radio');
      if (!response.ok) throw new Error(response.status === 429 ? (await response.json()).error : 'Simülatör servisine ulaşılamadı.');
      attach((await response.json()).id);
    } catch (error) {
      start.disabled = false;
      statusText(error.message || 'Simülatör servisine ulaşılamadı.');
    }
  }
  async function press(key, heldLong = false, shift = false) {
    if (!ready || sending) return;
    if (pressed(chord) && !modifier) {
      if (key === 'SK1' || key === 'SK2') {
        modifier = key;
        toggle(panel.querySelector('[data-key="' + key + '"]'), true);
      }
      statusText(hint());
      return;
    }
    const sid = id;
    const params = new URLSearchParams({ key, modifier: modifier || (shift ? 'SK2' : ''), long: pressed(long) || heldLong ? '1' : '0' });
    inputCount++;
    sending = true;
    setReady(false);
    statusText('Tuş işleniyor…');
    try {
      const response = await post(endpoint(sid, 'key') + '?' + params);
      if (id !== sid) return;
      if (!response.ok) throw new Error();
      clearChord();
      toggle(long, false);
    } catch { if (id === sid) statusText('Tuş iletilemedi. Tekrar dene.'); }
    finally { if (id === sid) sending = false; }
  }
  for (const button of buttons) {
    let since = 0;
    button.onpointerdown = () => { since = performance.now(); };
    button.onpointercancel = () => { since = 0; };
    button.onclick = event => {
      press(button.dataset.key, event.detail > 0 && since > 0 && performance.now() - since >= 600, event.shiftKey);
      since = 0;
    };
  }
  start.onclick = open;
  end.onclick = async () => {
    const sid = id;
    end.disabled = true;
    try {
      const response = await post(endpoint(sid, 'end'));
      if (!response.ok && response.status !== 404) throw new Error();
      if (id === sid) reset('Oturum sona erdi.');
    } catch { statusText('Oturum kapatılamadı. Tekrar dene.'); }
    finally { end.disabled = false; }
  };
  long.onclick = () => { toggle(long, !pressed(long)); statusText(hint()); };
  chord.onclick = () => {
    if (pressed(chord)) clearChord(); else toggle(chord, true);
    statusText(hint());
  };
  const shortcuts = { ArrowUp:'UP', ArrowDown:'DOWN', ArrowLeft:'CCW', ArrowRight:'CW', Enter:'GREEN', Backspace:'RED', '*':'STAR', '#':'HASH' };
  document.addEventListener('keydown', event => {
    if (!ready || home.hidden || event.ctrlKey || event.altKey || event.metaKey || event.target.matches('input,select,textarea')) return;
    if (event.key === 'Enter' && event.target.closest('button')) return;
    const key = shortcuts[event.key] || (/^\d$/.test(event.key) ? event.key : null);
    if (!key) return;
    event.preventDefault();
    if (!event.repeat) held = { key, code:event.code, since:performance.now(), shift:event.shiftKey && key !== 'STAR' && key !== 'HASH' };
  });
  document.addEventListener('keyup', event => {
    if (!held || event.code !== held.code) return;
    const input = held;
    held = null;
    press(input.key, performance.now() - input.since >= 600, input.shift);
  });
  window.addEventListener('blur', () => { held = null; });
  find('#zoomKey').onclick = () => {
    if (dialog.open) { dialog.close(); return; }
    find('#zoomPanel').append(panel, info);
    dialog.showModal();
  };
  dialog.onclose = () => {
    find('.stage').append(panel, info);
    find('#zoomKey').focus();
  };
  setReady(false);
  if (location.protocol !== 'file:') {
    const previous = sessionStorage.getItem(storage);
    if (previous) attach(previous);
    else if (location.hash === '#telsiz') open();
  }
})();
