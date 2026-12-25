# Copyright (C) 2026 TA8BMO
# Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
"""The direct way to the phones (WebRTC, UDP): the sound no longer goes around by Cloudflare and one lost packet no longer holds up
all that come after it. The work is done by the Edge or Chrome of this computer, started without a window, with a page of ours
(web/dogrudan.html): what it has to do with the internet, and the encryption, is kept up to date by Windows. Where it cannot be
done, everything goes on through the tunnel."""
import asyncio, json, os, secrets, subprocess, time
from aiohttp import web, WSMsgType


class Direct:
    def __init__(self, folder, page, adopt, browser, say=print):
        self.folder, self.page, self.adopt, self.browser, self.say = folder, page, adopt, browser, say
        self.port = 0; self.once = None; self.cookie = None; self.ws = None; self.proc = None; self.task = None; self.asked = {}; self.next = 0
        self.on_state = lambda rid, m: None; self.on_data = lambda rid, data: None

    # ---- the browser without a window
    def start(self):
        if self.task is None or self.task.done(): self.task = asyncio.ensure_future(self.run())

    async def stop(self):
        t, self.task = self.task, None
        if t:
            t.cancel()
            try: await t
            except (asyncio.CancelledError, Exception): pass
        await self.end()

    async def end(self):
        p, self.proc = self.proc, None; self.once = self.cookie = None
        if self.ws is not None and not self.ws.closed: await self.ws.close()
        if p and p.poll() is None:
            p.terminate()
            for _ in range(40):
                if p.poll() is not None: break
                await asyncio.sleep(0.05)

    async def run(self):
        exe = self.browser()
        if not exe: self.say('Direct way: no Edge or Chrome here'); return
        wait = 5
        while True:
            self.once = secrets.token_urlsafe(24); self.cookie = secrets.token_urlsafe(24); began = time.monotonic()
            cmd = [exe, '--headless=new', '--user-data-dir=' + self.folder, '--no-first-run', '--no-default-browser-check', '--disable-gpu', '--disable-extensions', '--disable-sync', '--mute-audio',
                   '--disable-background-networking', '--disable-component-update', '--disable-breakpad', '--disable-features=WebRtcHideLocalIpsWithMdns', 'http://127.0.0.1:%d/dogrudan?d=%s' % (self.port, self.once)]
            try:
                born = asyncio.ensure_future(asyncio.to_thread(subprocess.Popen, cmd, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, creationflags=0x08000000))
                try: self.proc = await asyncio.shield(born)
                except asyncio.CancelledError: self.proc = await born; raise
                self.adopt(self.proc.pid)
                while self.proc.poll() is None and (self.ws is not None or time.monotonic() - began < 30): await asyncio.sleep(1)
            except OSError as e: self.say('Direct way:', type(e).__name__)
            await self.end()
            wait = 5 if time.monotonic() - began > 600 else min(600, wait * 3)
            self.say('Direct way: the browser ended, again in %d s' % wait); await asyncio.sleep(wait)

    # ---- its page; let in once, with the word of this start
    async def h_page(self, request):
        if not self.once or not secrets.compare_digest(request.query.get('d', ''), self.once): return web.Response(status=403)
        self.once = None
        r = web.Response(body=open(self.page, 'rb').read(), content_type='text/html', charset='utf-8', headers={'Cache-Control': 'no-store',
            'Content-Security-Policy': "default-src 'none'; script-src 'unsafe-inline'; connect-src 'self' ws://127.0.0.1:%d" % self.port})
        r.set_cookie('d', self.cookie, httponly=True, samesite='Strict', path='/dogrudan'); return r

    async def h_ws(self, request):
        if not self.cookie or not secrets.compare_digest(request.cookies.get('d', ''), self.cookie) or request.headers.get('Origin') != 'http://127.0.0.1:%d' % self.port: return web.Response(status=403)
        ws = web.WebSocketResponse(max_msg_size=65536); await ws.prepare(request); self.ws = ws; self.say('Direct way: ready')
        try:
            async for m in ws:
                if m.type == WSMsgType.BINARY and len(m.data) > 4: self.on_data(int.from_bytes(m.data[:4], 'little'), m.data[4:])
                elif m.type == WSMsgType.TEXT:
                    j = json.loads(m.data); rid = j.get('rid')
                    if 'cevap' in j:
                        f = self.asked.pop(rid, None)
                        if f and not f.done(): f.set_result(j['cevap'])
                    elif 'metin' in j: self.on_data(rid, j['metin'])
                    else: self.on_state(rid, j)
        finally:
            if self.ws is ws: self.ws = None
            for f in self.asked.values(): f.done() or f.cancel()
            self.asked.clear(); self.on_state(None, {'durum': 'kapali'})
        return ws

    @property
    def ready(self): return self.ws is not None and not self.ws.closed

    async def answer(self, sdp):
        """(number, answer) for a phone's offer; None: not possible now."""
        if not self.ready: return None
        self.next += 1; rid = self.next; f = self.asked[rid] = asyncio.get_running_loop().create_future()
        try:
            await self.ws.send_str(json.dumps({'rid': rid, 'teklif': sdp}))
            r = await asyncio.wait_for(f, 8)
            return (rid, r) if r else None
        except (asyncio.TimeoutError, asyncio.CancelledError, ConnectionError, RuntimeError):
            self.drop(rid); return None
        finally: self.asked.pop(rid, None)

    def send(self, rid, data):
        """Bytes or text; false when there is nobody to take it. Nothing waits: what cannot go now is not worth sending later."""
        ws = self.ws
        if ws is None or ws.closed: return False
        asyncio.ensure_future(self._send(ws, rid.to_bytes(4, 'little') + data if isinstance(data, (bytes, bytearray)) else json.dumps({'rid': rid, 'metin': data}))); return True

    @staticmethod
    async def _send(ws, x):
        try: await (ws.send_str(x) if isinstance(x, str) else ws.send_bytes(x))
        except (ConnectionError, RuntimeError, OSError): pass

    def drop(self, rid):
        ws = self.ws
        if ws is not None and not ws.closed: asyncio.ensure_future(self._send(ws, json.dumps({'rid': rid, 'kapat': True})))
