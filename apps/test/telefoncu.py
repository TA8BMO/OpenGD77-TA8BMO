# Copyright (C) 2026 TA8BMO
# Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
"""A phone in Python for the tests: logs in, signs its commands, numbers its talk, as telefon.html does. By the tunnel only."""
import asyncio, hashlib, hmac, json, time
import aiohttp, ses, tunel
class Phone:
    def __init__(s): s.audio = []; s.screens = 0; s.j = []; s.closed = False; s.i = s.no = 0; s.held = s.going = False; s.n = 1000
    async def go(s, http, key, url='http://127.0.0.1:%d/ws', port=0, **k):
        s.key = key; s.ws = await http.ws_connect(url % port if '%d' in url else url); q = await s.ws.receive_json(); await s.ws.send_json({'auth': tunel.login_of(key, q['soru']), **k}); s.t = asyncio.ensure_future(s.rx()); return s
    async def rx(s):
        async for m in s.ws:
            if m.type == aiohttp.WSMsgType.TEXT: s.j.append(json.loads(m.data))
            elif m.data[0] == 0x91: s.audio.append((time.time(), len(ses.unpack(m.data))))
            elif m.data[0] == 0x83: s.screens += 1
        s.closed = True
    def last(s, k): return next((m[k] for m in reversed(s.j) if k in m), None)
    def mac(s, what, text): return hmac.new(hmac.new(s.key, what, hashlib.sha256).digest(), text.encode(), hashlib.sha256).hexdigest()
    def sealed(s, o, i=None):
        if i is None: s.i += 1; i = s.i
        m = json.dumps({**o, 'i': i}); return json.dumps({'m': m, 'h': s.mac(b'komut', s.last('nonce') + '|' + m)})
    async def cmd(s, o):
        if 'ptt' in o and 'no' not in o:
            if o['ptt'] and not s.held: s.no += 1
            s.held = o['ptt']; s.going = s.going and o['ptt']; o = {**o, 'no': s.no, **({} if o['ptt'] else {'son': s.n})}
        await s.ws.send_str(s.sealed(o))
    async def say(s, frame):
        s.n = max(s.n + 1, int(time.monotonic() * 50) - 5 if not s.going else 0); s.going = True; await s.ws.send_bytes(ses.pack(s.n, [frame]))
