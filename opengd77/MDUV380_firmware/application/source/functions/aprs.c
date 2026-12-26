/*
 * Copyright (C) 2023-2024 Roger Clark, VK3KYY / G4KYF
 *                         Daniel Caujolle-Bert, F1RMB
 * Modifications Copyright (C) 2026 TA8BMO (see LICENSE-TA8BMO.txt)
 *
 *
 *
 * Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions
 * are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer
 *    in the documentation and/or other materials provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used to endorse or promote products derived
 *    from this software without specific prior written permission.
 *
 * 4. Use of this source code or binary releases for commercial purposes is strictly forbidden. This includes, without limitation,
 *    incorporation in a commercial product or incorporation into a product or project which allows commercial use.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 * HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
 * ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE
 * USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 */

#if !defined(PLATFORM_GD77S)

#include <ctype.h>
#include "user_interface/uiAbMode.h"
#include "main.h"
#include "functions/settings.h"
#include "user_interface/uiLocalisation.h"
#include "user_interface/uiUtilities.h"
#include "interfaces/clockManager.h"
#include "functions/rxPowerSaving.h"

#if defined(CPU_MK22FN512VLL12)
#include "fsl_ftm.h"
#else // CPU_MK22FN512VLL12
#if !defined(PLATFORM_MD9600)
#include "hardware/AT1846S.h"
#endif
#endif // CPU_MK22FN512VLL12
#include "functions/aprs.h"
#include "functions/aprsAuto.h"
#include "functions/aprsCall.h"
#include "functions/aprsDigi.h"
#include "functions/link.h"
#include "functions/toneFinder.h"
#include "usbd_def.h"
#include "functions/p25RxTest.h"
#include "functions/fiveToneDecode.h"
#include "functions/voiceRecorder.h"
#include "functions/sound.h"
#include "hardware/HR-C6000.h"
#include "functions/satellite.h"
#if defined(HAS_GPS)
#include "interfaces/gps.h"
#endif
#include "user_interface/menuSystem.h"

#if !defined(TWO_PI)
#define TWO_PI 6.283185307179586476925286766559
#endif

#if !defined(SQUARE)
#define SQUARE(a) ((a) * (a))
#endif


#define AX25_PACKET_BUFFER_SIZE        364U // the longest packet a digipeater passes on (APRS_DIGI_FRAME_MAX), its flags and every stuffed bit
// Flags sent ahead of the frame, after the APRS_XMIT_TX_DELAY settling time:
// 40 at 1200 baud is about 270ms, so with the delay the frame starts some 320ms
// after keying - about the 300ms most trackers use. 16 (about 160ms in all) was
// too short for a digipeater whose squelch or demodulator is slow to open: it
// missed the start of the frame, and with it the whole packet. The
// longest frame (an e-mail, 129 characters) still fits the buffer with worst-case
// bit stuffing, at about 237 bytes.
#define APRS_PREAMBLE_FLAGS            40U
#define SMART_BEACONING_SPEED_MIN       54U // more than 1km/h (0.5399568034557235 kn == 1km/h)
#define APRS_DESTINATION            "APOG77" // MAX 6 char (excluding terminator)
#define APRS_CONFIG_SATELLITE            0U
#define APRS_CONFIG_CHANNEL              1U
#define APRS_ANTI_COLLISION_MS_MAX    2000U
#define APRS_QSY_SETTLE_MS              40U // after changing frequency, before the receiver or transmitter is used
#define APRS_QSY_CLEAR_READS             2U // readings in a row without a signal before sending on a config's own frequency
#define APRS_QSY_RETRY_MS             5000U // found busy: wait this long, then twice, three and four times it
#define APRS_QSY_RETRY_MULT_MAX          4U
#define APRS_USE_COURSETO_FOR_BEARING     1

#define APRS_MESSAGE_JOBS                  4 // messages and acknowledgements looked after at a time
#define APRS_MESSAGE_INFO_MAX            112 // the longest message composed on the radio is 108 characters
#define APRS_MESSAGE_SENDS_MAX            4U // the first one included
#define APRS_MESSAGE_LIFE_MS         600000U // given up after this, for one that cannot be sent again
#define APRS_MESSAGE_ACK_LIFE_MS      30000U // an acknowledgement later than this is no use
#define APRS_MESSAGE_ACK_DELAY_MS      1000U // plus up to as much again: digipeaters repeat the message first
#define APRS_MESSAGE_ACK_HOLD_MS      10000U // copies of a message heard this soon after answering it are the same sending
#define APRS_MESSAGE_LATER_MS          2000U // cannot transmit just now: look again after this
#define APRS_MESSAGE_CLEAR_READS          3U // readings in a row without a signal before sending


#if defined(CPU_MK22FN512VLL12)
// On MK22, isnan macro has a bug, circumvent it
#undef isnan
#define isnan(x) (__builtin_isnan(x))

// On MK22, round() doesn't exist, __builtin_round() is also not functionnal
// from newlib-cygwin:
//    https://sourceware.org/git/gitweb.cgi?p=newlib-cygwin.git;a=blob;f=newlib/libm/common/s_round.c;hb=master
typedef union
{
		double value;
		struct
		{
				uint32_t lsw;
				uint32_t msw;
		} parts;
} ieee_double_shape_type;

#define EXTRACT_WORDS(ix0,ix1,d)         \
		do {                             \
			ieee_double_shape_type ew_u; \
			ew_u.value = (d);            \
			(ix0) = ew_u.parts.msw;      \
			(ix1) = ew_u.parts.lsw;      \
		} while (0)

#define INSERT_WORDS(d,ix0,ix1)          \
		do {                             \
			ieee_double_shape_type iw_u; \
			iw_u.parts.msw = (ix0);      \
			iw_u.parts.lsw = (ix1);      \
			(d) = iw_u.value;            \
		} while (0)

double round(double x)
{
	/* Most significant word, least significant word. */
	int32_t msw, exponent_less_1023;
	uint32_t lsw;

	EXTRACT_WORDS(msw, lsw, x);

	/* Extract exponent field. */
	exponent_less_1023 = ((msw & 0x7ff00000) >> 20) - 1023;

	if (exponent_less_1023 < 20)
	{
		if (exponent_less_1023 < 0)
		{
			msw &= 0x80000000;
			if (exponent_less_1023 == -1)
				/* Result is +1.0 or -1.0. */
				msw |= ((int32_t)1023 << 20);
			lsw = 0;
		}
		else
		{
			uint32_t exponent_mask = 0x000fffff >> exponent_less_1023;
			if ((msw & exponent_mask) == 0 && lsw == 0)
				/* x in an integral value. */
				return x;

			msw += 0x00080000 >> exponent_less_1023;
			msw &= ~exponent_mask;
			lsw = 0;
		}
	}
	else if (exponent_less_1023 > 51)
	{
		if (exponent_less_1023 == 1024)
			/* x is NaN or infinite. */
			return x + x;
		else
			return x;
	}
	else
	{
		uint32_t exponent_mask = 0xffffffff >> (exponent_less_1023 - 20);
		uint32_t tmp;

		if ((lsw & exponent_mask) == 0)
			/* x is an integral value. */
			return x;

		tmp = lsw + (1 << (51 - exponent_less_1023));
		if (tmp < lsw)
			msw += 1;
		lsw = tmp;

		lsw &= ~exponent_mask;
	}
	INSERT_WORDS(x, msw, lsw);

	return x;
}
#endif

typedef struct
{
	uint8_t                      packetBuffer[AX25_PACKET_BUFFER_SIZE];
	uint16_t                     packetBufferBitPosition;
	uint16_t                     bitStuffingCounter;
	uint16_t                     crc;
	bool                         currentBitNRZI;
	bool                         baudIs300;
} AX25Encoder_t;

// Beaconing

typedef struct
{
	double                       latitude;
	double                       longitude;
} aprsBeaconingCoordinates_t;

typedef struct
{
	uint32_t                     time; // ms
	uint16_t                     bearing; // hundredth degree
	uint16_t                     speed; // hundredth of knots
	aprsBeaconingCoordinates_t   coords;
} aprsBeaconingLocation_t;

typedef struct
{
	ticksTimer_t                 checkTimer;
	ticksTimer_t                 nextBeaconTimer;

#if defined(APRS_USE_COURSETO_FOR_BEARING)
	aprsBeaconingCoordinates_t   previousBearingPosition;
	uint16_t                     currentCourse;
#endif

	aprsBeaconingLocation_t      currentLocation;
	aprsBeaconingLocation_t      previousLocation;

	codeplugAPRS_Config_t        aprsConfig[APRS_CONFIG_CHANNEL + 1];

	double                       fixedLocationLat;
	double                       fixedLocationLon;

#if defined(RATE_MESSAGE_FEATURE)
	uint8_t                      rateMessageCount;
#endif

	bool                         triggerBeaconing;
	uint8_t                      decayMult; // 1 to 32

	bool                         hasDoneQSY; // on the config's own frequency, the channel still to be put back
	uint8_t                      qsyBusyCount; // tries in a row that found that frequency busy

	aprsBeaconingSettings_t      settings;
}  aprsBeaconingData_t;

aprsBeaconingData_t aprsBcnData =
{
	.checkTimer = { 0, 0 },
	.nextBeaconTimer = { 0, 0 },
#if defined(APRS_USE_COURSETO_FOR_BEARING)
	.previousBearingPosition = { 0.0, 0.0 },
	.currentCourse = 0U,
#endif
	.currentLocation = { .time = 0U, .coords = { .latitude = 0.0, .longitude = 0.0 }, .bearing = UINT16_MAX, .speed = 0U },
	.previousLocation = { .time = 0U, .coords = { .latitude = 0.0, .longitude = 0.0 }, .bearing = UINT16_MAX, .speed = 0U },
	.fixedLocationLat = NAN,
	.fixedLocationLon = NAN,
#if defined(RATE_MESSAGE_FEATURE)
	.rateMessageCount = 0,
#endif
	.triggerBeaconing = false,
	.decayMult = APRS_BEACON_DECAY_MULT_MIN,
	.settings =
	{
		.state = (APRS_BEACONING_STATE_LOCATION_FROM_CHANNEL | APRS_BEACONING_STATE_COMPRESSED_FORMAT) /* without Decay: 10 minutes became hours for who stays at home (GitHub #36) */,
		.mode = APRS_BEACONING_MODE_OFF,
		.initialInterval = APRS_BEACON_INITIAL_INTERVAL_DEFAULT, // Offset in initialIntervals[]
#if defined(RATE_MESSAGE_FEATURE)
		.messageInterval = APRS_BEACON_MESSAGE_INTERVAL_DEFAULT,
#endif
		.smart =
		{
			.slowRate = APRS_SMART_BEACON_SLOW_RATE_DEFAULT,
			.fastRate = APRS_SMART_BEACON_FAST_RATE_DEFAULT,
			.lowSpeed = APRS_SMART_BEACON_LOW_SPEED_DEFAULT,
			.highSpeed = APRS_SMART_BEACON_HIGH_SPEED_DEFAULT,
			.turnAngle = APRS_SMART_BEACON_TURN_ANGLE_DEFAULT,
			.turnSlope = APRS_SMART_BEACON_TURN_SLOPE_DEFAULT,
			.turnTime = APRS_SMART_BEACON_TURN_TIME_DEFAULT,
		}
	}
};

const uint16_t initialIntervalsInSecs[APRS_BEACON_INITIAL_INTERVAL_MAX + 1] = { 12, 30, 60, 120, 180, 300, 600, 1200, 1800, 3600 };

static char myCall[16];
static int lenBits = 0;
static volatile uint32_t lastTone;
static volatile int bitPos = 0;
static volatile uint8_t dataByte;
static AX25Encoder_t encoderData;
static codeplugAPRS_Config_t *aprsConfig;

volatile aprsSendProgress_t aprsTxProgress = APRS_TX_IDLE; // used in the ISR


typedef struct
{
	uint32_t     rxFreq; // the channel it belongs to: it is only sent, and answered, there
	uint32_t     txFreq;
	ticksTimer_t nextTimer;
	ticksTimer_t lifeTimer;
	bool         isAck;
	uint8_t      sends;
	char         to[10];
	char         id[6];
	char         info[APRS_MESSAGE_INFO_MAX];
} aprsMessageJob_t;

// Main RAM is full. Nothing here is cleared at power-on: aprsMessageJobsUsed says
// which are in use, one bit each.
__attribute__((section(".ccmnoload"))) static aprsMessageJob_t aprsMessageJobs[APRS_MESSAGE_JOBS];
static uint8_t aprsMessageJobsUsed = 0;
static uint8_t aprsMessageClearReads = 0;

// Automatic APRS (aprsAuto.c): what the radio goes back to after one
static struct
{
	bool          active;
	uint8_t       power;
	digModeKind_t mode;
	uint8_t       dstarDst;
} aprsAutoBack = { false, 0U, DIGMODE_NONE, 0U };
__attribute__((section(".ccmnoload"))) static codeplugAPRS_Config_t aprsAutoConfig; // written before each one
static void aprsAutoGoBack(void);

static bool aprsBeaconingStateEnabled(aprsBeaconingStates_t s);
static bool aprsBeaconingLocationIsValid(aprsBeaconingLocation_t *location);
static bool gpsFixIsValid(void);
static void enqueueCharNrzi(AX25Encoder_t *encoderData, uint8_t data, bool useBitStuffing);

static void enqueueBit(AX25Encoder_t *encoderData, bool data)
{
	// Never past the end of the buffer. Nothing the radio sends comes near it, but
	// a frame cut short is better than memory after the buffer overwritten.
	if (encoderData->packetBufferBitPosition >= (AX25_PACKET_BUFFER_SIZE * 8U))
	{
		return;
	}

	if (data)
	{
		encoderData->packetBuffer[encoderData->packetBufferBitPosition / 8U] |= 0x01 << (encoderData->packetBufferBitPosition % 8U);
	}
	encoderData->packetBufferBitPosition++;
}

static void updateCRC(AX25Encoder_t *encoderData, bool dataBit)
{
	uint16_t crcXorDataBit = (encoderData->crc ^ dataBit);

	encoderData->crc >>= 1;

	if (crcXorDataBit & 0x01)
	{
		encoderData->crc ^= 0x8408;
	}
}

static void enqueueCRC(AX25Encoder_t *encoderData)
{
	uint8_t crc_lo = (encoderData->crc ^ 0xff);
	uint8_t crc_hi = ((encoderData->crc >> 8) ^ 0xff);

	enqueueCharNrzi(encoderData, crc_lo, true);
	enqueueCharNrzi(encoderData, crc_hi, true);
}

static void enqueuePadOfLength(AX25Encoder_t *encoderData, uint32_t len)
{
	for (uint8_t j = 0; j < len; j++)
	{
		enqueueCharNrzi(encoderData, (' ' << 1), true);
	}
}

