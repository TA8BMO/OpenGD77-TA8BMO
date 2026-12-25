# Copyright (C) 2026 TA8BMO
# Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
"""The new way end to end: the program, the fake radio, and phones that are the real page in a real Edge. The direct way is WebRTC
between two browsers on this computer; the tunnel is stood in for by a proxy here that can stall and break."""
import asyncio, base64, hashlib, hmac, json, os, re, subprocess, sys, tempfile, threading, time
A = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); sys.path[:0] = [os.path.join(A, 'kaynak'), os.path.join(A, 'test')]
import aiohttp, ses, telefoncu, tunel, win
from aiohttp import web
R, T, W, G, S = 19401, 19402, 19403, 19404, 19405; veri = tempfile.mkdtemp(prefix='ta8bmo-'); fails = []; seen = []
def check(ok, what, note=''): print('[%s] %s%s' % ('PASS' if ok else 'FAIL', what, (' - ' + str(note)) if note != '' else ''), flush=True); ok or fails.append(what)
async def until(f, s=6):
    end = time.time() + s
    while time.time() < end:
        if v := f(): return v
        await asyncio.sleep(0.03)
gate = []; site = {}
async def aprsis(r, w):
    w.write(b'# aprsc 2.1\r\n'); l = await r.readline(); gate.append(l); w.write(b'# logresp X %s, server T\r\n' % (b'verified' if b'pass 12345 ' in l else b'unverified'))
    while l := await r.readline(): gate.append(l)
class Raw(telefoncu.Phone):
    async def go(s, h, key, **k): await super().go(h, key, port=T, **k); await until(lambda: s.last('auth') is not None); return s
