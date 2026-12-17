#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define RADIO_MODE_NONE 0
#define RADIO_MODE_ANALOG 1
#define RADIO_MODE_DIGITAL 2
#define CODEPLUG_CHANNEL_FLAG4_RX_ONLY 4
#define AB_HOLD 0
#define AB_TS_MASK 0x40
#define QSO_DISPLAY_DEFAULT_SCREEN 0
#define SETTINGS_USB_NONE 0
#define USB_MODE_HOTSPOT 2
#define UI_TX_SCREEN 20
#define UI_CHANNEL_MODE 21
#define APRS_TX_IDLE 0
#define MELODY_ERROR_BEEP 1
#define PROMPT_SEQUENCE_CHANNEL_NAME_OR_VFO_FREQ 0
#define PROMPT_THRESHOLD_2 0
#define BUTTON_SK2 2
#define BUTTONCHECK_DOWN(ev,button) ((ev)->buttons & (button))
typedef struct {int buttons, events;} uiEvent_t;
#include "channel_record.h"
typedef struct {int value;} abLive_t;
typedef struct {
  struct_codeplugChannel_t ch;
  abLive_t live;
  bool valid; int number;
  int skipUntil, skipReason, unread, idle;
  char heardAt[5];
} Side;
static struct {
  Side side[2];
  uint8_t sel, cur;
  bool running, vfo, needDraw;
  int heardSide;
} ab;
static struct {uint8_t txPowerLevel; uint16_t UNUSED_2;} nonVolatileSettings;
static struct {
  int currentSelectedChannelNumber; bool reverseRepeaterChannel, talkaround, displayChannelSettings; int rxBeepState;
  struct {bool active,toneActive;} Scan; struct {bool isKeying;} DTMFContactList;
} uiDataGlobal;
static struct {bool isEnabled;} monitorModeData;
static bool trxTransmissionEnabled,trxIsTransmitting;
static int settingsUsbMode,aprsTxProgress,menu=UI_CHANNEL_MODE;
static struct_codeplugChannel_t channelScreenChannelData;
static struct_codeplugChannel_t *currentChannelData=&channelScreenChannelData;
static int beeps, vfoSelections, goneVfo, manualStops;
static bool manualP25InUse;
#define RX_BEEP_UNSET 0
static unsigned int now; static unsigned int ticksGetMillis(void){return now;}


static bool bIsVfo;
static bool abIsVfo(uint8_t side){return !ab.vfo && side==1 && bIsVfo;}
static uint8_t currentMode; static bool p25ModeIsOn(void){return currentMode!=0;}
static void p25ModeStop(void){currentMode=0;manualP25InUse=false;manualStops++;}
static struct_codeplugChannel_t *abChannel(uint8_t side){
  return side==ab.sel?&channelScreenChannelData:&ab.side[side].ch;
}
static int menuSystemGetCurrentMenuNumber(void){return menu;}
static bool abAtRoot(void){return true;}
static bool abMenuAllows(int root){return root==UI_CHANNEL_MODE;}
static bool toneFinderIsBusy(void){return false;}
static bool abRangeScan(void){return false;}
static bool uiVFOModeNewScreenActive(void){return true;}
static bool abSame(void){return abChannel(0)->rxFreq==abChannel(1)->rxFreq;}
static uint8_t trxGetMode(void){return currentChannelData->chMode;}
static void uiChannelModeSaveSquelch(void){}
static void menuPrivateCallClear(void){}