static void enqueueCharNrzi(AX25Encoder_t *encoderData, uint8_t data, bool useBitStuffing)
{
	bool currentBit;

	for (uint8_t i = 0; i < 8U; i++)
	{
		currentBit = (data & 0x01);

		updateCRC(encoderData, currentBit);

		if (currentBit)
		{
			enqueueBit(encoderData, encoderData->currentBitNRZI);
			encoderData->bitStuffingCounter++;

			if (useBitStuffing && (encoderData->bitStuffingCounter == 5))
			{
				encoderData->currentBitNRZI ^= 1;
				enqueueBit(encoderData, encoderData->currentBitNRZI);

				encoderData->bitStuffingCounter = 0U;
			}
		}
		else
		{
			encoderData->currentBitNRZI ^= 1;
			enqueueBit(encoderData, encoderData->currentBitNRZI);

			encoderData->bitStuffingCounter = 0U;
		}

		data >>= 1;
	}
}

static void enqueueString(AX25Encoder_t *encoderData, const char *str)
{
	uint8_t i = 0;

	while (str[i] != 0)
	{
		enqueueCharNrzi(encoderData, str[i], true);
		i++;
	};
}

static void enqueueFlagOfLength(AX25Encoder_t *encoderData, uint8_t len)
{
	for (uint8_t i = 0; i < len; i++)
	{
		enqueueCharNrzi(encoderData, 0x7E, false); // 0x7E flag
	}
}

static void enqueueHeader(AX25Encoder_t *encoderData)
{
	//int len = MIN(strlen(APRS_DESTINATION), 6U);

	for (uint32_t i = 0; i < strlen(APRS_DESTINATION); i++)
	{
		enqueueCharNrzi(encoderData, (APRS_DESTINATION[i] << 1), true);
	}

	//if (len < 6U)
	//{
	//	enqueuePadOfLength(encoderData, (6U - len));
	//}

	enqueueCharNrzi(encoderData, ('0' << 1), true);

	uint8_t len = MIN(strlen(myCall), 6U);

	for (uint8_t i = 0; i < len; i++)
	{
		enqueueCharNrzi(encoderData, (myCall[i] << 1), true);
	}

	if (len < 6U)
	{
		enqueuePadOfLength(encoderData, (6U - len));
	}

	// Without a path - a message from a channel that has no APRS config - the
	// sender is the last address. A path of six spaces is not a valid one.
	uint8_t numPaths = ((strlen(aprsConfig->paths[0].name) == 0) ? 0U : ((strlen(aprsConfig->paths[1].name) == 0) ? 1U : 2U));

	enqueueCharNrzi(encoderData, (((aprsConfig->senderSSID + '0') << 1) + ((numPaths == 0U) ? 1U : 0U)), true);

	for (uint8_t p = 0; p < numPaths; p++)
	{
		len = MIN(strlen(aprsConfig->paths[p].name), 6U);

		for (uint8_t i = 0; i < len; i++)
		{
			enqueueCharNrzi(encoderData, (aprsConfig->paths[p].name[i] << 1), true);
		}

		if (len < 6U)
		{
			enqueuePadOfLength(encoderData, (6U - len));
		}

		uint8_t isEnd = (p == (numPaths - 1)) ? 1U : 0U;

		enqueueCharNrzi(encoderData, (((aprsConfig->paths[p].SSID + '0') << 1) + isEnd), true);
	}

	enqueueCharNrzi(encoderData, 0x03, true);
	enqueueCharNrzi(encoderData, 0xF0, true);
}

static void enqueuePayload(AX25Encoder_t *encoderData, const char *latStr, const char *lonStr, const char *courseAndSpeed)
{
	static const uint8_t DT_POS = '!';

	uint8_t symbol = (aprsConfig->iconIndex + '!'); //'+'; // + = cross symbol. Y = yacht etc
	uint8_t symTable = ((aprsConfig->iconTable == 0) ? '/' : '\\'); //' = secondary table

	enqueueCharNrzi(encoderData, DT_POS, true);

	if (aprsBeaconingStateEnabled(APRS_BEACONING_STATE_COMPRESSED_FORMAT))
	{
		enqueueCharNrzi(encoderData, symTable, true);
		enqueueString(encoderData, latStr);
		enqueueString(encoderData, lonStr);
		enqueueCharNrzi(encoderData, symbol, true);
		enqueueString(encoderData, (courseAndSpeed ? courseAndSpeed : "  "));
		enqueueCharNrzi(encoderData, (courseAndSpeed ? (/*0x26 (Other)*/ 0x3E /* (RMC)*/ + '!') : '!'), true);
	}
	else
	{
		enqueueString(encoderData, latStr);
		enqueueCharNrzi(encoderData, symTable, true);
		enqueueString(encoderData, lonStr);
		enqueueCharNrzi(encoderData, symbol, true);

		if (courseAndSpeed != NULL)
		{
			enqueueString(encoderData, courseAndSpeed);
		}
	}

	// One that fills its field has no zero behind it, but the frequency
	for (uint32_t i = 0; (i < sizeof(aprsConfig->comment)) && (aprsConfig->comment[i] != 0); i++)
	{
		enqueueCharNrzi(encoderData, aprsConfig->comment[i], true);
	}
}

static void aprsTxEnded(void)
{
#if defined(CPU_MK22FN512VLL12)
	trxSelectVoiceChannel(AT1846_VOICE_CHANNEL_MIC);
	disableAudioAmp(AUDIO_AMP_MODE_RF);
#else // CPU_MK22FN512VLL12
#if defined(PLATFORM_MD9600)
	trxDTMFoff(true);
	trxSelectVoiceChannel(AT1846_VOICE_CHANNEL_MIC);
#else // PLATFORM_MD9600
	AT1846sWriteTone1Reg(0);

	disableAudioAmp(AUDIO_AMP_MODE_RF);
	trxSelectVoiceChannel(AT1846_VOICE_CHANNEL_MIC);
#endif // PLATFORM_MD9600
	HRC6000SetMic(true);
#endif // CPU_MK22FN512VLL12
}

static void aprsCompressLatitude(double lat, char *str)
{
	int latRes;
	int lat0, lat1, lat2, lat3;

	latRes = (int)round(380926.0 * (90.0 - lat));

	lat0 = (latRes / (91 * 91 * 91));
	latRes -= (lat0 * (91 * 91 * 91));

	lat1 = (latRes / (91 * 91));
	latRes -= (lat1 * (91 * 91));

	lat2 = (latRes / 91);
	latRes -= (lat2 * 91);

	lat3 = latRes;

	str[0] = (lat0 + '!');
	str[1] = (lat1 + '!');
	str[2] = (lat2 + '!');
	str[3] = (lat3 + '!');
	str[4] = 0;
}

static void aprsCompressLongitude(double lon, char *str)
{
	int lonRes;
	int lon0, lon1, lon2, lon3;

	lonRes = (int)round(190463.0 * (180.0 + lon));

	lon0 = (lonRes / (91 * 91 * 91));
	lonRes -= (lon0 * (91 * 91 * 91));

	lon1 = (lonRes / (91 * 91));
	lonRes -= (lon1 * (91 * 91));

	lon2 = (lonRes / 91);
	lonRes -= (lon2 * 91);

	lon3 = lonRes;

	str[0] = (lon0 + '!');
	str[1] = (lon1 + '!');
	str[2] = (lon2 + '!');
	str[3] = (lon3 + '!');
	str[4] = 0;
}

// Everything after a frame has been assembled: work out its length, choose the
// bit rate, hand the radio over to the tone generator and start the timer that
// clocks the bits out. Factored out of aprsSendPacket so that message frames can
// use the identical, already proven transmit path.
static void aprsStartBitStream(void)
{
	lenBits = encoderData.packetBufferBitPosition; // every bit, including a part-filled last byte
	bitPos = 0;
	lastTone = 0xFFFFFFFF;

#if defined(PLATFORM_MD9600)
	encoderData.baudIs300 = false;
#else // PLATFORM_MD9600
	encoderData.baudIs300 = ((aprsConfig->flags & 0x01) != 0);
#endif // PLATFORM_MD9600

#if defined(CPU_MK22FN512VLL12)
	ftm_config_t ftmInfo;
	FTM_GetDefaultConfig(&ftmInfo);
	ftmInfo.prescale = kFTM_Prescale_Divide_4;
	FTM_Init(FTM1, &ftmInfo);
	FTM_SetTimerPeriod(FTM1, USEC_TO_COUNT((!encoderData.baudIs300 ? 833U : 3333U), (CLOCK_GetFreq(kCLOCK_BusClk) / 4)));//use 2087U instead of 833 if in HS_RUN clock speed mode
	FTM_EnableInterrupts(FTM1, kFTM_TimeOverflowInterruptEnable);

	GPIO_PinWrite(GPIO_RX_audio_mux, Pin_RX_audio_mux, 1);
	enableAudioAmp(AUDIO_AMP_MODE_RF);

	AT1846sWriteTone1Reg(lastTone);
	trxSelectVoiceChannel(AT1846_VOICE_CHANNEL_TONE1);

	aprsTxProgress = APRS_TX_IN_PROGRESS;

	EnableIRQ(FTM1_IRQn);
	FTM_StartTimer(FTM1, kFTM_SystemClock);
#else // CPU_MK22FN512VLL12
	htim6.Instance = TIM6;
	htim6.Init.Prescaler = encoderData.baudIs300 ? 7 : 1; // 7 gives 300 baud. 1 gives 1200 baud
	htim6.Init.CounterMode = TIM_COUNTERMODE_UP;

#if defined(PLATFORM_MD9600)
	htim6.Init.Period = 15000;
#else // PLATFORM_MD9600
	htim6.Init.Period = 30000;
#endif // PLATFORM_MD9600

	htim6.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
	if (HAL_TIM_Base_Init(&htim6) != HAL_OK)
	{
		Error_Handler();
	}

	TIM_MasterConfigTypeDef sMasterConfig = { 0 };
	sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
	sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
	if (HAL_TIMEx_MasterConfigSynchronization(&htim6, &sMasterConfig) != HAL_OK)
	{
		Error_Handler();
	}

	HRC6000SetMic(false);

#if defined(PLATFORM_MD9600)
	uint32_t lastTone = 1;
	trxSetTone1(lastTone);
#else // PLATFORM_MD9600
	soundSetAprsTxMute(true);
	uint32_t lastTone = 0;
	AT1846sWriteTone1Reg(lastTone);
	trxSelectVoiceChannel(AT1846_VOICE_CHANNEL_TONE1);
#endif // PLATFORM_MD9600

	aprsTxProgress = APRS_TX_IN_PROGRESS;
	if (HAL_TIM_Base_Start_IT(&htim6) != HAL_OK)
		aprsTxProgress = APRS_TX_FINISHED;
#endif // CPU_MK22FN512VLL12
}

// Position masking: the middle of the square the position is in, 0.0005, 0.001,
// 0.005, 0.01, 0.05, 0.1, 0.5 or 1 degree wide. It used to send the corner nearest
// 0,0, always off the same way, and every other size was less than half of what
// it should be, so it hid less than was asked for.
static double aprsMaskCoordinate(double degrees, int ambiguity)
{
	static const uint16_t squaresPerDegree[] = { 2000, 1000, 200, 100, 20, 10, 2 };
	double squares = ((ambiguity <= 7) ? squaresPerDegree[ambiguity - 1] : 1);

	return ((floor(degrees * squares) + 0.5) / squares);
}

static bool aprsSendPacket(codeplugAPRS_Config_t *config, aprsBeaconingLocation_t *previousLocation, aprsBeaconingLocation_t *currentLocation)
{
	double lat;
	double lon;
	char latStr[16];
	char lonStr[16];
	char courseSpeedStr[16];
	bool courseAndSpeed = false;
	bool gpsAndLocationAreValid = (aprsBeaconingStateEnabled(APRS_BEACONING_STATE_LOCATION_FROM_GPS) && aprsBeaconingLocationIsValid(previousLocation) && aprsBeaconingLocationIsValid(currentLocation));

	aprsConfig = config;

	encoderData.bitStuffingCounter = 0;
	encoderData.currentBitNRZI = false; // clear
	memset(encoderData.packetBuffer, 0, AX25_PACKET_BUFFER_SIZE);
	encoderData.packetBufferBitPosition = 0;

	codeplugGetRadioName(myCall);
	aprsCallCut(myCall);

	int ambiguity = codeplugAPRSGetAmbiguity(aprsConfig);
	bool usePosition = (aprsConfig->flags & 0x02);

	if (usePosition)
	{
		uint32_t tmp1 = aprsConfig->latitude[2];
		tmp1 = (tmp1 << 8) + aprsConfig->latitude[1];
		tmp1 = (tmp1 << 8) + aprsConfig->latitude[0];

		lat = latLongFixed24ToDouble(tmp1);

		uint32_t tmp2 = aprsConfig->longitude[2];
		tmp2 = (tmp2 << 8) + aprsConfig->longitude[1];
		tmp2 = (tmp2 << 8) + aprsConfig->longitude[0];

		lon = latLongFixed24ToDouble(tmp2);
	}
	else
	{
		lat = currentLocation->coords.latitude;
		lon = currentLocation->coords.longitude;
	}

	// I used to refuse a zero position here, to keep "NN!!NN!!" (what 0,0
	// compresses to) off the network. Bad idea: with no GPS fix the position is
	// 0,0, the stock firmware happily sends it, and mine just stayed silent. I'd
	// rather it behave like stock, so that guard is gone. The real cure for
	// NN!!NN!! is a real position, not a silent radio.
	//
	// 0,0 is nobody's position though, and this one had me scratching my head. My beacons
	// were reaching the igate (TB8ATA-8 heard them fine, qAR and all) but I never
	// showed up on aprs.fi, and I blamed the igate. It was the position: the fixed
	// one in the APRS settings was left at zero, and aprs.fi quietly drops a 0,0
	// position. So now the best real position the radio has goes out instead - the
	// GPS's if it has a fix right now, otherwise the last one it saved (only ever
	// from a fix, or typed in) - and only if it has none at all does 0,0 still go.
	if ((fabs(lat) < 1E-6) && (fabs(lon) < 1E-6))
	{
#if defined(HAS_GPS)
		if (gpsFixIsValid())
		{
			lat = gpsData.LatitudeHiRes;
			lon = gpsData.LongitudeHiRes;
		}
		else
#endif
		if (nonVolatileSettings.locationLat != SETTINGS_UNITIALISED_LOCATION_LAT)
		{
			lat = latLongFixed32ToDouble(nonVolatileSettings.locationLat);
			lon = latLongFixed32ToDouble(nonVolatileSettings.locationLon);
		}
	}

	if (ambiguity != 0)
	{
		lat = aprsMaskCoordinate(lat, ambiguity);
		lon = aprsMaskCoordinate(lon, ambiguity);
	}

	if (aprsBeaconingStateEnabled(APRS_BEACONING_STATE_COMPRESSED_FORMAT))
	{
		aprsCompressLatitude(lat, latStr);
		aprsCompressLongitude(lon, lonStr);

		if (gpsAndLocationAreValid)
		{
			// Altitude ?

			if (currentLocation->speed > 0)
			{
				int iSpeed = (int)(currentLocation->speed * 1E-2);
				int iCourse = (int)(currentLocation->bearing * 1E-2);
				int c; // speed
				int s; // course

				// Course
				c = (iCourse / 4);

				if (c < 0)
				{
					c += 90;
				}

				if (c >= 90)
				{
					c -= 90;
				}

				c += '!';

				// Speed
				s = (int)round(log(iSpeed + 1.0) / log(1.08));
				s += '!';

				courseSpeedStr[0] = c;
				courseSpeedStr[1] = s;
				courseSpeedStr[2] = 0;
				courseAndSpeed = true;
			}

		}
	}
	else
	{
		// Rounded as a whole. Rounding the hundredths by themselves turned 12.996
		// minutes into "12.100", one character too long, and nobody could read it.
		int latHundredths = (int)round(fabs(lat) * 6000.0); // hundredths of a minute
		int lonHundredths = (int)round(fabs(lon) * 6000.0);

		snprintf(latStr, 16, "%02d%02d.%02d%c", (latHundredths / 6000), ((latHundredths / 100) % 60), (latHundredths % 100), ((lat >= 0) ? 'N' : 'S'));
		snprintf(lonStr, 16, "%03d%02d.%02d%c", (lonHundredths / 6000), ((lonHundredths / 100) % 60), (lonHundredths % 100), ((lon >= 0) ? 'E' : 'W'));

		if (gpsAndLocationAreValid)
		{
			// Altitude ?

			if (currentLocation->speed > 0)
			{
				snprintf(courseSpeedStr, 16, "%03u/%03u", (uint16_t)(currentLocation->bearing * 1E-2), (uint16_t)(currentLocation->speed * 1E-2));
				courseAndSpeed = true;
			}
		}
	}

	enqueueFlagOfLength(&encoderData, APRS_PREAMBLE_FLAGS);

	encoderData.crc = 0xFFFF; // Initialise CRC now, after data has been sent as CRC does is only for data bytes
	enqueueHeader(&encoderData);
	enqueuePayload(&encoderData, latStr, lonStr, (courseAndSpeed ? courseSpeedStr : NULL));
	enqueueCRC(&encoderData);
	enqueueFlagOfLength(&encoderData, 3U);

	aprsStartBitStream();

	return true;
}

