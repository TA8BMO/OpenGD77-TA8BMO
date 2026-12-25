# Copyright (C) 2026 TA8BMO
# Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
"""The update: whose list is believed, what is fetched, and the change of the program itself with the packed one (argument: the exe)."""
import asyncio, base64, hashlib, json, os, shutil, subprocess, sys, tempfile, time
A = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); sys.path[:0] = [os.path.join(A, 'kaynak')]
import guncelle as G
from aiohttp import web
fails = []; D = tempfile.mkdtemp(prefix='ta8bmo-g-')
def check(ok, what, note=''): print('[%s] %s%s' % ('PASS' if ok else 'FAIL', what, (' - ' + str(note)) if note != '' else ''), flush=True); ok or fails.append(what)
def ssl(*a, **k): return subprocess.run(['openssl', *a], capture_output=True, check=True, **k).stdout
pem = os.path.join(D, 'k.pem'); ssl('genrsa', '-out', pem, '3072'); KEY = (int(ssl('rsa', '-in', pem, '-noout', '-modulus').split(b'=')[1], 16), 65537)
def lst(d, key=pem, edit=lambda s: s):
    data = json.dumps(d, separators=(',', ':')); f = os.path.join(D, 'x'); open(f, 'wb').write(data.encode()); return json.dumps({'veri': edit(data), 'imza': base64.b64encode(ssl('dgst', '-sha256', '-sign', key, f)).decode()}).encode()
body = os.urandom(3 << 20); pc = {'surum': '0.6', 'url': 'https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/download/a/TA8BMO.exe', 'sha256': hashlib.sha256(body).hexdigest(), 'boy': len(body), 'not': {'tr': 'x'}}; good = {'tarih': 100, 'pc': pc}
check(G.opened(lst(good), KEY)['pc']['surum'] == '0.6', 'a list signed with the key is read'); check(G.opened(lst(good)) is None, 'one signed with another key is not')
check(G.opened(lst(good, edit=lambda s: s.replace('0.6', '0.7')), KEY) is None, 'nor one that was changed afterwards'); check(all(G.opened(x, KEY) is None for x in (b'', b'{}', b'[]', b'{"veri":5,"imza":1}', lst({**good, 'pc': {**pc, 'url': 'https://evil.example/a.exe'}}), lst({**good, 'pc': {**pc, 'url': pc['url'] + '/../../x'}}), lst({'tarih': 1}))), 'nor nonsense, nor one that leads elsewhere')
s = bytearray(base64.b64decode(json.loads(lst(good))['imza'])); check(not G.signed(b'x', bytes(s), KEY) and not G.signed(b'', b'\0' * 384, KEY) and not G.signed(b'', b'\0' * 383 + b'\1', KEY) and not G.signed(b'x', b'', KEY), 'nor empty and trivial signatures')
check(G.number('0.10') > G.number('0.9') and G.number('x') == () and G.number('1.0;x') == (), 'versions are compared as numbers')
async def net():
    site = {'l': lst(good)}
    async def h(q):
        n = q.match_info['n']
        return web.Response(body=site[n]) if n in site else web.Response(status=404)
    a = web.Application(); a.add_routes([web.get('/{n}', h)]); r = web.AppRunner(a); await r.setup(); t = web.TCPSite(r, '127.0.0.1', 0); await t.start(); base = 'http://127.0.0.1:%d/' % t._server.sockets[0].getsockname()[1]; G.KEY = KEY; dates = []
    u = G.Update('0.5', os.path.join(D, 'g'), lambda: None, url=base + 'l'); u.remember = dates.append; check(await u.look() and u.state == 'var' and dates == [100], 'a newer version is seen'); site['l'] = lst({'tarih': 50, 'pc': {**pc, 'surum': '0.9'}}); check(not await u.look() and u.new['surum'] == '0.6', 'a list from before is not believed'); site['l'] = lst({'tarih': 101, 'pc': {**pc, 'surum': '0.5'}}); check(await u.look() and u.state == '' and u.new is None, 'the same version is no news'); del site['l']; check(not await u.look(), 'no list, no harm')
    for name, b, ok in (('whole', body, True), ('damaged', body[:-1] + b'x', False), ('too long', body + b'xx', False), ('cut short', body[:-9], False)):
        site['f'] = b; u.new = {**pc, 'url': base + 'f'}
        class S(str): pass
        old, G.aiohttp.ClientResponse.url_ok = None, None; path = await fetch_plain(u); check(bool(path) == ok and (ok or u.state == 'olmadi') and not any(x.endswith('.yeni') for x in os.listdir(u.folder)), 'a file that comes %s: %s' % (name, 'taken' if ok else 'refused'))
    await r.cleanup()
