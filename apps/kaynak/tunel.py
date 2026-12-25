# Copyright (C) 2026 TA8BMO
# Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
"""The way in from the internet: a Cloudflare quick tunnel (no account), and how a phone finds its address, which is a new one at
every start: put, sealed, on an ntfy.sh topic only the phone's key leads to."""
import asyncio, base64, hashlib, hmac, json, lzma, os, re, socket, struct, subprocess, threading, time
import aiohttp

URL = re.compile(r'https://[a-z0-9.-]+\.trycloudflare\.com')
NTFY = 'https://ntfy.sh'
DOH = 'https://cloudflare-dns.com/dns-query'
ZONE = 'trycloudflare.com'
ZONE_NS = ('kevin.ns.cloudflare.com', 'marjory.ns.cloudflare.com')
AGAIN_S = 6 * 3600                 # ntfy keeps a message for 12 hours


def part(key, what): return hmac.new(key, what.encode(), hashlib.sha256).digest()
def login_of(key, word): return part(key, 'giris|' + word).hex()          # the word is a new one for every connection: an answer overheard is worth nothing
def topic_of(key): return 'ta8bmo-' + part(key, 'konu').hex()[:32]


def seal(key, text, nonce=None):
    """HMAC-SHA256 as the key stream (counter) and over the result: the phone's browser has it, too."""
    data = text.encode(); nonce = nonce or os.urandom(16); a, b = part(key, 'sifre'), part(key, 'muhur')
    stream = b''.join(hmac.new(a, nonce + i.to_bytes(4, 'big'), hashlib.sha256).digest() for i in range(len(data) // 32 + 1))
    ct = bytes(x ^ y for x, y in zip(data, stream))
    return base64.urlsafe_b64encode(nonce + ct + hmac.new(b, nonce + ct, hashlib.sha256).digest()).decode()


class Tunnel:
    """state: 'kapali', 'aciliyor', 'hazir', 'hata'. port: the local server the internet may reach."""
    def __init__(self, packed, folder, port, adopt, changed, say=print):
        self.packed, self.folder, self.port, self.adopt, self.changed, self.say = packed, folder, port, adopt, changed, say
        self.state, self.url, self.delay = 'kapali', None, None
        self.task = self.proc = None
        self.keys = lambda: []
        self.told = {}
        self.why = ''                      # what the last try to reach the address ended with
        self.again = asyncio.Event()        # set: leave the address again now (new keys)
        self.publish_to = None     # NTFY when the phones use the fixed page

    def set(self, state, url=None):
        self.state, self.url = state, url
        self.changed()

    def start(self):
        if self.task is None or self.task.done():
            self.task = asyncio.ensure_future(self.run())

    async def stop(self):
        if self.task:
            self.task.cancel()
            try: await self.task
            except (asyncio.CancelledError, Exception): pass
            self.task = None
        await self.end()
        self.set('kapali')

    async def end(self):
        p, self.proc = self.proc, None
        if p is None: return
        if p.poll() is None: p.terminate()
        for _ in range(60):
            if p.poll() is not None: return
            await asyncio.sleep(0.05)

    def exe(self):
        """cloudflared travels packed (14 MB instead of 56) and is unpacked once."""
        path = os.path.join(self.folder, 'cloudflared.exe'); want = open(self.packed + '.sha256').read().split()[0]
        if os.path.exists(path):
            with open(path, 'rb') as f:
                if hashlib.file_digest(f, 'sha256').hexdigest() == want: return path
        with lzma.open(self.packed) as f, open(path + '.yeni', 'wb') as o:
            while (b := f.read(1 << 20)): o.write(b)
        with open(path + '.yeni', 'rb') as f:
            if hashlib.file_digest(f, 'sha256').hexdigest() != want: raise OSError('cloudflared is damaged')
        os.replace(path + '.yeni', path)
        return path

    async def run(self):
        wait = 3
        while True:
            self.set('aciliyor')
            try:
                began = time.monotonic()
                await self.once()
                wait = 3 if time.monotonic() - began > 300 else min(60, wait * 2)
            except asyncio.CancelledError:
                raise
            except Exception as e:
                self.say('Tunnel:', type(e).__name__, e); wait = min(60, wait * 2)
            await self.end(); self.set('hata')
            await asyncio.sleep(wait)

    async def once(self):
        t0 = time.monotonic(); steps = []
        step = lambda what: steps.append('%s %.1f' % (what, time.monotonic() - t0))
        exe = await asyncio.to_thread(self.exe); step('program')
        empty = os.path.join(self.folder, 'tunel.yml'); open(empty, 'w').close()  # not the user's own cloudflared settings
        # in a thread: the virus scanner looks at a new program for seconds, and a talk may be going on
        born = asyncio.ensure_future(asyncio.to_thread(subprocess.Popen, [exe, 'tunnel', '--config', empty, '--no-autoupdate', '--url', 'http://127.0.0.1:%d' % self.port],
                stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, creationflags=0x08000000))
        try: self.proc = p = await asyncio.shield(born)
        except asyncio.CancelledError: self.proc = await born; raise   # stopped just now: end() has to know of it
        self.adopt(p.pid)
        lines = asyncio.Queue(); loop = asyncio.get_running_loop()

        def read():
            try:
                for l in p.stderr: loop.call_soon_threadsafe(lines.put_nowait, l.decode('utf-8', 'replace'))
                loop.call_soon_threadsafe(lines.put_nowait, None)
            except (RuntimeError, ValueError, OSError): pass          # the application has ended
        threading.Thread(target=read, daemon=True).start()
        url = None
        async with asyncio.timeout(45):
            up = False; line = ''
            while url is None or not up:
                line, before = await lines.get(), line
                if line is None: raise OSError('cloudflared ended: ' + URL.sub('(address)', before.strip())[-200:])
                m = URL.search(line)
                if m and 'api.trycloudflare' not in m[0]: url = m[0]; step('address')
                if 'Registered tunnel connection' in line: up = True; step('connected')
                self.trouble(line)
        drain = asyncio.ensure_future(self.drain(lines))
        try:
            async with aiohttp.ClientSession(timeout=aiohttp.ClientTimeout(total=10)) as s:
                await self.in_dns(url.split('//')[1]); step('name')
                if not await self.answers(s, url): raise OSError('the address does not answer: ' + self.why)
                step('answers'); self.say('Tunnel ready, seconds:', ', '.join(steps))
                self.set('hazir', url)
                bad = 0; said = 0.0
                while bad < 3:
                    if self.again.is_set() or said == 0.0 or time.monotonic() - said > AGAIN_S:
                        self.again.clear()
                        if await self.publish(s, url): said = time.monotonic()
                    wake = asyncio.ensure_future(self.again.wait())
                    try: await asyncio.wait({drain, wake}, timeout=30 if bad or not said else 60, return_when=asyncio.FIRST_COMPLETED)
                    finally: wake.cancel()
                    if p.poll() is not None: raise OSError('cloudflared ended')
                    if await self.reach(s, url): bad = 0
                    elif await self.online(s): bad += 1      # the line works, the tunnel does not
                raise OSError('the tunnel stopped answering')
        finally:
            drain.cancel()

    async def answers(self, s, url):
        """A new try every three seconds while the older ones still wait: on a bad line one of them is always stuck."""
        tries = set(); end = time.monotonic() + 80
        try:
            while time.monotonic() < end:
                tries.add(asyncio.ensure_future(self.reach(s, url, 20)))
                done, _ = await asyncio.wait(tries, timeout=3, return_when=asyncio.FIRST_COMPLETED)
                tries -= done
                if any(t.result() for t in done): return True
                if done: await asyncio.sleep(1)
            return False
        finally:
            for t in tries: t.cancel()

    async def drain(self, lines):
        while (l := await lines.get()) is not None: self.trouble(l)

    def trouble(self, line):
        if not (' ERR ' in line or ' WRN ' in line) or 'was empty' in line: return
        kind = line[21:70]; now = time.monotonic()                              # the same complaint once in ten minutes
        if now - self.told.get(kind, -1e9) > 600:
            self.told[kind] = now; self.say('cloudflared:', URL.sub('(address)', line.strip())[21:260])

    async def in_dns(self, host):
        """Until the new name exists (about two seconds). Only the zone's own server is asked: any other would keep a too early
        'no such name' for a minute, the one this computer uses included."""
        loop = asyncio.get_running_loop()

        async def ask(ip, name):
            q = struct.pack('>6H', 0x5441, 0, 1, 0, 0, 0) + b''.join(bytes([len(p)]) + p.encode() for p in name.split('.')) + b'\0\0\1\0\1'
            with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
                s.setblocking(False); s.connect((ip, 53))
                for n in range(5):                                              # question or answer may get lost
                    await loop.sock_sendall(s, q)
                    try: a = await asyncio.wait_for(loop.sock_recv(s, 1500), 1.2); break
                    except asyncio.TimeoutError:
                        if n == 4: raise
            return bool(a[2] & 4), (a[3] & 15) == 0 and a[6:8] != b'\0\0'      # its own word, and: the name is there

        end = time.monotonic() + 20
        for ns in ZONE_NS:
            try:
                ip = (await loop.getaddrinfo(ns, 53, family=socket.AF_INET))[0][4][0]
                if not (await ask(ip, ZONE))[0]: continue                       # somebody in between answers in its place
                while time.monotonic() < end:
                    if (await ask(ip, host))[1]: return
                    await asyncio.sleep(0.4)
            except (OSError, asyncio.TimeoutError): pass
        await asyncio.sleep(8)                                                  # it cannot be asked from here: time enough

    async def reach(self, s, url, most=10):
        t = time.perf_counter()
        try:
            async with s.get(url + '/saglik', timeout=aiohttp.ClientTimeout(total=most)) as r:
                ok = r.status == 200 and (await r.text()) == 'TA8BMO'; self.why = 'HTTP %d' % r.status
        except (aiohttp.ClientError, asyncio.TimeoutError, OSError) as e:
            self.why = type(e).__name__ + ' ' + URL.sub('(address)', str(e)).replace(url[8:], '(address)')[:120]; return False
        if ok:
            self.delay = time.perf_counter() - t; self.changed()
        return ok

    async def online(self, s):
        try:
            async with s.get(DOH, params={'name': 'example.com', 'type': 'A'}, headers={'accept': 'application/dns-json'}) as r: return r.status == 200
        except (aiohttp.ClientError, asyncio.TimeoutError, OSError): return False

    async def publish(self, s, url):
        if not self.publish_to: return True
        ok = True
        for k in self.keys():
            try:
                async with s.post(self.publish_to + '/' + topic_of(k), data=seal(k, json.dumps({'u': url, 't': int(time.time())}))) as r: ok = ok and r.status == 200
            except (aiohttp.ClientError, asyncio.TimeoutError, OSError): ok = False
        if not ok: self.say('The address could not be left for the phones, trying again')
        return ok