// The current channel's APRS config, whether or not the beacon is in use. A
// channel without one gets an empty one: no SSID and no path.
static bool aprsMessageLoadConfig(void)
{
	codeplugAPRS_Config_t *config = &aprsBcnData.aprsConfig[APRS_CONFIG_CHANNEL];

	if (codeplugAPRSGetDataForIndex(currentChannelData->aprsConfigIndex, config))
	{
		return true;
	}

	memset(config, 0x00, sizeof(codeplugAPRS_Config_t));
	return false;
}

// Sends an arbitrary APRS information field: a message, or the acknowledgement
// of one. The frame is identical to a beacon apart from what goes after the
// header, so everything here reuses the beacon's own encoder and transmit path
// rather than repeating it.
//
// The SSID and the path come from the channel's APRS config. That is read here,
// as the beacon only loads it when it is switched on: with the beacon off a
// message went out without its SSID and path, or with another channel's.
//
// The radio is keyed here and left transmitting; aprsBeaconingTxStateTick(),
// which the main loop already calls, sees the bit stream finish and unkeys. Do
// not add a second teardown - that state machine owns it.
bool aprsSendInfoField(const char *info)
{
	uint32_t m;

	if ((info == NULL) || (info[0] == 0) || (aprsTxProgress != APRS_TX_IDLE) ||
			trxTransmissionEnabled || trxIsTransmitting ||
			(trxGetMode() != RADIO_MODE_ANALOG) ||
			(codeplugChannelGetFlag(currentChannelData, CHANNEL_FLAG_RX_ONLY) != 0) ||
			(trxMayTransmit(currentChannelData->txFreq) == false))
	{
		return false;
	}

	aprsMessageLoadConfig();
	aprsConfig = &aprsBcnData.aprsConfig[APRS_CONFIG_CHANNEL];

	codeplugGetRadioName(myCall);
	aprsCallCut(myCall);

	encoderData.bitStuffingCounter = 0;
	encoderData.currentBitNRZI = false;
	memset(encoderData.packetBuffer, 0, AX25_PACKET_BUFFER_SIZE);
	encoderData.packetBufferBitPosition = 0;

	// Hand the codec back before keying. The receive decoders hold it while the
	// squelch is open, and transmit needs it for the microphone path; waiting for
	// their own tick to notice is too late, because the settling delay below runs
	// first and blocks this task.
	fiveToneDecodeReleaseCapture();

	LedWrite(LED_GREEN, 0);
	LedWrite(LED_RED, 1);
	HRC6000ClearIsWakingState();
	trxIsTransmitting = true;
	trxSetTX(); // sets trxTransmissionEnabled itself

	m = ticksGetMillis();
	while ((ticksGetMillis() - m) < APRS_XMIT_TX_DELAY)
	{
		vTaskDelay((1 / portTICK_PERIOD_MS));
	}

	enqueueFlagOfLength(&encoderData, APRS_PREAMBLE_FLAGS);
	encoderData.crc = 0xFFFF; // only covers the data, so start it after the flags
	enqueueHeader(&encoderData);
	enqueueString(&encoderData, info);
	enqueueCRC(&encoderData);
	enqueueFlagOfLength(&encoderData, 3U);

	aprsStartBitStream();
	return true;
}

void aprsBitStreamSender(void)
{
	uint32_t newTone;

	if (aprsTxProgress != APRS_TX_IN_PROGRESS)
	{
		return;
	}

	// Every bit of the frame goes out, the closing flags included. This used to
	// count whole bytes and stop as the last one was loaded, so that byte - and any
	// part-filled one after it, bit stuffing rarely leaves a whole number - never
	// went. Of the three closing flags only about one made it to the air, and a
	// receiver that missed the end threw the whole packet away. For a long time
	// all I heard back from the city digis was the odd short beep; this may well
	// have been part of it. Stopping only here, a full bit period after the
	// last bit was set, lets that last bit play out.
	if (bitPos >= lenBits)
	{
//		AT1846SWriteTone1Reg(0);
		// just stop the ISR and flag that the data has been sent.

#if defined(CPU_MK22FN512VLL12)
		FTM_StopTimer(FTM1);
		DisableIRQ(FTM1_IRQn);
#else // CPU_MK22FN512VLL12
		HAL_TIM_Base_Stop_IT(&htim6);
#endif // CPU_MK22FN512VLL12

		aprsTxProgress = APRS_TX_FINISHED;			// Tell the foreground we've finished, so it can do the speaker and other stuff
		return;
	}

	if ((bitPos % 8) == 0)
	{
		dataByte = encoderData.packetBuffer[bitPos / 8];
	}

#if defined(CPU_MK22FN512VLL12)
	newTone = (encoderData.baudIs300 ? 16000 : 12000) + ((dataByte & 0x01) ? (encoderData.baudIs300 ? 2000 : 10000) : 0);

	if (newTone != lastTone)
	{
		AT1846sWriteTone1Reg(newTone);
	}
#else // CPU_MK22FN512VLL12
#if defined(PLATFORM_MD9600)
	newTone = 1200 + ((dataByte & 0x01) ? 1000 : 0);
	if (newTone != lastTone)
	{
		int tval = (newTone * 65536) / 32000;												//calculate the value required to generate this tone
		uint8_t tH = (tval >> 8) & 0xFF;
		uint8_t tL = tval & 0xFF;
		SPI0WritePageRegByteExtended(0x01, 0x11B, tH);// Set  DTMF tone osc 1 to frequency of the required tone
		SPI0WritePageRegByteExtended(0x01, 0x11A, tL);


		SPI0WritePageRegByteExtended(0x01, 0x123, tH);// Set  DTMF tone osc 2 to frequency of the required tone
		SPI0WritePageRegByteExtended(0x01, 0x122, tL);
		lastTone = newTone;
	}
#else // PLATFORM_MD9600
	newTone = (encoderData.baudIs300 ? 16000 : 12000) + ((dataByte & 0x01) ? (encoderData.baudIs300 ? 2000 : 10000) : 0);
	if (newTone != lastTone)
	{
		AT1846sWriteTone1Reg(newTone);
		lastTone = newTone;
	}
#endif // PLATFORM_MD9600
#endif // CPU_MK22FN512VLL12

	dataByte >>= 1;
	bitPos++;
}

#if defined(CPU_MK22FN512VLL12)
void FTM1_IRQHandler(void)
{
    /* Clear interrupt flag.*/
    FTM_ClearStatusFlags(FTM1, kFTM_TimeOverflowFlag);
	aprsBitStreamSender();
    __DSB();
}

#endif // CPU_MK22FN512VLL12

//
// *****************
// *** Beaconing ***
// *****************
//
// Aknowlegments:
//     - SmartBeaconing™ is a beaconing algorithm invented by Tony Arnerich KD7TA and Steve Bragg KA9MVA.
//     - largely inspired by https://github.com/erstec/APRS-ESP/blob/master/src/smartBeaconing.cpp from Ernest Stepanov LY3PH.
//

static bool aprsBeaconingStateEnabled(aprsBeaconingStates_t s)
{
	return ((aprsBcnData.settings.state & s) == s);
}

// Returns true if the bit value has changed.
static bool aprsBeaconingStateSetEnable(aprsBeaconingStates_t s, bool enabled)
{
	if ((s & (APRS_BEACONING_STATE_LOCATION_FROM_CHANNEL | APRS_BEACONING_STATE_LOCATION_FROM_GPS)) != 0)
	{
		return false;
	}

	bool ret = (((aprsBcnData.settings.state & s) != 0) != enabled);

	if (enabled)
	{
		aprsBcnData.settings.state |= s;
	}
	else
	{
		aprsBcnData.settings.state &= ~s;
	}

	return ret;
}

static bool gpsPVTIsValid(void)
{
#if defined(HAS_GPS)
	if (nonVolatileSettings.gps > GPS_MODE_OFF)
	{
		return ((gpsData.Status & (GPS_STATUS_HAS_FIX | GPS_STATUS_HAS_POSITION | GPS_STATUS_HAS_SPEED | GPS_STATUS_HAS_TIME)) == (GPS_STATUS_HAS_FIX | GPS_STATUS_HAS_POSITION | GPS_STATUS_HAS_SPEED | GPS_STATUS_HAS_TIME));
	}
#endif

	return false;
}

static bool gpsFixIsValid(void)
{
#if defined(HAS_GPS)
	if (nonVolatileSettings.gps > GPS_MODE_OFF)
	{
		return ((gpsData.Status & GPS_STATUS_HAS_FIX) == GPS_STATUS_HAS_FIX);
	}
#endif

	return false;
}

static void aprsBeaconingInvalidateLocation(aprsBeaconingLocation_t *location)
{
	location->bearing = UINT16_MAX;
	location->coords.latitude = location->coords.longitude = 0.0;
	location->speed = 0U;
	location->time = 0U;
}

static bool aprsBeaconingLocationIsValid(aprsBeaconingLocation_t *location)
{
	return (location->bearing != UINT16_MAX);
}

static bool aprsBeaconingCurrentPositionIsValid(void)
{
	return ((aprsBeaconingStateEnabled(APRS_BEACONING_STATE_LOCATION_FROM_GPS) && (nonVolatileSettings.locationLat != SETTINGS_UNITIALISED_LOCATION_LAT)) ||
			(aprsBeaconingStateEnabled(APRS_BEACONING_STATE_LOCATION_FROM_CHANNEL) && ((isnan(aprsBcnData.fixedLocationLat) == 0) && (isnan(aprsBcnData.fixedLocationLon) == 0))));
}

static double aprsGetFixedPositionLatitude(void)
{
	double lat = 0.0;

	if (isnan(aprsBcnData.fixedLocationLat) == 0)
	{
		return aprsBcnData.fixedLocationLat;
	}
	else
	{
		if (aprsBeaconingStateEnabled(APRS_BEACONING_STATE_HAS_APRS_CONFIG))
		{
			if (aprsBcnData.aprsConfig[APRS_CONFIG_CHANNEL].flags & 0x02)
			{
				uint32_t tLat = aprsBcnData.aprsConfig[APRS_CONFIG_CHANNEL].latitude[2];
				tLat = (tLat << 8) + aprsBcnData.aprsConfig[APRS_CONFIG_CHANNEL].latitude[1];
				tLat = (tLat << 8) + aprsBcnData.aprsConfig[APRS_CONFIG_CHANNEL].latitude[0];

				aprsBcnData.fixedLocationLat = latLongFixed24ToDouble(tLat);

				return aprsBcnData.fixedLocationLat;
			}
		}

		// Returns NAN if no position is valid, not even the one stored in the settings.
		if (nonVolatileSettings.locationLat == SETTINGS_UNITIALISED_LOCATION_LAT)
		{
			return NAN;
		}
		else
		{
			aprsBcnData.fixedLocationLat = lat = latLongFixed32ToDouble(nonVolatileSettings.locationLat);
		}
	}

	return lat;
}

static double aprsGetFixedPositionLongitude(void)
{
	double lon = 0.0;

	if (isnan(aprsBcnData.fixedLocationLon) == 0)
	{
		return aprsBcnData.fixedLocationLon;
	}
	else
	{
		if (aprsBeaconingStateEnabled(APRS_BEACONING_STATE_HAS_APRS_CONFIG))
		{
			if (aprsBcnData.aprsConfig[APRS_CONFIG_CHANNEL].flags & 0x02)
			{
				uint32_t tLon = aprsBcnData.aprsConfig[APRS_CONFIG_CHANNEL].longitude[2];
				tLon = (tLon << 8) + aprsBcnData.aprsConfig[APRS_CONFIG_CHANNEL].longitude[1];
				tLon = (tLon << 8) + aprsBcnData.aprsConfig[APRS_CONFIG_CHANNEL].longitude[0];

				aprsBcnData.fixedLocationLon = latLongFixed24ToDouble(tLon);

				return aprsBcnData.fixedLocationLon;
			}
		}

		if (nonVolatileSettings.locationLat == SETTINGS_UNITIALISED_LOCATION_LAT)
		{
			return NAN;
		}
		else
		{
			aprsBcnData.fixedLocationLon = lon = latLongFixed32ToDouble(nonVolatileSettings.locationLon);
		}
	}

	return lon;
}

static double aprsGetBearingAngleDiff(double a, double b)
{
	double delta = fmod(fabs(a - b), 360.0);

	return (delta <= 180.0 ? delta : (360.0 - delta));
}