async def fetch_plain(u):                                    # the test's server has no https: that one condition is met for it
    import re, inspect; src = inspect.getsource(G.Update.fetch).replace("or r.url.scheme != 'https'", ''); ns = {}; exec('async def f' + src.split('async def fetch')[1].replace('\n    ', '\n'), G.__dict__, ns); return await ns['f'](u)
async def store():
    import depo; fw = os.urandom(5000); h = hashlib.sha256(fw).hexdigest(); names = 'firmware/v1/a.bin', 'firmware/v1/b.bin'; d = depo.Depo(os.path.join(D, 'depo'), 'http://127.0.0.1:9/'); idx = lambda **a: json.dumps({'releases': [{'assets': {k: {'path': 'firmware/v1/%s.bin' % k, 'sha256': v} for k, v in a.items()}}]}).encode()
    d.write('firmware/index.json', idx(a=h, b=h)); d.write(names[0], fw); d.write(names[1], fw); check(await d.get(names[0]) == fw and await d.get(names[1]) == fw, 'no signed list seen yet: the one of the site is taken')
    raw = lst({**good, 'yazilim': {names[0]: h}}); d.trust(G.opened(raw, KEY), raw); check(await d.get(names[0]) == fw and await d.get(names[1]) is None, 'with a signed list: what is not on it is refused'); e = depo.Depo(d.folder, d.site); e.recall(lambda x: G.opened(x, KEY)); check(e.signed == {names[0]: h}, 'and it is remembered'); e.write('uygulama.json', raw.replace(b'a.bin', b'b.bin')); e.signed = None; e.recall(lambda x: G.opened(x, KEY)); check(e.signed is None, 'a changed one is not')
asyncio.run(net()); asyncio.run(store())
if len(sys.argv) > 1:
    os.environ['TA8BMO_VERI'] = veri = os.path.join(D, 'veri'); os.makedirs(veri); here = os.path.join(D, 'yer'); os.makedirs(here); exe = os.path.join(here, 'TA8BMO.exe'); shutil.copy(sys.argv[1], exe); new = os.path.join(D, 'new.exe'); shutil.copy(sys.argv[1], new); sha = lambda p: hashlib.sha256(open(p, 'rb').read()).hexdigest()
    run = os.path.join(veri, 'calisiyor.json'); sign = os.path.join(veri, 'yeni_calisti.txt'); real = G.start; G.start = lambda e, *a: real(e, *a, '--penceresiz', '--simgesiz', '--kal', '--radyo', 'socket://127.0.0.1:9', '--kapi', '19500', '--ilk', '9999')
    def end():
        import urllib.request
        for _ in range(100):
            if os.path.exists(run): break
            time.sleep(.2)
        d = json.load(open(run)); r = urllib.request.Request('http://127.0.0.1:%d/yap/kapat' % d['port'], b'{}', {'Cookie': 't=' + d['t'], 'Content-Type': 'application/json'}); urllib.request.urlopen(r, timeout=5)
        for _ in range(60):
            if not os.path.exists(run): break
            time.sleep(.2)
        time.sleep(1.5)
    t = time.time(); ok = G.change(exe, new, sha(new), sign, seconds=60); check(ok and os.path.exists(exe) and os.path.exists(exe + '.eski'), 'the new program takes the place of the old one and runs, s', round(time.time() - t, 1)); end()
    open(new, 'wb').write(b'MZ' + os.urandom(5000)); t = time.time(); before = sha(exe); ok = G.change(exe, new, sha(new), sign, seconds=60); check(not ok and sha(exe) == before and not os.path.exists(exe + '.eski'), 'one that does not start: the old one is back, s', round(time.time() - t, 1)); end(); check(True, 'and runs again')
    shutil.copy(sys.argv[1], new); check(G.change(exe, new, '0' * 64, sign) is False and sha(exe) == before, 'a file that changed after it was checked is not used'); end()
    subprocess.run(['icacls', here, '/deny', os.environ['USERNAME'] + ':(WD,AD,DC)'], capture_output=True); ok = G.change(exe, new, sha(new), sign); check(ok is False and sha(exe) == before, 'a folder that may not be written: the old one goes on'); end(); subprocess.run(['icacls', here, '/remove:d', os.environ['USERNAME']], capture_output=True)
shutil.rmtree(D, ignore_errors=True); print('[SUMMARY]', len(fails), 'failed'); sys.exit(bool(fails))
