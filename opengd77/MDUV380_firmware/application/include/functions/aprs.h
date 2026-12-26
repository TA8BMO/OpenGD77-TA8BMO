/*
 * Copyright (C) 2023-2024 Roger Clark, VK3KYY / G4KYF
 *                         Daniel Caujolle-Bert, F1RMB
 * Modifications Copyright (C) 2026 TA8BMO (see LICENSE-TA8BMO.txt)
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

#ifndef _OPENGD77_APRS_H_
#define _OPENGD77_APRS_H_

#if !defined(PLATFORM_GD77S)

#include "functions/codeplug.h"

//#define RATE_MESSAGE_FEATURE 1 // Enable this to enable the send a special beacon message each settings.messageInterval frame

#define APRS_BEACON_DECAY_MULT_MIN            1U
#define APRS_BEACON_DECAY_MULT_STEP           2U
#define APRS_BEACON_DECAY_MULT_MAX           32U

#define APRS_BEACON_INITIAL_INTERVAL_MIN      0U
#define APRS_BEACON_INITIAL_INTERVAL_DEFAULT  2U
#define APRS_BEACON_INITIAL_INTERVAL_MAX      9U

#define APRS_SMART_BEACON_SLOW_RATE_MIN       1U
#define APRS_SMART_BEACON_SLOW_RATE_DEFAULT  30U
#define APRS_SMART_BEACON_SLOW_RATE_MAX     100U

#define APRS_SMART_BEACON_FAST_RATE_MIN      10U
#define APRS_SMART_BEACON_FAST_RATE_DEFAULT 120U
#define APRS_SMART_BEACON_FAST_RATE_MAX     180U

#define APRS_SMART_BEACON_LOW_SPEED_MIN       2U
#define APRS_SMART_BEACON_LOW_SPEED_DEFAULT   5U
#define APRS_SMART_BEACON_LOW_SPEED_MAX      30U

#define APRS_SMART_BEACON_HIGH_SPEED_MIN      2U
#define APRS_SMART_BEACON_HIGH_SPEED_DEFAULT 70U
#define APRS_SMART_BEACON_HIGH_SPEED_MAX     90U

#define APRS_SMART_BEACON_TURN_ANGLE_MIN      5U
#define APRS_SMART_BEACON_TURN_ANGLE_DEFAULT 28U
#define APRS_SMART_BEACON_TURN_ANGLE_MAX     90U

#define APRS_SMART_BEACON_TURN_SLOPE_MIN      1U
#define APRS_SMART_BEACON_TURN_SLOPE_DEFAULT 26U
#define APRS_SMART_BEACON_TURN_SLOPE_MAX    255U

#define APRS_SMART_BEACON_TURN_TIME_MIN       5U
#define APRS_SMART_BEACON_TURN_TIME_DEFAULT  60U
#define APRS_SMART_BEACON_TURN_TIME_MAX     180U

#define APRS_BEACON_MESSAGE_INTERVAL_MIN      3U
#define APRS_BEACON_MESSAGE_INTERVAL_DEFAULT 10U
#define APRS_BEACON_MESSAGE_INTERVAL_MAX     30U

#define APRS_BEACON_DECAY_RESET_DISTANCE_MIN 15.0 // m

#define APRS_XMIT_TX_DELAY                   50U

typedef enum
{
	APRS_TX_IDLE = 0,
	APRS_TX_IN_PROGRESS,
	APRS_TX_FINISHED,
	APRS_TX_TERMINATE,
	APRS_TX_WAIT_PTT_OFF
} aprsSendProgress_t;

typedef enum
{
	APRS_BEACONING_STATE_ENABLED                    = (1 << 0),
	APRS_BEACONING_STATE_LOCATION_FROM_CHANNEL      = (1 << 1),
	APRS_BEACONING_STATE_LOCATION_FROM_GPS          = (1 << 2),
	APRS_BEACONING_STATE_DECAY_ALGO_ENABLED         = (1 << 3),
	APRS_BEACONING_STATE_COMPRESSED_FORMAT          = (1 << 4),
	APRS_BEACONING_STATE_HAS_APRS_CONFIG            = (1 << 5),
	APRS_BEACONING_STATE_HAS_APRS_SATELLITE_CONFIG  = (1 << 6),
	APRS_BEACONING_STATE_HAS_GPS_FIX                = (1 << 7)
} aprsBeaconingStates_t;

#if defined(HAS_GPS)
#define APRS_BEACONING_STATE_LOCATION_MAX   APRS_BEACONING_STATE_LOCATION_FROM_GPS
#else
#define APRS_BEACONING_STATE_LOCATION_MAX   APRS_BEACONING_STATE_LOCATION_FROM_CHANNEL
#endif
#define APRS_BEACONING_STATE_LOCATION_MIN   APRS_BEACONING_STATE_LOCATION_FROM_CHANNEL

typedef enum
{
	APRS_BEACONING_MODE_OFF = 0,
	APRS_BEACONING_MODE_MANUAL,
	APRS_BEACONING_MODE_PTT,
	APRS_BEACONING_MODE_AUTO,
	APRS_BEACONING_MODE_SMART_BEACONING
} aprsBeaconingMode_t;

typedef struct
{
	uint8_t                      slowRate; // in minutes (1..**30**..100) /// 7 bits
	uint8_t                      fastRate; // in seconds (10..**120**..180) /// 8 bits

	uint8_t                      lowSpeed; // in km/h (2..**5**..30) /// 5 bits
	uint8_t                      highSpeed; // in km/h (2..**70**..90) /// 7 bits

	uint8_t                      turnAngle; // in degrees (5..**28**..90) /// 7 bits
	uint8_t                      turnSlope; // (10degree/speed) (1.**26**.255) /// 8 bits
	uint8_t                      turnTime; // in seconds (5..**60**..180) /// 8 bits
} aprsSmartBeaconingSettings_t;

typedef enum
{
	APRS_POPUP_OFF,
	APRS_POPUP_5S,
	APRS_POPUP_10S,
	APRS_POPUP_KEY, // until a key is pressed
} aprsPopup_t;

typedef struct
{
	aprsBeaconingStates_t        state; // bitfield /// 8 bits
	aprsBeaconingMode_t          mode; /// 3 bits
	uint8_t                      initialInterval; // offset in initialIntervalsInSecs[] (0.2, 0.5, **1**, 2, 3, 5, 10, 20, 30, 60 min) /// 4 bits  [APRS_BEACON_INITIAL_INTERVAL_*]
#if defined(RATE_MESSAGE_FEATURE)
	uint8_t                      messageInterval; // 3 .. 30 /// 5 bits
#endif
	aprsSmartBeaconingSettings_t smart;
	bool silentRx;
	uint8_t popup; // the window of a station just heard: aprsPopup_t /// 2 bits
} aprsBeaconingSettings_t;


extern volatile aprsSendProgress_t aprsTxProgress;

void aprsBitStreamSender(void);
#if defined(PLATFORM_GD77)
void FTM1_IRQHandler(void);
#endif

void aprsBeaconingUpdateConfigurationFromSystemSettings(void);
void aprsBeaconingUpdateSystemSettingsFromConfiguration(void);

bool aprsBeaconingManualReady(void);   // SK1+2 sends this channel's own beacon: manual mode, with a configuration
bool aprsBeaconingIsPeriodic(void);    // this channel beacons by itself: SK1+1 stops and starts that

void aprsBeaconingGetSettings(aprsBeaconingSettings_t *dest);
void aprsBeaconingSetSettings(aprsBeaconingSettings_t *src);

void aprsBeaconingInit(void);
void aprsBeaconingStart(void);
void aprsBeaconingStop(void);
void aprsBeaconingResetTimers(void);
bool usbHostIsThere(void);             // a computer at the other end of the cable, not just power. Takes up to 6 ms
// Sends an arbitrary APRS information field - a message or its acknowledgement.
// Keys the radio; aprsBeaconingTxStateTick() unkeys when the frame has gone.
bool aprsSendInfoField(const char *info);
// The current channel is on an APRS frequency.
bool aprsChannelIsPackets(void);
bool aprsChannelIsPacketsOnly(void); // for silent receive: never a speech channel (GitHub #33)
bool aprsSilentRxEnabled(void);
aprsPopup_t aprsPopupSetting(void);

// Messages between stations. One sent from here is sent again until the other
// station acknowledges it, and one received is acknowledged by itself when the
// channel has an APRS config - without one the radio has no SSID to answer with.
#define APRS_MESSAGE_NOTE_MS              10000U // how long "message from ..." stays on the screen
// Looks after a message that has just been sent: the information field with its
// "{identifier" at the end.
void aprsMessageTrack(const char *info);
// A message for this station was heard; id is "" when the sender wants no answer.
void aprsMessageReceived(const char *from, const char *addressee, const char *id);
// An acknowledgement or a refusal was heard. False when nothing sent matches it.
bool aprsMessageAcknowledged(const char *from, const char *id, bool refused);
// Something is still to be sent or answered, so the receiver has to stay on.
bool aprsMessageIsWaiting(void);
void aprsBeaconingPrepareSatelliteConfig(void);
void aprsBeaconingInvalidateFixedPosition(void);
bool aprsBeaconingIsSuspended(void);
void aprsBeaconingSetSuspend(bool suspend);
void aprsBeaconingToggles(void);
aprsBeaconingMode_t aprsBeaconingGetMode(void);
bool aprsBeaconingSendBeacon(bool fromSatScreen);

#else //PLATFORM_GD77S

#define aprsBeaconingPrepareSatelliteConfig() do {} while(0)
#define aprsBeaconingInvalidateFixedPosition() do {} while(0)
#define aprsBeaconingResetTimers() do {} while(0)

#endif // PLATFORM_GD77S

// FM on a frequency of a tool's own (the SSTV screen), and back to the channel
void aprsToolTune(uint32_t freq);
void aprsToolShift(uint32_t freq);                 // a little to the side, for a satellite's Doppler: nothing else is set again
bool aprsToolIsAway(void);                          // one has the radio, on a frequency of its own
void aprsToolBack(void);
bool aprsToolBusy(uint32_t rxFreq, uint32_t txFreq, bool wide); // a tool's own transmission (SSTV): is it free?
void aprsToolTransmit(uint16_t tone, uint8_t power);
void aprsToolReceive(void);

#endif // _OPENGD77_APRS_H_
