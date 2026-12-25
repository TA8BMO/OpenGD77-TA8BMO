# Copyright (C) 2026 TA8BMO
# Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
"""Sound over the internet, one frame (20 ms, 160 mu-law bytes) at a time. Tampon plays it out evenly and as soon as the line allows:
it learns how late frames come, keeps just that much in hand, covers a lost frame with the last sound, and catches up (by taking
out whole periods of the voice) when a stall has left it behind. telefon.html has the same class for the other direction."""
FRAME = 160
MS = 20
SILENCE = b'\xff' * FRAME
OLD_MS = 1500                     # further behind than this words are left out; up to it the talk is only made a little quicker until it has caught up

_dec = []
for _i in range(256):
    _u = ~_i & 255; _t = (((_u & 15) << 3) + 0x84) << ((_u & 0x70) >> 4); _dec.append(0x84 - _t if _u & 0x80 else _t - 0x84)


def encode(s):
    s = int(s); sign = 0x80 if s < 0 else 0; s = min(abs(s), 32635) + 0x84
    e = s.bit_length() - 8                             # 0x84 has 8 bits: exponent 0
    return ~(sign | (e << 4) | ((s >> (e + 3)) & 15)) & 255


def pack(idx, frames):
    """A packet: 0x91, how many frames, the number of the newest (32 bit), the newest first; the others were sent before."""
    return bytes((0x91, len(frames))) + (idx & 0xFFFFFFFF).to_bytes(4, 'little') + b''.join(frames)


def unpack(data):
    """[(number, frame)], the newest first; nothing if it is not a packet."""
    if len(data) < 6 or data[0] != 0x91 or not 1 <= data[1] <= 4 or len(data) != 6 + data[1] * FRAME: return []
    idx = int.from_bytes(data[2:6], 'little')
    return [(idx - i, data[6 + i * FRAME:6 + (i + 1) * FRAME]) for i in range(data[1]) if idx >= i]


