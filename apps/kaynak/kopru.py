# Copyright (C) 2026 TA8BMO
# Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
"""The bridge of tools/link (bridge.py, unchanged) with what the application needs on top: the port can be given to another
program and taken back, phones on two ways at once (the tunnel, and the direct one of dogrudan.py), the sound in numbered frames
(ses.py), the window that sees the screen, and the APRS packets for the iGate."""
import asyncio, hashlib, hmac, json, os, re, secrets, time
import bridge as B
import ses, tunel
from aiohttp import web, WSMsgType

B.CLIENT_PTT_TIMEOUT_S = 2.0       # 0.8 in bridge.py: the internet stalls longer than that
SALT = os.urandom(16)
TICK = 0.02
DRAIN_MOST_S = 1.6
AGAIN = 3                         # frames in a packet of the direct way: the new one and the two before it
ORPHAN_S = 15                     # a phone whose tunnel broke keeps its place this long while the direct way holds
LOGIN_S, WAITING_MOST = 10, 48    # a connection has to say its key within this time; so many may be about to
PHONES_MOST = {'admin': 6, 'listen': 8}       # of each kind; the oldest makes room
ALIVE_S = 1.4                     # the direct way counts while something came over it in this time; else the sound goes both ways
BEHIND_MOST = 200                 # messages waiting for a phone that takes nothing: it is let go
RIGHT_AB, R_PACKET, H_AB = 2, 0x84, 0x09     # the radio's link from version 2 on


ASK_INFO = bytes([ord('R'), 9, 0, 0, 0, 0, 0, 0])      # the CPS's question for the radio's information: reads only
INFO_HEAD = bytes([ord('R'), 0, 46, 3, 0, 0, 0])       # its reply: 46 bytes, version 3
seen = {'inverted': True}                              # as the radio leaves the factory; the last answer stays


def inverted_of(data):
    """The setting "inverted screen" out of the reply: the panel turns the colours over, the link sends them unturned. None: no reply yet."""
    i = data.find(INFO_HEAD)
    return None if i < 0 or len(data) < i + 49 else bool(data[i + 47] & 1)


_open = B.serial.serial_for_url


def open_and_ask(*a, **k):
    """The radio answers this before the link begins only; in a link still open from before it ignores it."""
    s = _open(*a, **k)
    try:
        s.write(ASK_INFO); got = b''; end = time.monotonic() + 0.6
        while time.monotonic() < end and inverted_of(got) is None: got += s.read(256)
        v = inverted_of(got)
        if v is not None: seen['inverted'] = v
        print('Screen colours inverted:', seen['inverted'], '' if v is not None else '(the radio did not say)')
    except Exception:
        s.close()
        raise
    return s


B.serial.serial_for_url = open_and_ask
FLIP = bytes(255 - i for i in range(256))


class AppRadio(B.Radio):
    def __init__(self, port, loop, on_frame):
        super().__init__(port, loop, on_frame)
        self.paused = False

    def find_port(self):
        try: return None if self.paused else super().find_port()
        except OSError: return None                                            # Windows, while a device is just going


class Phone:
    """One phone, however many ways lead to it. To bridge.py it is a websocket."""
    def __init__(self, bridge, role, addr, nonce):
        self.b, self.role, self.addr, self.nonce = bridge, role, addr, nonce
        self.sid = secrets.token_urlsafe(16); self.born = time.monotonic()
        self.ws = self.line = None; self.rid = None; self.gone = False; self.leave = None; self.delay = None; self.kind = None; self.meeting = 0.0; self.heard = 0.0; self.id = secrets.token_hex(4)      # id: what the other phones may know of it
        self.tampon = ses.Tampon()
        self.top = 0; self.ids = set()                        # commands come by both ways: which have been done
        self.done = self.talk = 0                             # the last PTT that was let go, the one that is on

    @property
    def closed(self): return self.gone

    @property
    def tunnel(self): return self.ws is not None and not self.ws.closed

    async def send_str(self, s):
        if self.tunnel: await self.ws.send_str(s)
        elif self.rid is not None: self.b.direct.send(self.rid, s)

    async def send_bytes(self, d):
        if self.tunnel: await self.ws.send_bytes(d)

    async def close(self): self.b.out([self])

    def fresh(self, i):
        """The number of a command: each counts once, and a very old one not at all."""
        if not isinstance(i, int) or i <= self.top - 100 or i in self.ids or i > self.top + 100000: return False
        self.ids.add(i); self.top = max(self.top, i)
        if len(self.ids) > 300: self.ids = {x for x in self.ids if x > self.top - 100}
        return True