static bool abApply(uint8_t side){ab.sel=side;uiDataGlobal.currentSelectedChannelNumber=abIsVfo(side)?-1:side+1;channelScreenChannelData=ab.side[side].ch;return true;}
static void abSelectVfo(uint8_t side,bool announce){(void)side;(void)announce;vfoSelections++;}
static void trxSetPowerFromLevel(uint8_t power){(void)power;}
static bool abAudio(void){return false;}
static void announceItem(int label,int level){(void)label;(void)level;}
static void abLiveRestore(const abLive_t *l){(void)l;}
static void HRC6000ClearColorCodeSynchronisation(void){}
static void HRC6000PresetColorCode(void){}
static void lastHeardClearLastID(void){}
static void abState(int s){(void)s;}
static void soundSetMelody(int s){assert(s==MELODY_ERROR_BEEP);beeps++;}
static bool uiAbEnabled(void){return true;}
#define DIGM_TG_MAX          0xFFFFu
#define DIGM_NAC_AUTO        0xFFFFu   // the NAC last heard, else 293
#define DIGM_NAC_MAX         0xFFFu
#define DIGM_RAN_AUTO        0xFFu     // the RAN last heard, else 1
#define DIGM_RAN_MAX         63u
#define DIGM_DGID_MAX        99u       // 0: everyone

// D-STAR's own record, after the other one: that one is as the firmware before D-STAR wrote it, and stays good both ways
#define DIGM_DST_MODULES     5u        // the hotspot's module: A .. E
#define DIGM_DST_NUM_MAX     999u
#define DIGM_DST_TYPES       4u        // DCS, XRF, REF, XLX

typedef struct
{
	uint32_t magic;
	uint16_t reflNum;                  // 0 .. DIGM_DST_NUM_MAX
	uint8_t reflType;                  // 0 .. DIGM_DST_TYPES - 1
	uint8_t reflModule;                // 0 .. 25: A .. Z
	uint8_t module;                    // 0 .. DIGM_DST_MODULES - 1
	uint8_t spare;                     // 0
	uint16_t crc;
} digDstar_t;

typedef struct
{
	uint32_t magic;
	uint16_t p25Tg;                    // 0: not chosen yet
	uint16_t nxdnTg;                   // the same
	uint16_t p25Nac;                   // 0 .. DIGM_NAC_MAX, or DIGM_NAC_AUTO
	uint8_t nxdnRan;                   // 0 .. DIGM_RAN_MAX, or DIGM_RAN_AUTO
	uint8_t ysfDgid;                   // 0 .. DIGM_DGID_MAX
	uint8_t p25Trunk;                  // p25TrunkMode_t (p25Trunk.h); 0, off, in a record from before it
	uint8_t bootMode;                  // the digital mode chosen last (2 P25 ... 6 D-STAR), started again at power-on; 0: none (was spare, 0)
	uint16_t crc;                      // of everything before it
	digDstar_t ds;
} digModes_t;

static struct
{
	uint8_t mode;
	uint16_t value;
	uint16_t extra;
	uint8_t option;
	uint8_t aux;
	int number;
	uint8_t m17Can;
	uint8_t m17Destination;
	int8_t nxdnCorrection;
} channelDigital;
typedef uint8_t digModeKind_t;
static uint8_t destination;
static bool scoped;
static digModes_t global = {.p25Tg=77,.nxdnTg=88,.ysfDgid=99}, channel;
static const digModes_t *digModesGet(void) {return scoped ? &channel : &global;}
static void digModesUseChannel(const digModes_t *v) {scoped = v != NULL; if(scoped) channel=*v;}
static uint8_t digModeKind(void) {return currentMode;}
static bool p25ModeStart(void) {currentMode=1;return true;}
static bool c4fmModeStart(void) {currentMode=2;return true;}
static bool nxdnModeStart(void) {currentMode=3;return true;}
static bool m17ModeStart(void) {currentMode=4;return true;}
static bool dstarModeStart(void) {currentMode=5;return true;}
static void dstarDstIndexSet(uint8_t i) {destination=i;}

#define M17_DST_COUNT 5
#define P25_TRUNK_MODES 3
#define P25_TRUNK_OFF 0
#define CODEPLUG_CHANNEL_LIBREDMR_FLAG1_OPTIONAL_DMRID 128
#define nxdnTxFreqUnits() (-19)
#define m17Can() 15
#define m17DstIndex() 4
#define dstarModeIsOn() (currentMode==5)
#define dstarDstIndex() 3
#define DSTAR_DST_UNLINK 4