class Lateness:
    """How late frames are against the quickest of the last ten seconds, and how much of that has to be kept in hand."""
    BINS = 60

    def __init__(self, least, most): self.least, self.most = least, most; self.reset()

    def reset(self, start=60):
        self.bins = [0.0] * self.BINS; self.bins[min(self.BINS - 1, start // MS)] = 0.5; self.sum = 0.5
        self.base = self.before = None; self.turn = 0; self.target = max(self.least, start + MS)

    def anew(self, late, now):
        """A talk begins far later than the line explains: the other side's clock stood still meanwhile (a phone whose sound was
        put to sleep). Its count begins here; what was learnt of the line stays."""
        if self.base is not None and late - self.base > 300: self.base = self.before = self.now5 = late; self.turn = now

    def note(self, late, now):
        if self.base is not None and not -2000 < late - self.base < 8000: self.reset(self.target - MS)       # another clock
        if self.base is None: self.base = self.before = late; self.turn = now
        if now - self.turn > 5000: self.before, self.now5, self.turn = self.now5, late, now
        elif self.turn == now: self.now5 = late
        self.now5 = min(self.now5, late); self.base = min(self.before, self.now5)
        if late - self.base > self.most + 100: return                      # nothing kept in hand would have covered this
        n = min(self.BINS - 1, int((late - self.base) // MS)); keep = 0.995
        self.bins = [b * keep for b in self.bins]; self.bins[n] += 1 - keep if self.sum > 0.999 else 0.03
        self.sum = sum(self.bins); need = 0.975 * self.sum; got = 0.0
        for i, b in enumerate(self.bins):
            got += b
            if got >= need: break
        self.target = min(self.most, max(self.least, (i + 1) * MS + 10))


class Tampon:
    def __init__(self, least=40, most=900):
        self.late = Lateness(least, most); self.lost = self.shortened = self.dropped = 0; self.clear()

    def clear(self):
        """The talk is over; what was learnt of the line stays."""
        self.wait = {}; self.next = None; self.playing = False; self.out = []; self.hist = [0] * 320; self.gone = 0; self.rest = 0; self.end = None

    def put(self, idx, frame, now, first=True):
        """first: this packet's newest frame. The older ones it carries again say nothing about the line."""
        if first:
            if self.next is None and not self.wait: self.late.anew(now - idx * MS, now)
            self.late.note(now - idx * MS, now)
        if (self.next is not None and idx < self.next and idx > self.next - 500) or idx in self.wait: return
        if self.next is not None and idx <= self.next - 500: self.next = None; self.playing = False; self.wait.clear()   # the other side counts anew
        self.wait[idx] = frame
        if len(self.wait) > 400: del self.wait[min(self.wait)]

    def lag(self, now):
        """How long after its quickest possible arrival the next frame would be heard, ms."""
        if self.late.base is None: return self.late.target                     # nothing known of the line yet
        return now - self.next * MS - self.late.base + len(self.out) / 8

    @property
    def empty(self): return not self.wait and not self.out

    def _pcm(self, n):
        self.next = n + 1; self.gone = 0
        return [_dec[b] for b in self.wait.pop(n)]

    @staticmethod
    def _period(x, at=0):
        """The shift (5 to 20 ms) after which x is most like itself, and how much, 0 to 1."""
        a = x[at:at + 80]; ea = sum(v * v for v in a) + 1.0; best, lag = -1.0, 80
        for l in range(40, 161, 4):
            b = x[at + l:at + l + 80]
            if len(b) < 80: break
            c = sum(p * q for p, q in zip(a, b)) / (ea * (sum(v * v for v in b) + 1.0)) ** 0.5
            if c > best: best, lag = c, l
        return lag, best, ea / 80

    def _hide(self):
        """A frame that is not there: the last period goes on, getting quieter."""
        h = self.hist; r = h[::-1]; lag, like, _ = self._period(r)
        k = (1.0, 0.6, 0.25, 0.0)[min(3, self.gone)]; k2 = (0.6, 0.25, 0.0, 0.0)[min(3, self.gone)]; self.gone += 1
        if like < 0.3: k, k2 = k * 0.6, k2 * 0.6
        last = h[-lag:]; return [last[i % lag] * (k + (k2 - k) * i / FRAME) for i in range(FRAME)]

    def _join(self, x, y, n=40):
        """x fading into y over their first n."""
        return [x[i] + (y[i] - x[i]) * i / n for i in range(n)] + list(y[n:])

    def get(self, now):
        """The next 20 ms as mu-law, None: nothing to be heard."""
        while len(self.out) < FRAME:
            if not self._more(now): return None if not self.out else self._give(now, pad=True)
        return self._give(now)

    def _give(self, now, pad=False):
        x = self.out[:FRAME]; del self.out[:FRAME]
        if pad: x += [0] * (FRAME - len(x))
        self.hist = (self.hist + x)[-320:]
        return bytes(encode(max(-32768, min(32767, v))) for v in x)

    def _more(self, now):
        w = self.wait
        if not self.playing:
            if not w or self.late.base is None: return False
            f = min(w)
            if self.end is None and now < f * MS + self.late.base + self.late.target: return False
            self.playing = True; self.next = f; self.rest = 0
            x = self._pcm(f); self.out += self._join([0] * 40, x); return True
        self.rest = max(0, self.rest - 1); target = self.late.target; excess = self.lag(now) - target
        if self.next in w:
            if excess > OLD_MS and self.end is None and self.late.base is not None:                       # far behind after a stall: straight to where it should be
                to = int((now - self.late.base - target) // MS); ahead = [i for i in w if i >= to]
                if ahead:
                    old = self._hide(); n = min(ahead)
                    for i in [i for i in w if i < n]: del w[i]; self.dropped += 1
                    self.out += self._join(old, self._pcm(n)); return True
            was = self.gone; cover = self._hide() if was else None; n = self.next; x = self._pcm(n)
            if cover: x = self._join(cover, x)
            if excess > 25 and self.rest == 0 and self.end is None and self.next in w:
                x += self._pcm(self.next); lag, like, power = self._period(x, 20)
                if like > 0.55 or power < 2500 or excess > 150:            # one period less, or some of a pause
                    x = x[:20] + self._join(x[20:60], x[20 + lag:]); self.shortened += lag
                self.rest = 1 if excess > 120 else 3
            self.out += x; return True
        later = min(w) if w else None
        if later is not None:
            if later - self.next > 25: self.playing = False; return False   # the other side was silent for a while
            self.lost += 1; self.out += self._hide(); self.next += 1; return True
        if self.gone < 3 and not (self.end is not None and self.next > self.end): self.out += self._hide(); return True   # late: the last sound goes on for 60 ms
        self.playing = False; self.gone = 0; return False
