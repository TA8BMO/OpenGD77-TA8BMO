#!/usr/bin/env python3
# Copyright (C) 2026 TA8BMO
#
# Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions
# are met:
#
# 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.
#
# 2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer
#    in the documentation and/or other materials provided with the distribution.
#
# 3. Neither the name of the copyright holder nor the names of its contributors may be used to endorse or promote products derived
#    from this software without specific prior written permission.
#
# 4. Use of this source code or binary releases for commercial purposes is strictly forbidden. This includes, without limitation,
#    incorporation in a commercial product or incorporation into a product or project which allows commercial use.
#
# THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
# LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
# HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
# LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
# ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE
# USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
"""
TA8BMO Link bridge: the radio (link edition firmware) on USB <-> a web page.

The radio talks the link protocol over its USB serial port (see
application/source/functions/link.c). This program opens that port, serves the
page in web/ and passes everything between the two over a WebSocket:

  radio -> page: received audio (mu-law, 8kHz), the screen, status
  page -> radio: PTT, audio to transmit, keys, the channel knob, VFO frequency

Run it on the computer the radio is plugged into:

  pip install pyserial aiohttp
  python bridge.py --password GIZLI

then open http://<computer>:8080 on the phone. For use away from home, put it
behind Tailscale (tailscale serve) or another HTTPS tunnel: browsers only allow
the microphone on HTTPS pages (or on localhost).
"""
import argparse
import asyncio
import faulthandler
import hmac
import json
import os
import queue
import signal
import sys
import threading
import time

try:
    import serial
    import serial.tools.list_ports
    from aiohttp import web, WSMsgType
except ImportError:
    print('Gerekli paketler eksik / missing packages:  pip install pyserial aiohttp')
    sys.exit(2)

try:
    import qmx as qmxmod  # QRP Labs QMX / QMX+ (CAT, IQ waterfall, SSB): needs numpy and sounddevice
    QMX_MISSING = None
except ImportError as e:
    qmxmod = None
    QMX_MISSING = str(e)

SYNC = 0xA5

H_AUDIO, H_PTT, H_KEY, H_ROTARY, H_FREQ, H_SCREEN, H_PING, H_BYE, H_HELLO = 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x10
R_AUDIO, R_STATUS, R_SCREEN, R_HELLO = 0x81, 0x82, 0x83, 0x90

OPENGD77_VID, OPENGD77_PID = 0x1FC9, 0x0094

SCREEN_PIXELS = 160 * 128
PTT_KEEPALIVE_S = 0.3   # how often PTT is repeated to the radio while held (it lets go after 1s without)
CLIENT_PTT_TIMEOUT_S = 0.8

# Writing to the radio happens on its own thread so the web page never waits for the radio.
WRITE_TIMEOUT_S = 1.0         # one USB write may wait this long...
WRITE_STALL_RESET_S = 5.0     # ...and only if nothing goes through for this long is the port reopened
TX_QUEUE_MAX = 400            # frames waiting for the radio; more than this are dropped
AUDIO_BACKLOG_MAX = 25        # about 0.5 s of microphone audio; older audio is dropped instead of lagging

# The radio sends its status four times a second while linked. Silence means the link is gone on
# its side (it closes after 3 s without data from us, e.g. after a USB hiccup) even though the
# port is still open here: say HELLO again, and if even that brings nothing, reopen the port.
RADIO_SILENT_HELLO_S = 2.5
RADIO_SILENT_RESET_S = 15.0
HEARTBEAT_S = 2.0             # the page hears from the bridge at least this often (it reconnects if not)

LOG_NAME = 'link_log.txt'     # next to bridge.py: everything printed, with the time
LOG_MAX_BYTES = 5 * 1024 * 1024

# Against guessing the password (the page may be on the open internet, e.g. tailscale funnel)
MIN_PASSWORD_LEN = 10
FAIL_WINDOW_S = 600
LOGIN_FAILS_PER_ADDR = 5      # wrong passwords from one address in 10 minutes...
LOCK_ADDR_S = 1800            # ...lock that address out for 30 minutes
LOGIN_FAILS_TOTAL = 20        # wrong passwords from anywhere in 10 minutes...
LOCK_ALL_S = 3600             # ...lock everyone out for an hour


