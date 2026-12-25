# Copyright (C) 2026 TA8BMO
# Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
"""The colours on the phone are the ones on the radio's glass, with the setting "inverted screen" and without it."""
import asyncio, os, subprocess, sys, threading, time
A = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); sys.path[:0] = [os.path.join(A, 'kaynak'), os.path.join(A, 'kopru')]
from types import SimpleNamespace
import kopru
real = open(os.path.join(A, 'test', 'ekran565.bin'), 'rb').read(); bad = 0
def pixels(img):
    o = bytearray()
    for i in range(2, len(img) - 2, 3): o += img[i + 1:i + 3] * img[i]
    return bytes(o)
async def one(ters, port):
    global bad
    r = subprocess.Popen([sys.executable, os.path.join(A, 'test', 'sahte_telsiz.py'), str(port)], stdout=subprocess.DEVNULL, env={**os.environ, 'TERS': ters}); await asyncio.sleep(1.5)
    loop = asyncio.get_running_loop(); b = kopru.AppBridge(SimpleNamespace(password='x' * 64, listen_password='y' * 64, screen_interval=0.3)); b.loop = loop
    b.radio = kopru.AppRadio('socket://127.0.0.1:%d' % port, loop, b.on_frame); kopru.seen['inverted'] = ters == '0'       # the wrong guess to begin with
    threading.Thread(target=b.radio.run, daemon=True).start(); t = asyncio.ensure_future(b.ticker()); w = type("W", (), {"closed": False})(); b.clients.add(w); b.sel[w] = 'md'
    async def no(*a): pass
    b.safe_send = no; end = time.time() + 8
    while b.lastScreen is None and time.time() < end: await asyncio.sleep(0.1)
    got = pixels(b.lastScreen or b'\0\0'); wrong = sum(got[i:i + 2] != real[i:i + 2] for i in range(0, 40960, 2)); ok = len(got) == 40960 and wrong <= 1   # one pixel blinks on purpose
    print('[%s] inverted setting %s: %d of 20480 pixels differ from the glass' % ('PASS' if ok else 'FAIL', ters, wrong), flush=True); bad += not ok
    b.radio.stop = True; t.cancel(); r.kill()
async def main(): await one('1', 19831); await one('0', 19832)
asyncio.run(main()); os._exit(bad)
