from pathlib import Path
import subprocess,os
sim=Path(__file__).resolve().parents[1]
src=(sim.parent/'application/source/user_interface/uiChannelMode.c').read_text()
a=src.index('bool uiChannelModeSaveTalkgroup(uint32_t tg)')
b=src.index('\nvoid uiChannelModeSetTsOwner(',a)
helper=src[a:b]
cp=(sim.parent/'application/source/functions/codeplug.c').read_text()
a=cp.index('int codeplugContactGetFreeIndex(void)\n{')
b=cp.index('\n}\n',a)+3
free=cp[a:b].replace('codeplugContactGetFreeIndex','actualFreeIndex')

code=r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define ALL_CALL_VALUE 16777215
#define RADIO_MODE_DIGITAL 1
#define CONTACT_CALLTYPE_TG 0
#define CONTACT_CALLTYPE_ALL 2
#define CODEPLUG_CONTACT_FLAG_NO_TS_OVERRIDE 1
#define settingsSet(x,y) ((x)=(y))
typedef struct struct_codeplugChannel_t {int chMode,contact,other;} struct_codeplugChannel_t;
typedef struct struct_codeplugContact_t {char name[16];uint32_t tgNumber; int callType,reserve1,NOT_IN_CODEPLUGDATA_indexNumber;} struct_codeplugContact_t;
static struct_codeplugChannel_t channels[3]={{0},{1,0,55},{1,0,66}},channelScreenChannelData;
static struct_codeplugContact_t contacts[10];
static struct {int currentSelectedChannelNumber,tgBeforePcMode;} uiDataGlobal;
static struct {unsigned overrideTG;} nonVolatileSettings;
static bool channelTGNeedsDefault,failChannel,failContact,full;
static int writes;
static bool codeplugAllChannelsIndexIsInUse(int i){return i>=1&&i<=2;}
static bool uiAbSelectedIsVfo(void){return false;}
static void codeplugChannelGetDataForIndex(int n,struct_codeplugChannel_t *p){*p=channels[n];}
static int codeplugChannelDigitalMode(struct_codeplugChannel_t *p){return 0;}
static bool codeplugContactGetDataForIndex(int n,struct_codeplugContact_t*p){if(n<=0||n>=10||!contacts[n].tgNumber)return false;*p=contacts[n];return true;}
static int codeplugContactIndexByTGorPCFromNumber(int start,unsigned tg,int type,struct_codeplugContact_t*p,int ts){
 for(int i=start+1;i<10;i++)if(contacts[i].tgNumber==tg&&contacts[i].callType==type){*p=contacts[i];return i-1;}return -1;
}
static int codeplugContactGetFreeIndex(void){if(full)return 0;for(int i=1;i<10;i++)if(!contacts[i].tgNumber)return i;return 0;}
static void codeplugUtilConvertStringToBuf(const char *n,char *p,int size){strncpy(p,n,size);}
static bool codeplugContactSaveDataForIndex(int n,struct_codeplugContact_t*p){if(failContact)return false;contacts[n]=*p;contacts[n].NOT_IN_CODEPLUGDATA_indexNumber=n;return true;}
static bool codeplugChannelSaveDataForIndex(int n,struct_codeplugChannel_t*p){if(failChannel)return false;channels[n]=*p;writes++;return true;}
static void uiAbContactChanged(void){}
'''
code+=helper+'''
#define CODEPLUG_CONTACTS_MAX 4
static struct {int numTGContacts,numALLContacts,numPCContacts;struct {int index;} contactsLookupCache[4];} codeplugContactsCache;
'''+free

code+=r'''
int main(void){
 assert(actualFreeIndex()==1);
 codeplugContactsCache.numTGContacts=2;
 codeplugContactsCache.contactsLookupCache[0].index=1;
 codeplugContactsCache.contactsLookupCache[1].index=3;
 assert(actualFreeIndex()==2);
 codeplugContactsCache.contactsLookupCache[1].index=2;
 assert(actualFreeIndex()==3);
 uiDataGlobal.currentSelectedChannelNumber=1;
 assert(uiChannelModeSaveTalkgroup(286));
 assert(contacts[channels[1].contact].tgNumber==286 && channels[2].contact==0);
 uiDataGlobal.currentSelectedChannelNumber=2;
 assert(uiChannelModeSaveTalkgroup(3100));
 assert(contacts[channels[2].contact].tgNumber==3100 && contacts[channels[1].contact].tgNumber==286);
 // Reboot: drop all working state and read each channel independently.
 channelScreenChannelData=(struct_codeplugChannel_t){0};
 assert(contacts[channels[1].contact].tgNumber==286 && contacts[channels[2].contact].tgNumber==3100);
 assert(channels[1].other==55 && channels[2].other==66);
 assert(uiChannelModeSaveTalkgroup(286));
 assert(channels[2].contact==channels[1].contact);
 uiDataGlobal.currentSelectedChannelNumber=1;
 assert(uiChannelModeSaveTalkgroup(91));
 assert(contacts[channels[1].contact].tgNumber==91 && contacts[channels[2].contact].tgNumber==286);
 int old=channels[1].contact;
 failChannel=true;assert(!uiChannelModeSaveTalkgroup(123));assert(channels[1].contact==old);failChannel=false;
 failContact=true;assert(!uiChannelModeSaveTalkgroup(456));assert(channels[1].contact==old);failContact=false;
 full=true;assert(!uiChannelModeSaveTalkgroup(789));assert(channels[1].contact==old);
 assert(!uiChannelModeSaveTalkgroup(0));
 puts("PASS: # TG persisted in each channel, reboot, shared contact reuse/isolation, failure and full-table handling");
}
'''
out=sim/'out'
p=out/'tg_key_test.c';p.write_text(code)
exe=out/'tg_key_test.exe'
gcc=os.getenv('SIM_GCC',str(Path.home()/'sim_tools/w64devkit/bin/gcc.exe'))
subprocess.run([gcc,str(p),'-o',str(exe)],check=True)
subprocess.run([str(exe)],check=True)