static double DistanceBetweenTwoCoords(double lat1, double lon1, double lat2, double lon2)
{
	// returns distance in meters between two positions, both specified
	// as signed decimal-degrees latitude and longitude. Uses great-circle
	// distance computation for hypothetical sphere of radius 6372795 meters.
	// Because Earth is no exact sphere, rounding errors may be up to 0.5%.
	// Courtesy of Maarten Lamers
	double delta = ((lon1 - lon2) * DEG_TO_RAD);
	double sdlon = sin(delta);
	double cdlon = cos(delta);
	lat1 = (lat1 * DEG_TO_RAD);
	lat2 = (lat2 * DEG_TO_RAD);
	double slat1 = sin(lat1);
	double clat1 = cos(lat1);
	double slat2 = sin(lat2);
	double clat2 = cos(lat2);
	delta = (clat1 * slat2) - (slat1 * clat2 * cdlon);
	delta = SQUARE(delta);
	delta += SQUARE(clat2 * sdlon);
	delta = sqrt(delta);
	double denom = (slat1 * slat2) + (clat1 * clat2 * cdlon);
	delta = atan2(delta, denom);

	return (delta * 6372795);
}

#if defined(APRS_USE_COURSETO_FOR_BEARING)

static double courseTo(double lat1, double lon1, double lat2, double lon2)
{
	// returns course in degrees (North=0, West=270) from position 1 to position 2,
	// both specified as signed decimal-degrees latitude and longitude.
	// Because Earth is no exact sphere, calculated course may be off by a tiny fraction.
	// Courtesy of Maarten Lamers
	double dlon = ((lon2 - lon1) * DEG_TO_RAD);
	lat1 = (lat1 * DEG_TO_RAD);
	lat2 = (lat2 * DEG_TO_RAD);
	double a1 = sin(dlon) * cos(lat2);
	double a2 = sin(lat1) * cos(lat2) * cos(dlon);
	a2 = cos(lat1) * sin(lat2) - a2;
	a2 = atan2(a1, a2);

	if (a2 < 0.0)
	{
		a2 += TWO_PI;
	}

	return (a2 * RAD_TO_DEG);
}

uint16_t aprsBeaconingGetBearing(void)
{
	if (DistanceBetweenTwoCoords(aprsBcnData.previousBearingPosition.latitude, aprsBcnData.previousBearingPosition.longitude,
			aprsBcnData.currentLocation.coords.latitude, aprsBcnData.currentLocation.coords.longitude) > 2.0)
	{
		aprsBcnData.currentCourse = (uint16_t)(courseTo(aprsBcnData.previousBearingPosition.latitude, aprsBcnData.previousBearingPosition.longitude,
				aprsBcnData.currentLocation.coords.latitude, aprsBcnData.currentLocation.coords.longitude) * 1E2);

		memcpy(&aprsBcnData.previousBearingPosition, &aprsBcnData.currentLocation.coords, sizeof(aprsBeaconingCoordinates_t));
	}

	return aprsBcnData.currentCourse;
}
#endif // APRS_USE_COURSETO_FOR_BEARING

static bool aprsSmartBeaconingCornerPegging(double *currentSpeedMPS, uint32_t *timeDiff)
{
	*currentSpeedMPS = ((aprsBcnData.currentLocation.speed * 1E-2) * MPS_PER_KNOT);
	*timeDiff = (aprsBcnData.currentLocation.time - aprsBcnData.previousLocation.time);

	if (aprsBcnData.currentLocation.speed > SMART_BEACONING_SPEED_MIN)
	{
		if (aprsBeaconingLocationIsValid(&aprsBcnData.currentLocation) == false)
		{
			return false;
		}

		// if last bearing unknown, deploy turn_time
		if (aprsBeaconingLocationIsValid(&aprsBcnData.previousLocation) == false)
		{
			return ((*timeDiff / MILLISECS_PER_SEC) >= aprsBcnData.settings.smart.turnTime);
		}

		double turnDiff = aprsGetBearingAngleDiff((aprsBcnData.currentLocation.bearing * 1E-2), (aprsBcnData.previousLocation.bearing * 1E-2));
		double turnThreshold = MIN(120.0, ((aprsBcnData.settings.smart.turnAngle * 1.0) + ((aprsBcnData.settings.smart.turnSlope * 10.0) / (*currentSpeedMPS * MPS_TO_MPH))));

		return (((*timeDiff / MILLISECS_PER_SEC) >= ((uint32_t)aprsBcnData.settings.smart.turnTime)) && (turnDiff > turnThreshold));
	}

	return false;
}

static double aprsSmartBeaconingGetMaxSpeed(double currentSpeedMPS, uint32_t timeDiff)
{
    double dist = DistanceBetweenTwoCoords(aprsBcnData.currentLocation.coords.latitude, aprsBcnData.currentLocation.coords.longitude, aprsBcnData.previousLocation.coords.latitude, aprsBcnData.previousLocation.coords.longitude);

    return MAX(MAX((dist / (timeDiff / MILLISECS_PER_SEC)), currentSpeedMPS), ((aprsBcnData.previousLocation.speed * 1E-2) * MPS_PER_KNOT));
}

static uint32_t aprsSmartBeaconingSpeedRate(double speedMPS)
{
	int32_t slowRate = (aprsBcnData.settings.smart.slowRate * 60); // min => s
	int32_t fastRate = aprsBcnData.settings.smart.fastRate; // s
	double lowSpeed = (aprsBcnData.settings.smart.lowSpeed * MPS_PER_KMPH); // => m/s
	double highSpeed = (aprsBcnData.settings.smart.highSpeed * MPS_PER_KMPH); // => m/s

	if (speedMPS <= lowSpeed)
	{
		return slowRate;
	}
	else if (speedMPS >= highSpeed)
	{
		return fastRate;
	}

	return (uint32_t)(fastRate + (slowRate - fastRate) * (highSpeed - speedMPS) / (highSpeed - lowSpeed));
}

static bool aprsSmartBeaconingCheck(void)
{
	double currentSpeedMPS;
	uint32_t timeDiff;

	if ((aprsBeaconingLocationIsValid(&aprsBcnData.previousLocation) == false) || aprsSmartBeaconingCornerPegging(&currentSpeedMPS, &timeDiff))
	{
		return true;
	}

	uint32_t speedRate = aprsSmartBeaconingSpeedRate(aprsSmartBeaconingGetMaxSpeed(currentSpeedMPS, timeDiff));

	// timediff in seconds.
	if ((timeDiff / MILLISECS_PER_SEC) >= speedRate)
	{
		return true;
	}

	return false;
}

static void aprsBeaconingDecayTick(bool reset)
{
	if ((aprsBcnData.settings.mode != APRS_BEACONING_MODE_SMART_BEACONING) && aprsBeaconingStateEnabled(APRS_BEACONING_STATE_DECAY_ALGO_ENABLED))
	{
		if (reset)
		{
			aprsBcnData.decayMult = APRS_BEACON_DECAY_MULT_MIN;
		}
		else if (aprsBcnData.decayMult < APRS_BEACON_DECAY_MULT_MAX)
		{
			aprsBcnData.decayMult *= APRS_BEACON_DECAY_MULT_STEP;
		}
	}
}

// Puts the radio back on its channel after a beacon on the config's own
// frequency. Does nothing if it never left. The order is the one the channel
// and VFO screens load a channel in.
static void aprsBeaconingRestoreChannel(void)
{
	if (aprsBcnData.hasDoneQSY == false)
	{
		return;
	}

	aprsBcnData.hasDoneQSY = false;

	// The hotspot and the CPS run the radio themselves, and are not to be disturbed.
	if ((menuSystemGetCurrentMenuNumber() != UI_HOTSPOT_MODE) && (trxGetMode() != RADIO_MODE_NONE))
	{
		bool isDigital = (currentChannelData->chMode == RADIO_MODE_DIGITAL);
		bool forceDMO = (isDigital && (codeplugChannelGetFlag(currentChannelData, CHANNEL_FLAG_FORCE_DMO) != 0));
		bool isReversed = uiDataGlobal.reverseRepeaterVFO;
		uint32_t rxFreq;
		uint32_t txFreq;

		if (menuSystemGetRootMenuNumber() == UI_CHANNEL_MODE)
		{
			isReversed = uiDataGlobal.reverseRepeaterChannel;
			forceDMO = (forceDMO || (isDigital && isReversed));
		}

		rxFreq = (isReversed ? currentChannelData->txFreq : currentChannelData->rxFreq);
		txFreq = (isReversed ? currentChannelData->rxFreq : currentChannelData->txFreq);

		if ((menuSystemGetRootMenuNumber() == UI_CHANNEL_MODE) && uiDataGlobal.talkaround)
		{
			txFreq = rxFreq;
		}

		trxSetFrequency(rxFreq, txFreq, (forceDMO ? DMR_MODE_DMO : DMR_MODE_AUTO));
		trxSetModeAndBandwidth(currentChannelData->chMode, (codeplugChannelGetFlag(currentChannelData, CHANNEL_FLAG_BW_25K) != 0));

		if (isDigital == false)
		{
			trxSetRxCSS(RADIO_DEVICE_PRIMARY, currentChannelData->rxTone);
		}

		vTaskDelay((APRS_QSY_SETTLE_MS / portTICK_PERIOD_MS));

		if (isDigital)
		{
			HRC6000ResetTimeSlotDetection();
			HRC6000ClearActiveDMRID();
		}
	}

	uiDataGlobal.displayQSOState = QSO_DISPLAY_DEFAULT_SCREEN;
}

static void aprsBeaconingTxStateTick(void)
{
	switch(aprsTxProgress)
	{
		case APRS_TX_IDLE:
		case APRS_TX_IN_PROGRESS:
			break;

		case APRS_TX_FINISHED:
			aprsTxEnded();// foreground parts of APRS send finished
			// deliberate fall through
		case APRS_TX_TERMINATE:
			trxTransmissionEnabled = false;
			// In analog mode. Stop transmitting immediately
			LedWrite(LED_RED, 0);
#if defined(HAS_GPS)
			if (nonVolatileSettings.gps > GPS_MODE_OFF)
			{
				gpsDataInputStartStop(true);
			}
#endif
			// Need to wrap this in Task Critical to avoid bus contention on the I2C bus.
			trxSetRxCSS(RADIO_DEVICE_PRIMARY, ((aprsBcnData.hasDoneQSY || aprsToolIsAway()) ? CODEPLUG_CSS_TONE_NONE : currentChannelData->rxTone));
			trxActivateRx(true);
			trxIsTransmitting = false;
			PTTToggledDown = false;

#if !defined(CPU_MK22FN512VLL12) && !defined(PLATFORM_MD9600)
			soundSetAprsTxMute(false);
#endif
			aprsTxProgress = APRS_TX_WAIT_PTT_OFF;
			break;

		case APRS_TX_WAIT_PTT_OFF:
			// The channel back at once, PTT or not: the main loop does not read the buttons before this is IDLE again, and a PTT
			// waited for here was never seen let go (the radio had to be switched off). One still held down makes no event
			aprsBeaconingRestoreChannel();
			aprsAutoGoBack();
			aprsTxProgress = APRS_TX_IDLE;

			if (aprsBcnData.settings.mode == APRS_BEACONING_MODE_MANUAL)
			{
				uiDataGlobal.displayQSOState = QSO_DISPLAY_DEFAULT_SCREEN;
			}
			break;
	}
}

void aprsBeaconingInit(void)
{
	aprsBcnData.decayMult = APRS_BEACON_DECAY_MULT_MIN;
	aprsBeaconingStateSetEnable(APRS_BEACONING_STATE_ENABLED, false);
	aprsBeaconingStateSetEnable(APRS_BEACONING_STATE_HAS_GPS_FIX, false);
}

void aprsBeaconingStart(void)
{
	if (aprsBcnData.settings.mode != APRS_BEACONING_MODE_OFF)
	{
		aprsBeaconingResetTimers();
		aprsBeaconingInvalidateLocation(&aprsBcnData.currentLocation);
		aprsBeaconingStateSetEnable(APRS_BEACONING_STATE_ENABLED, true);
		aprsBeaconingStateSetEnable(APRS_BEACONING_STATE_HAS_GPS_FIX, false);
	}
}

void aprsBeaconingStop(void)
{
	if (aprsBcnData.settings.mode != APRS_BEACONING_MODE_OFF)
	{
		if (aprsTxProgress != APRS_TX_IDLE)
		{
#if !defined(CPU_MK22FN512VLL12)
			if (aprsTxProgress == APRS_TX_IN_PROGRESS)
				HAL_TIM_Base_Stop_IT(&htim6);
#endif
			aprsTxProgress = APRS_TX_FINISHED;
			aprsBeaconingTxStateTick();
		}

		aprsBeaconingStateSetEnable(APRS_BEACONING_STATE_ENABLED, false);
		ticksTimerReset(&aprsBcnData.checkTimer);
	}
}

void aprsBeaconingResetTimers(void)
{
	if ((uiDataGlobal.Scan.active == false) && (aprsBcnData.settings.mode != APRS_BEACONING_MODE_OFF))
	{
		uint8_t APRSConfigIndex = currentChannelData->aprsConfigIndex;
		bool    hasAPRSCfg = false;

#if defined(RATE_MESSAGE_FEATURE)
		aprsBcnData.rateMessageCount = 0;
#endif
		aprsBcnData.decayMult = APRS_BEACON_DECAY_MULT_MIN;
		aprsBcnData.qsyBusyCount = 0U;

		aprsBeaconingInvalidateLocation(&aprsBcnData.previousLocation);
		aprsBeaconingInvalidateFixedPosition();

		ticksTimerStart(&aprsBcnData.checkTimer, MILLISECS_PER_SEC); // 1s timer
		ticksTimerReset(&aprsBcnData.nextBeaconTimer);

		if (APRSConfigIndex != 0)
		{
			if (codeplugAPRSGetDataForIndex(APRSConfigIndex, &aprsBcnData.aprsConfig[APRS_CONFIG_CHANNEL]))
			{
				hasAPRSCfg = true;
			}
		}

		aprsBeaconingStateSetEnable(APRS_BEACONING_STATE_HAS_APRS_CONFIG, hasAPRSCfg);
	}

	if (aprsBeaconingStateEnabled(APRS_BEACONING_STATE_HAS_APRS_SATELLITE_CONFIG))
	{
		aprsBeaconingStateSetEnable(APRS_BEACONING_STATE_HAS_APRS_SATELLITE_CONFIG, false);
	}
}