async def main():
    exe = [sys.executable, os.path.join(A, 'kaynak', 'ta8bmo.py')]; env = {**os.environ, 'TA8BMO_VERI': veri, 'SITE': os.path.join(A, '..', 'flasher'), 'SURUM': '2'}
    rad = subprocess.Popen([sys.executable, os.path.join(A, 'test', 'sahte_telsiz.py'), str(R)], stdout=subprocess.PIPE, text=True, env=env); threading.Thread(target=lambda: [seen.append(json.loads(l)) for l in rad.stdout if l[0] == '{'], daemon=True).start()
    fw = os.urandom(200000); site['firmware/index.json'] = json.dumps({'releases': [{'tag': 'v9', 'assets': {'10W:TR': {'path': 'firmware/v9/x.bin', 'sha256': hashlib.sha256(fw).hexdigest()}, 'e': {'path': 'firmware/v9/bad.bin', 'sha256': '0' * 64}}}]}).encode(); site['firmware/v9/x.bin'] = fw; site['firmware/v9/bad.bin'] = b'x' * 9; asked = []
    hang = asyncio.Event()
    async def serve(q):
        n = q.match_info['n']; asked.append(n)
        if 'slow' in n: await asyncio.sleep(60)
        return web.Response(body=site[n]) if n in site else web.Response(status=404)
    a = web.Application(); a.add_routes([web.get('/{n:.+}', serve)]); run = web.AppRunner(a); await run.setup(); await web.TCPSite(run, '127.0.0.1', S).start(); aprs = await asyncio.start_server(aprsis, '127.0.0.1', G)
    # the way of the tunnel: a proxy that can hold everything back, or cut
    P = T + 10; hold = asyncio.Event(); hold.set(); lines = set()
    async def pipe(r, w):
        try:
            while d := await r.read(65536): await hold.wait(); w.write(d); await w.drain()
        except (OSError, asyncio.CancelledError): pass
        w.close()
    async def through(r, w):
        r2, w2 = await asyncio.open_connection('127.0.0.1', T); lines.update((w, w2)); await asyncio.gather(pipe(r, w2), pipe(r2, w))
    prox = await asyncio.start_server(through, '127.0.0.1', P)
    app = subprocess.Popen(exe + ['--radyo', 'socket://127.0.0.1:%d' % R, '--tunelsiz', '--penceresiz', '--simgesiz', '--kal', '--kapi', str(W), '--telkapi', str(T), '--aprskapi', str(G), '--site', 'http://127.0.0.1:%d/' % S, '--liste', 'http://127.0.0.1:%d/uygulama.json' % S, '--ilk', '1'], env=env); tel = None
    try:
        f = os.path.join(veri, 'calisiyor.json'); await until(lambda: os.path.exists(f), 25); d = json.load(open(f)); keys = json.loads(win.unprotect(open(os.path.join(veri, 'ayarlar.bin'), 'rb').read())); key = bytes.fromhex(keys['tam']); full = key.hex(); base = 'http://127.0.0.1:%d' % W
        async with aiohttp.ClientSession(cookie_jar=aiohttp.CookieJar(unsafe=True)) as h:
            await (await h.get(base + '/?t=' + d['t'])).read(); st = {}; w = await h.ws_connect(base + '/olay')
            async def rxw():
                async for m in w:
                    if m.type == aiohttp.WSMsgType.TEXT: st.update(json.loads(m.data).get('uyg', {}))
            asyncio.ensure_future(rxw()); yap = lambda ne, **k: h.post(base + '/yap/' + ne, json=k)
            check(await until(lambda: st.get('radyo') == 'bagli', 10), 'the radio is there')
            # ---- the store
            r = await h.get(base + '/site/firmware/index.json'); check(r.status == 200, 'the firmware list comes through the program'); r = await h.get(base + '/site/firmware/v9/x.bin'); check((await r.read()) == fw, 'a firmware too'); check((await h.get(base + '/site/firmware/v9/bad.bin')).status == 404, 'a damaged one does not')
            n = len(asked); r = await h.get(base + '/site/firmware/v9/x.bin'); check((await r.read()) == fw and len(asked) == n, 'the second time from this computer'); keep = dict(site); site.clear(); r = await h.get(base + '/site/firmware/index.json'); q = await h.get(base + '/site/firmware/v9/x.bin'); check(r.status == 200 and (await q.read()) == fw, 'without internet: the list and the firmware are still there'); site.update(keep)
            check([(await h.get(base + '/site/' + x)).status for x in ('firmware/..%2f..%2fayarlar.bin', 'donor/x.bin', 'firmware/v9/none.bin')] == [404] * 3 and (await h.get(base + '/site/yukleyici.html')).status == 200, 'nothing else, and the loader page is there')
            # ---- the iGate
            check((await yap('igate', acik=True, call='x', kod='12345')).status == 400 and (await yap('igate', acik=True, call='N0CALL-10', kod='secret')).status == 400 and (await yap('igate', acik=True, call='N0CALL-10', kod='1', sunucu='a b')).status == 400, 'wrong settings are refused')
            await yap('igate', acik=True, call='n0call-10', kod='12345', sunucu='localhost', konum=True, enlem='41,0082', boylam='28.9784'); check(await until(lambda: st.get('igate', {}).get('hal') == 'bagli'), 'the iGate logs in', gate[:1])
            check(await until(lambda: any(b'!4100.49NR02858.70E&' in x for x in gate), 3), 'and says where it is'); rad_ax = lambda i: next((x for x in gate if i in x), None)
            check(await until(lambda: rad_ax(b'>hello'), 15), 'a packet the radio heard goes out', rad_ax(b'>hello')); check(rad_ax(b'>hello') == b'TA1XYZ-9>APRS,YM1ABC*,WIDE2-1,qAO,N0CALL-10:>hello \xe7\r\n', 'as it must be written'); await asyncio.sleep(3.5); check(sum(b'>hello' in x for x in gate) == 1, 'once, though it was heard more often'); check(not any(b'NOGATE' in x or b'?APRS' in x or b'TCPIP,' in x for x in gate[1:]), 'what must not be gated is not')
            j = await (await yap('igateoku')).json(); check('kod' not in j and j['kodVar'], 'the passcode does not come back to the window'); await yap('igate', acik=False); check(await until(lambda: st['igate']['hal'] == 'kapali'), 'off again'); check('12345' not in open(os.path.join(veri, 'gunluk.txt'), encoding='utf-8').read(), 'the passcode is not in the log')
            check((await yap('git', u='https://evil.example/')).status == 400 and (await yap('git', u='https://github.com/TA8BMO/OpenGD77-TA8BMO.evil')).status == 400 and (await yap('git', u='file:///c:/windows')).status == 400, 'the window opens no other pages')
            check((await yap('yenile')).status == 409, 'no update where there is none'); check((await yap('igate', acik=False, call='x', kod='')).status == 400 and (await yap('igate', acik=False)).status == 200, 'saving a wrong iGate setting says so, switching it off always works')
            # ---- a phone: the real page, in an Edge of its own. Link on without cloudflared: only the direct way's browser
            await yap('link', ac=True); check(await until(lambda: 'Direct way: ready' in open(os.path.join(veri, 'gunluk.txt'), encoding='utf-8').read(), 25), 'the browser for the direct way is up')
            page = open(os.path.join(A, 'kaynak', 'web', 'telefon.html'), encoding='utf-8').read(); say = []; cmd = asyncio.Queue()
            probe = '''<script>window.onerror=(m)=>fetch('/say',{method:'POST',body:JSON.stringify({err:String(m)})});navigator.mediaDevices.getUserMedia=async()=>{const c=new AudioContext(),o=c.createOscillator(),d=c.createMediaStreamDestination();o.frequency.value=700;const g=c.createGain();g.gain.value=.4;o.connect(g);g.connect(d);o.start();return d.stream};
addEventListener('load',async()=>{for(;;){const r=await fetch('/cmd');const c=await r.text();if(c){let v;try{v=await (0,eval)(c)}catch(e){v='ERR '+e}await fetch('/say',{method:'POST',body:JSON.stringify({c:c.slice(0,60),v})})}}})</script>'''
            page = page.replace('<script src="ses.js"></script>', probe + '<script src="ses.js"></script>')
            async def pg(q): return web.Response(text=page, content_type='text/html')
            async def js(q): return web.Response(body=open(os.path.join(A, 'kaynak', 'web', 'ses.js'), 'rb').read(), content_type='text/javascript')
            async def sy(q): say.append(await q.json()); return web.Response()
            async def cm(q): return web.Response(text=await cmd.get())
            async def wsp(q):                                                   # the page speaks to its own origin: on to the proxy
                a = web.WebSocketResponse(max_msg_size=1 << 20); await a.prepare(q)
                async with aiohttp.ClientSession() as c, c.ws_connect('http://127.0.0.1:%d/ws' % P) as b:
                    async def go(x, y):
                        async for m in x: await (y.send_str(m.data) if m.type == aiohttp.WSMsgType.TEXT else y.send_bytes(m.data))
                        await y.close()
                    await asyncio.gather(go(a, b), go(b, a), return_exceptions=True)
                return a
            pa = web.Application(client_max_size=1 << 22); pa.add_routes([web.get('/', pg), web.get('/ses.js', js), web.post('/say', sy), web.get('/cmd', cm), web.get('/ws', wsp)]); pr = web.AppRunner(pa); await pr.setup(); await web.TCPSite(pr, '127.0.0.1', S + 1).start()
            async def ev(c): n = len(say); await cmd.put(c); x = await until(lambda: next((x for x in say[n:] if x.get('c') == c[:60]), None), 25); return x and x.get('v')
            k = base64.urlsafe_b64encode(key).decode().rstrip('=')
            tel = subprocess.Popen([win.browser(), '--headless=new', '--user-data-dir=' + os.path.join(veri, 'tel'), '--no-first-run', '--autoplay-policy=no-user-gesture-required', '--disable-gpu', '--disable-sync', 'http://127.0.0.1:%d/#k=%s' % (S + 1, k)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            await ev("document.getElementById('kKutu').click(),document.getElementById('kBaglan').click(),1"); check(await until(lambda: st.get('telefon') == 1, 25), 'the page is let in', [x for x in say if 'err' in x or 'ERR' in str(x.get('v'))][:3]); check(await until(lambda: st.get('dogrudan') == 1, 25), 'and has the direct way', st.get('dgec'))
            await asyncio.sleep(4); q = await ev("new Promise(r=>{const f=calan.port.onmessage;calan.port.onmessage=(e)=>r(e.data)})"); check(q and q['hedef'] <= 150, 'sound in hand at the phone, ms', q); check(await ev("$('ptt').disabled") is False, 'PTT can be pressed'); print('       delay on the page:', await ev("$('gec').textContent"))
            async def talk(sec, during=None):
                n = len(seen); t = time.time(); await ev('pttBasil(),1'); on = await until(lambda: next((x for x in seen[n:] if x.get('tx') == 'on'), None), 3)
                if during: await during()
                await asyncio.sleep(max(0, sec - (time.time() - t))); await ev('pttBirak(),1'); off = await until(lambda: next((x for x in seen[n:] if x.get('tx') == 'off'), None), 4); await asyncio.sleep(.3); return on, off, sum(x.get('tx') == 'on' for x in seen[n:])
            on, off, times = await talk(3); check(off and times == 1 and off['longestGapMs'] < 90 and off['audioMs'] > 2500 and off['firstAudioMs'] < 260, 'a talk of 3 s on the direct way', off)
            async def stall(): await asyncio.sleep(.5); hold.clear(); await asyncio.sleep(3); hold.set()
            on, off, times = await talk(5, stall); check(off and times == 1 and off['longestGapMs'] < 90, 'the tunnel stands still for 3 s in the middle: nothing to be heard of it', off)
            async def cut(): await asyncio.sleep(.5); [x.close() for x in list(lines)]; lines.clear(); await asyncio.sleep(2)
            on, off, times = await talk(5, cut); check(off and times == 1 and off['longestGapMs'] < 90 and st.get('telefon') == 1, 'the tunnel breaks and comes back: the same talk goes on, the same phone', off)
            # the direct way opens while somebody is talking; and one that has died without a word (nothing comes or goes over it, though it says "open")
            await ev("rtcKapat(),1"); await until(lambda: st.get('dogrudan') == 0, 5)
            async def opens(): await ev("(rtcKez=0,rtcAc()),1"); await until(lambda: st.get('dogrudan') == 1, 4)
            on, off, times = await talk(5, opens); check(off and times == 1 and st.get('dogrudan') == 1 and off['longestGapMs'] < 250 and off['audioMs'] > 4600, 'the direct way opens in the middle of a talk', off); on, off, times = await talk(2); check(off and off['audioMs'] > 1700, 'and the next talk has its sound', off)
            async def dies(): await asyncio.sleep(1); await ev("kanal.send=()=>{},kanal.onmessage=null,1")
            on, off, times = await talk(8, dies); check(off and times == 1 and off['audioMs'] > 8000 - 3100 and off['longestGapMs'] < 3100, 'the direct way dies without a word: the tunnel takes over within 3 s', off); check(await until(lambda: st.get('dogrudan') == 1 and True, 12), 'and there is a new direct way')
            await asyncio.sleep(1.5); q5 = await Raw().go(h, key); n = len(seen); await ev("(yaz9=(geldi(JSON.stringify({owner:false,kim:ben,no:pttNo}),false),pttBasil(),1))"); await until(lambda: any(x.get('tx') == 'on' for x in seen[n:]), 3); await q5.cmd({'ptt': True}); m5 = await until(lambda: next((x for x in reversed(q5.j) if x.get('owner') and x.get('kim')), None), 2); await ev("geldi(JSON.stringify({owner:false,kim:ben,no:pttNo-1}),false),1"); await asyncio.sleep(.5); check(m5 and m5['kim'] != q5.last('ben') and await ev("ptt") is True, 'two at once: the second is told who has it; a late word about an earlier talk does not cut this one'); await ev("pttBirak(),1"); await until(lambda: any(x.get('tx') == 'off' for x in seen[n:]), 3); n = len(seen); await q5.cmd({'ptt': False}); await q5.cmd({'ptt': True}); await until(lambda: any(x.get('tx') == 'on' for x in seen[n:]), 2); await ev("pttBasil(),1"); await asyncio.sleep(.6); check(await ev("ptt") is False and await ev("baskasi") is True, 'and the page lets go when somebody else has it'); await q5.cmd({'ptt': False}); await until(lambda: any(x.get('tx') == 'off' for x in seen[n:]), 3); await q5.ws.close(); await asyncio.sleep(.5)
            n = len(seen); await ev("$('ab').click(),yollaJ({key:50,btn:2,hold:120}),1"); check(await until(lambda: any(x.get('ab') for x in seen[n:]) and any(x.get('key') == [50, 2, 12] for x in seen[n:]), 3), 'A/B and SK2 with a key reach the radio'); await asyncio.sleep(.5); check(sum(1 for x in seen[n:] if x.get('ab')) == 1 and sum(1 for x in seen[n:] if 'key' in x) == 1, 'once each, though sent both ways')
            n = len(seen); await ev("(()=>{const b=document.querySelector('[data-mod=\"2\"]');b.setPointerCapture=()=>{};b.dispatchEvent(new PointerEvent('pointerdown',{pointerId:1,cancelable:true}));setTimeout(()=>b.dispatchEvent(new PointerEvent('pointerup',{pointerId:1,cancelable:true})),80);return 1})()"); x = await until(lambda: next((x for x in seen[n:] if 'key' in x), None), 3); check(x and x['key'][:2] == [0, 2] and x['key'][2] <= 20 and await ev("tutulan") == 0, 'SK2 alone: one short press, and it does not stay down', x)
            check(await until(lambda: st.get('dogrudan') == 1 and len(seen) and True, 3) and await ev("(st||{}).ab") == 'a', 'the page knows the side')
            await ev("rtcKapat(),RTCPeerConnection=undefined,durumla(),1"); check(await until(lambda: st.get('dogrudan') == 0, 6), 'without the direct way'); on, off, times = await talk(3); check(off and times == 1 and off['longestGapMs'] < 120 and off['audioMs'] > 2500, 'the tunnel carries the talk', off)
            check([x for x in say if 'err' in x] == [], 'no fault on the page', [x for x in say if 'err' in x][:2]); tel.kill(); await until(lambda: st.get('telefon') == 0, 25)
            # ---- somebody who knows the tunnel, and tricks
            p = await Raw().go(h, key); ok = p.last('auth') and p.last('nonce'); n = len(seen); await p.cmd({'ptt': True, 'no': 5}); await until(lambda: any(x.get('tx') == 'on' for x in seen[n:]), 2); await p.cmd({'ptt': False, 'no': 5}); await until(lambda: any(x.get('tx') == 'off' for x in seen[n:]), 3); n = len(seen); await p.cmd({'ptt': True, 'no': 5}); await p.cmd({'ptt': True, 'no': 4}); await asyncio.sleep(.7); check(ok and not any(x.get('tx') == 'on' for x in seen[n:]), 'an old PTT that comes late does not key the radio')
            m = lambda sdp, no: p.mac(b'dogrudan', 'teklif|%s|%s' % (no, sdp)); n = len(seen); old = p.sealed({'rot': 1}); await p.ws.send_str(old); await until(lambda: any('knob' in x for x in seen[n:]), 2); n = len(seen); await p.ws.send_str(old); await p.ws.send_str(p.sealed({'rot': 1}).replace('rot', 'rot ')); await p.ws.send_json({'rot': 1}); await p.ws.send_json({'ptt': True, 'no': 9}); q2 = await Raw().go(h, key); await q2.ws.send_str(old); await asyncio.sleep(.7); check(not any('knob' in x or 'tx' in x for x in seen[n:]), 'a command repeated, changed, unsigned or from another connection does nothing'); await q2.ws.close()
            lis = bytes.fromhex(keys['dinle']); q3 = await Raw().go(h, lis); n = len(seen); q3.key = key; await q3.cmd({'rot': 1}); await q3.ws.send_json({'rtc': {'sdp': 'v=0', 'imza': 'x'}}); await asyncio.sleep(.5); check(q3.last('role') == 'listen' and not any('knob' in x for x in seen[n:]), 'nor does anything from a listener'); await q3.ws.close()
            await p.ws.send_json({'rtc': {'sdp': 'v=0', 'imza': 'é' * 64}}); await p.ws.send_json({'rtc': {'sdp': 'v=0', 'imza': m('v=0', 'other')}}); await p.ws.send_json({'rtc': {'sdp': 'x' * 20000}}); await asyncio.sleep(.7); check(not any('rtc' in x for x in p.j), 'an offer that is not signed with the key gets no answer'); await p.ws.send_json({'rtc': {'sdp': 'v=0\r\n', 'imza': m('v=0\r\n', p.last('nonce'))}}); check(await until(lambda: any('rtc' in x for x in p.j), 10) and p.last('rtc') is None, 'a signed one that makes no sense: "not possible"')
            p.no = 20; n = len(seen); await p.cmd({'ptt': True}); await until(lambda: any(x.get('tx') == 'on' for x in seen[n:]), 2)
            for x in ({'ptt': False, 'no': p.no, 'son': None}, {'ptt': True, 'no': None}, {'key': 'a'}, {'freq': {}}, {'rot': 1e99}, {'ptt': 'x', 'no': 'y'}): await p.cmd(x)
            off = await until(lambda: any(x.get('tx') == 'off' for x in seen[n:]), 3); n = len(seen); p.held = False; p.no += 1; await p.cmd({'ptt': True, 'no': p.no})
            for i in range(60): await p.say(bytes([0x55]) * 160); await asyncio.sleep(.02)
            await p.cmd({'ptt': False, 'no': p.no, 'son': p.n}); q4 = await until(lambda: next((x for x in seen[n:] if x.get('tx') == 'off'), None), 4); check(off and q4 and q4['audioMs'] > 900, 'crooked commands: the talk after them has its sound', q4)
            for x in ('[]', '5', 'null', '{"m":5,"h":"x"}', '{"m":"5","h":"é"}', '{"ping":' + '[' * 900 + ']' * 900 + '}', '{"rtc":5}', '{"rtc":{"sdp":5}}', '{' * 5000): await p.ws.send_str(x)
            await p.ws.send_bytes(b'\x91\xff'); await p.ws.send_bytes(b''); await p.ws.send_json({'ping': 1}); check(await until(lambda: p.last('pong') == 1, 3), 'nonsense does not end the connection')
            # listeners that take nothing in: they are let go, and cannot hold up the button that throws everybody out
            deaf = []
            for _ in range(9):
                x = await Raw().go(h, lis); x.t.cancel(); x.ws._response.connection.transport.pause_reading(); deaf.append(x)
            check(await until(lambda: 0 < st.get('telefon') <= 9, 3), 'eight listeners at the most', st.get('telefon')); t0 = time.time(); r = await yap('cikar'); check(time.time() - t0 < 1 and await until(lambda: p.closed and st.get('telefon') == 0, 3), 'all phones out, at once', round(time.time() - t0, 2)); old = await Raw().go(h, key); check(old.last('auth') is False, 'the old code is worth nothing')
            u = await h.ws_connect('http://127.0.0.1:%d/ws' % T); await u.receive_json(); await u.send_str('{"auth":"\\ud800"}'); check((await u.receive_json()).get('auth') is False, 'a crooked key is a wrong key')
            async with aiohttp.ClientSession(connector=aiohttp.TCPConnector(limit=0)) as z:
                check((await z.get(base + '/dogrudan?d=x')).status == 403 and (await z.get(base + '/dogrudan/ws')).status == 403, 'the direct way\'s page is only for its own browser'); o = []; full2 = False
                while len(o) < 60 and not full2:
                    try: o.append(await z.ws_connect('http://127.0.0.1:%d/ws' % T))
                    except aiohttp.WSServerHandshakeError as e: full2 = e.status == 503
                t0 = time.time(); await asyncio.gather(*(x.receive() for x in o)); y = await asyncio.gather(*(asyncio.wait_for(x.receive(), 14) for x in o), return_exceptions=True); check(all(getattr(m, 'type', None) in (aiohttp.WSMsgType.CLOSE, aiohttp.WSMsgType.CLOSED, aiohttp.WSMsgType.CLOSING) for m in y) and time.time() - t0 < 13, 'and those are sent away after 10 s', round(time.time() - t0, 1)); check(full2, 'no more than 48 connections that have not said who they are'); await asyncio.gather(*(x.close() for x in o))
            hang.set(); ix = json.loads(site['firmware/index.json']); ix['releases'][0]['assets']['z'] = {'path': 'firmware/v9/slow.bin', 'sha256': '1' * 64}; site['firmware/index.json'] = json.dumps(ix).encode(); await (await h.get(base + '/site/firmware/index.json')).read(); slow = asyncio.ensure_future(h.get(base + '/site/firmware/v9/slow.bin')); await asyncio.sleep(.5); check((await (await h.get(base + '/site/firmware/v9/x.bin')).read()) == fw, 'what is here does not wait for a download that hangs')
            await yap('kapat'); check(await until(lambda: app.poll() is not None, 14) and app.poll() == 0, 'it ends, also with a download hanging', app.poll()); slow.cancel(); left = subprocess.run(['powershell', '-NoProfile', '-Command', "(Get-CimInstance Win32_Process -Filter \"name='msedge.exe'\" | ? { $_.CommandLine -like '*%s*' }).Count" % os.path.basename(veri)], capture_output=True, text=True).stdout.strip(); check(left in ('', '0'), 'and its browser with it', left)
    finally:
        for x in (app, rad, tel): x and x.poll() is None and subprocess.run(['taskkill', '/T', '/F', '/PID', str(x.pid)], capture_output=True)
    log = open(os.path.join(veri, 'gunluk.txt'), encoding='utf-8').read(); check('Traceback' not in log and keys['tam'] not in log and full not in log, 'no fault and no key in the log'); 'Traceback' in log and print(log[-2500:]); os.environ.get('LOG') and print(log)
    print('[SUMMARY]', len(fails), 'failed'); return bool(fails)
sys.exit(asyncio.run(main()))
