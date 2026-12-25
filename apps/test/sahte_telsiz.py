# Copyright (C) 2026 TA8BMO
# Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
"""A radio that is none: the Link side of the firmware (link.c) over TCP, for bridge.py's socket:// port.
Nothing here transmits. What it was told is printed as JSON lines."""
import json, math, os, socket, sys, threading, time
sys.path.insert(0, os.environ.get('KOPRU', os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'kopru')))
import bridge as B
HERE = os.path.dirname(os.path.abspath(__file__))
PIX = open(os.path.join(HERE, 'ekran565.bin'), 'rb').read()
TERS = os.environ.get('TERS', '1') == '1'          # the setting "inverted screen": the link sends the colours unturned
if TERS: PIX = bytes(255 - x for x in PIX)
CH = [('VHF YEREL', 145500000, False), ('UHF DIJITAL', 433450000, True), ('ROLE 1', 145650000, False)]

SURUM = int(os.environ.get('SURUM', '1'))       # the link's version: 2 has A/B and packets
def ax(dst, src, path, info):
    a = [(dst, 0), (src, 0)] + path; out = b''
    for i, (c, h) in enumerate(a):
        n, _, k = c.partition('-'); out += bytes(ord(x) << 1 for x in n.ljust(6)) + bytes([0x60 | (int(k or 0) << 1) | (0x80 if h else 0) | (i == len(a) - 1)])
    return out + b'\x03\xf0' + info
PAKET = [ax('APRS', 'TA1XYZ-9', [('YM1ABC', 1), ('WIDE2-1', 0)], b'>hello \xe7\r'), ax('APRS', 'TA2AAA', [('NOGATE', 0)], b'>NOGATE'), ax('APRS', 'TA2AAA', [], b'?APRS?'), ax('APRS', 'TA2BBB', [], b'}TA3CCC>APRS,TCPIP,TA2BBB*:>x'), b'\x00' * 30]

def say(**k): print(json.dumps(dict(t=round(time.time(), 3), **k)), flush=True)

def mulaw(s):
    sign = 0x80 if s < 0 else 0; s = min(abs(int(s)), 32635) + 0x84; e = 7; m = 0x4000
    while not (s & m) and e > 0: e -= 1; m >>= 1
    return ~(sign | (e << 4) | ((s >> (e + 3)) & 15)) & 0xFF

class Radio:
    def __init__(s, c): s.c = c; s.lock = threading.Lock(); s.last = time.time(); s.ptt = 0; s.tx = False; s.hello = False; s.ch = 1; s.freq = None; s.audio = []; s.sid = 0; s.alive = True; s.txStart = 0
    def out(s, t, p):
        with s.lock: s.c.sendall(B.frame(t, p))
    def screen(s):
        s.sid = (s.sid + 1) & 255; pos = 0; tint = s.sid & 1 # one pixel differs: the bridge sends changed screens only
        while pos < 20480:
            start = pos; runs = bytearray()
            while pos < 20480 and len(runs) < 246:
                a, b = PIX[2 * pos], PIX[2 * pos + 1]; n = 1
                if pos == 20479 and tint: a ^= 8
                while n < 255 and pos + n < 20479 and PIX[2 * (pos + n)] == a and PIX[2 * (pos + n) + 1] == b: n += 1
                runs += bytes([n, a, b]); pos += n
            s.out(B.R_SCREEN, bytes([s.sid, start & 255, start >> 8, 2 | (pos >= 20480)]) + bytes(runs))
    def clock(s):
        n = 0; t0 = time.time(); st = 0
        try:
            while s.alive:
                time.sleep(max(0, t0 + (n + 1) * 0.02 - time.time())); n += 1; now = time.time()
                if s.hello and now - s.last > 3: s.hello = False; say(link='gone: nothing for 3 s')
                on = (now - s.ptt) < 1.0 and (now - s.txStart < 180 if s.tx else True)
                if on != s.tx:
                    s.tx = on
                    if on: s.txStart = now; s.audio = []
                    else:
                        g = [b - a for a, b in zip([x for x, _ in s.audio], [x for x, _ in s.audio[1:]])]
                        say(tx='off', seconds=round(now - s.txStart, 2), audioMs=sum(k for _, k in s.audio) // 8, longestGapMs=round(1000 * max(g, default=0)), firstAudioMs=round(1000 * (s.audio[0][0] - s.txStart)) if s.audio else None)
                    if on: say(tx='on')
                if not s.hello: continue
                if not s.tx and (int(now) % 12) < 9: # nine seconds of a "talk", three of silence
                    s.out(B.R_AUDIO, bytes(mulaw(9000 * math.sin(2 * math.pi * 500 * (n * 160 + i) / 8000)) for i in range(160)))
                if now - st > 0.25:
                    st = now; name, f, dmr = CH[s.ch]; f = s.freq or f
                    fl = (1 if s.tx else 0) | (2 if not s.tx and (int(now) % 12) < 9 else 0) | (4 if s.freq else 0) | (8 if dmr else 0) | (16 if s.tx else 0) | (0x40 if SURUM > 1 else 0)
                    if SURUM > 1 and n % 100 < 13:
                        f0 = PAKET[(n // 100) % len(PAKET)]
                        for i in range(0, len(f0), 40): s.out(0x84, bytes([i + 40 >= len(f0)]) + f0[i:i + 40])
                    s.out(B.R_STATUS, bytes([fl, (-71) & 255]) + (f // 10).to_bytes(4, 'little') * 2 + bytes([83, 20]) + name.encode().ljust(16, b'\xff') + bytes([1]))
        except OSError: pass
    def run(s):
        threading.Thread(target=s.clock, daemon=True).start(); p = B.FrameParser()
        try:
            while (d := s.c.recv(4096)):
                if not s.hello and d.startswith(bytes([ord('R'), 9])): s.c.sendall(bytes([ord('R'), 0, 46, 3, 0, 0, 0]) + bytes(40) + (0xE000 | TERS).to_bytes(2, 'little')); say(info='asked')
                for t, x in p.feed(d):
                    s.last = time.time()
                    if t == B.H_HELLO: s.out(B.R_HELLO, bytes([SURUM, 1])); s.hello or say(link='hello'); s.hello = True
                    elif t == B.H_PTT: s.ptt = s.last if x and x[0] else 0
                    elif t == B.H_AUDIO: s.audio.append((s.last, len(x)))
                    elif t == B.H_SCREEN: s.screen()
                    elif t == B.H_KEY: say(key=list(x))
                    elif t == B.H_ROTARY: n = x[0] - 256 if x[0] > 127 else x[0]; s.ch = (s.ch + n) % 3; s.freq = None; say(knob=n)
                    elif t == B.H_FREQ: s.freq = int.from_bytes(x, 'little') * 10; say(freq=s.freq)
                    elif t == 0x09: say(ab=1)
                    elif t == B.H_BYE: s.hello = False; s.ptt = 0; say(link='bye')
        except OSError: pass
        s.alive = False; say(port='closed')

srv = socket.create_server(('127.0.0.1', int(sys.argv[1]))); say(port='listening')
while True:
    c, _ = srv.accept(); c.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1); say(port='open'); Radio(c).run()
