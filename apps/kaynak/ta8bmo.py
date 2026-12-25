# Copyright (C) 2026 TA8BMO
# Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
"""TA8BMO for Windows: the radio on the phone (Link), the channel editor and the loader of the site, in one window.

Two servers. The window's (127.0.0.1, a fixed port, so the browser keeps its permissions) knows everything and answers only with
this start's token; the phones' has nothing but the phone page and its socket, and is the only one the tunnel leads to."""
import argparse, asyncio, base64, json, os, re, secrets, sys, threading, time, traceback, urllib.request
from types import SimpleNamespace

HERE = getattr(sys, '_MEIPASS', None) or os.path.dirname(os.path.abspath(__file__))
if not getattr(sys, 'frozen', False):
    sys.path.insert(0, os.environ.get('KOPRU') or os.path.join(HERE, '..', 'kopru'))
import win
from aiohttp import web, WSMsgType, ClientSession, ClientTimeout

VERSION = '1.0'
WINDOW_PORT = 18450
PHONE_PAGE = None     # the fixed page on the site, once it is there: 'https://ta8bmo.github.io/OpenGD77-TA8BMO/baglan.html'
DATA = os.path.abspath(os.environ.get('TA8BMO_VERI') or os.path.join(os.environ.get('LOCALAPPDATA', '.'), 'TA8BMO'))
SITE = os.path.join(HERE, 'site') if os.path.isdir(os.path.join(HERE, 'site')) else (os.environ.get('SITE') or '')
CF = os.path.join(HERE, 'cloudflared.xz')
OUTSIDE = 'https://github.com/TA8BMO/OpenGD77-TA8BMO', 'https://buymeacoffee.com/ta8bmo', 'https://ta8bmo.github.io/OpenGD77-TA8BMO/', 'https://radioid.net/static/user.csv'      # the only pages the window may open in the browser
TYPES = {'.html': 'text/html', '.js': 'text/javascript', '.css': 'text/css', '.png': 'image/png', '.ico': 'image/x-icon', '.txt': 'text/plain', '.json': 'application/json', '.svg': 'image/svg+xml'}
PHONE_CSP = ("default-src 'self'; script-src 'self' 'unsafe-inline' blob:; worker-src blob:; style-src 'self' 'unsafe-inline'; img-src 'self' data: blob:; "
             "connect-src 'self' wss: https://ntfy.sh; frame-ancestors 'none'; base-uri 'none'")

WINDOW_CSP = ("default-src 'self'; script-src 'self' 'unsafe-inline'; style-src 'self' 'unsafe-inline' https://fonts.googleapis.com; font-src https://fonts.gstatic.com; img-src 'self' data: blob:; "
              "connect-src 'self' ws://127.0.0.1:%d https://radioid.net; frame-src 'self'; object-src 'none'; base-uri 'none'; form-action 'self'")


class Settings:
    """Next to the log, sealed by Windows for this user: the phones' keys are in it."""
    def __init__(self):
        self.path = os.path.join(DATA, 'ayarlar.bin'); self.d = {}
        try: self.d = json.loads(win.unprotect(open(self.path, 'rb').read()))
        except FileNotFoundError: pass
        except Exception as e: print('Settings cannot be read, starting anew:', type(e).__name__)
        self.d.setdefault('dil', win.ui_language()); self.d.setdefault('link', False)
        for k in ('tam', 'dinle'):
            if len(self.d.get(k, '')) != 32: self.d[k] = secrets.token_hex(16)
        self.d.setdefault('igate', {}); self.d.setdefault('liste', 0)
        self.save()

    def save(self):
        with open(self.path + '.yeni', 'wb') as f: f.write(win.protect(json.dumps(self.d).encode()))
        os.replace(self.path + '.yeni', self.path)

    def key(self, role): return bytes.fromhex(self.d[role])
    def new_keys(self): self.d.update(tam=secrets.token_hex(16), dinle=secrets.token_hex(16)); self.save()


