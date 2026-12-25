# Copyright (C) 2026 TA8BMO
# Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
"""A receive-only iGate: the APRS packets the radio hears go to APRS-IS (aprs.fi and the rest). Nothing from the internet ever goes
on the air. The rules are those of aprs-is.net/IGateDetails: what must not be gated is not, everything else goes as it was heard."""
import asyncio, math, re, time

CALL = re.compile(r'[A-Z0-9]{3,6}(-([1-9]|1[0-5]))?')          # the station's own
HEARD = re.compile(r'[A-Z0-9]{1,6}(-([1-9]|1[0-5]))?')         # in a packet
SERVER = re.compile(r'[a-z0-9]([a-z0-9.-]{1,80})[a-z0-9]')
SERVERS = 'rotate.aprs2.net', 'euro.aprs2.net', 'noam.aprs2.net', 'asia.aprs2.net'
PORT = 14580
STOP = {'TCPIP', 'TCPXX', 'NOGATE', 'RFONLY'}
AGAIN_S, BEACON_S, MOST_A_MINUTE = 30, 1800, 120


def address(b):
    """(call, the bit that says it was repeated) of seven bytes."""
    name = ''.join(chr(x >> 1) for x in b[:6]).rstrip(' '); n = (b[6] >> 1) & 15
    return name + ('-%d' % n if n else ''), bool(b[6] & 0x80)


def line_of(frame, call):
    """What goes to APRS-IS for an AX.25 frame, or None: not a packet, or one that may not be gated."""
    n = 0
    while n + 7 <= len(frame) and n < 70:
        n += 7
        if frame[n - 1] & 1: break
    if n < 14 or not frame[n - 1] & 1 or len(frame) < n + 3 or frame[n] & 0xEF != 0x03 or frame[n + 1] != 0xF0: return None
    a = [address(frame[i:i + 7]) for i in range(0, n, 7)]
    if not all(HEARD.fullmatch(c) for c, _ in a): return None
    info = re.split(rb'[\r\n\0]', frame[n + 2:], maxsplit=1)[0]
    if not info: return None
    dst, src, path = a[0][0], a[1][0], a[2:]
    if info[:1] == b'}':                                         # from another network, by way of the air: the packet inside counts
        m = re.match(rb'^\}([A-Z0-9-]{1,9})>([A-Za-z0-9*,-]{1,90}):(.+)$', info, re.S)
        if not m: return None
        src = m[1].decode(); inner = m[2].decode().split(','); dst = inner[0]; info = m[3]
        if not HEARD.fullmatch(src) or not HEARD.fullmatch(dst): return None
        hops = inner[1:]
    else:
        last = max((i for i, (_, h) in enumerate(path) if h), default=-1)
        hops = [c + ('*' if i == last else '') for i, (c, _) in enumerate(path)]
    if any(h.rstrip('*').split('-')[0].upper() in STOP for h in hops) or info[:1] == b'?': return None
    return ('%s>%s:' % (src, ','.join([dst] + hops + ['qAO', call]))).encode() + info


def position(lat, lon):
    def part(v, wide, signs):
        a = abs(v); d = int(a); m = round((a - d) * 60, 2)
        if m >= 60: d, m = d + 1, 0.0
        return '%0*d%05.2f%s' % (wide, d, m, signs[v < 0])
    return '%s/%s' % (part(lat, 2, 'NS'), part(lon, 3, 'EW'))


def clean(d):
    """The settings as they may be used, or the name of the one that is wrong."""
    call = str(d.get('call', '')).strip().upper(); code = str(d.get('kod', '')).strip(); server = str(d.get('sunucu') or SERVERS[0]).strip().lower()
    out = {'acik': bool(d.get('acik')), 'call': call, 'kod': code, 'sunucu': server, 'konum': bool(d.get('konum')), 'enlem': None, 'boylam': None}
    if not CALL.fullmatch(call): return 'call'
    if not re.fullmatch(r'\d{1,5}', code): return 'kod'                    # always a number; a password typed here by mistake would travel in the clear
    if not SERVER.fullmatch(server) or '..' in server: return 'sunucu'
    if out['konum']:
        try: lat, lon = (float(str(d.get(k, '')).replace(',', '.')) for k in ('enlem', 'boylam'))
        except ValueError: return 'yer'
        if not (math.isfinite(lat) and math.isfinite(lon) and abs(lat) < 90 and abs(lon) < 180 and (lat or lon)): return 'yer'
        out.update(enlem=round(lat, 4), boylam=round(lon, 4))
    return out


