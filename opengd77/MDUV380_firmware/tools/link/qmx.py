"""
TA8BMO Link - QRP Labs QMX / QMX+ support for bridge.py

  * CAT over the QMX's USB serial port (Kenwood TS-480 style, ';' terminated).
  * IQ mode (CAT Q91;): the USB sound card carries raw I (left) and Q (right) at
    48 ksps. From that: a 48 kHz wide spectrum / waterfall, and the receiver
    (USB, LSB, CW, AM) demodulated here and sent to the page as 8 kHz mu-law.
  * SSB transmit: the phone's microphone (8 kHz mu-law) up to 48 kHz into the
    QMX's USB sound card, IQ mode off and the SSB source on USB audio while
    transmitting, keyed with TX; / RX;.

Measured on a QMX+ (firmware 1_04): the IQ centre (0 Hz) is the dial frequency
minus 12 kHz, the same in LSB and USB, and the spectrum is not inverted.

Needs: pip install numpy sounddevice pyserial
"""
import math
import queue
import threading
import time

import numpy as np
import serial
import serial.tools.list_ports
import sounddevice as sd

QMX_VID, QMX_PID = 0x0483, 0xA34C
FS = 48000
IQ_CENTRE_OFFSET = 12000      # dial - IQ centre (Hz)
BLOCK = 960                   # 20 ms at 48 kHz
DECIM = 6                     # 48 kHz -> 8 kHz
FFT_N = 2048
SPEC_BINS = 1024
SPEC_INTERVAL = 0.1           # 10 spectrum lines a second
SPEC_DB_LO, SPEC_DB_HI = -150.0, -30.0   # dBFS mapped onto 0..255
POLL_INTERVAL = 0.25
PTT_HOLD_S = 0.8              # PTT must be repeated within this (the page does it every 250 ms)
MAX_TX_S = 180                # and a transmission is cut after this
CW_PITCH = 700
IQ_SWITCH_MUTE_S = 0.4        # after IQ mode is back on, the sound card may still bring ordinary audio

MODES = {1: 'LSB', 2: 'USB', 3: 'CW', 5: 'AM', 6: 'DIGI', 7: 'CWR', 9: 'DIGIR'}
MODE_CODES = {v: k for k, v in MODES.items()}
TX_MODES = (1, 2, 6, 9)       # voice from the phone only in SSB / digi

S_SPEC, S_AUDIO = 0xA1, 0xB1  # binary frames to the page


# ---------------------------------------------------------------- mu-law (G.711), as the page and the firmware
def mulaw_encode(x):
    s = np.asarray(x, dtype=np.int32)
    sign = np.where(s < 0, 0x80, 0)
    s = np.minimum(np.abs(s), 32635) + 0x84
    exp = np.clip(np.floor(np.log2(s)).astype(np.int32) - 7, 0, 7)
    mant = (s >> (exp + 3)) & 0x0F
    return ((~(sign | (exp << 4) | mant)) & 0xFF).astype(np.uint8)


def _mulaw_table():
    t = np.zeros(256, dtype=np.float32)
    for u in range(256):
        v = ~u & 0xFF
        m = (((v & 0x0F) << 3) + 0x84) << ((v & 0x70) >> 4)
        t[u] = ((0x84 - m) if (v & 0x80) else (m - 0x84)) / 32768.0
    return t


MULAW_DECODE = _mulaw_table()


# ---------------------------------------------------------------- filters
def lowpass(n, cutoff, fs):
    k = np.arange(n) - (n - 1) / 2
    h = np.sinc(2 * cutoff / fs * k) * np.blackman(n)
    return h / h.sum()


def bandpass_complex(n, f1, f2, fs):
    """Passes f1..f2 (may be negative) of a complex signal."""
    k = np.arange(n) - (n - 1) / 2
    return lowpass(n, (f2 - f1) / 2, fs) * np.exp(2j * np.pi * ((f1 + f2) / 2) / fs * k)


