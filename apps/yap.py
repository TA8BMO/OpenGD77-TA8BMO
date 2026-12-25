# Copyright (C) 2026 TA8BMO
# Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
"""Makes dagit/TA8BMO.exe: one file with everything in it. Run with ortam/Scripts/python.exe."""
import os, shutil, subprocess, sys
A = os.path.dirname(os.path.abspath(__file__)); K = os.path.join(A, 'kaynak'); D = os.path.join(A, 'derle')
LINK = os.path.join(A, 'kopru'); SITE = os.path.join(A, '..', 'flasher')
sys.path.insert(0, K); import ta8bmo
os.makedirs(D, exist_ok=True); site = os.path.join(D, 'site'); shutil.rmtree(site, ignore_errors=True)
# of the site only the channel editor and the loader: pages, scripts, styles and the driver helper; no firmware and no donor file (depo.py fetches those)
def want(folder, names):
    rel = os.path.relpath(folder, SITE).replace('\\', '/')
    return [n for n in names if (rel == '.' and n not in SITE_TOP) or n in ('__pycache__',) or (n.endswith(('.py', '.bin', '.g77', '.cmd', '.exe')) and n != 'TA8BMO_Driver_Setup.cmd')]
SITE_TOP = {l.strip() for l in open(os.path.join(A, 'site_dosyalari.txt')) if l.strip()}
shutil.copytree(SITE, site, ignore=want)
v = ta8bmo.VERSION.split('.') + ['0'] * 4
open(os.path.join(D, 'surum.txt'), 'w', encoding='utf-8').write('''VSVersionInfo(ffi=FixedFileInfo(filevers=(%s),prodvers=(%s)),kids=[StringFileInfo([StringTable('040904B0',[StringStruct('CompanyName','TA8BMO'),
StringStruct('FileDescription','TA8BMO'),StringStruct('FileVersion','%s'),StringStruct('ProductName','TA8BMO'),StringStruct('ProductVersion','%s'),StringStruct('OriginalFilename','TA8BMO.exe')])]),VarFileInfo([VarStruct('Translation',[1033,1200])])])'''
    % (','.join(v[:4]), ','.join(v[:4]), ta8bmo.VERSION, ta8bmo.VERSION))
assert all(open(os.path.join(A, 'android', 'assets', a), 'rb').read() == open(os.path.join(K, 'web', b), 'rb').read() for a, b in (('index.html', 'telefon.html'), ('ses.js', 'ses.js'))), 'the APK is older than the page: run android/build.sh and copy it to kaynak/web'
m = open(os.path.join(A, 'android', 'AndroidManifest.xml'), encoding='utf-8').read(); import json, re
json.dump({'kod': int(re.search(r'versionCode="(\d+)"', m)[1]), 'surum': re.search(r'versionName="([\d.]+)"', m)[1]}, open(os.path.join(K, 'web', 'apk.json'), 'w'))
data = [(os.path.join(K, 'web'), 'web'), (site, 'site'), (os.path.join(K, 'cloudflared.xz'), '.'), (os.path.join(K, 'cloudflared.xz.sha256'), '.'), (os.path.join(A, 'lisanslar'), 'lisanslar')]
cmd = [sys.executable, '-m', 'PyInstaller', '--onefile', '--noconsole', '--noconfirm', '--name', 'TA8BMO', '--icon', os.path.join(K, 'web', 'simge.ico'), '--version-file', os.path.join(D, 'surum.txt'),
       '--paths', LINK, '--paths', K, '--hidden-import', 'serial.urlhandler.protocol_socket', '--workpath', os.path.join(D, 'is'), '--specpath', D, '--distpath', os.path.join(A, 'dagit')]
for m in ('numpy', 'sounddevice', 'tkinter', 'PIL', 'unittest', 'pydoc', 'sqlite3'): cmd += ['--exclude-module', m]
for s, d in data: cmd += ['--add-data', s + os.pathsep + d]
subprocess.check_call(cmd + [os.path.join(K, 'ta8bmo.py')])
exe = os.path.join(A, 'dagit', 'TA8BMO.exe'); print(exe, os.path.getsize(exe))