class IGate:
    """state: 'kapali', 'baglaniyor', 'bagli', 'sifre' (the server does not take the passcode), 'hata'."""
    def __init__(self, version, changed, say=print, port=PORT):
        self.version, self.changed, self.say, self.port = version, changed, say, port
        self.set = {}; self.state = 'kapali'; self.task = None; self.w = None; self.sent = self.heard = 0; self.last = []; self.seen = {}; self.minute = []

    def show(self, state): self.state = state; self.changed()

    async def use(self, d):
        await self.stop(); self.set = d
        if d.get('acik'): self.task = asyncio.ensure_future(self.run())

    async def stop(self):
        t, self.task = self.task, None
        if t:
            t.cancel()
            try: await t
            except (asyncio.CancelledError, Exception): pass
        self.show('kapali')

    async def run(self):
        wait = 5
        while True:
            self.show('baglaniyor'); began = time.monotonic(); why = 'hata'
            try: why = await self.once()
            except asyncio.CancelledError: raise
            except (OSError, asyncio.TimeoutError, asyncio.IncompleteReadError, ValueError) as e: self.say('iGate:', type(e).__name__)
            wait = 5 if time.monotonic() - began > 300 else min(600, wait * 2)
            if why == 'sifre': wait = 600                                   # not until something is changed, or much later
            self.show(why); await asyncio.sleep(wait)

    async def once(self):
        s = self.set; r, w = await asyncio.wait_for(asyncio.open_connection(s['sunucu'], self.port, limit=4096), 20)
        try:
            w.write(('user %s pass %s vers TA8BMO %s\r\n' % (s['call'], s['kod'], self.version)).encode()); await w.drain(); beacon = 0.0
            while True:
                line = await asyncio.wait_for(r.readline(), 90)             # the server says something every 20 s
                if not line: raise OSError('closed')
                if line.startswith(b'# logresp') and self.w is None:
                    if b' unverified' in line: self.say('iGate: the passcode is not the one of this call'); return 'sifre'
                    if b' verified' in line: self.w = w; self.say('iGate: connected'); self.show('bagli')
                if self.w and s['konum'] and time.monotonic() - beacon > BEACON_S or (self.w and s['konum'] and not beacon):
                    beacon = time.monotonic(); p = position(s['enlem'], s['boylam'])
                    w.write(('%s>APRS,TCPIP*:!%sR%s&TA8BMO iGate (RX)\r\n' % (s['call'], *p.split('/'))).encode()); await w.drain()
        finally:
            self.w = None; w.close()
        return 'hata'

    def packet(self, frame):
        """A frame from the radio."""
        if self.state == 'kapali': return
        self.heard += 1; line = line_of(frame, self.set['call']); now = time.monotonic()
        src = line.split(b'>')[0].decode() if line else None; ok = False
        if line and self.w is not None:
            head, _, info = line.partition(b':'); key = head.split(b',')[0], info   # the same packet by way of another digipeater
            self.seen = {k: t for k, t in self.seen.items() if now - t < AGAIN_S}; self.minute = [t for t in self.minute if now - t < 60]
            if key not in self.seen and len(self.minute) < MOST_A_MINUTE and self.w.transport.get_write_buffer_size() < 65536:
                self.seen[key] = now; self.minute.append(now); self.w.write(line + b'\r\n'); self.sent += 1; ok = True
        if src: self.last = ([{'call': src, 'saat': time.strftime('%H:%M'), 'gitti': ok}] + [x for x in self.last if x['call'] != src])[:8]
        self.changed()

    def shown(self): return {'hal': self.state, 'duyulan': self.heard, 'giden': self.sent, 'son': self.last}