class App:
    def __init__(self, args):
        import bridge, depo, dogrudan, guncelle, igate, kopru, tunel
        self.B, self.T, self.G, self.I = bridge, tunel, guncelle, igate
        self.args = args; self.set = Settings(); self.token = secrets.token_urlsafe(24)
        self.loop = asyncio.get_running_loop()
        self.bridge = kopru.AppBridge(SimpleNamespace(password=None, listen_password=None, screen_interval=0.4)); self.bridge.loop = self.loop
        self.radio = self.bridge.radio = kopru.AppRadio(args.radyo, self.loop, self.bridge.on_frame)
        self.bridge.changed = self.push
        self.logins(); self.tray = None; self.quit = asyncio.Event(); self.lastWindow = time.monotonic(); self.saidTray = False; self.takeBack = None; self.sent = None
        self.kill = win.job(); self.busy = 0.0              # the loader is writing the radio until then, unless it says so again
        self.direct = self.bridge.direct = dogrudan.Direct(os.path.join(DATA, 'dogrudan'), os.path.join(HERE, 'web', 'dogrudan.html'), self.kill, (lambda: None) if args.dogrudansiz else win.browser)
        self.direct.on_state, self.direct.on_data = self.bridge.direct_state, self.bridge.direct_data
        self.gate = igate.IGate(VERSION, self.push, port=args.aprskapi); self.bridge.on_packet = self.gate.packet
        self.depo = depo.Depo(os.path.join(DATA, 'depo'), args.site)
        self.update = guncelle.Update(VERSION, os.path.join(DATA, 'guncelleme'), self.push, self.set.d['liste'], url=args.liste); self.update.failed = args.geri; self.update.remember = self.remember; self.update.listed = self.depo.trust; self.depo.recall(guncelle.opened); self.changeTo = None
        try: self.bridge.apk = json.load(open(os.path.join(HERE, 'web', 'apk.json')))
        except (OSError, ValueError): pass

    def remember(self, date): self.set.d['liste'] = date; self.set.save()

    def logins(self):
        self.bridge.keys = {k: self.set.key(k) for k in ('tam', 'dinle')}

    def lang(self, tr, en): return tr if self.set.d['dil'] == 'tr' else en

    # ---- what the window shows
    def state(self):
        r, st = self.radio, self.bridge.lastStatus or {}
        radio = 'verildi' if r.paused else ('bagli' if r.connected and r.helloOk else ('araniyor' if not r.connected else 'cevapsiz'))
        t = self.tunnel; phones = self.bridge.phones; way = [p for p in phones if p.rid is not None]; u = self.update; g = self.set.d['igate']; h = self.bridge.helloInfo or {}
        return {'uyg': {'dogrudan': len(way), 'dgec': min((p.delay for p in way if p.delay), default=None) and round(min(p.delay for p in way if p.delay), 3), 'igate': {**self.gate.shown(), 'acik': bool(g.get('acik')), 'call': g.get('call', ''), 'yazilim': h.get('version', 0) >= 2 if radio == 'bagli' else None, 'rx': st.get('rx') if radio == 'bagli' and not st.get('dmr') else None},
                        'yeni': {'hal': u.state, 'surum': u.new['surum'], 'not': str((u.new.get('not') or {}).get(self.set.d['dil'], ''))[:300], 'acil': bool(u.new.get('acil')), 'pay': round(u.done, 2)} if u.new else None, 'depo': self.depo.kept(), 'surum': VERSION, 'dil': self.set.d['dil'], 'radyo': radio, 'pil': st.get('bat') if radio == 'bagli' else None, 'link': self.set.d['link'], 'yol': t.state,
                        'gecikme': round(t.delay, 2) if t.delay and t.state == 'hazir' else None, 'telefon': len(phones), 'yayin': self.bridge.pttOwner is not None, 'takildi': self.bridge.stalled is not None and time.monotonic() - self.bridge.stalled < 600, 'site': bool(SITE)}}

    def push(self):
        s = json.dumps(self.state())
        if s != self.sent:
            self.sent = s
            for w in list(self.bridge.windows): asyncio.ensure_future(self.bridge.safe_send(w, s))

    async def beat(self):
        said = 0.0
        while True:
            t = time.monotonic(); await asyncio.sleep(0.5); late = time.monotonic() - t - 0.5
            if late > 0.4: print('The computer kept the program waiting %.1f s' % late)
            try: self.one_beat()
            except Exception:
                if time.monotonic() - said > 600: said = time.monotonic(); traceback.print_exc()

    def one_beat(self):
        self.push(); trim_log()
        if self.bridge.windows: self.lastWindow = time.monotonic()
        elif time.monotonic() - self.lastWindow > 6:
            if self.radio.paused and self.takeBack is None: self.bridge.take_port()        # the window went with the radio in its hands
            on = self.set.d['link'] or self.gate.state != 'kapali'
            if not on and not self.args.kal and self.update.state not in ('iniyor', 'hazir'): self.quit.set()               # nothing left to do
            elif not self.saidTray and on and self.tray:
                self.saidTray = True
                self.tray.say('TA8BMO', self.lang('Telefon bağlantısı ya da iGate açık kaldı. Durdurmak için bu simgeye sağ tıkla.', 'The phone connection or the iGate stays on. Right-click this sign to stop it.'))

    async def looks(self):
        """The donor for the loader, once; and what is new."""
        await asyncio.sleep(self.args.ilk)
        while True:
            try:
                if not self.depo.kept()['donor']: await self.depo.get('donor/MD9600-CSV-2571V5-V26.45.bin'); self.push()
                ok = await self.update.look() and self.depo.kept()['donor']
            except Exception as e: print('Looking for news:', type(e).__name__); ok = False
            await asyncio.sleep(12 * 3600 if ok else 3600)

    # ---- the window's server
    @web.middleware
    async def guard(self, request, handler):
        host = request.headers.get('Host', '')
        if host != '127.0.0.1:%d' % self.port: return web.Response(status=403)            # another name for this address: not our window
        if request.path in ('/dogrudan', '/dogrudan/ws'): return await handler(request)    # has a word of its own, and nothing else to do here
        if request.query.get('t') == self.token and request.path == '/':
            r = web.HTTPFound('/'); r.set_cookie('t', self.token, httponly=True, samesite='Strict'); return r
        if not secrets.compare_digest(request.cookies.get('t', ''), self.token): return web.Response(status=403, text='TA8BMO')
        o = request.headers.get('Origin')
        if o and o != 'http://' + host: return web.Response(status=403)
        r = await handler(request)
        if not r.prepared: r.headers.setdefault('Cache-Control', 'no-cache'); r.headers.setdefault('X-Content-Type-Options', 'nosniff'); r.headers.setdefault('X-Frame-Options', 'SAMEORIGIN')
        if r.content_type == 'text/html' and not r.prepared: r.headers.setdefault('Content-Security-Policy', WINDOW_CSP % self.port)
        return r

    def file(self, root, name):
        path = os.path.realpath(os.path.join(root, *name.split('/')))
        if not path.startswith(os.path.realpath(root) + os.sep) or not os.path.isfile(path): raise web.HTTPNotFound()
        return path, TYPES.get(os.path.splitext(path)[1].lower(), 'application/octet-stream')

    async def h_page(self, request):
        path, kind = self.file(os.path.join(HERE, 'web'), request.match_info.get('ad') or 'pencere.html')
        return web.Response(body=open(path, 'rb').read(), content_type=kind, charset='utf-8' if kind.startswith('text') else None)

    async def h_site(self, request):
        """The site's own files, as they are; its pages get ek.js in front and lose the site's header."""
        if not SITE: raise web.HTTPNotFound()
        name = request.match_info['ad']
        if name.startswith(('firmware/', 'donor/')):
            data = await self.depo.get(name); self.push()
            if data is None: raise web.HTTPNotFound()
            return web.Response(body=data, content_type='application/json' if name.endswith('.json') else 'application/octet-stream')
        path, kind = self.file(SITE, name); body = open(path, 'rb').read()
        if kind == 'text/html':
            add = '<script>try{localStorage.setItem("flasherLang","%s")}catch(e){}</script><script src="/ek.js"></script><style>header.top{display:none!important}</style>' % self.set.d['dil']
            body = body.replace(b'<head>', b'<head>' + add.encode(), 1)
        return web.Response(body=body, content_type=kind, charset='utf-8' if kind.startswith('text') else None)

    async def h_radioid(self, request):
        prefix, page = request.query.get('prefix', ''), request.query.get('page', '1')
        if not re.fullmatch(r'[0-9]{3,8}', prefix) or not re.fullmatch(r'[1-9][0-9]?', page): raise web.HTTPBadRequest()
        async with ClientSession(timeout=ClientTimeout(total=15)) as s, s.get('https://radioid.net/api/users', params={'id': prefix, 'id_sel': 'B', 'page': page, 'per_page': 200},
                headers={'User-Agent': 'TA8BMO-Web-CPS (https://github.com/TA8BMO/OpenGD77-TA8BMO)'}) as r:
            body = await r.content.read(512 * 1024 + 1)
            if r.status != 200 or len(body) > 512 * 1024: raise web.HTTPBadGateway()
        return web.Response(body=body, content_type='application/json')

    async def h_socket(self, request):
        ws = web.WebSocketResponse(heartbeat=10); await ws.prepare(request); b = self.bridge
        b.sel[ws] = 'pencere'; b.windows.add(ws); b.clients.add(ws); print('Window open:', len(b.windows))
        try:
            await ws.send_str(json.dumps(self.state()))
            if b.lastScreen: await ws.send_bytes(b.lastScreen)
            async for m in ws: pass
        finally:
            for x in (b.windows, b.clients): x.discard(ws)
            b.sel.pop(ws, None); b.pending.pop(ws, None); self.lastWindow = time.monotonic(); print('Window gone, left:', len(b.windows))
        return ws

    async def h_do(self, request):
        what = request.match_info['ne']; m = (await request.json()) if request.can_read_body else {}
        if what == 'link':
            self.set.d['link'] = bool(m.get('ac')); self.set.save(); await self.link()
        elif what == 'qr':
            role = 'dinle' if m.get('rol') == 'dinle' else 'tam'; t = self.tunnel
            if t.state != 'hazir': return web.json_response({'neden': 'yol'}, status=409)
            k = base64.urlsafe_b64encode(self.set.key(role)).decode().rstrip('=')
            return web.json_response({'adres': (PHONE_PAGE or t.url + '/') + '#k=' + k, 'sabit': bool(PHONE_PAGE)})
        elif what == 'cikar':
            self.set.new_keys(); self.logins()
            self.bridge.out(self.bridge.phones); self.tunnel.again.set()
        elif what == 'dil':
            self.set.d['dil'] = 'en' if m.get('dil') == 'en' else 'tr'; self.set.save()
        elif what == 'birak':
            if self.takeBack: self.takeBack.cancel(); self.takeBack = None
            if not await self.bridge.give_port(): return web.json_response({'neden': 'yayin'}, status=409)
        elif what == 'al':
            if self.takeBack: self.takeBack.cancel()
            self.takeBack = self.loop.call_later(float(m.get('bekle', 2.5)), self.back)            # the radio restarts after a write and is opened again at once
        elif what == 'igate':
            d = self.I.clean({**self.set.d['igate'], **{k: m[k] for k in ('acik', 'call', 'kod', 'sunucu', 'konum', 'enlem', 'boylam') if k in m and (k != 'kod' or m[k] != '')}})
            if isinstance(d, str):
                if m == {'acik': False}: d = {**self.set.d['igate'], 'acik': False}
                else: return web.json_response({'neden': d}, status=400)
            self.set.d['igate'] = d; self.set.save(); await self.gate.use(d); self.awake()
        elif what == 'igateoku': return web.json_response({**{k: v for k, v in self.set.d['igate'].items() if k != 'kod'}, 'kodVar': bool(self.set.d['igate'].get('kod')), 'sunucular': self.I.SERVERS})
        elif what == 'git':
            u = str(m.get('u', ''))
            if not any(u == o or u.startswith(o.rstrip('/') + x) for o in OUTSIDE for x in '/#') or re.search(r'[\s"<>\\]|\.\.', u): raise web.HTTPBadRequest()
            win.open_page(u)
        elif what == 'mesgul': self.busy = time.monotonic() + 90 if m.get('v') else 0.0
        elif what == 'depo': return web.json_response(self.depo.kept())
        elif what == 'surucu': os.startfile(os.path.join(SITE, 'windows', 'TA8BMO_Driver_Setup.cmd'))
        elif what == 'yenile':
            if not getattr(sys, 'frozen', False) or not self.update.new: return web.json_response({'neden': 'yok'}, status=409)
            if self.update.state not in ('iniyor', 'hazir'): asyncio.ensure_future(self.renew())
        elif what == 'yenibak': return web.json_response({'oldu': await self.update.look()})
        elif what == 'kapat': self.quit.set()
        elif what == 'gunluk': os.startfile(os.path.join(DATA, 'gunluk.txt'))
        elif what == 'lisans': os.startfile(os.path.join(HERE, 'lisanslar', 'LISANSLAR.txt'))
        else: raise web.HTTPNotFound()
        self.push()
        return web.json_response({})

    def back(self): self.takeBack = None; self.bridge.take_port()

    async def renew(self):
        """The new program: fetched, and put in place when nobody is talking and the radio is not being written."""
        path = await self.update.fetch()
        if not path: return
        self.update.show('hazir')
        while self.bridge.pttOwner is not None or self.radio.paused or time.monotonic() < self.busy: await asyncio.sleep(1)
        self.changeTo = path, self.update.new['sha256']; self.quit.set()

    def awake(self): win.stay_awake(self.set.d['link'] or self.gate.state != 'kapali')

    async def link(self):
        self.awake()
        if self.set.d['link']: self.args.tunelsiz or self.tunnel.start(); self.direct.port = self.port; self.direct.start()
        else:
            await self.direct.stop()
            self.bridge.out(self.bridge.phones); await self.tunnel.stop()

    # ---- the phones' server
    async def h_phone(self, request):
        r = web.Response(body=open(os.path.join(HERE, 'web', 'telefon.html'), 'rb').read(), content_type='text/html', charset='utf-8')
        r.headers.update({'Content-Security-Policy': PHONE_CSP, 'Referrer-Policy': 'no-referrer', 'X-Content-Type-Options': 'nosniff', 'Cache-Control': 'no-store'})
        return r

    async def h_ses(self, request):
        return web.Response(body=open(os.path.join(HERE, 'web', 'ses.js'), 'rb').read(), content_type='text/javascript', charset='utf-8', headers={'Cache-Control': 'no-store', 'X-Content-Type-Options': 'nosniff'})

    async def h_apk(self, request):
        path = os.path.join(HERE, 'web', 'TA8BMO-Link.apk')
        if not os.path.isfile(path): raise web.HTTPNotFound()
        return web.FileResponse(path, headers={'Content-Type': 'application/vnd.android.package-archive', 'Content-Disposition': 'attachment; filename="TA8BMO-Link.apk"', 'X-Content-Type-Options': 'nosniff'})

    async def serve(self):
        async def health(_): return web.Response(text='TA8BMO')
        async def phone(request): return await self.bridge.handle_ws(request)
        inner = web.Application(middlewares=[self.guard], client_max_size=64 * 1024)
        inner.add_routes([web.get('/', self.h_page), web.get('/dogrudan', self.direct.h_page), web.get('/dogrudan/ws', self.direct.h_ws), web.get('/olay', self.h_socket), web.post('/yap/{ne}', self.h_do), web.get('/site/{ad:.+}', self.h_site), web.get('/api/radioid', self.h_radioid), web.get('/{ad:.+}', self.h_page)])
        outer = web.Application(client_max_size=4096)
        outer.add_routes([web.get('/', self.h_phone), web.get('/ses.js', self.h_ses), web.get('/ta8bmo.apk', self.h_apk), web.get('/saglik', health), web.get('/ws', phone)])
        self.runners = [web.AppRunner(a, access_log=None, handler_cancellation=True, shutdown_timeout=2) for a in (inner, outer)]
        for r in self.runners: await r.setup()
        for p in (self.args.kapi, 0):
            try: s = web.TCPSite(self.runners[0], '127.0.0.1', p); await s.start(); break
            except OSError: print('Port', p, 'is taken')
        self.port = s._server.sockets[0].getsockname()[1]
        s = web.TCPSite(self.runners[1], '127.0.0.1', self.args.telkapi); await s.start()
        self.phonePort = s._server.sockets[0].getsockname()[1]

    def window(self, why='start'):
        print('Window wanted:', why)
        self.lastWindow = time.monotonic() + 60          # a browser's first start can take long
        if not win.show_window('TA8BMO'): win.open_window('http://127.0.0.1:%d/?t=%s' % (self.port, self.token), os.path.join(DATA, 'pencere'))

    async def run(self):
        T = self.T
        self.tunnel = T.Tunnel(CF, DATA, 0, self.kill, self.push)
        self.tunnel.keys = lambda: [self.set.key('tam'), self.set.key('dinle')]
        await self.serve(); self.tunnel.port = self.phonePort
        self.tunnel.publish_to = T.NTFY
        with open(os.path.join(DATA, 'calisiyor.json'), 'w') as f: json.dump({'port': self.port, 't': self.token}, f)
        threading.Thread(target=self.radio.run, daemon=True).start()
        tasks = [asyncio.ensure_future(x) for x in (self.bridge.ticker(), self.bridge.pacer(), self.beat(), self.looks())]
        call = lambda f: (lambda: self.loop.call_soon_threadsafe(f))
        if not self.args.simgesiz:
            asked = lambda: self.window('the sign')
            self.tray = win.Tray(os.path.join(HERE, 'web', 'simge.ico'), 'TA8BMO', call(asked), lambda: [(self.lang('Aç', 'Open'), call(asked)), (self.lang('Durdur ve çık', 'Stop and quit'), call(self.quit.set))])
        if self.set.d['link']: await self.link()
        if self.set.d['igate'].get('acik'): await self.gate.use(self.set.d['igate']); self.awake()
        if self.args.guncellendi and os.path.dirname(os.path.abspath(self.args.guncellendi)) == DATA:
            with open(self.args.guncellendi, 'w') as f: f.write(VERSION)                   # the old program is waiting for this
        if getattr(sys, 'frozen', False) and not self.args.guncellendi: await asyncio.to_thread(self.G.tidy, sys.executable, os.path.join(DATA, 'guncelleme'))
        if not self.args.penceresiz: self.window()
        print('Running: window port %d, phone port %d' % (self.port, self.phonePort))
        try: await self.quit.wait()
        finally:
            print('Stopping')
            if self.bridge.pttOwner is not None: self.bridge.release_ptt()
            for w in list(self.bridge.windows): await self.bridge.safe_send(w, json.dumps({'kapandi': True, 'yenileniyor': bool(self.changeTo)}))
            self.radio.write(self.B.frame(self.B.H_PTT, [0])); self.radio.write(self.B.frame(self.B.H_BYE)); await asyncio.sleep(0.4)
            self.radio.stop = True
            for t in tasks: t.cancel()
            await self.tunnel.stop(); await self.direct.stop(); await self.gate.stop()
            if self.tray: self.tray.close()
            try: os.remove(os.path.join(DATA, 'calisiyor.json'))
            except OSError: pass
            self.bridge.out(self.bridge.phones)
            for w in list(self.bridge.windows):
                try: await asyncio.wait_for(w.close(), 1)
                except Exception: pass
            for r in self.runners:
                try: await asyncio.wait_for(r.cleanup(), 5)
                except (asyncio.TimeoutError, OSError): print('Something was still going on')