class Tee:
    """Console output, each line with the time, also written to the log file, so what happened
    while nobody watched the window (a night, a trip) can be read afterwards."""

    def __init__(self, stream, f, lock):
        self.stream = stream
        self.f = f
        self.lock = lock
        self.atLineStart = True

    def write(self, s):
        if not s:
            return 0
        with self.lock:
            out = []
            for part in s.splitlines(True):
                if self.atLineStart:
                    out.append(time.strftime('[%Y-%m-%d %H:%M:%S] '))
                out.append(part)
                self.atLineStart = part.endswith('\n')
            text = ''.join(out)
            for dst in (self.stream, self.f):
                try:
                    dst.write(text)
                    dst.flush()
                except Exception:
                    pass
        return len(s)

    def flush(self):
        pass

    def fileno(self):
        return self.stream.fileno()


def start_log():
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), LOG_NAME)
    try:
        if os.path.getsize(path) > LOG_MAX_BYTES:
            os.replace(path, path[:-4] + '_eski.txt')
    except OSError:
        pass
    try:
        f = open(path, 'a', encoding='utf-8', errors='replace')
    except OSError:
        return None
    lock = threading.Lock()
    sys.stdout = Tee(sys.stdout, f, lock)
    sys.stderr = Tee(sys.stderr, f, lock)
    return f


def keep_pc_awake():
    """The radio is used from far away: the computer must not go to sleep while the bridge runs
    (sleep cuts the USB, the tunnel and the bridge at once). The screen may still switch off.
    Holds for as long as the calling thread (the main one) lives; no administrator rights needed."""
    if sys.platform != 'win32':
        return
    try:
        import ctypes
        ES_CONTINUOUS, ES_SYSTEM_REQUIRED = 0x80000000, 0x00000001
        if ctypes.windll.kernel32.SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED):
            print('Bilgisayar bridge calistikca uykuya gecmeyecek / the PC stays awake while the bridge runs')
    except Exception as e:
        print('Uyku engellenemedi / cannot keep the PC awake:', e)


def frame(ftype, payload=b''):
    payload = bytes(payload)
    s = (ftype + len(payload) + sum(payload)) & 0xFF
    return bytes([SYNC, ftype, len(payload)]) + payload + bytes([s])


class FrameParser:
    """0xA5, type, length, payload, 8-bit sum - the same as the firmware's."""

    def __init__(self):
        self.state = 0
        self.ftype = self.flen = self.fsum = 0
        self.buf = bytearray()
        self.badSum = 0    # diagnostics: frames thrown away for a wrong sum, bytes skipped looking for 0xA5
        self.skipped = 0

    def feed(self, data):
        out = []
        for b in data:
            if self.state == 0:
                if b == SYNC:
                    self.state = 1
                else:
                    self.skipped += 1
            elif self.state == 1:
                self.ftype = b
                self.fsum = b
                self.state = 2
            elif self.state == 2:
                self.flen = b
                self.fsum = (self.fsum + b) & 0xFF
                self.buf = bytearray()
                self.state = 3 if self.flen else 4
            elif self.state == 3:
                self.buf.append(b)
                self.fsum = (self.fsum + b) & 0xFF
                if len(self.buf) >= self.flen:
                    self.state = 4
            else:
                if b == self.fsum:
                    out.append((self.ftype, bytes(self.buf)))
                else:
                    self.badSum += 1
                self.state = 0
        return out


