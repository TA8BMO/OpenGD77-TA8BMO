# Copyright (C) 2026 TA8BMO
# Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
"""The application as it runs, with the fake radio behind it and phones made of Python in front. No window, no tunnel."""
import asyncio, json, os, subprocess, sys, tempfile, time
A = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); sys.path[:0] = [os.path.join(A, 'kaynak'), os.path.join(A, 'test')]
import aiohttp, win, tunel, telefoncu
EXE = sys.argv[1:] or [sys.executable, os.path.join(A, 'kaynak', 'ta8bmo.py')]
R, T, W = 19101, 19102, 19103; veri = tempfile.mkdtemp(prefix='ta8bmo-'); fails = []
def check(ok, what, note=''): print('[%s] %s%s' % ('PASS' if ok else 'FAIL', what, (' - ' + str(note)) if note != '' else ''), flush=True); ok or fails.append(what)
seen = []
def radio_reader(p):
    for l in p.stdout:
        try: seen.append(json.loads(l))
        except ValueError: print('radio:', l.strip())
async def until(f, s=6):
    end = time.time() + s
    while time.time() < end:
        v = f()
        if v: return v
        await asyncio.sleep(0.05)
    return None
class Phone(telefoncu.Phone):
    async def go(s, http, key, **k): return await super().go(http, key, port=T, **k)
