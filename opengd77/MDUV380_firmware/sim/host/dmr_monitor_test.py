from pathlib import Path
import subprocess, os
sim=Path(__file__).resolve().parents[1]
h=(sim.parent/'application/source/hardware/HR-C6000.c').read_text()
v=(sim.parent/'application/source/user_interface/uiVFOMode.c').read_text()
start=h.index('if (hrc.transmissionEnabled == false)\n\t{\n\t\tif ((hrc.ccHold == false)')
end=h.index('\n\tif (reg82Result)',start)
rx=h[start:end]
a=h.index('void HRC6000ClearColorCodeSynchronisation(void)\n{')
b=h.index('\n}\n',a)+3
reset=h[a:b]
a=v.index('if((uiDataGlobal.Scan.stepTimeMilliseconds > 150) && (p25ModeIsOn() == false) &&')
b=v.index('\n\t\t\t{',a)
condition=v[a:b].strip()[2:]
condition=condition[:condition.rfind(')')+1] if '//' not in condition else condition.split('//')[0].strip()
a=v.index('if (!p25ModeIsOn() && ((nonVolatileSettings.dmrCcTsFilter & DMR_CC_FILTER_PATTERN) == 0))',v.index('//DMR Fast Mode'))
b=v.index('\n\t\t\t\t\tuiDataGlobal.Scan.state',a)
pause=v[a:b]
code=r'''
#include <stdbool.h>
#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#define DMR_CC_FILTER_PATTERN 1
#define DMR_TS_FILTER_PATTERN 2
#define CC_PROBE_MAX_COUNT 8
#define CC_PROBE_LOCKED 9
#define DMR_MODE_RMO 1
#define RADIO_DEVICE_PRIMARY 0
#define SCAN_SHORT_PAUSE_TIME 500
static struct { unsigned dmrCcTsFilter; } nonVolatileSettings;
static struct {bool transmissionEnabled,ccHold;unsigned lastRxColorCode,rxColorCode,lastRxColorCodeCount;uint32_t lastRxColorCodeTime,ccHoldTimer;} hrc;
static bool ccPreset,headerRowIsDirty,otherMode;
static struct {int trxDMRModeTx;} d,*currentRadioDevice=&d;
static struct {struct {int stepTimeMilliseconds;struct {int timeout;} timer;} Scan;} uiDataGlobal;
static unsigned currentCC,writes,now;
static unsigned trxGetDMRColourCode(void){return currentCC;}
static void trxSetDMRColourCode(unsigned cc){currentCC=cc;writes++;}
static int trxGetSNRMargindBm(int d){return 20;}
static void SPI0WritePageRegByte(int a,int b,int c){}
static uint32_t ticksGetMillis(void){return now++;}
static bool p25ModeIsOn(void){return otherMode;}
'''
code+=reset+'\nstatic void sample(unsigned cc){bool reg52Result=true;hrc.rxColorCode=cc;now+=60;\n'+rx+'}\n'
code+='\nstatic bool slow(void){return '+condition+';}\nstatic int pause_ms(void){'+pause+'return uiDataGlobal.Scan.timer.timeout;}\n'
code+=r'''
int main(void){
 for(int cc=0;cc<16;cc++){
  nonVolatileSettings.dmrCcTsFilter=1;currentCC=(cc+1)%16;writes=0;
  HRC6000ClearColorCodeSynchronisation();sample(cc);assert(hrc.ccHold && writes==0);
  nonVolatileSettings.dmrCcTsFilter=0;HRC6000ClearColorCodeSynchronisation();
  assert(!hrc.ccHold && hrc.lastRxColorCodeCount==0);
  for(int i=0;i<12;i++) sample(cc);
  assert(hrc.ccHold && currentCC==cc && writes==1);
  HRC6000ClearColorCodeSynchronisation();assert(!hrc.ccHold);
  sample(cc); sample(cc); now+=250; sample(cc);
  assert(!hrc.ccHold && hrc.lastRxColorCodeCount==0);
  for(int i=0;i<12;i++)sample(i%2);assert(!hrc.ccHold);
 }
 uiDataGlobal.Scan.stepTimeMilliseconds=300;
 nonVolatileSettings.dmrCcTsFilter=1;assert(slow());
 nonVolatileSettings.dmrCcTsFilter=0;assert(!slow() && pause_ms()==1600);
 nonVolatileSettings.dmrCcTsFilter=2;assert(!slow() && pause_ms()==1600);
 otherMode=true;assert(!slow() && pause_ms()==500);
 puts("PASS: all 16 CCs, fixed filter, stale lock reset, alternating CC rejection, one retune, slow/fast monitor acquisition and other-mode pause");
}
'''
out=sim/'out'
f=out/'dmr_monitor_test.c';f.write_text(code)
exe=out/'dmr_monitor_test.exe'
gcc=os.getenv('SIM_GCC',str(Path.home()/'sim_tools/w64devkit/bin/gcc.exe'))
subprocess.run([gcc,str(f),'-o',str(exe)],check=True)
subprocess.run([str(exe)],check=True)