class Radio:
    """The serial side. A reader thread parses frames and hands them to the asyncio loop;
    a writer thread sends what the loop queued, so a slow radio never stalls the web page.

    Only the reader thread opens and closes the port, and it closes it only while holding
    self.lock, which the writer holds for each write: closing a Windows COM port while
    another thread is inside a read or write on it can crash Python (access violation)."""

    def __init__(self, port, loop, on_frame):
        self.portName = port
        self.loop = loop
        self.on_frame = on_frame
        self.ser = None
        self.lock = threading.Lock()
        self.connected = False
        self.helloOk = False
        self.stop = False
        self.resetWanted = None    # set by the writer, acted on by the reader
        self.rxBytes = 0           # bytes from the radio since the last write that went through (diagnostics)
        self.lastFrameAt = 0.0     # when the last whole frame came from the radio (or the port opened)
        self.txq = queue.Queue(TX_QUEUE_MAX)

    def find_port(self):
        if self.portName:
            return self.portName
        for p in serial.tools.list_ports.comports():
            if (p.vid == OPENGD77_VID) and (p.pid == OPENGD77_PID):
                return p.device
        return None

    def write(self, data):
        """Queue a frame for the radio. Never blocks: called from the asyncio loop."""
        if self.ser is None:
            return False
        if (data[1] == H_AUDIO) and (self.txq.qsize() > AUDIO_BACKLOG_MAX):
            return False  # the radio is behind: drop audio rather than let it lag
        try:
            self.txq.put_nowait(data)
            return True
        except queue.Full:
            return False

    def _close(self, s, reason):
        """Close port s if it is still the current one. Reader thread only, with self.lock held."""
        self.resetWanted = None
        if (s is None) or (self.ser is not s):
            return
        try:
            s.close()
        except Exception:
            pass
        self.ser = None
        self.connected = False
        self.helloOk = False
        print('Telsiz baglantisi koptu / radio disconnected:', reason)

    def run_writer(self):
        stallSince = None
        while not self.stop:
            try:
                data = self.txq.get(timeout=0.2)
            except queue.Empty:
                continue
            with self.lock:  # held for the write, so the reader cannot close the port under it
                s = self.ser
                if (s is None) or self.resetWanted:
                    stallSince = None
                    continue
                try:
                    s.write(data)
                    stallSince = None
                    self.rxBytes = 0
                except serial.SerialTimeoutException:
                    # The radio did not take the data in time. A short hiccup is normal; only a radio that
                    # takes nothing for WRITE_STALL_RESET_S seconds gets its port reopened.
                    now = time.monotonic()
                    if stallSince is None:
                        stallSince = now
                    elif (now - stallSince) >= WRITE_STALL_RESET_S:
                        stallSince = None
                        self.resetWanted = ('telsiz %d sn veri almadi, bu surede telsizden %d bayt geldi / radio took no data for %d s, sent %d bytes'
                                            % (WRITE_STALL_RESET_S, self.rxBytes, WRITE_STALL_RESET_S, self.rxBytes))
                except (serial.SerialException, OSError, AttributeError, TypeError) as e:
                    stallSince = None
                    self.resetWanted = 'yazma hatasi / write error: %s' % e

    def run(self):
        threading.Thread(target=self.run_writer, daemon=True).start()
        parser = self.parser = FrameParser()
        while not self.stop:
            s = self.ser
            if s is None:
                port = self.find_port()
                if port is None:
                    time.sleep(1)
                    continue
                try:
                    s = serial.serial_for_url(port, 115200, timeout=0.05, write_timeout=WRITE_TIMEOUT_S) # COM5, /dev/ttyACM0, or socket://host:port for testing
                except (serial.SerialException, OSError) as e:
                    print('Port acilamadi / cannot open', port, '-', e, '(CPS acik mi? / is the CPS open?)')
                    time.sleep(2)
                    continue
                while True:  # frames queued for the previous connection are stale
                    try:
                        self.txq.get_nowait()
                    except queue.Empty:
                        break
                with self.lock:
                    self.ser = s
                self.lastFrameAt = time.monotonic()
                self.rxBytes = 0
                self.connected = True
                parser = self.parser = FrameParser()
                print('Telsiz portu acildi / radio port open:', port)
            if self.resetWanted:
                with self.lock:
                    self._close(s, self.resetWanted)
                time.sleep(1)
                continue
            try:
                data = s.read(4096)
            except (serial.SerialException, OSError, AttributeError, TypeError) as e:
                with self.lock:
                    self._close(s, 'okuma hatasi / read error: %s' % e)
                time.sleep(1)
                continue
            self.rxBytes += len(data)
            for ftype, payload in parser.feed(data):
                self.lastFrameAt = time.monotonic()
                if ftype == R_HELLO:
                    self.helloOk = True
                self.loop.call_soon_threadsafe(self.on_frame, ftype, payload)
        with self.lock:
            self._close(self.ser, 'kapatiliyor / shutting down')