void aprsBeaconingPrepareSatelliteConfig(void)
{
	bool hasAprsConfig = false;
	int APRSConfigIndex = codeplugAPRSGetIndexOfName(currentActiveSatellite->name);

	if (APRSConfigIndex != 0)
	{
		if (codeplugAPRSGetDataForIndex(APRSConfigIndex, &aprsBcnData.aprsConfig[APRS_CONFIG_SATELLITE]))
		{
			hasAprsConfig = true;
		}
	}
	else
	{
		if (satelliteDataNative[uiDataGlobal.SatelliteAndAlarmData.currentSatellite].AdditionalData[0] != 0)
		{
			aprsBcnData.aprsConfig[APRS_CONFIG_SATELLITE].senderSSID = 7U;
			aprsBcnData.aprsConfig[APRS_CONFIG_SATELLITE].comment[0] = 0U;
			aprsBcnData.aprsConfig[APRS_CONFIG_SATELLITE].iconTable = 0U;
			aprsBcnData.aprsConfig[APRS_CONFIG_SATELLITE].iconIndex = ('0' - '!');

			memcpy(aprsBcnData.aprsConfig[APRS_CONFIG_SATELLITE].paths[0].name, &satelliteDataNative[uiDataGlobal.SatelliteAndAlarmData.currentSatellite].AdditionalData[0], 6U);
			aprsBcnData.aprsConfig[APRS_CONFIG_SATELLITE].paths[0].SSID = satelliteDataNative[uiDataGlobal.SatelliteAndAlarmData.currentSatellite].AdditionalData[6] - '0';
			memcpy(aprsBcnData.aprsConfig[APRS_CONFIG_SATELLITE].paths[1].name, &satelliteDataNative[uiDataGlobal.SatelliteAndAlarmData.currentSatellite].AdditionalData[7], 6U);
			aprsBcnData.aprsConfig[APRS_CONFIG_SATELLITE].paths[1].SSID = satelliteDataNative[uiDataGlobal.SatelliteAndAlarmData.currentSatellite].AdditionalData[13] - '0';

			hasAprsConfig = true;
		}
	}

	aprsBeaconingStateSetEnable(APRS_BEACONING_STATE_HAS_APRS_SATELLITE_CONFIG, hasAprsConfig);

	// Ensure to get fixed position updated, when entering the Satellite
	// screen, as aprsBeaconingTick() could invalidate it when Satellite screen
	// isn't running.
	if (hasAprsConfig)
	{
		(void)aprsGetFixedPositionLatitude();
		(void)aprsGetFixedPositionLongitude();
	}
}

void aprsBeaconingInvalidateFixedPosition(void)
{
	aprsBcnData.fixedLocationLat = aprsBcnData.fixedLocationLon = NAN;
}

bool aprsBeaconingIsSuspended(void)
{
	return ((aprsBcnData.settings.mode != APRS_BEACONING_MODE_OFF) && (aprsBeaconingStateEnabled(APRS_BEACONING_STATE_ENABLED) == false));
}

void aprsBeaconingSetSuspend(bool suspend)
{
	if (aprsBcnData.settings.mode != APRS_BEACONING_MODE_OFF)
	{
		if (suspend)
		{
			aprsBeaconingStateSetEnable(APRS_BEACONING_STATE_ENABLED, false);
		}
		else
		{
			if (aprsBeaconingStateEnabled(APRS_BEACONING_STATE_ENABLED) == false)
			{
				//aprsBcnData.decayMult = APRS_BEACON_DECAY_MULT_MIN;
				aprsBcnData.qsyBusyCount = 0U;
				ticksTimerStart(&aprsBcnData.checkTimer, MILLISECS_PER_SEC); // 1s timer
				aprsBeaconingStateSetEnable(APRS_BEACONING_STATE_ENABLED, true);
			}
		}
	}
}

void aprsBeaconingToggles(void)
{
	if (aprsBcnData.settings.mode != APRS_BEACONING_MODE_OFF)
	{
		char buf[SCREEN_LINE_BUFFER_SIZE];
		bool running = aprsBeaconingStateEnabled(APRS_BEACONING_STATE_ENABLED);

		aprsBeaconingSetSuspend(running);

		snprintf(buf, SCREEN_LINE_BUFFER_SIZE, "%s: %s", LANG7("Kanal APRS", "Ch. APRS", "APRS canal", "APRS \352\340\355.", "Kanal-APRS", "APRS canal", "APRS canal", "APRS kan.", "APRS can."), (running ? currentLanguage->off : currentLanguage->on));
		uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, 1000, buf, false);
	}
}

bool aprsBeaconingManualReady(void)
{
	return ((aprsBcnData.settings.mode == APRS_BEACONING_MODE_MANUAL) && aprsBeaconingStateEnabled(APRS_BEACONING_STATE_ENABLED) &&
			aprsBeaconingStateEnabled(APRS_BEACONING_STATE_HAS_APRS_CONFIG) && (uiDataGlobal.Scan.active == false) && (digModeEngineIsOn() == false) && (uiAbSelectedIsDigital() == false) &&
			((trxGetMode() == RADIO_MODE_ANALOG) ||
					((trxGetMode() == RADIO_MODE_DIGITAL) && (codeplugAPRSGetTxFrequency(&aprsBcnData.aprsConfig[APRS_CONFIG_CHANNEL]) != 0U))));
}

bool aprsBeaconingIsPeriodic(void)
{
	return ((aprsBcnData.settings.mode >= APRS_BEACONING_MODE_PTT) && aprsBeaconingStateEnabled(APRS_BEACONING_STATE_HAS_APRS_CONFIG));
}

aprsBeaconingMode_t aprsBeaconingGetMode(void)
{
	return aprsBcnData.settings.mode;
}

// Is somebody being heard on the channel? A squelch set fully open says so all the time: then the frequency itself is asked
static bool aprsChannelIsHeard(void)
{
	if ((LedRead(LED_GREEN) == 0) && ((getAudioAmpStatus() & AUDIO_AMP_MODE_RF) == 0))
	{
		return false;
	}

	uint8_t sql = ((currentChannelData->sql != 0U) ? currentChannelData->sql : nonVolatileSettings.squelchDefaults[currentRadioDevice->trxCurrentBand[TRX_RX_FREQ_BAND]]);

	return (((trxGetMode() == RADIO_MODE_ANALOG) && (sql <= 1U)) ? trxFrequencyIsBusy() : true);
}

// Returns true if the beacon has been sent.
bool aprsBeaconingSendBeacon(bool fromSatScreen)
{
	// A config can have a frequency of its own. The radio then goes there for the
	// beacon, in FM and without tones, and comes back when it has been sent, so
	// the channel can be a DMR one. In PTT mode the beacon rides on the end of an
	// over, and from the satellite screen on the satellite's uplink: both stay
	// where they are.
	uint32_t qsyFrequency = (((fromSatScreen == false) && (aprsBcnData.settings.mode != APRS_BEACONING_MODE_PTT) &&
			aprsBeaconingStateEnabled(APRS_BEACONING_STATE_HAS_APRS_CONFIG)) ?
					codeplugAPRSGetTxFrequency(&aprsBcnData.aprsConfig[APRS_CONFIG_CHANNEL]) : 0U);
	uint32_t txFrequency = ((qsyFrequency != 0U) ? qsyFrequency : currentChannelData->txFreq);

	if (uiDataGlobal.Scan.active || digModeEngineIsOn() || uiAbSelectedIsDigital() || // All Mode: the P25, C4FM, NXDN, M17 or D-STAR receiver has the C6000
			((trxGetMode() != RADIO_MODE_ANALOG) && ((trxGetMode() != RADIO_MODE_DIGITAL) || (qsyFrequency == 0U))) ||
			((trxGetMode() == RADIO_MODE_DIGITAL) && ((slotState != DMR_STATE_IDLE) || trxTransmissionEnabled)) || // not in the middle of an over
			((fromSatScreen == false) && ((aprsBcnData.settings.mode == APRS_BEACONING_MODE_OFF) || (aprsBeaconingStateEnabled(APRS_BEACONING_STATE_ENABLED) == false)))
			|| (aprsTxProgress != APRS_TX_IDLE)
	)
	{
		return false;
	}

	// Ignore PTT rate when in satellite mode.
	if ((fromSatScreen == false) && (aprsBcnData.settings.mode == APRS_BEACONING_MODE_PTT))
	{
		if ((ticksTimerHasExpired(&aprsBcnData.nextBeaconTimer) == false)
				|| (aprsBeaconingStateEnabled(APRS_BEACONING_STATE_HAS_APRS_CONFIG) == false))
		{
			return false;
		}
	}

	/// Build and Send beacon Here
#if defined(RATE_MESSAGE_FEATURE)
	if (((aprsBcnData.rateMessageCount % aprsBcnData.settings.messageInterval) == 0))
	{

	}
#endif

	bool anyManualMode = (fromSatScreen || (aprsBcnData.settings.mode == APRS_BEACONING_MODE_PTT) || (aprsBcnData.settings.mode == APRS_BEACONING_MODE_MANUAL));

	// check config validity
	if (anyManualMode)
	{
		char buffer[SCREEN_LINE_BUFFER_SIZE];
		bool configIsValid = ((fromSatScreen && aprsBeaconingStateEnabled(APRS_BEACONING_STATE_HAS_APRS_SATELLITE_CONFIG)) ||
				((fromSatScreen == false) && aprsBeaconingStateEnabled(APRS_BEACONING_STATE_HAS_APRS_CONFIG)));
		bool positionIsValid = aprsBeaconingCurrentPositionIsValid();

		snprintf(buffer, SCREEN_LINE_BUFFER_SIZE, "%s%c",
				((configIsValid && positionIsValid) ? "APRS Tx" : (positionIsValid ? currentLanguage->APRS : currentLanguage->location)),
				((configIsValid && positionIsValid) ? '\0' : '?'));

		if (configIsValid && positionIsValid)
		{
			//DISPLAY_Y_POS_TX_TIMER
			int16_t yPos = (fromSatScreen ? DISPLAY_Y_POS_CONTACT : DISPLAY_Y_POS_TX_TIMER);
			ucFont_t font = (fromSatScreen ? FONT_SIZE_3 : FONT_SIZE_4);
			int16_t fontHeight = (fromSatScreen ? FONT_SIZE_3_HEIGHT : FONT_SIZE_4_HEIGHT);
#if ! defined(HAS_COLOURS)
			int16_t tBorder = (fromSatScreen ? 0 : 6);
			int16_t bBorder = (fromSatScreen ? -1 : 12);
#endif

			displayThemeApply(THEME_ITEM_FG_TX_COUNTER, THEME_ITEM_BG);
#if defined(HAS_COLOURS)
			displayFillRect(0, yPos, DISPLAY_SIZE_X, fontHeight, true);
#else
			displayFillRect(0, (yPos + tBorder), DISPLAY_SIZE_X, (fontHeight - bBorder), true);
#endif
			displayPrintCentered(yPos, buffer, font);
			displayThemeResetToDefault();
			displayRender();
		}
		else
		{
			uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, 1500, buffer, true);
			soundSetMelody(MELODY_ERROR_BEEP);
			return false;
		}
	}

	if (fromSatScreen == false)
	{
		// toggle xmit
		switch (aprsBcnData.settings.mode)
		{
			case APRS_BEACONING_MODE_MANUAL:
			case APRS_BEACONING_MODE_AUTO:
			case APRS_BEACONING_MODE_SMART_BEACONING:
				if ((txFrequency != 0) &&
						((qsyFrequency != 0U) ? (trxGetBandFromFrequency(qsyFrequency) != FREQUENCY_OUT_OF_BAND) :
								(codeplugChannelGetFlag(currentChannelData, CHANNEL_FLAG_RX_ONLY) == 0)) &&
						(((qsyFrequency != 0U) ? trxCheckFrequencyInAmateurBand(txFrequency) : trxMayTransmit(txFrequency))
#if defined(PLATFORM_MD9600)
								|| (codeplugChannelGetFlag(currentChannelData, CHANNEL_FLAG_OUT_OF_BAND) != 0)
#endif
				) && aprsBeaconingStateEnabled(APRS_BEACONING_STATE_HAS_APRS_CONFIG))
				{
					// A beacon of its own accord never waits here, and never leaves somebody who is being heard: another look in a
					// second (aprsBeaconingTick). It stood still for two seconds out of three, keys and PTT with it, until the talk
					// was over. The one asked for by hand is waited for, below
					if ((aprsBcnData.settings.mode != APRS_BEACONING_MODE_MANUAL) && aprsChannelIsHeard())
					{
						return false;
					}

					rxPowerSavingSetState(ECOPHASE_POWERSAVE_INACTIVE);

#if defined(HAS_GPS)
					if (nonVolatileSettings.gps > GPS_MODE_OFF)
					{
						gpsDataInputStartStop(false);
					}
#endif

					watchdogRun(false);

					// Avoid collision.
					uint32_t waitingForXmit = (APRS_ANTI_COLLISION_MS_MAX / RSSI_NOISE_SAMPLE_PERIOD_PIT);

					if (qsyFrequency != 0U)
					{
						uint32_t clearReads = 0U;

						fiveToneDecodeReleaseCapture(); // the receive decoders let go of the codec before the mode changes

						aprsBcnData.hasDoneQSY = true;
						radioSetTRxDevice(RADIO_DEVICE_PRIMARY);
						trxSetFrequency(qsyFrequency, qsyFrequency, DMR_MODE_AUTO);
						trxSetModeAndBandwidth(RADIO_MODE_ANALOG, false);
						trxSetRxCSS(RADIO_DEVICE_PRIMARY, CODEPLUG_CSS_TONE_NONE);
						trxSetTxCSS(CODEPLUG_CSS_TONE_NONE);
						trxTerminateCheckAnalogSquelch(RADIO_DEVICE_PRIMARY); // what the squelch knew was about the channel
						LedWrite(LED_GREEN, 0);

						vTaskDelay((APRS_QSY_SETTLE_MS / portTICK_PERIOD_MS));

						while ((waitingForXmit > 0U) && (clearReads < APRS_QSY_CLEAR_READS))
						{
							clearReads = (trxFrequencyIsBusy() ? 0U : (clearReads + 1U));
							vTaskDelay((RSSI_NOISE_SAMPLE_PERIOD_PIT / portTICK_PERIOD_MS));
							waitingForXmit--;
						}
					}
					else
					{
						while((waitingForXmit > 0) && (LedRead(LED_GREEN) || ((getAudioAmpStatus() & AUDIO_AMP_MODE_RF) != 0)))
						{
							vTaskDelay((RSSI_NOISE_SAMPLE_PERIOD_PIT / portTICK_PERIOD_MS));
							waitingForXmit--;
							trxCheckAnalogSquelch();
						}
					}

					watchdogRun(true);

					if (waitingForXmit == 0U)
					{
#if defined(HAS_GPS)
						if (nonVolatileSettings.gps > GPS_MODE_OFF)
						{
							gpsDataInputStartStop(true);
						}
#endif
						if (qsyFrequency != 0U)
						{
							aprsBeaconingRestoreChannel();

							if (aprsBcnData.qsyBusyCount < APRS_QSY_RETRY_MULT_MAX)
							{
								aprsBcnData.qsyBusyCount++;
							}
						}
						return false;
					}

					aprsBcnData.qsyBusyCount = 0U;

					LedWrite(LED_GREEN, 0);
					LedWrite(LED_RED, 1);

					HRC6000ClearIsWakingState();
					trxSetTX();

					// TX Delay;
					uint32_t m = ticksGetMillis();
					while((ticksGetMillis() - m) < APRS_XMIT_TX_DELAY)
					{
						vTaskDelay((1 / portTICK_PERIOD_MS));
					}
				}
				else
				{
					return false;
				}
				break;

			default:
				break;

		}
	}

	aprsSendPacket(&aprsBcnData.aprsConfig[(fromSatScreen ? APRS_CONFIG_SATELLITE : APRS_CONFIG_CHANNEL)], &aprsBcnData.previousLocation, &aprsBcnData.currentLocation);

