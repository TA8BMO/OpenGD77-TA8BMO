"""Optional independent D-STAR TX regression, run with Python 3 and SIM_GCC.

Place ambe3600x2400.c, ambe3600x2400_const.h, ecc.c, ecc_const.h, mbelib.c,
mbelib.h and mbelib_const.h from https://github.com/szechyjs/mbelib (1.3.0)
and include/dstar_const.h from https://github.com/szechyjs/dsd in
sim/out/mbelib. No network access, firmware or external libraries on the radio.
Extra arguments are 8 kHz mono signed 16-bit LE raw speech files.
"""
import os
from pathlib import Path
import subprocess
import sys
import wave

sim = Path(__file__).resolve().parents[1]
out = sim / 'out'
ref = out / 'mbelib'
app = sim.parent / 'application'
src = app / 'source/functions'
gcc = os.getenv('SIM_GCC', str(Path.home() / 'sim_tools/w64devkit/bin/gcc.exe')
                if os.name == 'nt' else 'gcc')
if not (ref / 'dstar_const.h').exists():
    sys.exit(__doc__)
# Compile the real microphone conditioning, not an approximation of its response.
source = (src / 'p25RxTest.c').read_text(encoding='utf-8')
start = source.index('#define PTX_LVL_TARGET')
stop = source.index('static uint32_t ptxFifoCount(void)', start)
voice_start = source.index('static void dtxVoiceFromPcm(')
voice_stop = source.index('static void dtxBegin(', voice_start)
(out / 'dstar_level.inc').write_text(source[start:stop] + source[voice_start:voice_stop],
                                    encoding='utf-8')
exe = out / 'dstar_reference.exe'
files = [sim / 'host/dstar_reference.c', *sorted(src.glob('rfMbe*.c')),
         src / 'rfFecGolay.c', src / 'rfDstar.c',
         ref / 'ambe3600x2400.c', ref / 'ecc.c', ref / 'mbelib.c']
subprocess.run([gcc, '-std=gnu11', '-O2', '-I', ref, '-I', out,
                '-I', app / 'include', '-I', sim / 'host/stubs',
                *files, '-lm', '-o', exe], check=True)
failed = False
for speech in [sim / 'testdata/c2_hts1a.raw', *map(Path, sys.argv[1:])]:
    for scale in ('1', '4'):
        raw = out / f'ref-{speech.stem}-{scale}.raw'
        rc = subprocess.run([exe, speech, raw, scale]).returncode
        if rc not in (0, 1):
            sys.exit(f'Decoder failed ({rc})')
        failed |= rc != 0
        data = raw.read_bytes()
        if not data or len(data) != speech.stat().st_size // 320 * 320:
            sys.exit('Missing speech frames')
        with wave.open(str(raw.with_suffix('.wav')), 'wb') as wav:
            wav.setparams((1, 2, 8000, 0, 'NONE', 'not compressed'))
            wav.writeframes(data)
sys.exit(int(failed))
