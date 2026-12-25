# Copyright (C) 2026 TA8BMO
# Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
"""The site's firmware list, firmware files and codec donor, kept on this computer once they have been fetched: the loader works
without the internet with whatever it has loaded, or kept, before. Every file is checked against its SHA-256, and, once a signed list
(guncelle.py) has been seen, against that: whoever got hold of the site could not hand out a firmware of his own through this program."""
import asyncio, hashlib, json, os, re
import aiohttp

SITE = 'https://ta8bmo.github.io/OpenGD77-TA8BMO/'
DONOR = 'donor/MD9600-CSV-2571V5-V26.45.bin', 'd8a653307222e576ee416ab6d4704d14758fa71c1b0e826ffd840f26266cf11f'     # as image.js has it
FIRMWARE = re.compile(r'^firmware/[A-Za-z0-9][\w.-]{0,40}/[A-Za-z0-9][\w.-]{0,120}\.bin$')
MOST, KEEP = 3 << 20, 24


class Depo:
    def __init__(self, folder, site=SITE, say=print): self.folder, self.site, self.say = folder, site, say; self.lock = asyncio.Lock(); self.signed = None; os.makedirs(folder, exist_ok=True)

    def trust(self, d, raw=None):
        """A signed list has come: d is what it says."""
        if isinstance(d.get('yazilim'), dict): self.signed = d['yazilim']; raw and self.write('uygulama.json', raw)

    def recall(self, opened):
        raw = self.read('uygulama.json'); d = opened(raw) if raw else None
        if d: self.trust(d)

    def path(self, name): return os.path.join(self.folder, name.replace('/', '~'))

    def read(self, name):
        try:
            with open(self.path(name), 'rb') as f: return f.read(MOST + 1)
        except OSError: return None

    def write(self, name, data):
        p = self.path(name); os.makedirs(self.folder, exist_ok=True)
        with open(p + '.yeni', 'wb') as f: f.write(data)
        os.replace(p + '.yeni', p)

    async def fetch(self, name, seconds):
        async with aiohttp.ClientSession(timeout=aiohttp.ClientTimeout(total=seconds)) as s, s.get(self.site + name, allow_redirects=False) as r:
            if r.status != 200: raise OSError('HTTP %d' % r.status)
            data = b''
            async for part in r.content.iter_chunked(65536):
                data += part
                if len(data) > MOST: raise OSError('too long')
            return data

    def hashes(self, data):
        """path -> SHA-256 of a list; an error if it is none."""
        out = {}
        d = json.loads(data)
        for rel in d['releases'] + (d.get('trials') or []):
            for a in rel['assets'].values():
                if FIRMWARE.match(a['path']) and re.fullmatch(r'[0-9a-f]{64}', a['sha256']): out[a['path']] = a['sha256']
        return out

    async def get(self, name):
        """The bytes, or None: not there and not to be had."""
        if name == 'firmware/index.json':
            try: data = await self.fetch(name, 10); self.hashes(data); self.write(name, data); return data
            except (aiohttp.ClientError, asyncio.TimeoutError, OSError, ValueError, KeyError, TypeError, AttributeError) as e: self.say('Firmware list from this computer:', type(e).__name__); return self.read(name)
        if name == DONOR[0]: want = DONOR[1]
        elif FIRMWARE.match(name):
            try: want = self.hashes(self.read('firmware/index.json') or b'')[name]
            except (ValueError, KeyError, TypeError, AttributeError): return None
            if self.signed is not None and self.signed.get(name) != want: self.say('A firmware that is not on the signed list: refused'); return None
        else: return None
        good = lambda d: d is not None and hashlib.sha256(d).hexdigest() == want
        data = self.read(name)                                                 # what is here waits for no download
        if good(data): return data
        async with self.lock:
            data = self.read(name)
            if good(data): return data
            for _ in range(2):
                try: data = await self.fetch(name, 90)
                except (aiohttp.ClientError, asyncio.TimeoutError, OSError) as e: self.say('Not to be had now:', type(e).__name__); return None
                if good(data): self.write(name, data); self.tidy(name); return data
            self.say('A file came damaged'); return None

    def tidy(self, newest):
        have = sorted((os.path.getmtime(os.path.join(self.folder, n)), n) for n in os.listdir(self.folder) if n.endswith('.bin') and n.startswith('firmware~') and n != newest.replace('/', '~'))
        for _, n in have[:max(0, len(have) - KEEP + 1)]:
            try: os.remove(os.path.join(self.folder, n))
            except OSError: pass

    def kept(self):
        try: names = os.listdir(self.folder)
        except OSError: names = []
        return {'donor': DONOR[0].replace('/', '~') in names, 'dosya': sum(n.startswith('firmware~') and n.endswith('.bin') for n in names)}