#if defined(RATE_MESSAGE_FEATURE)
	aprsBcnData.rateMessageCount = (aprsBcnData.rateMessageCount + 1) % aprsBcnData.settings.messageInterval;
#endif

	if (anyManualMode)
	{
		if (aprsBcnData.settings.mode == APRS_BEACONING_MODE_PTT)
		{
			ticksTimerStart(&aprsBcnData.nextBeaconTimer, (initialIntervalsInSecs[aprsBcnData.settings.initialInterval] * MILLISECS_PER_SEC));
		}

		memcpy(&aprsBcnData.previousLocation, &aprsBcnData.currentLocation, sizeof(aprsBeaconingLocation_t));
	}

	return true;
}

void aprsBeaconingUpdateConfigurationFromSystemSettings(void)
{
	// Unpack
	aprsBcnData.settings.mode            = ((nonVolatileSettings.aprsBeaconingSettingsPart1[0] >> 29) & 0x7);
	aprsBcnData.settings.smart.lowSpeed  = ((nonVolatileSettings.aprsBeaconingSettingsPart1[0] >> 24) & 0x1F);
	aprsBcnData.settings.smart.fastRate  = ((nonVolatileSettings.aprsBeaconingSettingsPart1[0] >> 16) & 0xFF);
	aprsBcnData.settings.smart.turnSlope = ((nonVolatileSettings.aprsBeaconingSettingsPart1[0] >> 8) & 0xFF);
	aprsBcnData.settings.smart.turnTime  =  (nonVolatileSettings.aprsBeaconingSettingsPart1[0] & 0xFF);

	uint8_t messageInterval = 0;

	messageInterval                      = (((nonVolatileSettings.aprsBeaconingSettingsPart1[1] >> 21) & 0x1F) + APRS_BEACON_MESSAGE_INTERVAL_MIN);
	aprsBcnData.settings.smart.slowRate  = ((nonVolatileSettings.aprsBeaconingSettingsPart1[1] >> 14) & 0x7F);
	aprsBcnData.settings.smart.highSpeed = ((nonVolatileSettings.aprsBeaconingSettingsPart1[1] >> 7) & 0x7F);
	aprsBcnData.settings.smart.turnAngle =  (nonVolatileSettings.aprsBeaconingSettingsPart1[1] & 0x7F);

#if defined(RATE_MESSAGE_FEATURE)
	aprsBcnData.settings.messageInterval = messageInterval;
#else
	(void)messageInterval;
#endif

	aprsBcnData.settings.state = ((nonVolatileSettings.aprsBeaconingSettingsPart2 >> 4) & 0xFF);
	// Part1[1] uses bits 0..25 for the previous settings. Part2's upper
	// nibble is reserved for the old NXDN correction.
	aprsBcnData.settings.silentRx = (nonVolatileSettings.aprsBeaconingSettingsPart1[1] & (1U << 26)) != 0;
	aprsBcnData.settings.popup = ((nonVolatileSettings.aprsBeaconingSettingsPart1[1] >> 27) & 0x3); // never set before
	aprsBcnData.settings.initialInterval = (nonVolatileSettings.aprsBeaconingSettingsPart2 & 0xF);
}

void aprsBeaconingUpdateSystemSettingsFromConfiguration(void)
{
	uint8_t messageInterval = APRS_BEACON_MESSAGE_INTERVAL_MIN;
	uint16_t v16;
	uint32_t v32;

	// Pack
	v32 = (((aprsBcnData.settings.mode & 0x7) << 29) | ((aprsBcnData.settings.smart.lowSpeed & 0x1F) << 24) |
			(aprsBcnData.settings.smart.fastRate << 16) | (aprsBcnData.settings.smart.turnSlope << 8) |
			aprsBcnData.settings.smart.turnTime);

	settingsSet(nonVolatileSettings.aprsBeaconingSettingsPart1[0], v32);

#if defined(RATE_MESSAGE_FEATURE)
	messageInterval = (aprsBcnData.settings.messageInterval - APRS_BEACON_MESSAGE_INTERVAL_MIN);
#endif

	v32 = (((uint32_t) (aprsBcnData.settings.popup & 0x3) << 27) | (aprsBcnData.settings.silentRx ? (1U << 26) : 0U) | ((messageInterval & 0x1F) << 21) | ((aprsBcnData.settings.smart.slowRate & 0x7F) << 14) |
			((aprsBcnData.settings.smart.highSpeed & 0x7F) << 7) | (aprsBcnData.settings.smart.turnAngle & 0x7F));

	v32 |= (nonVolatileSettings.aprsBeaconingSettingsPart1[1] & SETTINGS_NO_HOLIDAY_SCREEN); // not of APRS (settings.h)

	settingsSet(nonVolatileSettings.aprsBeaconingSettingsPart1[1], v32);

	// The top four bits are where All Mode v2.0.3 and older kept the NXDN transmit frequency correction: kept for a radio
	// that has not set it since (digModes.c digmOldTxFrq)
	v16 = (((aprsBcnData.settings.state & 0xFF) << 4) | (aprsBcnData.settings.initialInterval & 0xF) |
			(nonVolatileSettings.aprsBeaconingSettingsPart2 & 0xF000));

	settingsSet(nonVolatileSettings.aprsBeaconingSettingsPart2, v16);
}

void aprsBeaconingGetSettings(aprsBeaconingSettings_t *dest)
{
	memcpy(dest, &aprsBcnData.settings, sizeof(aprsBeaconingSettings_t));
}

void aprsBeaconingSetSettings(aprsBeaconingSettings_t *src)
{
	if (memcmp(src, &aprsBcnData.settings, sizeof(aprsBeaconingSettings_t)) != 0)
	{
		aprsBeaconingStop();
		memcpy(&aprsBcnData.settings, src, sizeof(aprsBeaconingSettings_t));
		aprsBeaconingUpdateSystemSettingsFromConfiguration();
		aprsBeaconingStart();
	}
}

// Is the channel tuned to packets rather than speech? The frequencies below are
// APRS ones around the world that are not used for speech elsewhere. Any other is
// recognised when the channel's APRS config has it as its TX frequency.
bool aprsSilentRxEnabled(void)
{
	return aprsBcnData.settings.silentRx;
}

aprsPopup_t aprsPopupSetting(void)
{
	return (aprsPopup_t) aprsBcnData.settings.popup;
}

// 0: speech. 1: a channel with an APRS config that sends on the channel's own frequency: packets may come in, but it
// can be a speech channel as well. 2: an APRS frequency, or the config's own TX frequency: packets only.
static uint8_t aprsChannelPacketKind(void)
{
	static const uint32_t knownFrequencies[] = { 14480000U, 14439000U, 14464000U, 14466000U, 14457500U, 14462000U, 14493000U };
	static bool validConfig;
	static uint32_t configFrequency = 0U;
	static ticksTimer_t readTimer = { 0, 0 };
	static uint8_t configIndex = 0U;

	if (currentChannelData == NULL)
	{
		return 0U;
	}

	for (size_t i = 0; i < (sizeof(knownFrequencies) / sizeof(knownFrequencies[0])); i++)
	{
		if (currentChannelData->rxFreq == knownFrequencies[i])
		{
			return 2U;
		}
	}

	if (currentChannelData->aprsConfigIndex == 0U)
	{
		return 0U;
	}

	// The config is in the flash chip, and this is asked on every turn of the main loop.
	if ((configIndex != currentChannelData->aprsConfigIndex) || ticksTimerHasExpired(&readTimer))
	{
		codeplugAPRS_Config_t config;

		configIndex = currentChannelData->aprsConfigIndex;
		validConfig = codeplugAPRSGetDataForIndex(configIndex, &config);
		configFrequency = validConfig ? codeplugAPRSGetTxFrequency(&config) : 0U;
		ticksTimerStart(&readTimer, (2U * MILLISECS_PER_SEC));
	}

	// A valid profile using the channel frequency is also a packet channel.
	// Otherwise the FM recorder takes the shared decoder arena.
	if (validConfig == false)
	{
		return 0U;
	}
	return ((configFrequency == currentChannelData->rxFreq) ? 2U : ((configFrequency == 0U) ? 1U : 0U));
}

bool aprsChannelIsPackets(void)
{
	return (aprsChannelPacketKind() != 0U);
}

// Silent APRS receive keeps the speaker shut on packet-only channels. A speech channel that only has an APRS config
// (beacons on its own frequency) stays audible: muting it silenced speech, in A/B too (GitHub #33).
bool aprsChannelIsPacketsOnly(void)
{
	return (aprsChannelPacketKind() == 2U);
}

// The same station, whatever the SSID: a message typed without one is answered
// with it.
static bool aprsMessageSameStation(const char *a, const char *b)
{
	while ((*a != 0) && (*a != '-') && (toupper((unsigned char) *a) == toupper((unsigned char) *b)))
	{
		a++;
		b++;
	}

	return (((*a == 0) || (*a == '-')) && ((*b == 0) || (*b == '-')));
}

static bool aprsMessageJobIsUsed(int i)
{
	return ((aprsMessageJobsUsed & (1U << i)) != 0);
}

static void aprsMessageJobFree(int i)
{
	aprsMessageJobsUsed &= (uint8_t) ~(1U << i);
}

// A place for a new one. When all are taken a message makes room by dropping the
// one sent most often, or an acknowledgement; a new acknowledgement does not, as
// the sender will repeat the message anyway.
static aprsMessageJob_t *aprsMessageJobNew(bool isAck, const char *to, const char *id, uint32_t lifeMs)
{
	int slot = -1;

	for (int i = 0; i < APRS_MESSAGE_JOBS; i++)
	{
		if (aprsMessageJobIsUsed(i) == false)
		{
			slot = i;
			break;
		}
	}

	if (slot < 0)
	{
		if (isAck)
		{
			return NULL;
		}

		slot = 0;
		for (int i = 1; i < APRS_MESSAGE_JOBS; i++)
		{
			if ((aprsMessageJobs[slot].isAck == false) &&
					(aprsMessageJobs[i].isAck || (aprsMessageJobs[i].sends > aprsMessageJobs[slot].sends)))
			{
				slot = i;
			}
		}
	}

	aprsMessageJob_t *job = &aprsMessageJobs[slot];

	memset(job, 0, sizeof(aprsMessageJob_t));
	job->rxFreq = currentChannelData->rxFreq;
	job->txFreq = currentChannelData->txFreq;
	job->isAck = isAck;
	snprintf(job->to, sizeof(job->to), "%s", to);
	snprintf(job->id, sizeof(job->id), "%s", id);
	ticksTimerStart(&job->lifeTimer, lifeMs);
	aprsMessageJobsUsed |= (uint8_t) (1U << slot);

	return job;
}

static void aprsMessageNotify(const char *what, const char *call, const int16_t *melody)
{
	char note[20];

	snprintf(note, sizeof(note), "%s %s", what, call);
	displayLightTrigger(false);
	uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, 4000, note, true);
	soundSetMelody(melody);
}

static void aprsMessageNotifyFailed(const char *call)
{
	aprsMessageNotify(LANG7("Onay yok", "No ack", "Sin ACK", "\xCD\xE5\xF2 \xEE\xF2\xE2.", "Ohne ACK", "Sans ACK", "Sem ACK", "Brak potw.", "Nessun ack"), call, MELODY_NACK_BEEP);
}

void aprsMessageTrack(const char *info)
{
	const char *id = strrchr(info, '{');
	char to[10];
	int n = 0;

	if ((id == NULL) || (strlen(info) >= APRS_MESSAGE_INFO_MAX))
	{
		return;
	}

	while ((n < 9) && (info[n + 1] != ' '))
	{
		to[n] = info[n + 1];
		n++;
	}
	to[n] = 0;

	aprsMessageJob_t *job = aprsMessageJobNew(false, to, (id + 1), APRS_MESSAGE_LIFE_MS);

	strcpy(job->info, info);
	job->sends = 1U;
	ticksTimerStart(&job->nextTimer, (30U * MILLISECS_PER_SEC));
}

void aprsMessageReceived(const char *from, const char *addressee, const char *id)
{
	char call[16];
	char own[20];

	// Nobody is to be answered while scanning or on a satellite, nor for a
	// message without an identifier.
	if ((id[0] == 0) || uiDataGlobal.Scan.active || (aprsMessageLoadConfig() == false))
	{
		return;
	}

	// Only the station it is addressed to, SSID and all: another radio with the
	// same callsign may be the one that should answer.
	codeplugGetRadioName(call);
	aprsCallCut(call);

	if (aprsBcnData.aprsConfig[APRS_CONFIG_CHANNEL].senderSSID != 0)
	{
		snprintf(own, sizeof(own), "%s-%u", call, (unsigned int) aprsBcnData.aprsConfig[APRS_CONFIG_CHANNEL].senderSSID);
	}
	else
	{
		snprintf(own, sizeof(own), "%s", call);
	}

	if (strcasecmp(own, addressee) != 0)
	{
		return;
	}

	for (int i = 0; i < APRS_MESSAGE_JOBS; i++)
	{
		if (aprsMessageJobIsUsed(i) && aprsMessageJobs[i].isAck &&
				(strcmp(aprsMessageJobs[i].to, from) == 0) && (strcmp(aprsMessageJobs[i].id, id) == 0))
		{
			return; // a digipeater's copy of one that is being answered
		}
	}

	aprsMessageJob_t *job = aprsMessageJobNew(true, from, id, APRS_MESSAGE_ACK_LIFE_MS);

	if (job != NULL)
	{
		snprintf(job->info, sizeof(job->info), ":%-9.9s:ack%s", job->to, job->id);
		ticksTimerStart(&job->nextTimer, (APRS_MESSAGE_ACK_DELAY_MS + (ticksGetMillis() % APRS_MESSAGE_ACK_DELAY_MS)));
	}
}

bool aprsMessageAcknowledged(const char *from, const char *id, bool refused)
{
	for (int i = 0; i < APRS_MESSAGE_JOBS; i++)
	{
		aprsMessageJob_t *job = &aprsMessageJobs[i];
		size_t idLen = (aprsMessageJobIsUsed(i) ? strlen(job->id) : 0U);

		// After the identifier comes padding, or a '}' and what newer software adds.
		if ((idLen != 0U) && (job->isAck == false) && (strncmp(job->id, id, idLen) == 0) &&
				((id[idLen] == 0) || (id[idLen] == ' ') || (id[idLen] == '}')) && aprsMessageSameStation(job->to, from))
		{
			aprsMessageJobFree(i);

			if (refused)
			{
				aprsMessageNotifyFailed(from);
			}
			else
			{
				aprsMessageNotify(LANG7("Ula\x96t\x93", "Delivered", "Entregado", "\xC4\xEE\xF8\xEB\xEE", "Erhalten", "Remis", "Entregue", "Dostarczono", "Consegnato"), from, MELODY_ACK_BEEP);
			}
			return true;
		}
	}

	return false;
}

