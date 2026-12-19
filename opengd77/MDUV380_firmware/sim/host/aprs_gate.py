"""Exercise the radio's APRS timer, speaker gate and encoder with simulated hardware."""
from pathlib import Path
import subprocess, os

sim = Path(__file__).resolve().parents[1]
src = sim.parent / 'application/source/functions'
out = sim / 'out'
out.mkdir(exist_ok=True)
aprs = (src / 'aprs.c').read_text(encoding='utf8')
sound = (src / 'sound.c').read_text(encoding='utf8')


def part(text, a, b):
    start = text.index(a)
    return text[start:text.index(b, start)]


c = r'''
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <assert.h>
#define AX25_PACKET_BUFFER_SIZE 512
#define APRS_DESTINATION "APOG77"
#define MIN(a,b) ((a)<(b)?(a):(b))
#define AUDIO_AMP_MODE_RF 2
#define AUDIO_AMP_MODE_BEEP 1
#define AUDIO_AMP_MODE_PROMPT 4
#define __get_PRIMASK() 0
#define __set_PRIMASK(x) ((void)(x))
#define __disable_irq()
#define HAL_OK 0
#define HAL_TIM_Base_Stop_IT(x) ((void)0)
#define HAL_TIM_Base_Start_IT(x) fail
#define HRC6000SetMic(x) ((void)0)
#define trxSelectVoiceChannel(x) ((void)0)
static int fail, tone;
static bool speaker;
static uint8_t audioAmpStatusMask;
static void radioAudioAmp(bool on) { speaker = on; }
static void AT1846sWriteTone1Reg(int n) { tone = n; }
static char myCall[] = "TA8BMO";
static struct { unsigned flags, senderSSID; struct {char name[8]; unsigned SSID;} paths[2]; } cfg, *aprsConfig = &cfg;
enum { APRS_TX_IDLE, APRS_TX_IN_PROGRESS, APRS_TX_FINISHED };
static int aprsTxProgress, bitPos, lenBits;
static uint32_t lastTone;
static uint8_t dataByte;
typedef struct {
'''
c += part(aprs, 'uint8_t                      packetBuffer[', '} AX25Encoder_t;')
c += '} AX25Encoder_t;\nstatic AX25Encoder_t encoderData;\n'
c += part(sound, 'uint8_t getAudioAmpStatus(void)', 'void soundSetMelody(')
c += part(aprs, 'static void enqueueCharNrzi(', 'static void enqueuePayload(')
c += part(aprs, 'static void aprsTxEnded(void)', 'static void aprsCompressLatitude')
# Omit the peripheral clock setup, keep both tone selection and the timer ISR.
start = part(aprs, 'static void aprsStartBitStream(void)', '\n}\n') + '\n}\n'
c += start[:start.index('#if defined(CPU_MK22')] + '#if 1\n' + start[start.index('HRC6000SetMic(false);'):]
c += part(aprs, 'void aprsBitStreamSender(void)', '\n}\n') + '\n}\n'
c += r'''
#define APRS_BEACON_MESSAGE_INTERVAL_MIN 3
#define RATE_MESSAGE_FEATURE
#define settingsSet(x,y) ((x)=(y))
#define MILLISECS_PER_SEC 1000
typedef struct {int a,b;} ticksTimer_t;
#define ticksTimerHasExpired(t) 1
#define ticksTimerStart(t,n) ((void)(t))
typedef unsigned codeplugAPRS_Config_t;
static struct {unsigned rxFreq, aprsConfigIndex;} ch,*currentChannelData=&ch;
static bool codeplugAPRSGetDataForIndex(int n, unsigned *p){*p=n==2 ? 14480000 : 0;return n<=2;}
static unsigned codeplugAPRSGetTxFrequency(unsigned *p){return *p;}
static struct {uint32_t aprsBeaconingSettingsPart1[2]; uint16_t aprsBeaconingSettingsPart2;} nonVolatileSettings;
static struct {struct {unsigned mode,state,initialInterval,messageInterval; bool silentRx;
 struct {unsigned lowSpeed,fastRate,turnSlope,turnTime,slowRate,highSpeed,turnAngle;} smart;} settings;} aprsBcnData;
'''
c += part(aprs,'void aprsBeaconingUpdateConfigurationFromSystemSettings(void)','void aprsBeaconingGetSettings(')
c += part(aprs,'bool aprsSilentRxEnabled(void)','// The same station, whatever')
c += r'''
int main(void) {
 nonVolatileSettings.aprsBeaconingSettingsPart1[0]=0x23456789;
 nonVolatileSettings.aprsBeaconingSettingsPart1[1]=0x01234567;
 nonVolatileSettings.aprsBeaconingSettingsPart2=0xabcd;
 aprsBeaconingUpdateConfigurationFromSystemSettings();
 assert(!aprsSilentRxEnabled());
 for(int i=0;i<2;i++){
  aprsBcnData.settings.silentRx=!i;
  aprsBeaconingUpdateSystemSettingsFromConfiguration();
  assert(nonVolatileSettings.aprsBeaconingSettingsPart1[0]==0x23456789);
  assert(nonVolatileSettings.aprsBeaconingSettingsPart1[1]==(0x01234567u|(!i<<26)));
  assert(nonVolatileSettings.aprsBeaconingSettingsPart2==0xabcd);
  memset(&aprsBcnData,0,sizeof aprsBcnData);
  aprsBeaconingUpdateConfigurationFromSystemSettings();
  assert(aprsSilentRxEnabled()==!i);
 }
 ch.rxFreq=14550000;
 assert(!aprsChannelIsPackets());
 ch.aprsConfigIndex=1; assert(aprsChannelIsPackets());
 ch.aprsConfigIndex=2; assert(!aprsChannelIsPackets());
 ch.aprsConfigIndex=3; assert(!aprsChannelIsPackets());
 ch.rxFreq=14480000; ch.aprsConfigIndex=0; assert(aprsChannelIsPackets());
 for (int i=0;i<100;i++) {
  cfg.flags=i%2;
  memset(&encoderData,0,sizeof encoderData);
  enqueueFlagOfLength(&encoderData,4);
  encoderData.crc=0xffff;
  enqueueHeader(&encoderData);
  enqueueString(&encoderData,i%2?":TA1TST   :ack42":"!4100.00N/02900.00E-Test");
  enqueueCRC(&encoderData);
  enqueueFlagOfLength(&encoderData,3);
  enableAudioAmp(2);
  assert(speaker);
  aprsStartBitStream();
  assert(!speaker && aprsTxProgress==APRS_TX_IN_PROGRESS);
  for(int n=0;n<lenBits;n++) {
   enableAudioAmp(1|(n%2?4:2));
   aprsBitStreamSender();
   assert(!speaker);
   assert(tone==(i%2?16000:12000) || tone==(i%2?18000:22000));
   putchar(tone==(i%2?16000:12000)?'0':'1');
   disableAudioAmp(1|4);
  }
  puts("");
  aprsBitStreamSender();
  assert(aprsTxProgress==APRS_TX_FINISHED && !speaker);
  aprsTxEnded();
  assert(!tone && !speaker);
  soundSetAprsTxMute(false);
  soundSetAprsRxMute(true);
  enableAudioAmp(2);
  assert(!speaker && getAudioAmpStatus()==2);
  enableAudioAmp(1); assert(speaker);
  disableAudioAmp(1); assert(!speaker);
  soundSetAprsRxMute(false); assert(speaker);
  disableAudioAmp(2); assert(!speaker);
 }
 fail=1;
 aprsStartBitStream();
 assert(aprsTxProgress==APRS_TX_FINISHED);
 return 0;
}
'''
source = out / 'aprs_gate.c'
source.write_text(c,encoding='utf8')
exe = out / 'aprs_gate.exe'
gcc = os.getenv('SIM_GCC', str(Path.home() / 'sim_tools/w64devkit/bin/gcc.exe') if os.name == 'nt' else 'gcc')
subprocess.run([gcc, '-O2', str(source), '-o', str(exe)],check=True)
frames = subprocess.check_output([exe],text=True).splitlines()
assert len(frames)==100
for i,line in enumerate(frames):
    bits = ''.join('1' if a==b else '0' for a,b in zip('0'+line,line))
    assert bits.startswith('01111110'*4) and bits.endswith('01111110'*3)
    data = bits[32:-24].replace('111110','11111')
    assert len(data)%8==0
    packet = bytes(int(data[j:j+8][::-1],2) for j in range(0,len(data),8))
    assert packet[14:16]==b'\x03\xf0'
    assert packet[16:-2]==(b':TA1TST   :ack42' if i%2 else b'!4100.00N/02900.00E-Test')
    crc=65535
    for b in packet:
        crc ^= b
        for _ in range(8):
            crc=(crc>>1) ^ (0x8408 if crc&1 else 0)
    assert crc==0xf0b8
print('PASS: 100 muted streams, 300/1200 baud tone selection, independent NRZI/AX.25 FCS, RX beep, unmute, settings round trip and channel selection')