class Bridge:
    def __init__(self, args):
        self.args = args
        self.clients = set()       # authenticated websockets
        self.pttOwner = None       # the websocket holding PTT
        self.pttLastSeen = 0.0
        self.screenParts = bytearray()
        self.screenNext = 0
        self.screenId = -1
        self.lastScreen = None
        self.lastStatus = None
        self.radio = None
        self.helloInfo = None
        self.roles = {}            # websocket -> 'admin' or 'listen'
        self.loginFails = {}       # address (or '*' for everyone) -> times of recent wrong passwords
        self.lockUntil = {}
        self.sel = {}              # websocket -> 'md' (MD-UV390) or 'qmx': whose audio, screen, spectrum it gets
        self.pending = {}          # websocket -> sends not yet done (a slow phone skips spectrum lines)
        self.specOff = set()       # websockets that switched the QMX waterfall off
        self.scrParts = 0          # screen diagnostics: parts in, parts out of order, whole screens
        self.scrBad = 0
        self.scrDone = 0
        self.scrLastDone = 0.0
        self.scrLastWarn = 0.0
        self.scrGap = '-'
        self.lastStatusAt = 0.0
        self.helloAt = 0.0
        self.pttRadio = 'md'       # which radio the PTT holder is transmitting on
        self.qmx = None
        self.lastQmx = None
        self.loop = None

    # ---- radio -> page
    def on_frame(self, ftype, payload):
        if ftype == R_AUDIO:
            self.broadcast_bytes(bytes([R_AUDIO]) + payload, skip=self.pttOwner, radio='md')
        elif ftype == R_STATUS and len(payload) >= 29:
            self.on_status(payload)
        elif ftype == R_SCREEN and len(payload) >= 4:
            self.on_screen(payload)
        elif ftype == R_HELLO:
            self.helloInfo = {'version': payload[0] if payload else 0, 'plus10w': (len(payload) > 1 and payload[1] == 1)}
            self.helloAt = time.monotonic()
            print('Telsiz link modunda / radio in link mode:', self.helloInfo)
            if len(payload) >= 11:
                # Link edition with a watchdog: why the radio last restarted (once, after the restart)
                reason = payload[2]
                pc = int.from_bytes(payload[3:7], 'little')
                lr = int.from_bytes(payload[7:11], 'little')
                if reason == 1:
                    print('!! Telsiz bir hata (HardFault) yuzunden yeniden basladi / radio restarted after a fault: PC=0x%08X LR=0x%08X' % (pc, lr))
                elif reason == 2:
                    print('!! Telsiz donmustu, watchdog yeniden baslatti / radio hung, the watchdog restarted it')
            self.broadcast_json({'radio': True})

    def on_status(self, p):
        flags = p[0]
        name = bytes(p[12:28]).split(b'\xff')[0].split(b'\x00')[0].decode('latin1', 'replace').strip()
        st = {
            'tx': bool(flags & 0x01), 'sig': bool(flags & 0x02), 'vfo': bool(flags & 0x04),
            'dmr': bool(flags & 0x08), 'rptt': bool(flags & 0x10),
            'rssi': p[1] - 256 if p[1] > 127 else p[1],
            'rx': int.from_bytes(p[2:6], 'little') * 10, 'txf': int.from_bytes(p[6:10], 'little') * 10,
            'bat': p[10], 'buf': p[11] * 16, 'name': name, 'menu': p[28],
        }
        prev = self.lastStatus
        if (prev is None) or (prev['tx'] != st['tx']):
            # Transmit on/off, with what matters when the radio goes away during a transmission.
            print('Telsiz %s / radio %s: pil %%%d, menu %d, %s, uzaktan PTT %s, TX tamponu %d bayt'
                  % ('YAYINDA' if st['tx'] else 'dinlemede', 'TX' if st['tx'] else 'RX', st['bat'], st['menu'],
                     'DMR' if st['dmr'] else 'FM', 'evet' if st['rptt'] else 'hayir', st['buf']))
        self.lastStatus = st
        self.lastStatusAt = time.monotonic()
        self.broadcast_json({'st': st})

    def on_screen(self, p):
        sid, start, flags = p[0], p[1] | (p[2] << 8), p[3]
        self.scrParts += 1
        if start == 0:
            self.screenId = sid
            self.screenParts = bytearray()
            self.screenNext = 0
        if (sid != self.screenId) or (start != self.screenNext):
            if self.screenId != -1:  # the first part out of place in this screen: note what came instead
                self.scrGap = 'ekran %d: %d. pikselden parca beklenirken ekran %d / %d. piksel geldi' % (self.screenId, self.screenNext, sid, start)
            self.screenId = -1  # a part went missing: wait for the next screen
            self.scrBad += 1
            return
        runs = p[4:]
        self.screenParts += runs
        self.screenNext += sum(runs[i] for i in range(0, len(runs) - 2, 3))
        if flags & 0x01:
            if self.screenNext != SCREEN_PIXELS:
                self.scrBad += 1
            else:
                self.scrDone += 1
                self.scrLastDone = time.monotonic()
                img = bytes([R_SCREEN, flags & 0x02]) + bytes(self.screenParts)
                if img != self.lastScreen:
                    self.lastScreen = img
                    self.broadcast_bytes(img, radio='md')
            self.screenId = -1

    def broadcast_bytes(self, data, skip=None, radio=None, droppable=False, spectrum=False):
        for ws in list(self.clients):
            if ws is skip or ws.closed:
                continue
            if spectrum and ws in self.specOff:
                continue
            if radio and self.sel.get(ws, 'md') != radio:
                continue
            if droppable and self.pending.get(ws, 0) > 4:
                continue  # this phone is behind: skip a spectrum line rather than queue it
            self.pending[ws] = self.pending.get(ws, 0) + 1
            asyncio.ensure_future(self.safe_send(ws, data))

    def broadcast_json(self, obj):
        self.broadcast_bytes(json.dumps(obj), None)

    async def safe_send(self, ws, data):
        try:
            if isinstance(data, str):
                await ws.send_str(data)
            else:
                await ws.send_bytes(data)
        except Exception:
            pass
        finally:
            if ws in self.pending:
                self.pending[ws] -= 1

    # ---- QMX -> page (called from the QMX threads)
    def on_qmx_status(self, st):
        self.loop.call_soon_threadsafe(self._qmx_status, st)

    def _qmx_status(self, st):
        self.lastQmx = st
        self.broadcast_json({'qst': st})

    def on_qmx_spectrum(self, data):
        self.loop.call_soon_threadsafe(lambda: self.broadcast_bytes(data, radio='qmx', droppable=True, spectrum=True))

    def on_qmx_audio(self, data):
        self.loop.call_soon_threadsafe(lambda: self.broadcast_bytes(
            data, skip=(self.pttOwner if self.pttRadio == 'qmx' else None), radio='qmx'))

    # ---- page -> radio
    def release_ptt(self):
        if self.pttOwner is not None:
            self.pttOwner = None
            if self.pttRadio == 'qmx':
                if self.qmx:
                    self.qmx.ptt(False)
            else:
                self.radio.write(frame(H_PTT, [0]))
                print('PTT birakildi (MD-UV390) / PTT released')
            self.broadcast_json({'owner': False})

    # ---- login: two passwords (full control, listen only) and a lockout against guessing
    def client_address(self, request):
        # Behind tailscale serve/funnel every connection comes from 127.0.0.1; the
        # proxy adds the real address to X-Forwarded-For. Take the last entry, the
        # one the proxy added: the ones before it are whatever the visitor sent,
        # and a made-up address there must not get around the lockout.
        fwd = request.headers.get('X-Forwarded-For', '')
        return (fwd.split(',')[-1].strip() if fwd else (request.remote or '?'))

    def locked_out(self, addr, now):
        for key in (addr, '*'):
            until = self.lockUntil.get(key, 0)
            if until > now:
                return until - now
        return 0

    def note_failure(self, addr, now):
        for key, limit, lock_s in ((addr, LOGIN_FAILS_PER_ADDR, LOCK_ADDR_S), ('*', LOGIN_FAILS_TOTAL, LOCK_ALL_S)):
            fails = [t for t in self.loginFails.get(key, []) if (now - t) < FAIL_WINDOW_S]
            fails.append(now)
            self.loginFails[key] = fails
            if len(fails) >= limit:
                self.lockUntil[key] = now + lock_s
                self.loginFails[key] = []
                print('GIRIS KILITLENDI / login locked: %s for %d min' % ('everyone' if key == '*' else key, lock_s // 60))

    def check_password(self, pw):
        if hmac.compare_digest(pw.encode(), self.args.password.encode()):
            return 'admin'
        if self.args.listen_password and hmac.compare_digest(pw.encode(), self.args.listen_password.encode()):
            return 'listen'
        return None

    async def handle_ws(self, request):
        ws = web.WebSocketResponse(heartbeat=10, max_msg_size=65536)
        await ws.prepare(request)
        authed = False
        role = None
        addr = self.client_address(request)
        try:
            async for msg in ws:
                if msg.type == WSMsgType.TEXT:
                    try:
                        m = json.loads(msg.data)
                    except ValueError:
                        continue
                    if not authed:
                        now = time.monotonic()
                        wait = self.locked_out(addr, now)
                        if wait:
                            await ws.send_str(json.dumps({'auth': False, 'locked': int(wait // 60) + 1}))
                            break
                        role = self.check_password(str(m.get('auth', '')))
                        if role is None:
                            self.note_failure(addr, now)
                            print('Yanlis sifre / wrong password from', addr)
                            await asyncio.sleep(2)  # slow down guessing
                            await ws.send_str(json.dumps({'auth': False}))
                            break
                        authed = True
                        self.roles[ws] = role
                        self.clients.add(ws)
                        print('Giris / login: %s (%s)' % (addr, 'tam kontrol' if role == 'admin' else 'yalnizca dinleme'))
                        await ws.send_str(json.dumps({'auth': True, 'role': role, 'radio': self.radio.connected and self.radio.helloOk}))
                        if self.lastScreen:
                            await ws.send_bytes(self.lastScreen)
                        if self.lastStatus:
                            await ws.send_str(json.dumps({'st': self.lastStatus}))
                        await ws.send_str(json.dumps({'qmx': self.qmx is not None, 'qst': self.lastQmx}))
                        continue
                    if 'sel' in m:
                        self.sel[ws] = 'qmx' if m['sel'] == 'qmx' else 'md'  # what to watch: listen-only may choose too
                        if self.sel[ws] == 'md' and self.lastScreen:
                            await ws.send_bytes(self.lastScreen)  # screens only go out when they change
                    if 'spec' in m:
                        if m['spec']:
                            self.specOff.discard(ws)
                        else:
                            self.specOff.add(ws)
                    if role == 'admin':
                        try:
                            self.on_client_json(ws, m) # PTT, keys, knob, frequency: full control only
                        except Exception as e:  # a malformed command must not drop the connection
                            print('Gecersiz komut yok sayildi / bad command ignored:', type(e).__name__, e)
                    elif ('q' in m) or m.get('ptt'):
                        print('Yalnizca dinleme girisi: komut yok sayildi / listen-only login, command ignored (%s)' % addr)
                elif msg.type == WSMsgType.BINARY and authed:
                    # Audio to transmit: only from whoever holds PTT.
                    if ws is self.pttOwner:
                        data = msg.data
                        if self.pttRadio == 'qmx':
                            if self.qmx:
                                self.qmx.tx_audio(data)
                        else:
                            for i in range(0, len(data), 200):
                                self.radio.write(frame(H_AUDIO, data[i:i + 200]))
                elif msg.type in (WSMsgType.ERROR, WSMsgType.CLOSE):
                    break
        finally:
            self.clients.discard(ws)
            self.roles.pop(ws, None)
            self.sel.pop(ws, None)
            self.pending.pop(ws, None)
            self.specOff.discard(ws)
            if ws is self.pttOwner:
                self.release_ptt()
        return ws

    def on_client_json(self, ws, m):
        if 'ptt' in m:
            if m['ptt']:
                if self.pttOwner is None or self.pttOwner is ws:
                    if self.pttOwner is None:
                        self.pttRadio = 'qmx' if (m.get('r') == 'qmx' and self.qmx) else 'md'
                        self.broadcast_json({'owner': True})
                        if self.pttRadio == 'md':
                            st = self.lastStatus or {}
                            print('Telefondan PTT basildi (MD-UV390) / PTT from the page: pil %%%s, %s'
                                  % (st.get('bat'), 'DMR' if st.get('dmr') else 'FM'))
                    self.pttOwner = ws
                    self.pttLastSeen = time.monotonic()
                    if self.pttRadio == 'qmx':
                        self.qmx.ptt(True)
                    else:
                        self.radio.write(frame(H_PTT, [1]))
            elif ws is self.pttOwner:
                self.release_ptt()
        if isinstance(m.get('q'), dict):
            if not self.qmx:
                print('QMX destegi kapali, komut yok sayildi / QMX support off')
                return
            q = m['q']
            print('Telefondan QMX komutu / QMX command from the page:', q)
            try:
                if 'hz' in q:
                    self.qmx.set_freq(int(q['hz']))
                if 'mhz' in q:
                    self.qmx.set_freq(int(round(float(str(q['mhz']).replace(',', '.')) * 1e6)))
                if 'step' in q:
                    self.qmx.step(max(-1000000, min(1000000, int(q['step']))))
                if 'mode' in q:
                    self.qmx.set_mode(str(q['mode']))
            except (TypeError, ValueError):
                pass
        if 'key' in m:
            key = int(m['key']) & 0xFF
            btn = int(m.get('btn', 0)) & 0x07
            hold = max(5, min(255, int(m.get('hold', 150)) // 10))
            self.radio.write(frame(H_KEY, [key, btn, hold]))
        if 'rot' in m:
            steps = max(-20, min(20, int(m['rot'])))
            self.radio.write(frame(H_ROTARY, [steps & 0xFF]))
        if 'freq' in m:
            try:
                hz = int(round(float(str(m['freq']).replace(',', '.')) * 1e6))
            except (TypeError, ValueError):
                return
            if 100000000 <= hz <= 600000000:
                self.radio.write(frame(H_FREQ, (hz // 10).to_bytes(4, 'little')))

    # ---- housekeeping
    async def ticker(self):
        # Never lets an error end it: without the ticker there are no pings, and the radio drops the link.
        while True:
            try:
                await self.ticker_loop()
            except asyncio.CancelledError:
                raise
            except Exception:
                import traceback
                print('Zamanlayici hatasi, devam ediliyor / ticker error, carrying on:')
                traceback.print_exc()
                await asyncio.sleep(0.5)

    async def ticker_loop(self):
        lastPtt = lastPing = lastScreen = lastBeat = 0.0
        radioOkSent = None
        while True:
            now = time.monotonic()
            r = self.radio
            # Is the radio still answering? (see RADIO_SILENT_HELLO_S)
            if r.connected:
                silent = now - r.lastFrameAt
                if r.helloOk and (silent > RADIO_SILENT_HELLO_S):
                    r.helloOk = False
                    st = self.lastStatus or {}
                    pr = getattr(r, 'parser', None)
                    print('Telsizden %.1f sn veri gelmedi, link yeniden kuruluyor / nothing from the radio for %.1f s, saying HELLO again'
                          % (silent, silent))
                    print('   son durum / last status: %s, pil %%%s, menu %s, uzaktan PTT %s, PTT sahibi %s; bozuk cerceve %s, atlanan bayt %s'
                          % ('YAYINDA' if st.get('tx') else 'dinlemede', st.get('bat'), st.get('menu'),
                             'evet' if st.get('rptt') else 'hayir', 'var' if self.pttOwner is not None else 'yok',
                             pr.badSum if pr else '-', pr.skipped if pr else '-'))
                elif (silent > RADIO_SILENT_RESET_S) and not r.resetWanted:
                    r.lastFrameAt = now
                    r.resetWanted = ('telsiz %d sn hic cevap vermedi, port yeniden aciliyor / no answer for %d s, reopening the port'
                                     % (RADIO_SILENT_RESET_S, RADIO_SILENT_RESET_S))
            radioOk = r.connected and r.helloOk
            if (radioOk != radioOkSent) or ((now - lastBeat) >= HEARTBEAT_S):
                # The pages learn at once when the radio goes, and hear something every few seconds
                # even when nothing else comes (they reconnect if they do not).
                radioOkSent = radioOk
                lastBeat = now
                self.broadcast_json({'hb': 1, 'radio': radioOk})
            if r.connected and not r.helloOk:
                if self.pttOwner is not None and self.pttRadio == 'md':
                    self.release_ptt()
                r.write(frame(H_HELLO, b'TA8BMO'))
                await asyncio.sleep(0.5)
                continue
            if self.pttOwner is not None:
                if (now - self.pttLastSeen) > CLIENT_PTT_TIMEOUT_S:
                    self.release_ptt()  # the page stopped saying PTT: let go
                elif (now - lastPtt) >= PTT_KEEPALIVE_S:
                    lastPtt = now
                    if self.pttRadio == 'qmx':
                        if self.qmx:
                            self.qmx.ptt(True)
                    else:
                        r.write(frame(H_PTT, [1]))
            if (now - lastPing) >= 0.5:
                lastPing = now
                r.write(frame(H_PING))
            if self.clients and (now - lastScreen) >= self.args.screen_interval:
                lastScreen = now
                r.write(frame(H_SCREEN))
            # The radio answers but no whole screen arrives: say what is coming in.
            if (self.clients and r.connected and r.helloOk and ((now - max(self.scrLastDone, self.helloAt)) > 10)
                    and ((now - self.scrLastWarn) > 30)):
                self.scrLastWarn = now
                pr = getattr(r, 'parser', None)
                print('Ekran gelmiyor / no screen from the radio: %d parca geldi, %d eksik/sirasiz, %d tam ekran (son %s); '
                      'bozuk toplamli cerceve %d, atlanan bayt %d; ilk kayip: %s'
                      % (self.scrParts, self.scrBad, self.scrDone,
                         ('%d sn once' % (now - self.scrLastDone)) if self.scrLastDone else 'hic',
                         pr.badSum if pr else -1, pr.skipped if pr else -1, self.scrGap))
            await asyncio.sleep(0.05)

    async def index(self, request):
        return web.FileResponse(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'web', 'index.html'))


def main():
    logFile = start_log()
    # If Python itself crashes, write where (all threads) before dying: into the log, where it can be read later.
    faulthandler.enable(file=logFile if logFile else sys.__stderr__)
    print('---- TA8BMO Link bridge basliyor / starting (Python %s) ----' % sys.version.split()[0])
    ap = argparse.ArgumentParser(description='TA8BMO Link bridge')
    ap.add_argument('--port', help='seri port (COM5 gibi); bos ise otomatik bulunur / serial port, auto if omitted')
    ap.add_argument('--http-port', type=int, default=8080)
    ap.add_argument('--bind', default='0.0.0.0')
    ap.add_argument('--password', default=os.environ.get('LINK_PASSWORD', ''), help='tam kontrol sifresi (PTT, tuslar) / full control password (or LINK_PASSWORD)')
    ap.add_argument('--listen-password', default=os.environ.get('LINK_LISTEN_PASSWORD', ''), help='yalnizca dinleme sifresi (istege bagli) / listen-only password (or LINK_LISTEN_PASSWORD)')
    ap.add_argument('--screen-interval', type=float, default=0.4, help='ekran yenileme (s) / screen refresh (s)')
    ap.add_argument('--qmx-port', help='QMX CAT portu (COM7 gibi); bos ise otomatik / QMX CAT port, auto if omitted')
    ap.add_argument('--no-qmx', action='store_true', help='QMX destegini kapat / no QMX support')
    args = ap.parse_args()

    # The page can be on the open internet: no password, or a short one, is not allowed.
    for name, pw in (('Tam kontrol sifresi', args.password), ('Dinleme sifresi', args.listen_password)):
        if (pw or name.startswith('Tam')) and len(pw) < MIN_PASSWORD_LEN:
            print('%s en az %d karakter olmali, gelen: %d karakter. / Password must be at least %d characters, got %d.'
                  % (name, MIN_PASSWORD_LEN, len(pw), MIN_PASSWORD_LEN, len(pw)))
            if any(ord(c) > 127 for c in pw) or (pw.strip() != pw):
                print('Sifrede Turkce harf ya da bosluk var: pencere bunlari bozabilir. Yalnizca a-z, A-Z, 0-9 kullanin.')
            sys.exit(2)  # 2 = wrong settings: BASLAT.cmd stops instead of restarting (any other exit restarts)
    if args.listen_password and args.listen_password == args.password:
        print('Iki sifre ayni olamaz. / The two passwords must differ.')
        sys.exit(2)

    keep_pc_awake()

    loop = asyncio.new_event_loop()
    asyncio.set_event_loop(loop)
    bridge = Bridge(args)
    bridge.loop = loop
    radio = Radio(args.port, loop, bridge.on_frame)
    bridge.radio = radio
    threading.Thread(target=radio.run, daemon=True).start()
    if not args.no_qmx:
        if qmxmod is None:
            print('QMX destegi kapali / QMX support off (pip install numpy sounddevice):', QMX_MISSING)
        else:
            bridge.qmx = qmxmod.Qmx(bridge.on_qmx_status, bridge.on_qmx_spectrum, bridge.on_qmx_audio, port=args.qmx_port,
                                    log=lambda *a: print(*a, flush=True))
            bridge.qmx.start()

    app = web.Application()
    app.router.add_get('/', bridge.index)
    app.router.add_get('/ws', bridge.handle_ws)

    async def start_ticker(app):
        app['ticker'] = asyncio.ensure_future(bridge.ticker())

    async def on_cleanup(app):
        radio.write(frame(H_PTT, [0]))
        radio.write(frame(H_BYE))
        if bridge.qmx:
            bridge.qmx.shutdown()  # receive, IQ mode back as it was, port closed
        await asyncio.sleep(0.6)  # let the writer threads finish
        radio.stop = True

    app.on_startup.append(start_ticker)
    app.on_cleanup.append(on_cleanup)

    # Closing the console window (BASLAT.cmd) skips on_cleanup: Windows gives a few seconds after
    # CTRL_CLOSE_EVENT (SIGBREAK here) - enough for the QMX thread to put the radio back to receive
    # and IQ mode back as it was (else WSJT-X and others would get IQ instead of audio).
    def on_console_close(*_):
        if bridge.qmx:
            bridge.qmx.shutdown()
            time.sleep(1.0)
        os._exit(0)

    if hasattr(signal, 'SIGBREAK'):
        signal.signal(signal.SIGBREAK, on_console_close)
    print('Sayfa / page: http://%s:%d' % ('localhost' if args.bind == '0.0.0.0' else args.bind, args.http_port))
    web.run_app(app, host=args.bind, port=args.http_port, loop=loop, print=None)


if __name__ == '__main__':
    main()