bool aprsMessageIsWaiting(void)
{
	return (aprsMessageJobsUsed != 0U);
}

// Sends what is due: an acknowledgement once, a message again and again until it
// is acknowledged, 30s, 60s and 120s apart.
// The rule of automatic APRS (aprsAutoBlocked) for what else goes out by itself, the channel's beacon and the messages'
// repeats and answers: nothing while a computer is on the cable, but for the link. Said once each time it is plugged in
static bool aprsCableHolds(void)
{
	static bool told = false;
	bool holds = (aprsAutoBlocked() == APRS_AUTO_BLOCK_CABLE);

	if (holds && (told == false))
	{
		aprsAutoHandResult(APRS_HAND_CABLE);
	}
	told = holds;
	return holds;
}

static void aprsMessageTick(uiEvent_t *ev, int currentMenu)
{
	for (int i = 0; i < APRS_MESSAGE_JOBS; i++)
	{
		aprsMessageJob_t *job = &aprsMessageJobs[i];

		if ((aprsMessageJobIsUsed(i) == false) || (ticksTimerHasExpired(&job->nextTimer) == false))
		{
			continue;
		}

		if ((job->isAck && (job->sends != 0U)) || (job->sends >= APRS_MESSAGE_SENDS_MAX) || ticksTimerHasExpired(&job->lifeTimer))
		{
			aprsMessageJobFree(i);

			if (job->isAck == false)
			{
				aprsMessageNotifyFailed(job->to);
			}
			return;
		}

		// Never where something else has the radio, and only on the channel the
		// message belongs to: the other station is listening there.
		if (trxTransmissionEnabled || trxIsTransmitting || ((ev->buttons & BUTTON_PTT) != 0) || uiDataGlobal.Scan.active ||
				(trxGetMode() != RADIO_MODE_ANALOG) || voiceRecorderIsPlaying() || soundMelodyIsPlaying() ||
				(currentMenu == UI_CPS) || (currentMenu == UI_CHANNEL_ZONE) || (currentMenu == UI_MORSE) || (currentMenu == UI_MORSE_TRAIN) ||
				(currentChannelData->rxFreq != job->rxFreq) || (currentChannelData->txFreq != job->txFreq))
		{
			ticksTimerStart(&job->nextTimer, APRS_MESSAGE_LATER_MS);
			return;
		}

		rxPowerSavingSetState(ECOPHASE_POWERSAVE_INACTIVE);

		if (aprsCableHolds())
		{
			ticksTimerStart(&job->nextTimer, APRS_MESSAGE_LATER_MS);
			return;
		}

		// The default squelch decides whether the channel is busy, so that one held
		// open by hand does not stop the answer.
		if (trxFrequencyIsBusy())
		{
			aprsMessageClearReads = 0U;
			ticksTimerStart(&job->nextTimer, (APRS_QSY_SETTLE_MS + (ticksGetMillis() % 250U)));
			return;
		}

		if (++aprsMessageClearReads < APRS_MESSAGE_CLEAR_READS)
		{
			return;
		}
		aprsMessageClearReads = 0U;

		if (aprsSendInfoField(job->info))
		{
			job->sends++;
			ticksTimerStart(&job->nextTimer, (job->isAck ? APRS_MESSAGE_ACK_HOLD_MS :
					(((job->sends >= APRS_MESSAGE_SENDS_MAX) ? 60U : (30U << (job->sends - 1U))) * MILLISECS_PER_SEC)));
		}
		else
		{
			ticksTimerStart(&job->nextTimer, APRS_MESSAGE_LATER_MS); // receive only, or outside the band limits
		}
		return;
	}
}

// ---------------------------------------------------------------------------
// Automatic APRS (aprsAuto.c): what the radio is doing, and the transmission
// ---------------------------------------------------------------------------
extern USBD_HandleTypeDef hUsbDeviceFS;

// The state alone can still say "configured" after the cable was pulled out (there is no VBUS sensing). A host sends a
// start of frame every millisecond: with the cable in, the frame number moves on.
bool usbHostIsThere(void)
{
	const USB_OTG_DeviceTypeDef *dev = (const USB_OTG_DeviceTypeDef *) ((uint32_t) USB_OTG_FS + USB_OTG_DEVICE_BASE);
	uint32_t frame, start;

	if (hUsbDeviceFS.dev_state != USBD_STATE_CONFIGURED)
	{
		return false;
	}
	frame = (dev->DSTS & USB_OTG_DSTS_FNSOF);
	start = ticksGetMillis();
	while ((ticksGetMillis() - start) < 6U)
	{
		if ((dev->DSTS & USB_OTG_DSTS_FNSOF) != frame)
		{
			return true;
		}
	}
	return false;
}

aprsAutoBlock_t aprsAutoBlocked(void)
{
	if ((settingsUsbMode == USB_MODE_HOTSPOT) || (menuSystemGetCurrentMenuNumber() == UI_HOTSPOT_MODE))
	{
		return APRS_AUTO_BLOCK_HOTSPOT;
	}
#if defined(LINK_EDITION)
	if (linkActive)
	{
		return APRS_AUTO_BLOCK_NONE;
	}
#endif
	return (usbHostIsThere() ? APRS_AUTO_BLOCK_CABLE : APRS_AUTO_BLOCK_NONE);
}

aprsAutoRadio_t aprsAutoRadioState(void)
{
	int menu = menuSystemGetCurrentMenuNumber();

	// The main screens only: elsewhere a screen may be using the receiver, or the user is setting something
	if (((menu != UI_CHANNEL_MODE) && (menu != UI_VFO_MODE) && (menu != UI_LOCK_SCREEN) && (menu != UI_APRS_NEW)) || aprsToolIsAway() ||
			trxTransmissionEnabled || trxIsTransmitting || (aprsTxProgress != APRS_TX_IDLE) || ((buttonsRead() & BUTTON_PTT) != 0) ||
			(trxGetMode() == RADIO_MODE_NONE) || monitorModeData.isEnabled ||
			voiceRecorderIsPlaying() || soundMelodyIsPlaying() || voicePromptsIsPlaying() ||
			toneFinderIsBusy() || uiDataGlobal.Scan.toneActive || uiVFOModeSweepScanning(true) ||
			(uiDataGlobal.Scan.active && (uiDataGlobal.Scan.scanType == SCAN_TYPE_DUAL_WATCH)) ||
			uiDataGlobal.displayChannelSettings || (uiDataGlobal.FreqEnter.index > 0))
	{
		return APRS_AUTO_RADIO_NOT_NOW;
	}

	// Something is being heard, or has just come up: never over it
	if (((getAudioAmpStatus() & AUDIO_AMP_MODE_RF) != 0) || (LedRead(LED_GREEN) != 0) || p25ModeInCall() ||
			((trxGetMode() == RADIO_MODE_DIGITAL) && (p25ModeIsOn() == false) && (slotState != DMR_STATE_IDLE)) ||
			(uiDataGlobal.Scan.active && (uiDataGlobal.Scan.state != SCAN_STATE_SCANNING)))
	{
		return APRS_AUTO_RADIO_CHANNEL_BUSY;
	}

	return APRS_AUTO_RADIO_FREE;
}

// The profile chosen, or the built-in one: a handheld, by way of the nearest digipeaters
static void aprsAutoLoadConfig(uint8_t profile)
{
	if ((profile != 0U) && codeplugAPRSGetDataForIndex(profile, &aprsAutoConfig))
	{
		return;
	}

	memset(&aprsAutoConfig, 0, sizeof(aprsAutoConfig));
	aprsAutoConfig.senderSSID = 7U;
	memcpy(aprsAutoConfig.paths[0].name, "WIDE1", 5U);
	aprsAutoConfig.paths[0].SSID = 1U;
	memcpy(aprsAutoConfig.paths[1].name, "WIDE2", 5U);
	aprsAutoConfig.paths[1].SSID = 1U;
	aprsAutoConfig.iconIndex = ('[' - '!');
	memcpy(aprsAutoConfig.comment, "OpenGD77", 8U);
}

static uint32_t aprsAutoFixed24(const char *v)
{
	return (((uint32_t)(uint8_t) v[2] << 16) | ((uint32_t)(uint8_t) v[1] << 8) | (uint8_t) v[0]);
}

// The position to send; false: there is none
static bool aprsAutoPosition(const aprsAutoSettings_t *s, double *lat, double *lon)
{
#if defined(HAS_GPS)
	if ((s->position != APRS_AUTO_POS_FIXED) && gpsFixIsValid())
	{
		*lat = gpsData.LatitudeHiRes;
		*lon = gpsData.LongitudeHiRes;
		return true;
	}
#endif
	if (s->position == APRS_AUTO_POS_GPS)
	{
		return false;
	}

	// The profile's own, else the one in the radio's settings
	aprsAutoLoadConfig(s->profile);
	if ((aprsAutoConfig.flags & 0x02) != 0)
	{
		*lat = latLongFixed24ToDouble(aprsAutoFixed24(aprsAutoConfig.latitude));
		*lon = latLongFixed24ToDouble(aprsAutoFixed24(aprsAutoConfig.longitude));
		if ((fabs(*lat) >= 1E-6) || (fabs(*lon) >= 1E-6))
		{
			return true;
		}
	}
	if (nonVolatileSettings.locationLat == SETTINGS_UNITIALISED_LOCATION_LAT)
	{
		return false;
	}
	*lat = latLongFixed32ToDouble(nonVolatileSettings.locationLat);
	*lon = latLongFixed32ToDouble(nonVolatileSettings.locationLon);
	return true;
}

bool aprsAutoHasPosition(const aprsAutoSettings_t *s)
{
	double lat;
	double lon;

	return aprsAutoPosition(s, &lat, &lon);
}

bool aprsAutoIsTransmitting(void)
{
	return aprsAutoBack.active;
}

// The channel is back (aprsBeaconingRestoreChannel): the power and the digital mode as they were
static void aprsAutoGoBack(void)
{
	if (aprsAutoBack.active == false)
	{
		return;
	}

	trxSetPowerFromLevel(aprsAutoBack.power);
	if ((aprsAutoBack.mode != DIGMODE_NONE) && (trxGetMode() == RADIO_MODE_DIGITAL))
	{
		digModeRestart(aprsAutoBack.mode, aprsAutoBack.dstarDst);
	}
	aprsAutoBack.active = false;
}

// A tool that listens in FM on a frequency of its own (SSTV), and the channel back afterwards, as automatic APRS does it
static struct
{
	bool active;
	digModeKind_t mode;
	uint8_t dstarDst;
	uint8_t power;
} aprsToolAway = { false, DIGMODE_NONE, 0U, 0U };

// The keypad lock lies over the tool's own page: what works by itself on a channel asks this, not the page
bool aprsToolIsAway(void)
{
	return aprsToolAway.active;
}

void aprsToolTune(uint32_t freq)
{
	if (aprsToolAway.active == false)
	{
		aprsToolAway.active = true;
		aprsToolAway.mode = digModeKind();
		aprsToolAway.dstarDst = dstarDstIndex();
		aprsToolAway.power = trxGetPowerLevel();
		rxPowerSavingSetState(ECOPHASE_POWERSAVE_INACTIVE);
		p25ModeStop();     // the C6000 back to DMR first
		toneFinderStop();  // it would put the channel's tone back
	}
	fiveToneDecodeReleaseCapture();
	radioSetTRxDevice(RADIO_DEVICE_PRIMARY);
	trxSetFrequency(freq, freq, DMR_MODE_AUTO);
	trxSetModeAndBandwidth(RADIO_MODE_ANALOG, true);
	trxSetRxCSS(RADIO_DEVICE_PRIMARY, CODEPLUG_CSS_TONE_NONE);
	trxTerminateCheckAnalogSquelch(RADIO_DEVICE_PRIMARY);
}

void aprsToolShift(uint32_t freq)
{
	trxSetFrequency(freq, freq, DMR_MODE_AUTO);
	trxPostponeReadRSSIAndNoise(100);
}

// The tool's transmission. First what it will be sent on is listened to, for a moment: true when somebody is there
bool aprsToolBusy(uint32_t rxFreq, uint32_t txFreq, bool wide)
{
	bool busy = false;

	aprsToolTune(rxFreq);
	trxSetFrequency(rxFreq, txFreq, DMR_MODE_AUTO);
	trxSetModeAndBandwidth(RADIO_MODE_ANALOG, wide);
	LedWrite(LED_GREEN, 0);
	vTaskDelay((APRS_QSY_SETTLE_MS / portTICK_PERIOD_MS));
	for (int i = 0; (i < 8) && (busy == false); i++)
	{
		busy = trxFrequencyIsBusy();
		vTaskDelay((RSSI_NOISE_SAMPLE_PERIOD_PIT / portTICK_PERIOD_MS));
	}
	return busy;
}

// On the frequencies aprsToolBusy() was given. power: 0 the radio's own, then its levels from 1
void aprsToolTransmit(uint16_t tone, uint8_t power)
{
#if defined(HAS_GPS)
	if (nonVolatileSettings.gps > GPS_MODE_OFF)
	{
		gpsDataInputStartStop(false);
	}
#endif
	trxSetTxCSS(tone);
	if (power != 0U)
	{
		trxSetPowerFromLevel((uint8_t) (power - 1U));
	}
	LedWrite(LED_GREEN, 0);
	LedWrite(LED_RED, 1);
	HRC6000ClearIsWakingState();
	trxSetTX();
}

void aprsToolReceive(void)
{
	trxTransmissionEnabled = false;
	LedWrite(LED_RED, 0);
	trxSetTxCSS(CODEPLUG_CSS_TONE_NONE);
	trxSetRxCSS(RADIO_DEVICE_PRIMARY, CODEPLUG_CSS_TONE_NONE);
	trxActivateRx(true);
	trxIsTransmitting = false;
#if defined(HAS_GPS)
	if (nonVolatileSettings.gps > GPS_MODE_OFF)
	{
		gpsDataInputStartStop(true);
	}
#endif
}

void aprsToolBack(void)
{
	if (aprsToolAway.active)
	{
		aprsToolAway.active = false;
		fiveToneDecodeReleaseCapture();
		trxTerminateCheckAnalogSquelch(RADIO_DEVICE_PRIMARY);
		LedWrite(LED_GREEN, 0);
		aprsBcnData.hasDoneQSY = true;
		aprsBeaconingRestoreChannel();
		if ((aprsToolAway.mode != DIGMODE_NONE) && (trxGetMode() == RADIO_MODE_DIGITAL))
		{
			digModeRestart(aprsToolAway.mode, aprsToolAway.dstarDst);
		}
		if (trxGetPowerLevel() != aprsToolAway.power)
		{
			trxSetPowerFromLevel(aprsToolAway.power);
		}
	}
}

// ---------------------------------------------------------------------------
// The digipeater's side of the radio (aprsDigi.c)
// ---------------------------------------------------------------------------
bool aprsDigiFreqOk(uint32_t freq)
{
	return ((trxGetBandFromFrequency(freq) != FREQUENCY_OUT_OF_BAND) && trxCheckFrequencyInAmateurBand(freq));
}

