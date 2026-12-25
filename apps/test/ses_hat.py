# Copyright (C) 2026 TA8BMO
# Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
"""ses.Tampon and the phone's copy of it on lines as they are: what is heard is compared with what was said."""
import json, math, os, random, subprocess, sys, time
A = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); sys.path[:0] = [os.path.join(A, 'kaynak')]
import ses
def voice(n, seed=1):
    """Something like speech: a pitch that wanders, syllables, pauses."""
    r = random.Random(seed); ph = 0; out = []; f = 140
    for i in range(n):
        t = i / 8000; f += r.uniform(-.02, .02) + (140 - f) * 1e-4; ph += f / 8000; syl = max(0, math.sin(2 * math.pi * 1.7 * t)) ** .5 * (1 if (t % 4) < 3.2 else 0)
        out.append(int(9000 * syl * (math.sin(2 * math.pi * ph) + .5 * math.sin(4 * math.pi * ph + .4) + .3 * math.sin(6 * math.pi * ph))))
    return out
SEC = 40; V = voice(SEC * 8000); F = [bytes(ses.encode(v) for v in V[i:i + 160]) for i in range(0, len(V), 160)]
LINES = {  # one way, ms: least, jitter; stalls a second, their length; lost; in order (the tunnel) or not (direct)
 'direct, good': dict(d=25, j=8, p=0, s=(0, 0), l=.002, o=0), 'direct, mobile': dict(d=45, j=25, p=.1, s=(60, 160), l=.02, o=0), 'direct, bad': dict(d=60, j=40, p=.3, s=(80, 250), l=.08, o=0),
 'tunnel, good': dict(d=70, j=20, p=.05, s=(80, 200), l=0, o=1), 'tunnel, crowded Wi-Fi': dict(d=80, j=40, p=.35, s=(250, 900), l=0, o=1), 'tunnel, one stall of 3 s': dict(d=70, j=15, p=0, s=(0, 0), l=0, o=1, big=(10, 3000))}
def arrivals(c, seed, again):
    r = random.Random(seed); out = []; free = 0; last = 0
    for i in range(len(F)):
        t = i * 20
        if c['p'] and r.random() < c['p'] * .02: free = max(free, t + r.uniform(*c['s']))
        if c.get('big') and i == c['big'][0] * 50: free = t + c['big'][1]
        if r.random() < c['l']: continue
        a = max(t, free) + c['d'] + abs(r.gauss(0, c['j'])) if c['o'] or free <= t else free + c['d'] + r.uniform(0, 4)
        if c['o']: a = last = max(a, last)
        out.append((a, i, max(0, i - again + 1)))
    return sorted(out)