async def main():
    rad = subprocess.Popen([sys.executable, os.path.join(A, 'test', 'sahte_telsiz.py'), str(R)], stdout=subprocess.PIPE, text=True)
    import threading; threading.Thread(target=radio_reader, args=(rad,), daemon=True).start()
    app = subprocess.Popen(EXE + ['--dogrudansiz', '--ilk', '9999', '--radyo', 'socket://127.0.0.1:%d' % R, '--penceresiz', '--simgesiz', '--kal', '--kapi', str(W), '--telkapi', str(T)], env={**os.environ, 'TA8BMO_VERI': veri})
    try:
        run = os.path.join(veri, 'calisiyor.json'); check(await until(lambda: os.path.exists(run), 25), 'the application starts'); d = json.load(open(run))
        keys = json.loads(win.unprotect(open(os.path.join(veri, 'ayarlar.bin'), 'rb').read())); check(keys['tam'].encode() not in open(os.path.join(veri, 'ayarlar.bin'), 'rb').read(), 'the keys are sealed in the settings')
        full, listen = bytes.fromhex(keys['tam']), bytes.fromhex(keys['dinle'])
        base = 'http://127.0.0.1:%d' % W
        async with aiohttp.ClientSession(cookie_jar=aiohttp.CookieJar(unsafe=True)) as http, aiohttp.ClientSession() as bare:
            async def st(s, url, **k):
                async with s.request(k.pop('m', 'GET'), url, allow_redirects=False, **k) as r: return r.status
            check(await st(bare, base + '/') == 403 and await st(bare, base + '/yap/qr', m='POST', json={}) == 403 and await st(bare, base + '/?t=wrong') == 403, 'the window server refuses whoever has not the token')
            check(await st(http, base + '/?t=' + d['t']) == 302 and await st(http, base + '/') == 200, 'and lets the window in')
            check(await st(http, base + '/', headers={'Host': 'evil.example:%d' % W}) == 403 and await st(http, base + '/yap/link', m='POST', json={'ac': True}, headers={'Origin': 'https://evil.example'}) == 403, 'not under another name, nor for another page')
            check([await st(bare, 'http://127.0.0.1:%d%s' % (T, p)) for p in ('/', '/saglik', '/yap/qr', '/olay', '/site/cps.html', '/pencere.html', '/ta8bmo.apk')] == [200, 200, 404, 404, 404, 404, 200], 'the phones\' server has the phone page, the Android application and nothing else')
            check(await st(http, base + '/site/../ta8bmo.py') in (403, 404) and await st(http, base + '/..%2fta8bmo.py') == 404, 'no way out of the folders')
            check(await until(lambda: any(x.get('link') == 'hello' for x in seen), 10), 'the radio is found and answers')
            w = await http.ws_connect(base + '/olay'); state = {}; pics = []
            async def rxw():
                async for m in w:
                    if m.type == aiohttp.WSMsgType.TEXT: state.update(json.loads(m.data).get('uyg', {}))
                    else: pics.append(m.data[0])
            asyncio.ensure_future(rxw()); check(await until(lambda: len(pics) > 2 and state.get('radyo') == 'bagli'), 'the window has the radio\'s state and screen', state.get('pil')); await asyncio.sleep(1); check(set(pics) == {0x83}, 'and no sound')
            bad = await Phone().go(http, b'x' * 16); check(await until(lambda: bad.last('auth') is False, 5), 'a wrong key is refused')
            p = await Phone().go(http, full); check(await until(lambda: p.last('auth') and p.screens and p.audio), 'the phone gets the screen and the sound')
            check(await until(lambda: state.get('telefon') == 1), 'the window counts one phone')
            await asyncio.sleep(2.2); n = len(p.audio); await until(lambda: len(p.audio) > n + 100, 14); a = [t for t, _ in p.audio[n:n + 100]]; check(1.7 < a[-1] - a[0] < 2.6 or a[-1] - a[0] > 4.5, '50 packets of sound a second', round(a[-1] - a[0], 2))
            await p.ws.send_json({'ping': 5}); check(await until(lambda: p.last('pong') == 5, 2), 'the delay can be measured')
            await p.cmd({'rot': 1}); await p.cmd({'key': 13, 'btn': 0, 'hold': 150}); await p.cmd({'freq': '145,725'})
            check(await until(lambda: any(x.get('knob') == 1 for x in seen) and any(x.get('key') == [13, 0, 15] for x in seen) and any(x.get('freq') == 145725000 for x in seen)), 'knob, key and frequency reach the radio')
            l = await Phone().go(http, listen); await until(lambda: l.last('role')); check(l.last('role') == 'listen', 'the listen-only code')
            k = len(seen); await l.cmd({'ptt': True}); await l.cmd({'rot': 1}); await asyncio.sleep(0.7); check(not any('tx' in x or 'knob' in x for x in seen[k:]), 'cannot transmit or turn the knob')
            # a talk of three seconds that arrives in lumps of 100 to 600 ms
            async def talk(lumps, lastWord=True):
                k = len(seen); await p.cmd({'ptt': True}); sent = 0; t0 = time.time(); i = 0
                while sent < 3000:
                    g = lumps[i % len(lumps)]; i += 1; end = time.time() + g / 1000
                    while time.time() < end: await asyncio.sleep(min(0.2, max(0, end - time.time()))); await p.cmd({'ptt': True})
                    due = int(min(3000, (time.time() - t0) * 1000) // 20 * 20)
                    while sent < due: await p.say(bytes([0x55]) * 160); sent += 20
                if lastWord: await p.cmd({'ptt': False})
                return k, sent
            L = [100, 400, 200, 600, 150]
            # the first time 600 ms are missing with 500 in hand: a gap of 100 and what a busy computer adds; the second time none
            for name, lumps, most in (('smooth', [20], 75), ('in lumps of 100 to 600 ms', L, 900), ('in the same lumps again', L, 900)):
                k, sent = await talk(lumps); off = await until(lambda: next((x for x in seen[k:] if x.get('tx') == 'off'), None), 5)
                check(off and off['audioMs'] >= sent * (.95 if name == 'smooth' else .55) and off['longestGapMs'] <= most, 'a talk that comes %s goes out, no gap over %d ms' % (name, most), off and '%d of %d ms, longest gap %d ms, sound %d ms after the PTT, on the air %.2f s' % (off['audioMs'], sent, off['longestGapMs'], off['firstAudioMs'], off['seconds']))
                await asyncio.sleep(0.4)
            k = len(seen); await p.cmd({'ptt': True}) # one stall of 1.5 s in the middle of a talk: it stays on the air
            for i in range(100):
                await p.say(bytes([0x55]) * 160); await asyncio.sleep(1.5 if i == 50 else 0.02)
                if i % 12 == 0 or i == 50: await p.cmd({'ptt': True})
            await p.cmd({'ptt': False}); await until(lambda: any(x.get('tx') == 'off' for x in seen[k:]), 5); await asyncio.sleep(0.4)
            check(sum(x.get('tx') == 'on' for x in seen[k:]) == 1, 'a stall of 1.5 s does not end the talk')
            q = await Phone().go(http, full); k = len(seen); await p.cmd({'ptt': True}); await until(lambda: any(x.get('tx') == 'on' for x in seen[k:]), 2)
            check(await st(http, base + '/yap/birak', m='POST', json={}) == 409, 'the port is not given away during a transmission')
            t0 = time.time(); off = await until(lambda: next((x for x in seen[k:] if x.get('tx') == 'off'), None), 5); check(off and 1.6 < time.time() - t0 < 2.7, 'a phone that says nothing more: off the air after, s', round(time.time() - t0, 2)); check(await until(lambda: state.get('takildi'), 2), 'and the window says that the line stalled')
            p.held = False; k = len(seen); await p.cmd({'ptt': True}); await until(lambda: any(x.get('tx') == 'on' for x in seen[k:]), 2); p.ws._response.connection.transport.abort(); t0 = time.time()
            off = await until(lambda: next((x for x in seen[k:] if x.get('tx') == 'off'), None), 5); check(off and time.time() - t0 < 1.4, 'a phone whose connection breaks: off the air after, s', round(time.time() - t0, 2))
            k = len(seen); check(await st(http, base + '/yap/birak', m='POST', json={}) == 200 and await until(lambda: any(x.get('port') == 'closed' for x in seen[k:]), 1), 'the port is free for the channel editor'); check(any(x.get('link') == 'bye' for x in seen[k:]), 'after a proper goodbye')
            check(await until(lambda: state.get('radyo') == 'verildi' and q.last('verildi'), 2), 'the window and the phone say so'); await asyncio.sleep(3.2); check(not any(x.get('port') == 'open' for x in seen[k:]), 'and it is left alone')
            await http.post(base + '/yap/al', json={}); await http.post(base + '/yap/birak', json={}); await asyncio.sleep(3); check(not any(x.get('port') == 'open' for x in seen[k:]), 'closed and opened again by the editor: still left alone')
            await http.post(base + '/yap/al', json={}); check(await until(lambda: any(x.get('link') == 'hello' for x in seen[k:]) and state.get('radyo') == 'bagli', 8), 'given back: the phone link goes on by itself')
            await http.post(base + '/yap/cikar', json={}); check(await until(lambda: q.closed, 3), 'all phones out'); old = await Phone().go(http, full); check(await until(lambda: old.last('auth') is False, 5), 'the old code is worth nothing')
            await http.post(base + '/yap/kapat', json={}); check(await until(lambda: app.poll() is not None, 10), 'it ends when told', app.poll())
    finally:
        for x in (app, rad): x.poll() is None and x.kill()
    log = open(os.path.join(veri, 'gunluk.txt'), encoding='utf-8').read(); check('Traceback' not in log and keys['tam'] not in log and full.hex() not in log, 'no fault and no key in the log'); 'Traceback' in log and print(log[-1500:])
    print('[SUMMARY]', len(fails), 'failed'); return bool(fails)
sys.exit(asyncio.run(main()))
