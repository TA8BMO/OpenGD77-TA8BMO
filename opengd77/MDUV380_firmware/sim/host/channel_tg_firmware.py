from pathlib import Path
import os, subprocess
sim=Path(__file__).resolve().parents[1]
src=(sim.parent/'application/source/user_interface/uiChannelMode.c').read_text()
a=src.index('bool channelTargetReset =')
b=src.index('tsDropOverrideOfOtherChannel(',a)
reset=src[a:b]
a=src.index('if (channelTargetReset)',src.index('// The stored channel contact'))
b=src.index('trxUpdateTsForCurrentChannelWithSpecifiedContact',a)
pick=src[a:b]
code=r'''
#include <stdbool.h>
#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#define SETTINGS_CHANNEL_MODE 0
#define MENU_STATUS_LIST_TYPE 1
#define MENU_STATUS_FORCE_FIRST 2
#define settingsSet(x,y) ((x)=(y))
static struct {int currentSelectedChannelNumber; unsigned tgBeforePcMode;} uiDataGlobal;
static struct {unsigned overrideTG; int currentIndexInTRxGroupList[1];} nonVolatileSettings;
static struct {int contact;} data,*currentChannelData=&data;
static struct {int NOT_IN_CODEPLUG_numTGsInGroup; int contacts[3];} currentRxGroupData={3,{101,102,103}};
static int currentContactData,menuChannelExitStatus;
static bool channelTGNeedsDefault=true;
static bool uiAbSelectedIsVfo(void){return false;}
#define codeplugContactGetDataForIndex(i,o) (*(o)=(i))
static int load(int channel,int contact,bool memory,bool group){
 int previousSelectedChannelNumber=uiDataGlobal.currentSelectedChannelNumber;
 uiDataGlobal.currentSelectedChannelNumber=channel;
 currentChannelData->contact=contact;
 bool useChannelDataInMemory=memory,rxGroupValid=group;
'''
code+=reset+pick+r'''
 return nonVolatileSettings.overrideTG?nonVolatileSettings.overrideTG:currentContactData;
}
int main(void){
 nonVolatileSettings.overrideTG=9;
 assert(load(1,286,true,true)==286);
 nonVolatileSettings.overrideTG=91;
 assert(load(1,286,true,true)==91);
 assert(load(2,3100,true,true)==3100);
 assert(load(1,286,true,true)==286);
 assert(load(3,0,false,true)==101);
 assert(load(4,91,false,false)==91);
 channelTGNeedsDefault=true;
 nonVolatileSettings.overrideTG=9;
 assert(load(4,91,true,false)==91);
 puts("PASS: boot, saved contact before TG list, manual TG isolation, channel return and empty contact fallback");
}
'''
out=sim/'out'
f=out/'channel_tg_firmware.c'; f.write_text(code)
exe=out/'channel_tg_firmware.exe'
gcc=os.getenv('SIM_GCC',str(Path.home()/'sim_tools/w64devkit/bin/gcc.exe'))
subprocess.run([gcc,str(f),'-o',str(exe)],check=True)
subprocess.run([str(exe)],check=True)