class FIR:
    """Streaming FIR, optionally keeping every 'decim'-th output."""

    def __init__(self, h, decim=1, dtype=complex):
        self.h = np.asarray(h)
        self.decim = decim
        self.state = np.zeros(len(h) - 1, dtype=dtype)
        self.phase = 0

    def __call__(self, x):
        buf = np.concatenate((self.state, x))
        self.state = buf[len(buf) - (len(self.h) - 1):]
        y = np.convolve(buf, self.h, mode='valid')
        if self.decim > 1:
            y = y[self.phase::self.decim]
            self.phase = (self.phase - len(x)) % self.decim
        return y


class Demod:
    """IQ at 48 kHz in, 8 kHz audio out for the mode the QMX is in."""

    def __init__(self):
        self.lpf = FIR(lowpass(127, 3400, FS), DECIM)
        self.mode = None
        self.nco = 0.0
        self.env = 1e-4
        self.dc = 0.0
        self.set_mode(2)

    def set_mode(self, mode):
        if mode == self.mode:
            return
        self.mode = mode
        fs = FS // DECIM
        name = MODES.get(mode, 'USB')
        # Where the dial frequency lands before the audio filter: 0 Hz for SSB and AM,
        # the CW pitch for CW (a signal right on the dial is heard as a 700 Hz note).
        self.shift = {'CW': CW_PITCH, 'CWR': -CW_PITCH}.get(name, 0)
        band = {'LSB': (-2800, -200), 'USB': (200, 2800), 'DIGI': (100, 3200), 'DIGIR': (-3200, -100),
                'CW': (CW_PITCH - 300, CW_PITCH + 300), 'CWR': (-CW_PITCH - 300, -CW_PITCH + 300),
                'AM': (-3300, 3300)}.get(name, (200, 2800))
        self.bpf = FIR(bandpass_complex(255, band[0], band[1], fs))
        self.am = (name == 'AM')

    def __call__(self, z):
        n = len(z)
        f = -(IQ_CENTRE_OFFSET - self.shift)  # move the dial frequency (plus the CW pitch) to 0 Hz
        w = 2 * np.pi * f / FS
        z = z * np.exp(1j * (self.nco + w * np.arange(n)))
        self.nco = (self.nco + w * n) % (2 * np.pi)
        y = self.bpf(self.lpf(z))
        if self.am:
            a = np.abs(y)
            self.dc = 0.95 * self.dc + 0.05 * a.mean()  # the carrier, about 0.4 s
            a = a - self.dc
        else:
            a = y.real
        # AGC: fast attack, about 9 dB a second decay
        peak = float(np.max(np.abs(a))) if len(a) else 0.0
        self.env = max(peak, self.env * 0.98, 1e-7)
        g = min(0.35 / self.env, 30000.0)
        return np.clip(a * g, -1.0, 1.0)