def judge(played, late, name, kind):
    """played: (time, 160 samples or None). late: (time, frame about to be heard)."""
    hole = 0; run = 0; worst = 0
    for t, x in played:
        i = int((t - 300) // 20)
        if x is None and 1000 < t < SEC * 1000 - 500: run += 20; hole += 20; worst = max(worst, run)
        elif x is not None: run = 0
    l = sorted(v for t, v in late if t > 3000); m = l[len(l) // 2]; end = sum(v for t, v in late[-100:]) / 100
    return dict(hole=hole, worst=worst, med=m, p95=l[int(len(l) * .95)], end=end)
def py(c, seed):
    arr = arrivals(c, seed, 3 if not c['o'] else 1); t = ses.Tampon(); k = 0; played = []; late = []
    for n in range(SEC * 50 + 100):
        now = 1000 + n * 20 + 7
        while k < len(arr) and arr[k][0] + 1000 <= now:
            a, i, lo = arr[k]; k += 1
            for q in range(i, lo - 1, -1): t.put(q, F[q], a + 1000, q == i)
        x = t.get(now); played.append((now - 1000, x))
        if t.next is not None and x is not None: late.append((now - 1000, now - 1000 - (t.next - 1) * 20))
    return judge(played, late, '', ''), t
bad = 0
WANT = {'direct, good': (0, 90), 'direct, mobile': (200, 170), 'direct, bad': (900, 330), 'tunnel, good': (300, 260), 'tunnel, crowded Wi-Fi': (4500, 1100), 'tunnel, one stall of 3 s': (3300, 220)}
js = None
try: js = json.loads(subprocess.run(['node', os.path.join(A, 'test', 'ses_hat.cjs')], input=json.dumps({'frames': [list(f) for f in F], 'sec': SEC, 'lines': {n: [arrivals(c, s, 3 if not c['o'] else 1) for s in (1, 2, 3)] for n, c in LINES.items()}}), stderr=sys.stderr, stdout=subprocess.PIPE, text=True, timeout=60).stdout)
except Exception as e: print('[FAIL] phone side not tried:', type(e).__name__, e); bad = 1
for name, c in LINES.items():
    for who in ('computer', 'phone'):
        if who == 'computer': t0 = time.time(); rs = [py(c, s) for s in (1, 2, 3)]; rr = [r for r, _ in rs]; note = 'lost %d, taken out %.1f s, left out %d, %.0f %% of one core' % (sum(t.lost for _, t in rs), sum(t.shortened for _, t in rs) / 8000, sum(t.dropped for _, t in rs), (time.time() - t0) / (3 * SEC) * 100)
        elif js: rr = [judge([tuple(p) for p in r['played']], [tuple(p) for p in r['late']], '', '') for r in js[name]]; note = ''
        else: continue
        m = {k: sum(r[k] for r in rr) / 3 for k in rr[0]}; ok = m['hole'] <= WANT[name][0] and m['med'] <= WANT[name][1] and m['end'] <= WANT[name][1] + 120; bad += not ok
        print('[%s] %-26s %-8s silent %4d ms of 40 s (longest %3d), behind %3d ms, at worst %4d, at the end %3d; %s' % ('PASS' if ok else 'FAIL', name, who, m['hole'], m['worst'], m['med'], m['p95'], m['end'], note))
if js: f = js['filter']; ok = abs(f['up1k'] - 1) < .02 and f['up3k'] > .8 and abs(f['down1k'] - 1) < .02 and abs(f['down441'] - 1) < .02 and f['down3k'] > .8 and f['down6k'] < .03; bad += not ok; print('[%s] the filters:' % ('PASS' if ok else 'FAIL'), {k: round(v, 3) for k, v in f.items()})
# a line without a fault: the very same bytes
t = ses.Tampon(); out = []
for n in range(200):
    t.put(n, F[n + 60], n * 20 + 10); x = t.get(n * 20 + 15)
    if x: out.append(x)
same = sum(a == b for a, b in zip(out[1:], F[61:])); ok = same >= len(out) - 2; bad += not ok; print('[%s] nothing is changed on a line without a fault: %d of %d frames' % ('PASS' if ok else 'FAIL', same, len(out)))
# talks from a phone whose clock stood still for a while in between, and one whose first frames are held up
for name, gap, hold in (('its clock slept 3 s between two talks', 150, 0), ('its clock slept 0.6 s', 30, 0), ('the first frames of a talk are held up for 0.7 s', 0, 700)):
    t = ses.Tampon(); now = 0; idx = 0; short = []
    for talk in range(3):
        t.clear(); got = []; q = [(max(now + i * 20 + 30, now + 30 + (hold if talk == 1 else 0)), idx + i) for i in range(250)]; start = now
        for n in range(330):
            now += 20
            while q and q[0][0] <= now: a, i = q.pop(0); t.put(i, F[i % 100 + 60], a)
            x = t.get(now); got.append(x is not None)
        short.append((sum(got) * 20, round(t.late.target))); idx += 330 + 100 - (gap if talk == 0 else 0); now += 2000
    ok = all(m >= 5000 - (900 if hold else 60) for m, _ in short) and short[2][1] <= 200 + hold and t.dropped == 0; bad += not ok; print('[%s] %s: ms of 5000 heard, kept in hand' % ('PASS' if ok else 'FAIL', name), short, 'frames left out', t.dropped)
ok = all(ses.encode(ses._dec[b]) in (b, 0xFF if b == 0x7F else b) for b in range(256)) and ses.unpack(ses.pack(7, [F[1], F[2]])) == [(7, F[1]), (6, F[2])] and not ses.unpack(b'\x91\x05' + bytes(4)) and not ses.unpack(b''); bad += not ok; print('[%s] mu-law and packets there and back' % ('PASS' if ok else 'FAIL'))
sys.exit(bool(bad))