class Quiet:
    def write(self, s): return len(s)
    def flush(self): pass


def trim_log(most=6 << 20):
    """It runs for weeks as an iGate: the log is looked after while it runs, too."""
    if time.monotonic() < trim_log.next: return
    trim_log.next = time.monotonic() + 60; path = os.path.join(DATA, 'gunluk.txt')
    try:
        if os.path.getsize(path) > most:
            with open(path, 'rb') as a, open(path[:-4] + '_eski.txt', 'wb') as b: a.seek(-most // 2, 2); b.write(a.read())
            os.truncate(path, 0)
    except OSError: pass


trim_log.next = 0.0


def log():
    import bridge
    path = os.path.join(DATA, 'gunluk.txt')
    try:
        if os.path.getsize(path) > 3 << 20: os.replace(path, path[:-4] + '_eski.txt')
    except OSError: pass
    f = open(path, 'a', encoding='utf-8', errors='replace'); lock = threading.Lock()
    sys.stdout = bridge.Tee(sys.stdout or Quiet(), f, lock); sys.stderr = bridge.Tee(sys.stderr or Quiet(), f, lock)


def wake_other():
    """A second start only brings the first one's window up."""
    for _ in range(20):
        try:
            d = json.load(open(os.path.join(DATA, 'calisiyor.json')))
            if not win.show_window('TA8BMO'): win.open_window('http://127.0.0.1:%d/?t=%s' % (d['port'], d['t']), os.path.join(DATA, 'pencere'))
            return
        except (OSError, ValueError, KeyError): time.sleep(0.25)


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--radyo', help='COM5, or socket://host:port for tests'); p.add_argument('--kapi', type=int, default=WINDOW_PORT); p.add_argument('--telkapi', type=int, default=0)
    p.add_argument('--dogrudansiz', action='store_true'); p.add_argument('--tunelsiz', action='store_true'); p.add_argument('--aprskapi', type=int, default=14580); p.add_argument('--site', default='https://ta8bmo.github.io/OpenGD77-TA8BMO/'); p.add_argument('--liste', default='https://ta8bmo.github.io/OpenGD77-TA8BMO/uygulama.json')
    p.add_argument('--ilk', type=float, default=20, help='seconds until it looks for news'); p.add_argument('--guncellendi', help='started by an update: the file that says it runs'); p.add_argument('--geri', action='store_true', help='started again after an update that failed')
    p.add_argument('--penceresiz', action='store_true'); p.add_argument('--simgesiz', action='store_true'); p.add_argument('--kal', action='store_true', help='stay without a window')
    args = p.parse_args(); os.makedirs(DATA, exist_ok=True)
    if not win.only_copy('TA8BMO-' + re.sub(r'\W', '_', os.path.abspath(DATA))): return wake_other()
    log(); print('---- TA8BMO %s ----' % VERSION)
    app = None
    async def go():
        nonlocal app; app = App(args); await app.run()
    win.fine_clock()
    try: asyncio.run(go())
    except Exception:
        traceback.print_exc()
        if not (app and app.changeTo): raise                 # the update goes on: without it no program would be left
    finally: print('Ended')
    if app and app.changeTo and getattr(sys, 'frozen', False):
        import guncelle
        win.only_copy_end()
        if guncelle.change(sys.executable, *app.changeTo, os.path.join(DATA, 'yeni_calisti.txt')): print('Updated')
    os._exit(0)         # the reader and tray threads are only waiting


if __name__ == '__main__':
    main()
