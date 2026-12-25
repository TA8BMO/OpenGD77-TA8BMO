# Copyright (C) 2026 TA8BMO
# Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
"""The application, the real tunnel and a phone on the other end of it; the radio is the fake one. Arguments: the program."""
import asyncio, json, os, subprocess, sys, tempfile, threading, time
A = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); sys.path[:0] = [os.path.join(A, 'kaynak'), os.path.join(A, 'test')]
import aiohttp, base64, ses, telefoncu, tunel
EXE = sys.argv[1:] or [sys.executable, os.path.join(A, 'kaynak', 'ta8bmo.py')]
R, T, W = 19301, 19302, 19303; veri = os.environ.get('TA8BMO_VERI') or tempfile.mkdtemp(prefix='ta8bmo-'); fails = []; seen = []
def check(ok, what, note=''): print('[%s] %s%s' % ('PASS' if ok else 'FAIL', what, (' - ' + str(note)) if note != '' else ''), flush=True); ok or fails.append(what)
def cloudflareds(): return subprocess.run(['tasklist', '/FI', 'IMAGENAME eq cloudflared.exe', '/NH'], capture_output=True, text=True).stdout.count('cloudflared.exe')
async def until(f, s):
    end = time.time() + s
    while time.time() < end:
        if v := f(): return v
        await asyncio.sleep(0.05)
async def main():
    env = {**os.environ, 'TA8BMO_VERI': veri}; before = cloudflareds()
    rad = subprocess.Popen([sys.executable, os.path.join(A, 'test', 'sahte_telsiz.py'), str(R)], stdout=subprocess.PIPE, text=True)
    threading.Thread(target=lambda: [seen.append(json.loads(l)) for l in rad.stdout if l[0] == '{'], daemon=True).start()
    if len(EXE) == 1: env['PATH'] = r'C:\Windows\system32;C:\Windows'      # no Python to be found
    app = subprocess.Popen(EXE + ['--radyo', 'socket://127.0.0.1:%d' % R, '--penceresiz', '--simgesiz', '--kal', '--kapi', str(W), '--telkapi', str(T)], env=env)
    try:
        run = os.path.join(veri, 'calisiyor.json'); t0 = time.time(); check(await until(lambda: os.path.exists(run), 40), 'starts, s', round(time.time() - t0, 1)); d = json.load(open(run)); base = 'http://127.0.0.1:%d' % W
        async with aiohttp.ClientSession(cookie_jar=aiohttp.CookieJar(unsafe=True)) as h:
            await (await h.get(base + '/?t=' + d['t'])).read(); st = {}; w = await h.ws_connect(base + '/olay')
            async def rxw():
                async for m in w:
                    if m.type == aiohttp.WSMsgType.TEXT: st.update(json.loads(m.data).get('uyg', {}))
            asyncio.ensure_future(rxw()); t0 = time.time(); await h.post(base + '/yap/link', json={'ac': True})
            check(await until(lambda: st.get("yol") == "hazir", 90), 'the way from the internet is ready, s after the button', round(time.time() - t0, 1))
            q = await (await h.post(base + '/yap/qr', json={'rol': 'tam'})).json(); url, k = q['adres'].split('/#k='); key = base64.urlsafe_b64decode(k + '==')
            async with h.get(url + '/') as r: page = await r.text(); check(r.status == 200 and 'linkHwPtt' in page and 'frame-ancestors' in r.headers.get('Content-Security-Policy', ''), 'the phone page comes over the internet', '%d kB' % (len(page) // 1024))
            async with h.get(url + '/yap/qr') as r: check(r.status == 404, 'and the window\'s side does not')
            ph = await telefoncu.Phone().go(h, key, url=url.replace('https', 'wss') + '/ws'); ws = ph.ws; pongs = []; seenp = 0; await until(lambda: ph.last('auth') is not None, 10); auth = [ph.last('auth')]
            check(auth[0] is True, 'the phone is let in')
            for _ in range(40):
                t0 = time.time(); await ws.send_json({'ping': t0})
                if await until(lambda: ph.last('pong') == t0, 4): pongs.append(time.time() - t0)
                await asyncio.sleep(0.1)
            await asyncio.sleep(1); p = sorted(pongs); check(len(p) == 40, 'there and back over the internet', 'median %.0f ms, worst %.0f ms' % (1000 * p[len(p) // 2], 1000 * p[-1]))
            g = sorted(b[0] - a[0] for a, b in zip(ph.audio, ph.audio[1:]) if b[0] - a[0] < 2.5); print('       received sound: %d packets, longest wait between two %.0f ms' % (len(ph.audio), 1000 * g[-1]))
            for n in range(3):
                k0 = len(seen); await ph.cmd({'ptt': True}); t0 = time.time(); i = 0
                while i < 300:
                    await asyncio.sleep(max(0, t0 + (i + 1) * 0.02 - time.time())); await ph.say(bytes([0x55]) * 160); i += 1
                    if i % 12 == 0: await ph.cmd({'ptt': True})
                await ph.cmd({'ptt': False}); await until(lambda: any(x.get('tx') == 'off' for x in seen[k0:]), 6); await asyncio.sleep(0.5)
                off = [x for x in seen[k0:] if x.get('tx') == 'off']; total = sum(x['audioMs'] for x in off)
                check(len(off) == 1 and total > 5000, 'six seconds of talk over the internet, in one piece', off and '%d ms, longest gap %d ms, begins %d ms after the PTT' % (total, max(x['longestGapMs'] for x in off), off[0]['firstAudioMs']))
            await h.post(base + '/yap/kapat', json={}); check(await until(lambda: app.poll() is not None, 12), 'it ends'); await asyncio.sleep(1); check(cloudflareds() <= before, 'and cloudflared with it')
    finally:
        for x in (app, rad): x.poll() is None and x.kill()
    log = open(os.path.join(veri, 'gunluk.txt'), encoding='utf-8').read(); check('Traceback' not in log and 'trycloudflare.com' not in log and k not in log, 'no fault, address or key in the log'); print('      ', '\n       '.join(l[22:200] for l in log.split('\n') if 'unnel' in l or 'cloudflared' in l or 'waiting' in l or 'Traceback' in l)); print('[SUMMARY]', len(fails), 'failed')
asyncio.run(main())
