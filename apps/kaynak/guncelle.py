# Copyright (C) 2026 TA8BMO
# Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
"""The program's own update. A list on the site says what the newest version is; it is signed with a key that is not on the site nor
in this program, so whoever got hold of the site could still not make a computer run something else. The new program is started
before the old one is thrown away: if it does not come up, the old one goes back to its place."""
import asyncio, base64, hashlib, json, os, re, subprocess, sys, time
import aiohttp

LIST = 'https://ta8bmo.github.io/OpenGD77-TA8BMO/uygulama.json'
FILES = re.compile(r'^https://github\.com/TA8BMO/OpenGD77-TA8BMO/releases/download/[\w.-]+/[\w.-]+$')
MOST = 120 << 20
LONGEST = 1 << 18
KEY = None                         # (n, 65537): anahtar.py
try: from anahtar import N; KEY = (N, 65537)
except ImportError: pass
HEAD = bytes.fromhex('3031300d060960864801650304020105000420')       # DigestInfo of SHA-256


def signed(data, sig, key=None):
    """RSA, PKCS #1 v1.5 with SHA-256; the whole block is compared, not taken apart."""
    key = key or KEY
    if not key: return False
    n, e = key; k = (n.bit_length() + 7) // 8
    if len(sig) != k or k < 256: return False
    tail = HEAD + hashlib.sha256(data).digest()
    return pow(int.from_bytes(sig, 'big'), e, n).to_bytes(k, 'big') == b'\0\1' + b'\xff' * (k - 3 - len(tail)) + b'\0' + tail


def number(v): return tuple(int(x) for x in v.split('.')) if re.fullmatch(r'\d{1,4}(\.\d{1,4}){1,3}', str(v)) else ()


def opened(raw, key=None):
    """What a list says, or None if it is not one of ours."""
    try:
        o = json.loads(raw); data = o['veri'].encode()
        if not signed(data, base64.b64decode(o['imza'], validate=True), key): return None
        d = json.loads(data); p = d['pc']
        if not number(p['surum']) or not FILES.match(p['url']) or not re.fullmatch(r'[0-9a-f]{64}', p['sha256']) or not 1 << 20 < int(p['boy']) < MOST: return None
        return d
    except (ValueError, KeyError, TypeError, AttributeError): return None


class Update:
    """state: '' nothing new, 'var' there is one, 'iniyor', 'hazir' about to change, 'olmadi'."""
    def __init__(self, version, folder, changed, seen=0, say=print, url=LIST):
        self.version, self.folder, self.changed, self.say, self.url = version, folder, changed, say, url
        self.state = ''; self.new = None; self.failed = False; self.done = 0.0; self.date = seen; self.remember = lambda date: None; self.listed = lambda d, raw: None

    def show(self, state): self.state = state; self.changed()

    async def look(self):
        """Once at the start and twice a day; true when the list could be read."""
        try:
            async with aiohttp.ClientSession(timeout=aiohttp.ClientTimeout(total=15)) as s, s.get(self.url) as r:
                raw = b''
                if r.status == 200:
                    async for part in r.content.iter_chunked(65536):
                        raw += part
                        if len(raw) > LONGEST: return False
        except (aiohttp.ClientError, asyncio.TimeoutError, OSError): return False
        if not raw: return False
        d = opened(raw)
        if d is None: self.say('Update list: the signature is not ours, left alone'); return False
        if int(d.get('tarih', 0)) < self.date: self.say('Update list: an old one, left alone'); return False       # somebody shows yesterday's
        self.date = int(d.get('tarih', 0)); self.remember(self.date); self.listed(d, raw)
        if self.state in ('iniyor', 'hazir'): return True
        self.new = d['pc'] if number(d['pc']['surum']) > number(self.version) else None; self.show(('olmadi' if self.failed else 'var') if self.new else ''); return True

    async def fetch(self):
        """The path of the new program, checked; None if it cannot be had."""
        p = self.new; path = os.path.join(self.folder, 'TA8BMO_%s.exe' % p['surum']); os.makedirs(self.folder, exist_ok=True); self.failed = False; self.done = 0.0; self.show('iniyor'); h = hashlib.sha256(); n = 0
        try:
            async with aiohttp.ClientSession(timeout=aiohttp.ClientTimeout(total=1800, sock_read=60)) as s, s.get(p['url']) as r:
                if r.status != 200 or r.url.scheme != 'https': raise OSError('HTTP %d' % r.status)
                with open(path + '.yeni', 'wb') as f:
                    async for part in r.content.iter_chunked(1 << 17):
                        n += len(part)
                        if n > p['boy']: raise OSError('too long')
                        h.update(part); f.write(part)
                        if n / p['boy'] - self.done > 0.02: self.done = n / p['boy']; self.changed()
            if n != p['boy'] or h.hexdigest() != p['sha256']: raise OSError('damaged')
            os.replace(path + '.yeni', path); return path
        except (aiohttp.ClientError, asyncio.TimeoutError, OSError) as e:
            self.say('Update not fetched:', type(e).__name__, str(e)[:80])
            try: os.remove(path + '.yeni')
            except OSError: pass
            self.show('olmadi'); return None


def start(exe, *args):
    env = {**os.environ, 'PYINSTALLER_RESET_ENVIRONMENT': '1'}                # it unpacks itself; not into this one's folder
    return subprocess.Popen([exe, *args], env=env, close_fds=True, cwd=os.path.dirname(exe), creationflags=0x00000200)


def end_of(p):
    subprocess.run([os.path.join(os.environ.get('SystemRoot', r'C:\Windows'), 'System32', 'taskkill.exe'), '/T', '/F', '/PID', str(p.pid)], capture_output=True, creationflags=0x08000000)


def change(exe, new, sha, sign, say=print, seconds=60):
    """After this program has let go of everything: the new one to its place and started. sign: a file it writes when it runs.
    False: it did not come up, or could not be put there (a folder that may not be written); the old one is there and started."""
    old, copy = exe + '.eski', exe + '.yeni'; p = None; moved = False
    try:
        with open(new, 'rb') as a, open(copy, 'wb') as b:                      # next to the old one first: here it shows whether that is allowed
            h = hashlib.sha256()
            while (x := a.read(1 << 20)): h.update(x); b.write(x)
        if h.hexdigest() != sha: raise OSError('the file has changed meanwhile')
        for x in (sign, old):
            try: os.remove(x)
            except FileNotFoundError: pass
        os.rename(exe, old); moved = True                                      # Windows lets a running program be renamed, not overwritten
        os.rename(copy, exe); p = start(exe, '--guncellendi', sign); end = time.monotonic() + seconds
        while time.monotonic() < end and p.poll() is None:
            if os.path.exists(sign): return True
            time.sleep(0.25)
    except OSError as e: say('Update:', type(e).__name__, str(e)[:120])
    if p and p.poll() is None: end_of(p)
    for _ in range(40 if moved else 0):                                       # the new one's file is free a moment after its end
        try: os.replace(old, exe); break
        except OSError: time.sleep(0.25)
    try: os.remove(copy)
    except OSError: pass
    say('Update: the new version did not start, the old one goes on'); start(exe, '--geri'); return False


def tidy(exe, folder):
    """What an update left behind."""
    for p in [exe + '.eski', exe + '.yeni'] + ([os.path.join(folder, n) for n in os.listdir(folder)] if os.path.isdir(folder) else []):
        try: os.remove(p)
        except OSError: pass