#define FUNCTION_EVENT 1
#define CH_DETAILS_VFO_CHANNEL (-1)
#define CODEPLUG_CHANNEL_DATA_STRUCT_SIZE 56
#define CHANNEL_FLAG_BW_25K 2
static struct_codeplugChannel_t storedChannel, tmpChannel;
static int detailsMode, detailsModePending, detailsModeAtEntry, writes;
static bool writeAllowed = true;
static char channelName[16] = "Edited";
static void codeplugUtilConvertStringToBuf(const char *s, char *d, int size) {memcpy(d,s,size);}
static void codeplugChannelGetDataForIndex(int index, struct_codeplugChannel_t *dst) {assert(index==1); *dst=storedChannel;}
static bool codeplugChannelSaveDataForIndex(int index, struct_codeplugChannel_t *ch) {
  assert(index==1);
  if (!writeAllowed) return false;
  storedChannel=*ch;
  writes++;
  return true;
}
static void codeplugChannelSetFlag(struct_codeplugChannel_t *ch, int flag, int value) {
  if(value) ch->flag4 |= flag; else ch->flag4 &= ~flag;
}
static struct_codeplugChannel_t vfo[2];
static void uiAbVfoStore(void) {if(abIsVfo(ab.sel))memcpy(&vfo[0].rxFreq,&channelScreenChannelData.rxFreq,40);}
static int vfoDirty, bootMode;
static void settingsSetVFODirty(void) {vfoDirty++;}
static int digModesBootMode(void) {return bootMode;}
static void digModesSetBootMode(uint32_t m) {bootMode=m;}
// As the real one, seen by the mode only
static int detailsModeRunning(void) {return currentMode ? currentMode+1 : (currentChannelData->chMode==RADIO_MODE_DIGITAL);}
static void settingsSaveIfNeeded(bool save) {(void)save;}
static void aprsBeaconingInvalidateFixedPosition(void) {}
static void aprsBeaconingResetTimers(void) {}

#include "channel_modes_under_test.h"