class TxAudio:
    """Phone microphone (8 kHz mu-law) to 48 kHz for the QMX's sound card."""

    def __init__(self):
        self.bpf = FIR(bandpass_complex(127, 300, 2700, FS // DECIM).real * 2, 1, dtype=float)
        self.up = FIR(lowpass(127, 3000, FS) * DECIM, 1, dtype=float)

    def __call__(self, mulaw_bytes):
        x = MULAW_DECODE[np.frombuffer(mulaw_bytes, dtype=np.uint8)].astype(float)
        x = self.bpf(x)
        z = np.zeros(len(x) * DECIM)
        z[::DECIM] = x
        y = self.up(z)
        return np.clip(y, -0.95, 0.95).astype(np.float32)


# ---------------------------------------------------------------- the radio
class Qmx:
    def __init__(self, on_status, on_spectrum, on_audio, port=None, log=print):
        self.on_status = on_status        # dict, from a worker thread
        self.on_spectrum = on_spectrum    # bytes (S_SPEC frame)
        self.on_audio = on_audio          # bytes (S_AUDIO frame)
        self.portName = port
        self.log = log
        self.stop = False
        self.cmdq = queue.Queue()
        self.iq = queue.Queue(maxsize=100)
        self.txbuf = queue.Queue(maxsize=200)
        self.st = {'ok': False, 'f': 0, 'm': 'USB', 'tx': False, 'sm': 0, 'iq': False}
        self.connected = False
        self.mode = 2
        self.freq = 0
        self.txOn = False
        self.pttWanted = False
        self.pttLast = 0.0
        self.txStart = 0.0
        self.origQ9 = None
        self.origSS = None
        self.inStream = None
        self.outStream = None
        self.outDevice = None
        self._lastPoll = 0.0
        self.lastIq = 0.0
        self.rxVfo = 0            # 0 = VFO A, 1 = VFO B (from IF;)
        self.refusedLogged = False
        self.txCheckAt = 0.0
        self.iqMuteUntil = 0.0    # spectrum and receiver paused until then (around TX)

    # -------- called from the bridge (asyncio thread): never block
    def start(self):
        threading.Thread(target=self._cat_thread, daemon=True).start()
        threading.Thread(target=self._dsp_thread, daemon=True).start()

    def shutdown(self):
        self.pttWanted = False
        self.cmdq.put(('quit',))

    def set_freq(self, hz):
        hz = int(hz)
        if 100000 <= hz <= 60000000:
            self.cmdq.put(('freq', hz))

    def step(self, hz):
        if self.freq:
            self.set_freq(self.freq + int(hz))

    def set_mode(self, name):
        if name in MODE_CODES:
            self.cmdq.put(('cat', 'MD%d;' % MODE_CODES[name]))

    def ptt(self, down):
        if down:
            self.pttLast = time.monotonic()
        self.pttWanted = bool(down)

    def tx_audio(self, mulaw_bytes):
        if self.txOn:
            try:
                self.txbuf.put_nowait(mulaw_bytes)
            except queue.Full:
                pass

    # -------- audio devices
    @staticmethod
    def _find_devices():
        """The QMX's sound card through WASAPI (48 kHz stereo), else any host API."""
        ins = outs = None
        try:
            # PortAudio reads the device list once; the QMX's sound card may have come (back) since.
            sd._terminate()
            sd._initialize()
        except Exception:
            pass
        try:
            apis = sd.query_hostapis()
            for want in ('Windows WASAPI', None):
                for i, d in enumerate(sd.query_devices()):
                    if 'QMX' not in d['name']:
                        continue
                    if want and apis[d['hostapi']]['name'] != want:
                        continue
                    if ins is None and d['max_input_channels'] >= 2:
                        ins = i
                    if outs is None and d['max_output_channels'] >= 2:
                        outs = i
                if ins is not None:
                    break
        except Exception:
            pass
        return ins, outs

    def _open_audio(self):
        ins, outs = self._find_devices()
        if ins is None:
            raise RuntimeError('QMX ses karti bulunamadi / QMX sound card not found')

        self.lastIq = time.monotonic()

        def cb(indata, frames, t, status):
            self.lastIq = time.monotonic()
            try:
                self.iq.put_nowait(indata[:, 0] + 1j * indata[:, 1])
            except queue.Full:
                pass

        self.inStream = sd.InputStream(device=ins, samplerate=FS, channels=2, dtype='float32', blocksize=BLOCK, callback=cb)
        self.inStream.start()
        self.outDevice = outs

    def _start_tx_audio(self):
        if self.outDevice is None:
            return
        self.txConv = TxAudio()
        self.txPending = np.zeros(0, dtype=np.float32)
        self.txPrimed = False

        def cb(outdata, frames, t, status):
            buf = self.txPending
            while len(buf) < frames:
                try:
                    buf = np.concatenate((buf, self.txConv(self.txbuf.get_nowait())))
                except queue.Empty:
                    break
            if not self.txPrimed and len(buf) < 2880:  # 60 ms in hand before starting
                self.txPending = buf
                outdata[:] = 0
                return
            self.txPrimed = True
            n = min(frames, len(buf))
            outdata[:n, 0] = buf[:n]
            outdata[:n, 1] = buf[:n]
            outdata[n:] = 0
            self.txPending = buf[n:]

        while not self.txbuf.empty():
            self.txbuf.get_nowait()
        self.outStream = sd.OutputStream(device=self.outDevice, samplerate=FS, channels=2, dtype='float32', blocksize=BLOCK, callback=cb)
        self.outStream.start()

    def _stop_tx_audio(self):
        if self.outStream is not None:
            try:
                self.outStream.stop()
                self.outStream.close()
            except Exception:
                pass
            self.outStream = None

    # -------- CAT thread: the only one that touches the serial port
    def _find_port(self):
        if self.portName:
            return self.portName
        for p in serial.tools.list_ports.comports():
            if (p.vid == QMX_VID) and (p.pid == QMX_PID):
                return p.device
        return None

    @staticmethod
    def _cat(s, cmd, reply=True):
        s.write(cmd.encode())
        if not reply:
            return None
        end = time.monotonic() + 0.3
        buf = b''
        while time.monotonic() < end:
            buf += s.read(64)
            if buf.endswith(b';'):
                break
        return buf.decode('latin1')

    def _cat_thread(self):
        s = None
        while not self.stop:
            if s is None:
                port = self._find_port()
                if port is None:
                    time.sleep(2)
                    continue
                try:
                    s = serial.Serial(port, 115200, timeout=0.05, write_timeout=1)
                    s.reset_input_buffer()
                    q9 = self._cat(s, 'Q9;')
                    ss = self._cat(s, 'SS;')
                    self.origQ9 = q9[2:3] if q9.startswith('Q9') else None
                    self.origSS = ss[2:3] if ss.startswith('SS') else None
                    self._cat(s, 'Q91;', False)
                    self._open_audio()
                    self.connected = True
                    self.log('QMX baglandi / QMX connected: %s (IQ modu acildi)' % port)
                except Exception as e:
                    self.log('QMX acilamadi / cannot open QMX: %s (baska bir program portu kullaniyor olabilir)' % e)
                    self._close(s)
                    s = None
                    time.sleep(5)
                    continue
            try:
                self._cat_step(s)
            except Exception as e:
                self.log('QMX baglantisi koptu / QMX disconnected: %s' % e)
                self._close(s)
                s = None
                time.sleep(2)
            time.sleep(0.02)
        if s is not None:
            try:
                self._release(s)
            except Exception:
                pass
            self._close(s)

    def _cat_step(self, s):
        now = time.monotonic()
        if (not self.txOn) and ((now - self.lastIq) > 3.0):
            raise RuntimeError('IQ sesi gelmiyor / no IQ audio for 3 s')  # the sound card went away: start again
        # PTT: only while the page keeps asking, never past the hard limit
        want = self.pttWanted and ((now - self.pttLast) < PTT_HOLD_S) and (self.mode in TX_MODES)
        if self.txOn and ((now - self.txStart) > MAX_TX_S):
            want = False
            self.pttWanted = False
            self.log('QMX: 3 dakika siniri, yayin kesildi / 3 minute limit, transmission cut')
        if self.pttWanted and ((now - self.pttLast) < PTT_HOLD_S) and (self.mode not in TX_MODES):
            if not self.refusedLogged:
                self.refusedLogged = True
                self.log('QMX: yayin yapilmadi, mod %s (yalnizca LSB/USB/DIGI) / no TX in this mode' % MODES.get(self.mode, self.mode))
        else:
            self.refusedLogged = False
        if want and not self.txOn:
            self.iqMuteUntil = float('inf')  # from before Q90; until just after Q91 at the end
            sr = self._cat(s, 'SR;')
            if sr.startswith('SR1'):
                self.log('QMX: SWR korumasi devrede, QMX yayin yapmaz (menuden ya da SR0; ile sifirla) / SWR protection is on')
            self._cat(s, 'Q90;', False)      # normal audio path for SSB transmit
            self._cat(s, 'SS0;', False)      # SSB from the USB sound card
            self._start_tx_audio()
            time.sleep(0.06)
            self._cat(s, 'TX;', False)
            self.txOn = True
            self.txStart = now
            self.txCheckAt = now + 1.0
            self.log('QMX: yayin basladi / TX on (%s, %d Hz, ses cikisi %s)' % (
                MODES.get(self.mode, self.mode), self.freq, 'var' if self.outStream is not None else 'YOK'))
        elif not want and self.txOn:
            self._release(s)
            self.log('QMX: yayin bitti / TX off')

        try:
            while True:
                c = self.cmdq.get_nowait()
                if c[0] == 'quit':
                    self.stop = True
                    return
                if self.txOn:
                    continue  # no retuning while transmitting
                if c[0] == 'freq':
                    cmd = ('FB' if self.rxVfo == 1 else 'FA') + '%011d;' % c[1]  # the VFO the QMX listens on
                else:
                    cmd = c[1]
                self._cat(s, cmd, False)
                self.log('QMX <- %s' % cmd)
                self._lastPoll = 0.0  # show the change at once
        except queue.Empty:
            pass

        if (now - self._lastPoll) >= POLL_INTERVAL:
            self._lastPoll = now
            r = self._cat(s, 'IF;')
            if r.startswith('IF') and len(r) >= 30:
                self.freq = int(r[2:13])
                tx = (r[28] == '1')
                try:
                    self.mode = int(r[29])
                    self.rxVfo = int(r[30])
                except (ValueError, IndexError):
                    pass
                if self.txOn and self.txCheckAt and now >= self.txCheckAt:
                    self.txCheckAt = 0.0
                    if not tx:
                        self.log('QMX: TX; gonderildi ama QMX yayina gecmedi (bant disi, SWR korumasi ya da QMX menude olabilir) / QMX did not key')
                sm = self._cat(s, 'SM;')
                try:
                    smv = int(sm[2:-1])
                except ValueError:
                    smv = 0
                self.st = {'ok': True, 'f': self.freq, 'm': MODES.get(self.mode, '?'), 'tx': tx or self.txOn, 'sm': smv,
                           'iq': not self.txOn}
                self.on_status(dict(self.st))

    def _release(self, s):
        if self.txOn:
            self._cat(s, 'RX;', False)
            self.txOn = False
            self._stop_tx_audio()
            if self.origSS is not None and self.origSS != '0':
                self._cat(s, 'SS%s;' % self.origSS, False)
            self._cat(s, 'Q91;', False)
            self.iqMuteUntil = time.monotonic() + IQ_SWITCH_MUTE_S

    def _close(self, s):
        self.connected = False
        self.st = dict(self.st, ok=False, tx=False)
        self.on_status(dict(self.st))
        try:
            if s is not None and self.origQ9 is not None:
                s.write(('Q9%s;' % self.origQ9).encode())  # leave IQ mode as it was, for WSJT-X and others
        except Exception:
            pass
        for st in (self.inStream, self.outStream):
            try:
                if st is not None:
                    st.stop()
                    st.close()
            except Exception:
                pass
        self.inStream = self.outStream = None
        try:
            if s is not None:
                s.close()
        except Exception:
            pass

    # -------- DSP thread: spectrum and receiver
    def _dsp_thread(self):
        demod = Demod()
        win = np.blackman(FFT_N)
        norm = 20 * math.log10(win.sum())
        hist = np.zeros(FFT_N, dtype=complex)
        lastSpec = 0.0
        out = np.zeros(0)
        while not self.stop:
            try:
                z = self.iq.get(timeout=0.5)
            except queue.Empty:
                continue
            if self.txOn or (time.monotonic() < self.iqMuteUntil):
                # IQ mode is off while transmitting, and around the switch the sound card carries
                # ordinary audio, which would show as a false signal either side of the IQ centre.
                out = np.zeros(0)
                hist = np.zeros(FFT_N, dtype=complex)
                continue
            hist = np.concatenate((hist, z))[-FFT_N:]
            now = time.monotonic()
            if (now - lastSpec) >= SPEC_INTERVAL:
                lastSpec = now
                X = np.fft.fftshift(np.fft.fft(hist * win))
                db = 20 * np.log10(np.abs(X) + 1e-12) - norm
                db = db.reshape(SPEC_BINS, -1).max(axis=1)
                q = np.clip((db - SPEC_DB_LO) * (255.0 / (SPEC_DB_HI - SPEC_DB_LO)), 0, 255).astype(np.uint8)
                centre = max(0, self.freq - IQ_CENTRE_OFFSET)
                self.on_spectrum(bytes([S_SPEC]) + centre.to_bytes(4, 'little') + FS.to_bytes(4, 'little') + q.tobytes())
            demod.set_mode(self.mode)
            a = demod(z)
            out = np.concatenate((out, a))
            while len(out) >= 160:
                pcm = (out[:160] * 32767).astype(np.int32)
                out = out[160:]
                self.on_audio(bytes([S_AUDIO]) + mulaw_encode(pcm).tobytes())