async def shut(ws, line):
    """Closed politely if the other side takes part, cut off if not."""
    try: await asyncio.wait_for(ws.close(), 2)
    except Exception: pass
    if line is not None and not line.is_closing(): line.abort()


class AppBridge(B.Bridge):
    side = ''                     # of A/B, as the radio says
    speaker = '', 0               # whose PTT it is or was, and which one
    direct = None                 # dogrudan.Direct, when there is one

    def __init__(self, args):
        super().__init__(args)
        self.windows = set()      # the application's own window(s): the screen and the state, no sound, no commands
        self.ending = None        # the phone let PTT go: the rest of its talk is still being sent
        self.changed = lambda: None
        self.stalled = None       # when a talk was last cut off because nothing came from the phone
        self.keys = {}            # role -> the key of its code
        self.apk = None           # what the phone may ask us for: {'kod', 'surum'}
        self.waiting = 0; self.wrongSaid = 0.0
        self.part = bytearray(); self.partAt = 0.0; self.num = None; self.old = []     # the radio's sound on its way out
        self.packet = bytearray(); self.on_packet = lambda frame: None

    def client_address(self, request):
        """Tells the phones apart; the log goes out with bug reports and needs nobody's internet address."""
        return 'phone ' + hashlib.sha256(SALT + str(super().client_address(request)).encode()).hexdigest()[:6]

    @property
    def phones(self):
        return [w for w in self.clients if w not in self.windows]

    def out(self, phones):
        """These phones are let go now; nothing they do or do not do can hold it up."""
        for p in list(phones):
            ws, line = p.ws, p.line; self.remove(p)
            if ws is not None: asyncio.ensure_future(shut(ws, line))

    def broadcast_bytes(self, data, *a, **k):
        self.out([p for p in self.phones if self.pending.get(p, 0) > BEHIND_MOST])
        super().broadcast_bytes(data, *a, **k)

    def tell(self, p, obj):
        self.pending[p] = self.pending.get(p, 0) + 1; asyncio.ensure_future(self.safe_send(p, json.dumps(obj)))

    # ---- radio -> phones
    def on_frame(self, ftype, payload):
        if ftype == B.R_AUDIO: self.sound(payload)
        elif ftype == R_PACKET and payload:
            self.packet += payload[1:]
            if payload[0] & 1 or len(self.packet) > 400:
                p, self.packet = bytes(self.packet), bytearray()
                if len(p) <= 400: self.on_packet(p)
        else: super().on_frame(ftype, payload)

    def on_status(self, p):
        self.side = 'b' if p[0] & 0x80 else 'a' if p[0] & 0x40 else ''
        super().on_status(p)

    def broadcast_json(self, obj):
        if 'st' in obj: obj['st']['ab'] = self.side
        if 'owner' in obj: obj['kim'], obj['no'] = self.speaker
        super().broadcast_json(obj)

    def sound(self, data):
        now = time.monotonic(); n = int(now * 1000 / ses.MS)
        if now - self.partAt > 0.15: self.part.clear(); self.num = None        # the squelch was closed
        self.partAt = now; self.part += data
        while len(self.part) >= ses.FRAME:
            f = bytes(self.part[:ses.FRAME]); del self.part[:ses.FRAME]
            if self.num is None or abs(n - self.num) > 12: self.num = n - 1; self.old = []      # a new talk, or the radio's clock has gone too far from ours
            self.num += 1; self.old = [f] + self.old[:AGAIN - 1]
            many = ses.pack(self.num, self.old); one = ses.pack(self.num, [f])
            for p in self.phones:
                if p is self.pttOwner or p.gone: continue
                if p.rid is not None and self.direct.send(p.rid, many) and now - p.heard < ALIVE_S: continue
                if p.tunnel and self.pending.get(p, 0) < 60:                    # over a second behind: this phone gets the newest again when it can
                    self.pending[p] = self.pending.get(p, 0) + 1; asyncio.ensure_future(self.safe_send(p, one))

    def on_screen(self, p):
        if seen['inverted']:                           # as the eye sees it on the radio: the two colour bytes of every run
            runs = bytearray(p[4:])
            for i in (1, 2): runs[i::3] = runs[i::3].translate(FLIP)
            p = bytes(p[:4]) + bytes(runs)
        before = self.lastScreen
        super().on_screen(p)
        if self.lastScreen is not before:
            for w in list(self.windows):
                if not w.closed:
                    self.pending[w] = self.pending.get(w, 0) + 1
                    asyncio.ensure_future(self.safe_send(w, self.lastScreen))

    # ---- phones -> radio
    def on_client_json(self, p, m):
        """A command that is known to come from the holder of the talk code."""
        if self.radio.paused: return
        if 'ptt' in m:
            no = int(m['no'])                                                 # every press has a number: the two ways do not keep the order
            if m['ptt']:
                if no <= p.done: return
                if p is self.pttOwner:
                    if no < p.talk: return                                    # an older one, late
                    if no != p.talk or self.ending is not None: p.tampon.clear(); self.ending = None      # pressed again before the rest was out
                elif self.pttOwner is None: p.tampon.clear()
                else: self.tell(p, {'owner': True, 'kim': self.speaker[0], 'no': self.speaker[1]}); return      # somebody else is talking
                p.talk = no; self.speaker = p.id, no
            else:
                t = p.tampon; last = max(t.wait) if t.wait else (t.next or 1) - 1; son = m.get('son')
                if isinstance(son, int) and last - 500 < son < last + 500 or (isinstance(son, int) and t.next is None and son >= 0): last = son
                p.done = max(p.done, no)
                if p is not self.pttOwner or no < p.talk: return
                t.end = last; self.ending = self.ending or time.monotonic()
                return
        if 'ab' in m:
            if (self.helloInfo or {}).get('version', 1) >= RIGHT_AB: self.radio.write(B.frame(H_AB))
            else: self.radio.write(B.frame(B.H_KEY, [0, 2, 12]))              # older firmware: SK2, short
        super().on_client_json(p, m)

    def talk_from(self, p, data):
        if p is not self.pttOwner: return
        now = time.monotonic() * 1000; got = ses.unpack(data)
        for i, (n, f) in enumerate(got): p.tampon.put(n, f, now, i == 0)
        if got and self.ending is None: self.pttLastSeen = time.monotonic()

    def release_ptt(self):
        w = self.pttOwner
        if w is not None and self.ending is None and not w.closed and time.monotonic() - self.pttLastSeen > B.CLIENT_PTT_TIMEOUT_S * 0.95:
            self.stalled = time.monotonic()
        self.ending = None
        if w is not None: w.done = max(w.done, w.talk); w.tampon.clear()
        super().release_ptt()

    async def pacer(self):
        """20 ms of the talk to the radio every 20 ms. Whatever goes wrong in it ends the talk, never this."""
        due = time.monotonic()
        while True:
            due += TICK
            now = time.monotonic()
            if now - due > 0.5: due = now
            await asyncio.sleep(max(0, due - now))
            if self.pttOwner is None: continue
            try: self.step(self.pttOwner)
            except Exception:
                import traceback
                print('The talk to the radio failed and was ended:'); traceback.print_exc()
                try: self.release_ptt()
                except Exception: traceback.print_exc()

    def step(self, p):
        t = p.tampon; f = t.get(time.monotonic() * 1000)
        if f: self.radio.write(B.frame(B.H_AUDIO, f))
        if self.ending is not None:
            past = time.monotonic() - self.ending                             # its last frames may still be on the way
            if (t.next is not None and t.end is not None and t.next > t.end and not t.out) or (past > 0.35 and t.empty and not t.playing) or past > DRAIN_MOST_S: self.release_ptt()
            else: self.pttLastSeen = time.monotonic()

    # ---- the way in through the tunnel
    async def handle_ws(self, request):
        ws = web.WebSocketResponse(heartbeat=20, max_msg_size=32768)
        if self.waiting >= WAITING_MOST: return web.Response(status=503)
        self.waiting += 1; waits = True; p = None; addr = self.client_address(request); nonce = secrets.token_hex(16)
        try:
            await ws.prepare(request); line = request.transport
            if line is not None: line.set_write_buffer_limits(high=16384)
            m = None
            try:
                async with asyncio.timeout(LOGIN_S):                          # for all of it: a ping now and then does not buy more
                    await ws.send_str(json.dumps({'soru': nonce, 'v': 2}))
                    first = await ws.receive()
                    m = json.loads(first.data) if first.type == WSMsgType.TEXT and len(first.data) < 1000 else None
            except (asyncio.TimeoutError, ValueError): pass
            role = self.role_of(m.get('auth'), nonce) if isinstance(m, dict) else None
            if role is None:
                if m is not None:
                    if time.monotonic() - self.wrongSaid > 10: self.wrongSaid = time.monotonic(); print('Wrong key from', addr)
                    await asyncio.sleep(2); await asyncio.wait_for(ws.send_str(json.dumps({'auth': False})), 2)
                await shut(ws, line); return ws
            self.waiting -= 1; waits = False; sid = m.get('oturum')
            p = next((x for x in self.phones if x.role == role and hmac.compare_digest(x.sid, sid)), None) if isinstance(sid, str) and sid.isascii() else None
            if p:                                                             # the same phone again: the direct way was still there
                before, cut = p.ws, p.line; p.ws, p.line = ws, line; self.keep(p); self.pending[p] = 0
                if before is not None: asyncio.ensure_future(shut(before, cut))
            else:
                same = sorted((x for x in self.phones if x.role == role and x is not self.pttOwner), key=lambda x: x.born)
                self.out(same[:max(0, len(same) - PHONES_MOST[role] + 1)])
                p = Phone(self, role, addr, nonce); p.ws, p.line = ws, line; self.clients.add(p); self.roles[p] = role
            print('Login: %s (%s)' % (addr, 'full control' if role == 'admin' else 'listen only'))
            await ws.send_str(json.dumps({'auth': True, 'role': role, 'radio': self.radio.connected and self.radio.helloOk, 'oturum': p.sid, 'nonce': p.nonce, 'ben': p.id, 'yol': role == 'admin' and bool(self.direct and self.direct.ready), 'apk': self.apk, 'owner': self.pttOwner is not None and self.pttOwner is not p}))
            if self.radio.paused: await ws.send_str(json.dumps({'radio': False, 'verildi': True}))
            if self.lastScreen: await ws.send_bytes(self.lastScreen)
            if self.lastStatus and self.radio.connected and self.radio.helloOk: await ws.send_str(json.dumps({'st': self.lastStatus}))
            async for msg in ws:
                if p.gone or p.ws is not ws: break
                if msg.type == WSMsgType.TEXT: self.text(p, msg.data)
                elif msg.type == WSMsgType.BINARY: self.talk_from(p, msg.data)
        except (ConnectionError, RuntimeError, asyncio.TimeoutError): pass    # gone while it was being answered
        finally:
            if waits: self.waiting -= 1
            if p is not None and p.ws is ws and not p.gone:
                p.ws = p.line = None
                if p.rid is None: self.remove(p)
                else: p.leave = asyncio.get_running_loop().call_later(ORPHAN_S, self.remove, p)
        return ws

    def role_of(self, word, nonce):
        if not isinstance(word, str) or len(word) != 64 or not word.isascii(): return None
        for role, k in (('admin', 'tam'), ('listen', 'dinle')):
            if k in self.keys and hmac.compare_digest(word, tunel.login_of(self.keys[k], nonce)): return role
        return None

    def text(self, p, data):
        """From a phone. What makes the radio do something is signed: the way there (Cloudflare) can pass it on, not make it."""
        if len(data) > 13000: return
        try: m = json.loads(data)
        except (ValueError, RecursionError): return
        if not isinstance(m, dict): return
        if 'ping' in m:
            if isinstance(m['ping'], (int, float)): self.tell(p, {'pong': m['ping']})
        elif p.role != 'admin': return
        elif 'rtc' in m: asyncio.ensure_future(self.meet(p, m['rtc']))
        elif isinstance(m.get('m'), str) and len(m['m']) < 2000 and self.same(m.get('h'), self.mac(b'komut', p.nonce + '|' + m['m'])):
            try:
                c = json.loads(m['m'])
                if p.fresh(c.get('i')): self.on_client_json(p, c)
            except Exception as e: print('Bad command ignored:', type(e).__name__)

    def mac(self, what, text):
        k = hmac.new(self.keys['tam'], what, hashlib.sha256).digest()
        return hmac.new(k, text.encode(), hashlib.sha256).hexdigest()

    @staticmethod
    def same(a, b): return isinstance(a, str) and a.isascii() and hmac.compare_digest(a, b)

    def keep(self, p):
        if p.leave: p.leave.cancel(); p.leave = None

    def remove(self, p):
        if p.gone: return
        p.gone = True; self.keep(p); self.clients.discard(p); self.roles.pop(p, None); self.pending.pop(p, None); self.sel.pop(p, None); self.specOff.discard(p)
        for x in (p.rid, p.kind):
            if x is not None and self.direct: self.direct.drop(x)
        p.rid = p.kind = None
        if p is self.pttOwner: self.release_ptt()

    # ---- the direct way: the two descriptions go through the tunnel, each signed with the key of the code, so nobody on that way can put himself in between
    def sign(self, p, what, sdp): return self.mac(b'dogrudan', '%s|%s|%s' % (what, p.nonce, sdp))

    async def meet(self, p, m):
        """Only for the talk code: a listener would learn this computer's address."""
        sdp = m.get('sdp') if isinstance(m, dict) else None
        if not isinstance(sdp, str) or len(sdp) > 12000 or not self.direct or not self.same(m.get('imza'), self.sign(p, 'teklif', sdp)): return
        if time.monotonic() - p.meeting < 2: self.tell(p, {'rtc': None}); return
        p.meeting = time.monotonic(); r = await self.direct.answer(sdp)
        if r is None or p.gone:
            if r: self.direct.drop(r[0])
            else: self.tell(p, {'rtc': None})
            return
        if p.rid is not None: self.direct.drop(p.rid)
        if p.kind is not None: self.direct.drop(p.kind)
        p.rid = None; p.kind = r[0]; self.tell(p, {'rtc': {'sdp': r[1], 'imza': self.sign(p, 'cevap', r[1])}})

    def direct_state(self, rid, m):
        for p in self.phones:
            if rid is None and p.rid is not None: self.lost_direct(p)          # the browser itself has gone
            elif rid is not None and m.get('durum') == 'acik' and p.kind == rid: p.rid = rid; p.kind = None; p.heard = time.monotonic(); p is self.pttOwner or p.tampon.late.reset(); print('Direct way to', p.addr)
            elif rid is not None and p.rid == rid:
                if m.get('durum') == 'kapali': self.lost_direct(p)
                elif 'gidis' in m: p.delay = m['gidis']
        self.changed()

    def lost_direct(self, p):
        p.rid = p.delay = None; print('Direct way lost to', p.addr)
        if not p.tunnel: self.remove(p)

    def direct_data(self, rid, data):
        p = next((x for x in self.phones if x.rid == rid), None)
        if p is None: return
        p.heard = time.monotonic()
        if not isinstance(data, str): self.talk_from(p, data)
        elif re.fullmatch(r'\{"ping":[0-9.]{1,30}\}', data): self.direct.send(rid, '{"pong":' + data[8:])      # back the same way: it is the way that is measured
        else: self.text(p, data)

    # ---- the port for another program (the Web CPS) and back
    async def give_port(self):
        """True: the port is free. False: somebody is transmitting."""
        if self.pttOwner is not None:
            return False
        r = self.radio
        if r.paused is False:
            r.paused = True
            if r.ser is not None:
                r.write(B.frame(B.H_PTT, [0]))
                r.write(B.frame(B.H_BYE))
                await asyncio.sleep(0.25)
                r.resetWanted = 'the port is given to another program'
            self.broadcast_json({'radio': False, 'verildi': True})
            self.changed()
        for _ in range(60):
            if r.ser is None:
                return True
            await asyncio.sleep(0.05)
        return r.ser is None

    def take_port(self):
        if self.radio.paused:
            self.radio.paused = False
            self.broadcast_json({'verildi': False})
            self.changed()