static struct_codeplugChannel_t fromWeb(int m) {
 struct_codeplugChannel_t ch={0};
 memcpy(&ch,rows[m],56);
 ch.chMode=ch.chMode?RADIO_MODE_DIGITAL:RADIO_MODE_ANALOG;
 return ch;
}
// The VFO screen starting on a VFO, in the order of uiVFOMode.c
static void vfoStart(int v){
 currentChannelData=&vfo[v];
 digModeStopUnless(digModeVfoMode(currentChannelData));
 digModeChannelPrepare(NULL,0);
 uiDataGlobal.currentSelectedChannelNumber=CH_DETAILS_VFO_CHANNEL;
 menuChannelDetailsApplyMode();
}
static void vfoChoose(int m){ // SK2+* up to mode m
 currentChannelData->chMode=m?RADIO_MODE_DIGITAL:RADIO_MODE_ANALOG;
 currentMode=m>1?m-1:0;
 menuChannelDetailsRememberMode();
}
static void vfoModes(void){
 detailsModePending=-1;
 for(int a=0;a<7;a++)for(int b=0;b<7;b++){
  memset(&ab,0,sizeof ab);ab.vfo=true;memset(vfo,0,sizeof vfo);
  vfo[0].NOT_IN_CODEPLUG_flag=1;vfo[1].NOT_IN_CODEPLUG_flag=3;vfo[0]._UNUSED_2=vfo[1]._UNUSED_2=1;
  currentMode=0;vfoStart(0);vfoChoose(a);vfoStart(1);vfoChoose(b);
  for(int i=0;i<20;i++){
   int m=(i%2)?b:a;vfoStart(i%2);
   assert(currentMode==(m>1?m-1:0));
   assert(codeplugChannelDigitalMode(currentChannelData)==0);
   if(i==10){currentMode=0;i-=1;vfoStart(1);assert(currentMode==(b>1?b-1:0));i+=1;} // power cycle: nothing running, the same VFO data
  }
  assert((vfo[0]._UNUSED_2&3)==1&&(vfo[1]._UNUSED_2&3)==1);
  // To a channel without a mode and back
  currentChannelData=&channelScreenChannelData;ab.vfo=false;bIsVfo=false;channelScreenChannelData=fromWeb(1);
  uiChannelModeLoadChannelData(true,false);menuChannelDetailsApplyMode();assert(currentMode==0);
 }
 // Side B of the channel screen as the VFO, against every kind of channel on A
 for(int a=0;a<7;a++)for(int b=0;b<7;b++){
  memset(&ab,0,sizeof ab);bIsVfo=true;ab.side[0].valid=ab.side[1].valid=true;currentMode=0;
  struct_codeplugChannel_t v=fromWeb(b?1:0);digModeVfoSetMode(&v,b);ab.side[1].ch=v;
  currentChannelData=&channelScreenChannelData;channelScreenChannelData=fromWeb(a);
  uiChannelModeLoadChannelData(true,false);menuChannelDetailsApplyMode();
  assert(currentMode==(a>1?a-1:0));
  for(int i=0;i<20;i++){shortRed();int m=(i%2)?a:b;assert(ab.sel==1-i%2);assert(currentMode==(m>1?m-1:0));
   if(m>=2)assert(!abMayRun());}
  shortRed();vfoChoose(4);assert(digModeVfoMode(&channelScreenChannelData)==4);
  shortRed();assert(currentMode==(a>1?a-1:0));shortRed();assert(currentMode==3);
 }
 // The single mode of earlier firmware goes to the VFO in use at power-on, once
 memset(&ab,0,sizeof ab);ab.vfo=true;bIsVfo=false;memset(vfo,0,sizeof vfo);vfo[0].chMode=vfo[1].chMode=RADIO_MODE_DIGITAL;
 currentMode=0;bootMode=2;vfoStart(1);assert(currentMode==1&&bootMode==0);vfoStart(0);assert(currentMode==0);vfoStart(1);assert(currentMode==1);
 // Chosen in Channel Details
 p25ModeStop();detailsModePending=3;vfoStart(1);assert(currentMode==2&&digModeVfoMode(&vfo[1])==3&&detailsModePending==-1);
 // The monitor, the spectrum ... left the VFO on DMR: back by itself once nothing else has the receiver, and only then
 for(int m=0;m<7;m++)for(int on=0;on<2;on++){
  currentMode=0;vfoStart(0);vfoChoose(1);vfoStart(1);vfoChoose(m);currentMode=0;now+=5000;
  bool *busy[]={&uiDataGlobal.Scan.active,&uiDataGlobal.Scan.toneActive,&monitorModeData.isEnabled,&uiDataGlobal.DTMFContactList.isKeying,&trxTransmissionEnabled,&trxIsTransmitting};
  for(unsigned i=0;i<sizeof busy/sizeof *busy;i++){*busy[i]=true;now+=5000;assert(!menuChannelDetailsRestoreVfoMode()&&currentMode==0);*busy[i]=false;}
  settingsUsbMode=USB_MODE_HOTSPOT;assert(!menuChannelDetailsRestoreVfoMode()&&currentMode==0);settingsUsbMode=0;
  assert(menuChannelDetailsRestoreVfoMode()==(m>1)&&currentMode==(m>1?m-1:0));
  assert(!menuChannelDetailsRestoreVfoMode());
  if(on){vfoChoose(1);now+=5000;assert(!menuChannelDetailsRestoreVfoMode()&&currentMode==0);} // DMR chosen by the user stays DMR
 }
 currentChannelData=&channelScreenChannelData;ab.vfo=false;
}
int main(void){
 uiDataGlobal.currentSelectedChannelNumber=1;
 for(int src=0;src<=6;src++)for(int dst=0;dst<=6;dst++){
   storedChannel=fromWeb(src);
   struct_codeplugChannel_t original=storedChannel;
   channelScreenChannelData=original;
   tmpChannel=original;
   tmpChannel.chMode=dst?RADIO_MODE_DIGITAL:RADIO_MODE_ANALOG;
   tmpChannel.sql=15;
   detailsModeAtEntry=src;
   detailsMode=dst;
   writes=0;
   uiEvent_t green={0};
   assert(saveChanges(&green));
   assert(writes==(src!=dst));
   assert(codeplugChannelDigitalMode(currentChannelData)==(dst>=2?dst:0));
   assert(codeplugChannelDigitalMode(&storedChannel)==(dst>=2?dst:0));
   assert(storedChannel.sql==original.sql);
   assert(!memcmp(storedChannel.name,original.name,16));
   channelScreenChannelData=storedChannel; // Reload the record, as on a fresh power-up.
   uiChannelModeLoadChannelData(true,false);
   assert(currentMode==(dst>=2?dst-1:0));
 }
 storedChannel=fromWeb(2);
 channelScreenChannelData=storedChannel;
 struct_codeplugChannel_t before=storedChannel;
 writes=0;
 for(int i=1;i<=7;i++){
   int next=(2+i)%7;
   switchMode();
   assert(codeplugChannelDigitalMode(currentChannelData)==(next>=2?next:0));
   assert(currentMode==(next>=2?next-1:0));
 }
 assert(!writes && !memcmp(&storedChannel,&before,56));
 detailsModeAtEntry=2; detailsMode=3; tmpChannel=*currentChannelData;
 uiEvent_t green={0}; writeAllowed=false;
 assert(!saveChanges(&green));
 assert(codeplugChannelDigitalMode(currentChannelData)==2);
 assert(codeplugChannelDigitalMode(&storedChannel)==2);
 writeAllowed=true;
 tmpChannel.sql=15;
 uiEvent_t functionEvent={.events=FUNCTION_EVENT};
 writes=0;
 assert(saveChanges(&functionEvent) && writes==0);
 assert(codeplugChannelDigitalMode(&storedChannel)==2);
 uiEvent_t sk2Green={.buttons=BUTTON_SK2};
 assert(saveChanges(&sk2Green) && writes==1);
 assert(codeplugChannelDigitalMode(&storedChannel)==3 && storedChannel.sql==15);
 for(int a=0;a<7;a++)for(int b=0;b<7;b++){
   memset(&ab,0,sizeof ab);
   ab.side[0].valid=ab.side[1].valid=true;
   channelScreenChannelData=fromWeb(a);ab.side[1].ch=fromWeb(b);
   uiChannelModeLoadChannelData(true,false);
   for(int i=0;i<20;i++){
    shortRed();int m=(i%2)?a:b;
    assert(ab.sel==1-i%2 && ab.cur==ab.sel);
    assert(currentMode==(m>1?m-1:0));
    assert(codeplugChannelDigitalMode(currentChannelData)==(m>1?m:0));
    struct_codeplugChannel_t original=fromWeb(m);
    assert(!memcmp(currentChannelData,&original,56));
    if(m>=2)assert(!abMayRun());
   }
 }
 for(int m=2;m<=6;m++){
   digModeChannelPrepare(NULL,0);
   global=(digModes_t){.p25Tg=286,.p25Nac=659,.p25Trunk=1,.ysfDgid=45,.nxdnTg=37,.nxdnRan=44,.ds={.reflNum=321,.reflType=2,.reflModule=8,.module=4}};
   nonVolatileSettings.UNUSED_2=4096;
   memset(&ab,0,sizeof ab);ab.side[0].valid=ab.side[1].valid=true;
   ab.side[1].ch=fromWeb(0);
   channelScreenChannelData=fromWeb(1);if(m==6)currentChannelData->flag4|=4;
   currentMode=m-1;shortRed();assert(currentMode==0);shortRed();assert(currentMode==m-1);
   for(int j=37;j<=53;j++)assert(((uint8_t*)currentChannelData)[j]==rows[m][j]);
   trxTransmissionEnabled=true;shortRed();assert(ab.sel==0);trxTransmissionEnabled=false;
 }
 assert(goneVfo==0);
 vfoModes();
 assert(goneVfo==0);
 puts("PASS 49 persistent menu changes, 7 shortcut steps, failed writes, SK2 and quickkeys, 980 A/B switches, 5 manual modes, 49 VFO A/B pairs and 49 with side B as the VFO, the mode back after the monitor or a scan, Web CPS byte agreement");
}