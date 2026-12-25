# Copyright (C) 2026 TA8BMO
# Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
"""Which computer the phone belongs to: a link of a stranger must not change that by itself. The real page in Edge, with a stand-in for
the Android application's functions. Nothing leaves this computer: every outside name leads nowhere."""
import http.server, json, os, subprocess, sys, tempfile, threading, time
A = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); sys.path[:0] = [os.path.join(A, 'kaynak')]; import win
K = os.path.join(A, 'kaynak', 'web'); got = []; ESKI, YENI = 'E' * 22, 'Y' * 22
probe = '''<script>window.TA8BMOApp={bilgi:()=>'{"sesPtt":true,"arka":false,"kod":4}',dinle(){},ayar(){},git(u){},eski(){},guncelle(){}};
addEventListener('load',async()=>{const bek=(ms)=>new Promise(r=>setTimeout(r,ms)),L=(x)=>fetch('/L',{method:'POST',body:JSON.stringify(x)}),q=new URLSearchParams(location.search);await bek(500);
const hal=()=>({ad:q.get('ad'),k:localStorage.getItem('ta8bmo.k'),bas:document.getElementById('kBas').textContent,kal:!document.getElementById('kKal').hidden,ist:istenen});await L(hal());
if(q.get('ad')==='kur'){localStorage.setItem('ta8bmo.k','%s');localStorage.setItem('ta8bmo.onay','1');location.href='/?ad=kendi'}
else if(q.get('ad')==='kendi')location.href='/?ad=link#k=%s&h=evil-x.trycloudflare.com';
else if(q.get('ad')==='link')document.getElementById('kKal').click();
else if(q.get('ad')===null&&!sessionStorage.s){sessionStorage.s=1;location.replace('/?ad=link2#k=%s&h=evil-x.trycloudflare.com')}
else if(q.get('ad')==='link2'){document.getElementById('kBaglan').click();await bek(200);await L({ad:'evet',k:localStorage.getItem('ta8bmo.k'),ist:istenen});localStorage.setItem('ta8bmo.k','%s');localStorage.setItem('ta8bmo.tarandi','1');location.replace('/?ad=kamera#k=%s')}
else await L({ad:'bitti'})})</script>''' % (ESKI, YENI, YENI, ESKI, YENI)
class H(http.server.BaseHTTPRequestHandler):
    def do_GET(s):
        p = s.path.split('?')[0]; b = open(os.path.join(K, 'telefon.html'), encoding='utf-8').read().replace('<script src="ses.js"></script>', probe + '<script src="ses.js"></script>').encode() if p == '/' else open(os.path.join(K, 'ses.js'), 'rb').read() if p == '/ses.js' else b''
        s.send_response(200); s.send_header('Content-Type', 'text/javascript' if p.endswith('.js') else 'text/html'); s.end_headers(); s.wfile.write(b)
    def do_POST(s): got.append(json.loads(s.rfile.read(int(s.headers['Content-Length'])))); s.send_response(200); s.end_headers()
    def log_message(s, *a): pass
h = http.server.ThreadingHTTPServer(('127.0.0.1', 0), H); threading.Thread(target=h.serve_forever, daemon=True).start()
p = subprocess.Popen([win.browser(), '--headless=new', '--disable-gpu', '--no-first-run', '--lang=tr', '--autoplay-policy=no-user-gesture-required', '--host-resolver-rules=MAP * ~NOTFOUND , EXCLUDE 127.0.0.1', '--user-data-dir=' + tempfile.mkdtemp(), 'http://127.0.0.1:%d/?ad=kur' % h.server_port], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
end = time.time() + 40
while time.time() < end and not any(x['ad'] == 'bitti' for x in got): time.sleep(.2)
subprocess.run(['taskkill', '/T', '/F', '/PID', str(p.pid)], capture_output=True); f = lambda ad, n=0: [x for x in got if x['ad'] == ad][n] if len([x for x in got if x['ad'] == ad]) > n else {}; bad = 0
for ok, what in ((f('kendi').get('ist') is True, 'the known computer: connects by itself'), (f('link').get('k') == ESKI and f('link').get('kal') and f('link').get('ist') is False, 'a link to another one: asks, and nothing is changed yet'), (f(None).get('k') == ESKI and f(None).get('ist') is True, '"stay with the old one": the old one'), (f('evet').get('k') == YENI and f('evet').get('ist') is True, 'said yes: the new one'), (f(None, 1).get('k') == YENI and f(None, 1).get('ist') is True, 'a code read with the camera needs no second question')): bad += not ok; print('[%s] %s' % ('PASS' if ok else 'FAIL', what))
if bad: print(*got[:12], sep='\n')
sys.exit(bool(bad))