bool aprsDigiPosition(uint8_t mode, double *lat, double *lon)
{
	aprsAutoSettings_t s = { .position = mode };

	return aprsAutoPosition(&s, lat, lon);
}

void aprsDigiListen(uint32_t freq)
{
	aprsToolTune(freq);
	trxSetTxCSS(CODEPLUG_CSS_TONE_NONE);
}

bool aprsDigiRadioFree(void)
{
	return ((aprsTxProgress == APRS_TX_IDLE) && (trxTransmissionEnabled == false) && (trxIsTransmitting == false) &&
			(trxGetMode() == RADIO_MODE_ANALOG) && (soundMelodyIsPlaying() == false) && (voicePromptsIsPlaying() == false) &&
			(LedRead(LED_GREEN) == 0) && (trxFrequencyIsBusy() == false));
}

bool aprsDigiSending(void)
{
	return (aprsTxProgress != APRS_TX_IDLE);
}

// A whole packet but its check: as aprsSendInfoField() sends one. aprsBeaconingTxStateTick() sees its end
bool aprsDigiSend(const uint8_t *frame, int len, uint8_t power)
{
	if ((aprsToolAway.active == false) || (aprsTxProgress != APRS_TX_IDLE) || trxTransmissionEnabled || trxIsTransmitting ||
			(trxGetMode() != RADIO_MODE_ANALOG))
	{
		return false;
	}
	aprsAutoLoadConfig(0U);              // 1200 baud
	aprsConfig = &aprsAutoConfig;
	encoderData.bitStuffingCounter = 0;
	encoderData.currentBitNRZI = false;
	memset(encoderData.packetBuffer, 0, AX25_PACKET_BUFFER_SIZE);
	encoderData.packetBufferBitPosition = 0;

	fiveToneDecodeReleaseCapture();
	trxSetModeAndBandwidth(RADIO_MODE_ANALOG, false);
	aprsToolTransmit(CODEPLUG_CSS_TONE_NONE, power);
	trxIsTransmitting = true;
	for (uint32_t m = ticksGetMillis(); (ticksGetMillis() - m) < APRS_XMIT_TX_DELAY; )
	{
		vTaskDelay((1 / portTICK_PERIOD_MS));
	}

	enqueueFlagOfLength(&encoderData, APRS_PREAMBLE_FLAGS);
	encoderData.crc = 0xFFFF;
	for (int i = 0; i < len; i++)
	{
		enqueueCharNrzi(&encoderData, frame[i], true);
	}
	enqueueCRC(&encoderData);
	enqueueFlagOfLength(&encoderData, 3U);
	aprsStartBitStream();
	return true;
}

// Off the channel, a look at the APRS frequency, and the packet. It has gone, and the radio is back on its channel, only
// once aprsBeaconingTxStateTick() has seen its end, as with a beacon
aprsAutoResult_t aprsAutoTransmit(const aprsAutoSettings_t *s)
{
	aprsBeaconingLocation_t here = { .time = 0U, .bearing = 0U, .speed = 0U };
	aprsBeaconingLocation_t before;
	char call[16];
	uint32_t looks = (APRS_ANTI_COLLISION_MS_MAX / RSSI_NOISE_SAMPLE_PERIOD_PIT);
	uint32_t clearReads = 0U;
	bool busy;
	bool ptt;

	codeplugGetRadioName(call);
	aprsCallCut(call);
	if ((aprsCallIsOne(call) == false) || (trxGetBandFromFrequency(s->freq) == FREQUENCY_OUT_OF_BAND) || (trxCheckFrequencyInAmateurBand(s->freq) == false) ||
			(aprsAutoPosition(s, &here.coords.latitude, &here.coords.longitude) == false))
	{
		return APRS_AUTO_REFUSED;
	}

	uiAbGoSelected(); // A/B: the channel to come back to is the selected side's

	aprsAutoBack.active = true;
	aprsAutoBack.power = trxGetPowerLevel();
	aprsAutoBack.mode = digModeKind();
	aprsAutoBack.dstarDst = dstarDstIndex();

	rxPowerSavingSetState(ECOPHASE_POWERSAVE_INACTIVE);
	p25ModeStop(); // P25, C4FM, NXDN, M17 or D-STAR: the C6000 back to DMR first
#if defined(HAS_GPS)
	if (nonVolatileSettings.gps > GPS_MODE_OFF)
	{
		gpsDataInputStartStop(false);
	}
#endif
	watchdogRun(false);
	fiveToneDecodeReleaseCapture();

	// As aprsBeaconingSendBeacon() goes to a config's own frequency
	aprsBcnData.hasDoneQSY = true;
	radioSetTRxDevice(RADIO_DEVICE_PRIMARY);
	trxSetFrequency(s->freq, s->freq, DMR_MODE_AUTO);
	trxSetModeAndBandwidth(RADIO_MODE_ANALOG, false);
	trxSetRxCSS(RADIO_DEVICE_PRIMARY, CODEPLUG_CSS_TONE_NONE);
	trxSetTxCSS(CODEPLUG_CSS_TONE_NONE);
	trxTerminateCheckAnalogSquelch(RADIO_DEVICE_PRIMARY);
	LedWrite(LED_GREEN, 0);
	vTaskDelay((APRS_QSY_SETTLE_MS / portTICK_PERIOD_MS));
	while ((looks > 0U) && (clearReads < APRS_QSY_CLEAR_READS))
	{
		clearReads = (trxFrequencyIsBusy() ? 0U : (clearReads + 1U));
		vTaskDelay((RSSI_NOISE_SAMPLE_PERIOD_PIT / portTICK_PERIOD_MS));
		looks--;
	}
	watchdogRun(true);

	// The PTT pressed meanwhile is the user's: back at once, and this one later
	busy = ((clearReads < APRS_QSY_CLEAR_READS) && (s->freqBusy != APRS_AUTO_SEND));
	ptt = ((buttonsRead() & BUTTON_PTT) != 0);
	if (busy || ptt)
	{
#if defined(HAS_GPS)
		if (nonVolatileSettings.gps > GPS_MODE_OFF)
		{
			gpsDataInputStartStop(true);
		}
#endif
		aprsBeaconingRestoreChannel();
		aprsAutoGoBack();
		return (ptt ? APRS_AUTO_LATER : APRS_AUTO_FREQ_BUSY);
	}

	aprsAutoLoadConfig(s->profile);
	aprsAutoConfig.flags &= (uint8_t) ~0x02; // the position is `here`
	aprsBeaconingInvalidateLocation(&before);
	if (s->power != 0U)
	{
		trxSetPowerFromLevel((uint8_t) (s->power - 1U));
	}

	uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, 1500, "APRS Tx", true);
	LedWrite(LED_RED, 1);
	HRC6000ClearIsWakingState();
	trxSetTX();
	for (uint32_t m = ticksGetMillis(); (ticksGetMillis() - m) < APRS_XMIT_TX_DELAY; )
	{
		vTaskDelay((1 / portTICK_PERIOD_MS));
	}
	aprsSendPacket(&aprsAutoConfig, &before, &here);
	return APRS_AUTO_SENT;
}

void aprsBeaconingTick(uiEvent_t *ev)
{
	if (aprsTxProgress != APRS_TX_IDLE)
	{
		aprsBeaconingTxStateTick();
		return;
	}

	int currentMenu = menuSystemGetCurrentMenuNumber();

	aprsDigiTick();
	aprsAutoTick();
	if (aprsTxProgress != APRS_TX_IDLE)
	{
		return;
	}

	// Do not automatically beaconing while in Satellite or TX screens
	if ((currentMenu == MENU_SATELLITE) || (currentMenu == UI_TX_SCREEN) || (currentMenu == UI_HOTSPOT_MODE) || (currentMenu == UI_CLOSE_CALL) || aprsToolIsAway())
	{
		return;
	}

	aprsMessageTick(ev, currentMenu);
	if (aprsTxProgress != APRS_TX_IDLE)
	{
		return; // one has just gone out, so no beacon on top of it
	}

	if (((uiDataGlobal.Scan.active == false) && uiAbIsOnSelected() && (aprsBcnData.settings.mode != APRS_BEACONING_MODE_OFF) && aprsBeaconingStateEnabled(APRS_BEACONING_STATE_ENABLED))
			&& aprsBeaconingStateEnabled(APRS_BEACONING_STATE_HAS_APRS_CONFIG))
	{
		if (ticksTimerHasExpired(&aprsBcnData.checkTimer))
		{
			bool locFromGPS = aprsBeaconingStateEnabled(APRS_BEACONING_STATE_LOCATION_FROM_GPS);
			bool gpsHasPVT = (locFromGPS ? gpsPVTIsValid() : false);
			bool forceEntering = (locFromGPS ? ((isnan(aprsBcnData.fixedLocationLat) == 0) ? false : true) : true); // every second check when GPS is OFF

			if (gpsHasPVT || forceEntering)
			{
				bool gpsFix             = (locFromGPS ? gpsFixIsValid() : true);
				bool checkForBeaconing  = (locFromGPS ? ((isnan(aprsBcnData.fixedLocationLat) == 0) ? gpsFix : true) : true);

				// Reset stored location when the Fix is lost or just acquired
				if (aprsBeaconingStateEnabled(APRS_BEACONING_STATE_LOCATION_FROM_GPS))
				{
					if (((gpsFix == false) && aprsBeaconingLocationIsValid(&aprsBcnData.previousLocation)) ||
							(gpsFix && (aprsBeaconingStateEnabled(APRS_BEACONING_STATE_HAS_GPS_FIX) == false)))
					{
						aprsBeaconingInvalidateLocation(&aprsBcnData.previousLocation);
						aprsBeaconingStateSetEnable(APRS_BEACONING_STATE_HAS_GPS_FIX, gpsFix);
					}
				}

				if (checkForBeaconing)
				{
					aprsBcnData.currentLocation.time = ticksGetMillis();

					if (locFromGPS)
					{
						aprsBcnData.currentLocation.coords.latitude  =
#if defined(HAS_GPS)
								gpsFix ? gpsData.LatitudeHiRes :
#endif
										aprsGetFixedPositionLatitude();

						aprsBcnData.currentLocation.coords.longitude =
#if defined(HAS_GPS)
								gpsFix ? gpsData.LongitudeHiRes :
#endif
										aprsGetFixedPositionLongitude();

						aprsBcnData.currentLocation.bearing          =
#if defined(HAS_GPS)
#if defined(APRS_USE_COURSETO_FOR_BEARING)
								(gpsFix && (gpsData.SpeedInHundredthKn > SMART_BEACONING_SPEED_MIN)) ? aprsBeaconingGetBearing() :
#else
								(gpsFix && (gpsData.SpeedInHundredthKn > SMART_BEACONING_SPEED_MIN)) ? gpsData.CourseInHundredthDeg :
#endif
#endif
										0U;
						aprsBcnData.currentLocation.speed            =
#if defined(HAS_GPS)
								(gpsFix && (gpsData.SpeedInHundredthKn > GPS_SPEED_THRESHOLD_MIN)) ? gpsData.SpeedInHundredthKn :
#endif
										0U;
					}
					else
					{
						aprsBcnData.currentLocation.coords.latitude  = aprsGetFixedPositionLatitude();
						aprsBcnData.currentLocation.coords.longitude = aprsGetFixedPositionLongitude();
						aprsBcnData.currentLocation.bearing          = 0U;
						aprsBcnData.currentLocation.speed            = 0U; // Fixed position
					}

					// No position is usable (GPS/Channel and settings ones), don't do anything for now.
					if (isnan(aprsBcnData.currentLocation.coords.latitude) != 0)
					{
						aprsBeaconingInvalidateLocation(&aprsBcnData.currentLocation);
						aprsBeaconingInvalidateLocation(&aprsBcnData.previousLocation);
						aprsBeaconingInvalidateFixedPosition();
						goto exitRearmTimer;
					}

					if (aprsBcnData.triggerBeaconing == false)
					{
						if (aprsBcnData.settings.mode == APRS_BEACONING_MODE_SMART_BEACONING)
						{
							if (aprsSmartBeaconingCheck())
							{
								aprsBcnData.triggerBeaconing = true;
							}
						}
						else if ((aprsBcnData.settings.mode == APRS_BEACONING_MODE_AUTO) && ticksTimerHasExpired(&aprsBcnData.nextBeaconTimer))
						{
							aprsBcnData.triggerBeaconing = true;
						}
					}
				}
			}

			if (aprsBcnData.triggerBeaconing)
			{
				bool beaconSent = false;

				// in MANUAL and PTT modes, we just need the updated position (even on fixed one, as aprsBeaconingResetTimers() also invalidate positions).
				// Not while the PTT is held: that is the user's, and it stopped a scan or its time ran out
				if (((aprsBcnData.settings.mode == APRS_BEACONING_MODE_AUTO) || (aprsBcnData.settings.mode == APRS_BEACONING_MODE_SMART_BEACONING)) &&
						((ev->buttons & BUTTON_PTT) == 0) && (PTTToggledDown == false) && (aprsCableHolds() == false))
				{
					beaconSent = aprsBeaconingSendBeacon(false);

					if (beaconSent && (aprsBcnData.settings.mode != APRS_BEACONING_MODE_SMART_BEACONING) )// Pure time driven
					{
						double dist = 0.0;

						if (aprsBeaconingLocationIsValid(&aprsBcnData.currentLocation) && aprsBeaconingLocationIsValid(&aprsBcnData.previousLocation))
						{
							dist = DistanceBetweenTwoCoords(aprsBcnData.currentLocation.coords.latitude, aprsBcnData.currentLocation.coords.longitude, aprsBcnData.previousLocation.coords.latitude, aprsBcnData.previousLocation.coords.longitude);
						}

						ticksTimerStart(&aprsBcnData.nextBeaconTimer, ((initialIntervalsInSecs[aprsBcnData.settings.initialInterval] * MILLISECS_PER_SEC) * aprsBcnData.decayMult));

						// Reset the Decay mult if we moved outside a radius of APRS_BEACON_DECAY_RESET_DISTANCE_MIN meters.
						aprsBeaconingDecayTick((dist > APRS_BEACON_DECAY_RESET_DISTANCE_MIN));
					}
				}

				// store current position as previous one for the next run
				if (beaconSent)
				{
					aprsBcnData.triggerBeaconing = false;
					memcpy(&aprsBcnData.previousLocation, &aprsBcnData.currentLocation, sizeof(aprsBeaconingLocation_t));
				}
			}

			exitRearmTimer:
			// Every look at a busy frequency of the config's own takes the radio off
			// its channel for two seconds, so those tries are spaced out.
			ticksTimerStart(&aprsBcnData.checkTimer, ((aprsBcnData.qsyBusyCount != 0U) ? (APRS_QSY_RETRY_MS * aprsBcnData.qsyBusyCount) : MILLISECS_PER_SEC)); // 1s timer
		}
	}
}
#endif // PLATFORM_GD77S
