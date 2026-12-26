/*
 * Copyright (C) 2026 TA8BMO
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
 * 5. The conditions of LICENSE-TA8BMO.txt also apply (SPDX-License-Identifier: LicenseRef-TA8BMO-1.0). Among them: every firmware with
 *    this code, or a part of it, shows "Based on TA8BMO All Mode - github.com/TA8BMO/OpenGD77-TA8BMO" on its Credits screen, and
 *    the source code of changed versions is published under the same license.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 * HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
 * ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE
 * USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 */

// ---------------------------------------------------------------------------
// USB remote link (link edition only).
//
// The radio sits at home on a computer's USB port; a small program there (see
// tools/link) passes everything on to a web page, so the radio can be used from
// a phone anywhere: listen, talk, change channel, type a frequency, and see the
// radio's own screen.
//
// Receive audio
// -------------
// Comes from the same place the five-tone and APRS decoders take it: on FM the
// C6000 codec digitises the receiver while the squelch is open (fiveToneDecode.c
// takes the codec over and starts the I2S capture). On DMR, and for beeps and
// prompts, it is the audio the MCU sends to the C6000 for the speaker. Either
// way 8kHz, sent as G.711 mu-law: 8KB/s, a few percent of what USB carries.
//
// Transmit audio
// --------------
// The C6000 modulates FM itself and takes the audio only from its own codec
// inputs - there is no register that makes it take samples from the MCU
// (RadioFoundry's bench notes on the DM-1701, the same TYT design, tried them
// all). But the beep pin, PC8, is wired to the codec's MIC_P/MIC_N inputs. So
// the computer's audio is played out of PC8 as PWM and the C6000 is told to
// listen to those inputs instead of the microphone (0xE0 = 0x8F). Tried on air
// with the TX test build: clean 1kHz and 600/1500Hz tones, nothing from the
// speaker. On DMR the same inputs feed the codec the AMBE encoder reads, so it
// should work there too, though that has not been tried.
//
// PC8 is TIM8 channel 3. TIM8 runs from the 72MHz APB2 clock: 225 steps give a
// 320kHz PWM carrier, well above anything the audio path passes, and the
// repetition counter makes an update every 40 periods - exactly 8000Hz, where
// the interrupt loads the next sample.
//
// Safety
// ------
// The computer has to keep saying "PTT" (at least every second) or the radio
// lets go by itself, so a lost connection never leaves it transmitting. A
// transmission is also cut after three minutes, on top of the radio's own TOT,
// and only starts again once the remote releases PTT. Transmit power and the
// rest of the transmitter are untouched: PTT goes through the normal transmit
// screen, exactly as if the button had been pressed.
//
// Protocol
// --------
// Both ways: 0xA5, type, length (0-255), payload, and an 8-bit sum of type,
// length and payload. A bad sum just drops the frame; the parser looks for the
// next 0xA5. The first frame from the computer must be HELLO: until then the
// port works for the CPS exactly as before, and after it everything received is
// the link's until the computer says BYE or goes quiet for three seconds.
// ---------------------------------------------------------------------------
#include "functions/link.h"
#include "user_interface/uiAbMode.h"

#if defined(LINK_EDITION)

#include <string.h>
#include "main.h"
#include "functions/settings.h"
#include "functions/sound.h"
#include "functions/ticks.h"
#include "functions/trx.h"
#include "functions/rxPowerSaving.h"
#include "functions/fiveToneDecode.h"
#include "hardware/HR-C6000.h"
#include "hardware/HX8353E.h"
#include "interfaces/hr-c6000_spi.h"
#include "interfaces/i2s.h"
#include "io/keyboard.h"
#include "io/buttons.h"
#include "user_interface/menuSystem.h"
#include "user_interface/uiUtilities.h"
#include "usbd_cdc_if.h"
#include "usb_device.h"

extern USBD_HandleTypeDef hUsbDeviceFS;

#define LK_SYNC            0xA5

// Computer to radio
#define LK_H_AUDIO         0x01 // mu-law samples, 8kHz
#define LK_H_PTT           0x02 // [1 = down, 0 = up], repeat at least every second while down
#define LK_H_KEY           0x03 // [key code][SK1/SK2/Orange buttons][hold, 10ms units]
#define LK_H_ROTARY        0x04 // [signed steps] the channel knob
#define LK_H_FREQ          0x05 // [u32 little endian, 10Hz units] VFO receive frequency
#define LK_H_SCREEN        0x06 // send the screen
#define LK_H_PING          0x07
#define LK_H_BYE           0x08
#define LK_H_AB            0x09 // to the other A/B side
#define LK_H_HELLO         0x10

// Radio to computer
#define LK_R_AUDIO         0x81
#define LK_R_STATUS        0x82
#define LK_R_SCREEN        0x83 // [id][start pixel u16][flags: 1 = last part, 2 = RGB][runs of: count, colour hi, colour lo]
#define LK_R_PACKET        0x84 // [1 = last part][an AX.25 frame as received, without its checksum]
#define LK_R_HELLO         0x90 // [protocol version][1 = 10W Plus]

#define LK_IDLE_MS         3000   // nothing from the computer for this long: the link is gone
#define LK_PTT_HOLD_MS     1000   // PTT must be repeated within this
#define LK_MAX_TX_MS       180000 // and a transmission is cut after this
#define LK_STATUS_MS       250
#define LK_CODEC_MS        100    // how often the codec input setting is asserted while transmitting

#define LK_C6000_CODEC_PTT 0x8F   // MIC_P + MIC_N (PC8), microphone off, LineOut2, I2S slave
#define LK_C6000_CODEC_DMR 0xC9   // HRC6000SetDMR()'s value, the microphone back

#define LK_RING_SIZE       2048   // a quarter of a second of mu-law each way
#define LK_TX_PREBUFFER    480    // 60ms in hand before playing, against the jitter of the internet and USB
#define LK_TX_DRIFT_HIGH   1200   // more than this queued: drop the odd sample to catch up

#define LK_PWM_TOP         224    // 225 steps: 320kHz
#define LK_PWM_MID         112
#define LK_PWM_AMPLITUDE   100    // full scale, as in the TX test that sounded clean
#define LK_PWM_REPEAT      39     // an update every 40 periods: 8000Hz

#define LK_CMD_QUEUE       16
#define LK_OUT_MAX         2048   // UserTxBufferFS
#define LK_SCREEN_SHARE    700    // bytes of every transfer kept for the screen

#define LK_WDOG_RELOAD     625    // independent watchdog: LSI / 256, about 5 s (3.4 s with the fastest LSI)
#define LK_CRASH_MAGIC     0x54413842u // "TA8B"

typedef struct
{
	uint8_t type;
	uint8_t len;
	uint8_t data[6];
} linkCommand_t;

volatile bool linkActive = false;
volatile uint32_t linkVirtualKey = KEY_NONE;
volatile uint32_t linkVirtualButtons = 0;

// Written in the USB interrupt, read in the main loop
static volatile uint32_t lkLastRxMs = 0;
static volatile uint32_t lkLastPttMs = 0;
static volatile bool lkPttRequest = false;
static volatile bool lkHelloPending = false;
static volatile bool lkScreenRequest = false;
static linkCommand_t lkCmd[LK_CMD_QUEUE];
static volatile uint8_t lkCmdIn = 0;
static volatile uint8_t lkCmdOut = 0;

// Main RAM is full, so the buffers live in CCMRAM. Nothing in them is read
// before it has been written (the ring indices start equal), so they need no
// clearing and take no flash (.ccmnoload). None of them is touched by DMA.

// Frame parser (USB interrupt)
static uint8_t lkParseState = 0;
static uint8_t lkParseType;
static uint8_t lkParseLen;
static uint8_t lkParsePos;
static uint8_t lkParseSum;
__attribute__((section(".ccmnoload"))) static uint8_t lkParseBuf[255];

// Audio from the computer: USB interrupt in, TIM8 interrupt out
__attribute__((section(".ccmnoload"))) static uint8_t lkTxRing[LK_RING_SIZE];
static volatile uint32_t lkTxIn = 0;
static volatile uint32_t lkTxOut = 0;
static volatile bool lkTxPlaying = false;
static uint8_t lkSourceGain = 0;                     // the C6000's input gain for it, 3dB each; the user's microphone gain is not for this
static bool lkGainTouched = false;
static int16_t (* volatile lkSource)(void) = NULL;   // the radio's own sound (linkPlay()) instead of the computer's

// Audio to the computer: I2S interrupt in, main loop out
__attribute__((section(".ccmnoload"))) static uint8_t lkRxRing[LK_RING_SIZE];
static volatile uint32_t lkRxIn = 0;
static volatile uint32_t lkRxOut = 0;

// Main loop state
static bool lkPtt = false;
static bool lkPttLatchedOff = false; // the three-minute cut: wait for the remote to let go
static uint32_t lkPttStartMs = 0;
static bool lkPwmOn = false;
static bool lkCodecTouched = false;
static uint32_t lkCodecMs = 0;
static uint32_t lkStatusMs = 0;
static uint32_t lkEcoMs = 0;
static int lkRotary = 0;
static uint8_t lkKeyState = 0;       // 0 idle, 1 key held, 2 buttons still held, 3 gap before the next key
static uint32_t lkKeyUntil = 0;
static bool lkScreenSending = false;
static uint32_t lkScreenPos = 0;
static uint8_t lkScreenId = 0;
static bool lkLastSignal = false;
static const uint8_t *lkPacket = NULL; // the decoder's own copy: it stays until the next packet, which takes longer than the way out
static uint32_t lkPacketLen = 0;
__attribute__((section(".ccmnoload"))) static uint8_t lkOut[LK_OUT_MAX];

// The independent watchdog: started by the first link, then fed by the main loop. A radio that
// stops (RF from the antenna into the USB cable while transmitting, a fault) restarts instead of
// hanging, and the restart also ends a transmission that would otherwise stay on.
static bool lkWdogOn = false;

// The computer went silent without saying BYE: perhaps RF from the antenna has wedged our USB
// (the PC still shows the port, but nothing goes either way). Restart the USB as if the cable had
// been pulled out and put back; the bridge then opens the fresh port by itself.
#define LK_USB_RESTART_GAP_MS 500
static volatile bool lkByeSaid = false;
static uint32_t lkUsbRestartAt = 0;

// Why the radio last restarted, told to the computer in the HELLO reply. Kept across the reset
// in CCM RAM that the start-up code does not clear; the magic number says it is real.
__attribute__((section(".ccmnoload"))) static volatile uint32_t lkCrash[4]; // magic, reason, PC, LR
static uint8_t lkResetReason = 0; // 0 normal start, 1 fault (PC/LR known), 2 watchdog
static uint32_t lkResetPc = 0;
static uint32_t lkResetLr = 0;

// ---------------------------------------------------------------------------
// G.711 mu-law
// ---------------------------------------------------------------------------
static uint8_t lkMuLawEncode(int sample)
{
	int sign = 0;
	int exponent = 7;

	if (sample < 0)
	{
		sample = -sample;
		sign = 0x80;
	}
	if (sample > 32635)
	{
		sample = 32635;
	}
	sample += 0x84;

	for (int mask = 0x4000; ((sample & mask) == 0) && (exponent > 0); mask >>= 1)
	{
		exponent--;
	}

	return (uint8_t) ~(sign | (exponent << 4) | ((sample >> (exponent + 3)) & 0x0F));
}

static int lkMuLawDecode(uint8_t u)
{
	int t;

	u = ~u;
	t = (((u & 0x0F) << 3) + 0x84) << ((u & 0x70) >> 4);

	return ((u & 0x80) ? (0x84 - t) : (t - 0x84));
}

// ---------------------------------------------------------------------------
// USB receive (interrupt)
// ---------------------------------------------------------------------------
static void lkQueueCommand(uint8_t type, const uint8_t *data, uint8_t len)
{
	uint8_t next = (lkCmdIn + 1) % LK_CMD_QUEUE;

	if (next != lkCmdOut)
	{
		lkCmd[lkCmdIn].type = type;
		lkCmd[lkCmdIn].len = ((len > sizeof(lkCmd[0].data)) ? sizeof(lkCmd[0].data) : len);
		memcpy(lkCmd[lkCmdIn].data, data, lkCmd[lkCmdIn].len);
		lkCmdIn = next;
	}
}

static void lkFrame(uint8_t type, const uint8_t *data, uint8_t len)
{
	lkLastRxMs = ticksGetMillis();

	switch (type)
	{
		case LK_H_AUDIO:
			if (lkPttRequest)
			{
				for (int i = 0; i < len; i++)
				{
					uint32_t next = (lkTxIn + 1) % LK_RING_SIZE;

					if (next == lkTxOut)
					{
						break; // full: the computer is ahead, drop the rest
					}
					lkTxRing[lkTxIn] = data[i];
					lkTxIn = next;
				}
				lkLastPttMs = lkLastRxMs;
			}
			break;
		case LK_H_PTT:
			lkPttRequest = ((len > 0) && (data[0] != 0));
			lkLastPttMs = lkLastRxMs;
			break;
		case LK_H_HELLO:
			lkHelloPending = true;
			break;
		case LK_H_SCREEN:
			lkScreenRequest = true;
			break;
		case LK_H_PING:
			break;
		default:
			lkQueueCommand(type, data, len); // keys, knob, frequency, BYE: main loop
			break;
	}
}

static void lkParse(const uint8_t *buf, uint32_t len)
{
	for (uint32_t i = 0; i < len; i++)
	{
		uint8_t b = buf[i];

		switch (lkParseState)
		{
			case 0:
				if (b == LK_SYNC)
				{
					lkParseState = 1;
				}
				break;
			case 1:
				lkParseType = b;
				lkParseSum = b;
				lkParseState = 2;
				break;
			case 2:
				lkParseLen = b;
				lkParseSum += b;
				lkParsePos = 0;
				lkParseState = ((b > 0) ? 3 : 4);
				break;
			case 3:
				lkParseBuf[lkParsePos++] = b;
				lkParseSum += b;
				if (lkParsePos >= lkParseLen)
				{
					lkParseState = 4;
				}
				break;
			default:
				if (b == lkParseSum)
				{
					lkFrame(lkParseType, lkParseBuf, lkParseLen);
				}
				lkParseState = 0;
				break;
		}
	}
}

bool linkUsbReceive(const uint8_t *buf, uint32_t len)
{
	if (!linkActive)
	{
		// Only a HELLO opens the link; anything else is the CPS's.
		if ((len < 3) || (buf[0] != LK_SYNC) || (buf[1] != LK_H_HELLO))
		{
			return false;
		}

		lkParseState = 0;
		lkTxIn = lkTxOut = 0;
		lkRxIn = lkRxOut = 0;
		lkCmdIn = lkCmdOut = 0;
		lkPttRequest = false;
		lkLastRxMs = ticksGetMillis();
		lkByeSaid = false;
		linkActive = true;
	}

	lkParse(buf, len);

	return true;
}

// ---------------------------------------------------------------------------
// Audio
// ---------------------------------------------------------------------------
void TIM8_UP_TIM13_IRQHandler(void)
{
	if (TIM8->SR & TIM_SR_UIF)
	{
		uint32_t duty = LK_PWM_MID;
		uint32_t queued = ((lkTxIn + LK_RING_SIZE - lkTxOut) % LK_RING_SIZE);
		static uint8_t dropCount = 0;

		TIM8->SR = ~TIM_SR_UIF;

		if (lkSource != NULL)
		{
			duty = (uint32_t) (LK_PWM_MID + (((int) lkSource() * LK_PWM_AMPLITUDE) / 32768));
		}
		else if (lkTxPlaying)
		{
			if (queued > 0)
			{
				int s = lkMuLawDecode(lkTxRing[lkTxOut]);

				lkTxOut = (lkTxOut + 1) % LK_RING_SIZE;

				// The computer's sound card and this crystal never quite agree:
				// if too much has piled up, quietly skip one sample in 64.
				if ((queued > LK_TX_DRIFT_HIGH) && ((++dropCount & 0x3F) == 0))
				{
					lkTxOut = (lkTxOut + 1) % LK_RING_SIZE;
				}

				duty = (uint32_t) (LK_PWM_MID + ((s * LK_PWM_AMPLITUDE) / 32768));
			}
			else
			{
				lkTxPlaying = false; // ran dry: wait for a new prebuffer
			}
		}
		else if (queued >= LK_TX_PREBUFFER)
		{
			lkTxPlaying = true;
		}

		TIM8->CCR3 = duty;
	}
}

static void lkPwmStart(void)
{
	GPIO_InitTypeDef gpio = { 0 };

	lkTxPlaying = false;
	__HAL_RCC_TIM8_CLK_ENABLE();

	TIM8->CR1 = 0;
	TIM8->PSC = 0;
	TIM8->ARR = LK_PWM_TOP;
	TIM8->RCR = LK_PWM_REPEAT;
	TIM8->CCR3 = LK_PWM_MID;
	TIM8->CCMR2 = (TIM_CCMR2_OC3M_2 | TIM_CCMR2_OC3M_1 | TIM_CCMR2_OC3PE); // PWM mode 1, preloaded
	TIM8->CCER = TIM_CCER_CC3E;
	TIM8->BDTR = TIM_BDTR_MOE; // an advanced timer: no output without this
	TIM8->EGR = TIM_EGR_UG;
	TIM8->SR = 0;
	TIM8->DIER = TIM_DIER_UIE;
	// A picture is all timing: its sound goes before the critical sections (5 and below). It calls nothing of FreeRTOS.
	NVIC_SetPriority(TIM8_UP_TIM13_IRQn, ((lkSource != NULL) ? 4 : 6));
	NVIC_EnableIRQ(TIM8_UP_TIM13_IRQn);
	TIM8->CR1 = (TIM_CR1_ARPE | TIM_CR1_CEN);

	gpio.Pin = BEEP_PWM_Pin;
	gpio.Mode = GPIO_MODE_AF_PP;
	gpio.Pull = GPIO_NOPULL;
	gpio.Speed = GPIO_SPEED_FREQ_HIGH;
	gpio.Alternate = GPIO_AF3_TIM8;
	HAL_GPIO_Init(BEEP_PWM_GPIO_Port, &gpio);

	lkPwmOn = true;
}

static void lkPwmStop(void)
{
	GPIO_InitTypeDef gpio = { 0 };

	// The pin back to what main.c made it: an output, low.
	HAL_GPIO_WritePin(BEEP_PWM_GPIO_Port, BEEP_PWM_Pin, GPIO_PIN_RESET);
	gpio.Pin = BEEP_PWM_Pin;
	gpio.Mode = GPIO_MODE_OUTPUT_PP;
	gpio.Pull = GPIO_NOPULL;
	gpio.Speed = GPIO_SPEED_FREQ_LOW;
	HAL_GPIO_Init(BEEP_PWM_GPIO_Port, &gpio);

	NVIC_DisableIRQ(TIM8_UP_TIM13_IRQn);
	TIM8->DIER = 0;
	TIM8->CR1 = 0;
	TIM8->BDTR = 0;
	__HAL_RCC_TIM8_CLK_DISABLE();

	lkTxPlaying = false;
	lkTxOut = lkTxIn;
	lkPwmOn = false;
}

// One I2S block, 20ms: the receiver on FM (the decoders' capture), or what goes
// to the speaker otherwise (DMR, beeps, prompts).
void linkI2SBlock(uint32_t bufNum)
{
	uint16_t (*src)[WAV_BUFFER_SIZE];

	if (!linkActive || trxTransmissionEnabled)
	{
		return;
	}

	if (isSending)
	{
		src = i2s_Tx_Buffer[bufNum];
	}
	else if (fiveToneDecodeIsRunning())
	{
		src = i2s_Rx_Buffer[bufNum];
	}
	else
	{
		return;
	}

	for (int h = 0; h < 2; h++)
	{
		for (int i = 0; i < WAV_BUFFER_SIZE; i += 2) // left channel only
		{
			uint32_t next = (lkRxIn + 1) % LK_RING_SIZE;

			if (next == lkRxOut)
			{
				return; // the computer is not reading: drop
			}
			lkRxRing[lkRxIn] = lkMuLawEncode((int16_t) src[h][i]);
			lkRxIn = next;
		}
	}
}

// The voice of a P25, C4FM, NXDN, M17 or D-STAR call. It goes to the C6000 over SPI, not I2S, so linkI2SBlock()
// never sees it: p25RxTest.c's TIM7 interrupt hands it over as it plays it. While a voice prompt is on I2S that one
// has the ring (one writer at a time).
void linkVoiceChunk(const int16_t *pcm, uint32_t n)
{
	if (!linkActive || trxTransmissionEnabled || isSending)
	{
		return;
	}

	for (uint32_t i = 0; i < n; i++)
	{
		uint32_t next = (lkRxIn + 1) % LK_RING_SIZE;

		if (next == lkRxOut)
		{
			return; // the computer is not reading: drop
		}
		lkRxRing[lkRxIn] = lkMuLawEncode(pcm[i]);
		lkRxIn = next;
	}
}

// ---------------------------------------------------------------------------
// Main loop
// ---------------------------------------------------------------------------
// A sound of the radio's own on the air (SSTV), by the same way as the computer's: from the next transmission until NULL.
// It is asked for 8000 samples a second in the interrupt. The link need not be on.
void linkPlay(int16_t (*source)(void), uint8_t gain)
{
	lkSourceGain = gain;
	lkSource = source;
}

bool linkPttIsDown(void)
{
	return lkPtt;
}

static int lkAddFrame(int pos, uint8_t type, const uint8_t *data, int len)
{
	uint8_t sum = (uint8_t) (type + len);

	if ((pos + len + 4) > LK_OUT_MAX)
	{
		return pos;
	}

	lkOut[pos++] = LK_SYNC;
	lkOut[pos++] = type;
	lkOut[pos++] = (uint8_t) len;
	for (int i = 0; i < len; i++)
	{
		lkOut[pos++] = data[i];
		sum += data[i];
	}
	lkOut[pos++] = sum;

	return pos;
}

void linkPacket(const uint8_t *frame, uint32_t len)
{
	if (linkActive)
	{
		lkPacket = frame;
		lkPacketLen = len;
	}
}

static int lkAddPacket(int pos)
{
	uint8_t part[241];

	for (uint32_t at = 0; at < lkPacketLen; )
	{
		uint32_t n = (((lkPacketLen - at) > (sizeof(part) - 1)) ? (sizeof(part) - 1) : (lkPacketLen - at));

		part[0] = (((at + n) >= lkPacketLen) ? 1 : 0);
		memcpy(&part[1], &lkPacket[at], n);
		pos = lkAddFrame(pos, LK_R_PACKET, part, (int) (n + 1));
		at += n;
	}
	lkPacketLen = 0;

	return pos;
}

static int lkAddStatus(int pos, bool hasSignal)
{
	uint8_t s[29];
	// A/B listening hops between its sides all the time: the phone is told the selected one until something is heard
	bool hopping = uiAbIsSearching();
	const struct_codeplugChannel_t *ch = (hopping ? uiAbSelectedChannel() : currentChannelData);
	uint32_t rx = ch->rxFreq;
	uint32_t tx = ch->txFreq;
	int rssi = trxGetRSSIdBm(RADIO_DEVICE_PRIMARY);
	bool vfo = (menuSystemGetCurrentMenuNumber() == UI_VFO_MODE);

	s[0] = (uint8_t) ((trxTransmissionEnabled ? 0x01 : 0) | (hasSignal ? 0x02 : 0) | (vfo ? 0x04 : 0) |
			(((hopping ? ch->chMode : trxGetMode()) == RADIO_MODE_DIGITAL) ? 0x08 : 0) | (lkPtt ? 0x10 : 0) | (lkTxPlaying ? 0x20 : 0) |
			(uiAbEnabled() ? 0x40 : 0) | (uiAbSelectedIsB() ? 0x80 : 0));
	s[1] = (uint8_t) ((int8_t) ((rssi < -127) ? -127 : ((rssi > 0) ? 0 : rssi)));
	memcpy(&s[2], &rx, 4);
	memcpy(&s[6], &tx, 4);
	s[10] = (uint8_t) getBatteryPercentage();
	s[11] = (uint8_t) (((lkTxIn + LK_RING_SIZE - lkTxOut) % LK_RING_SIZE) / 16);
	memcpy(&s[12], ch->name, 16);
	s[28] = (uint8_t) menuSystemGetCurrentMenuNumber();

	return lkAddFrame(pos, LK_R_STATUS, s, sizeof(s));
}

// The screen, run-length coded (most of it is flat colour), in as many parts as
// it takes - one or more per pass, in whatever room the audio left.
static int lkAddScreen(int pos)
{
	const displayPixel_t *screen = displayGetPrimaryScreenBuffer(); // palette indices (HX8353E.h)
	const uint32_t pixels = (DISPLAY_SIZE_X * DISPLAY_SIZE_Y);

	while (lkScreenSending && ((pos + 4 + 4 + 3) <= LK_OUT_MAX))
	{
		uint8_t part[255];
		int n = 4;
		int room = (((LK_OUT_MAX - pos - 4) < 255) ? (LK_OUT_MAX - pos - 4) : 255);

		part[0] = lkScreenId;
		part[1] = (uint8_t) (lkScreenPos & 0xFF);
		part[2] = (uint8_t) (lkScreenPos >> 8);
		part[3] = ((displayLCD_Type & DIPLAYLCD_TYPE_RGB) ? 0x02 : 0);

		while (((n + 3) <= room) && (lkScreenPos < pixels))
		{
			displayPixel_t p = screen[lkScreenPos];
			uint16_t v = displayPixelToNative(p);
			uint32_t run = 1;

			while ((run < 255) && ((lkScreenPos + run) < pixels) && (screen[lkScreenPos + run] == p))
			{
				run++;
			}

			// Kept byte swapped for the LCD: the low byte is the colour's high one.
			part[n++] = (uint8_t) run;
			part[n++] = (uint8_t) (v & 0xFF);
			part[n++] = (uint8_t) (v >> 8);
			lkScreenPos += run;
		}

		if (lkScreenPos >= pixels)
		{
			part[3] |= 0x01;
			lkScreenSending = false;
		}

		pos = lkAddFrame(pos, LK_R_SCREEN, part, n);
	}

	return pos;
}

static void lkSend(bool hasSignal, uint32_t now)
{
	USBD_CDC_HandleTypeDef *hcdc = (USBD_CDC_HandleTypeDef *) hUsbDeviceFS.pClassData;
	int pos = 0;

	if ((hcdc == NULL) || (hcdc->TxState != 0))
	{
		return; // the last lot is still going
	}

	if (lkHelloPending)
	{
		uint8_t h[11] = { LINK_PROTOCOL_VERSION,
#if defined(PLATFORM_VARIANT_UV380_PLUS_10W)
				1,
#else
				0,
#endif
				lkResetReason };

		memcpy(&h[3], &lkResetPc, 4);
		memcpy(&h[7], &lkResetLr, 4);
		lkResetReason = 0; // told once
		lkResetPc = lkResetLr = 0;
		lkHelloPending = false;
		pos = lkAddFrame(pos, LK_R_HELLO, h, sizeof(h));
	}

	// Audio first: it is the part that must not wait.
	while ((pos < 1024) && (lkRxOut != lkRxIn))
	{
		uint8_t chunk[200];
		int n = 0;

		while ((n < (int) sizeof(chunk)) && (lkRxOut != lkRxIn))
		{
			chunk[n++] = lkRxRing[lkRxOut];
			lkRxOut = (lkRxOut + 1) % LK_RING_SIZE;
		}
		pos = lkAddFrame(pos, LK_R_AUDIO, chunk, n);
	}

	if (((now - lkStatusMs) >= LK_STATUS_MS) || (hasSignal != lkLastSignal))
	{
		lkStatusMs = now;
		lkLastSignal = hasSignal;
		pos = lkAddStatus(pos, hasSignal);
	}

	if (lkPacketLen != 0)
	{
		pos = lkAddPacket(pos);
	}

	if (lkScreenRequest && !lkScreenSending)
	{
		lkScreenRequest = false;
		lkScreenSending = true;
		lkScreenPos = 0;
		lkScreenId++;
	}
	// The screen always gets a share: audio stops at about 1KB and status is small, so at least
	// 700 bytes of every transfer are left for it. (It used to go only when audio left it room,
	// and a busy radio - audio flowing, a recording being encoded - never did: no screen at all.)
	if (lkScreenSending && (pos <= (LK_OUT_MAX - LK_SCREEN_SHARE)))
	{
		pos = lkAddScreen(pos);
	}

	if (pos > 0)
	{
		CDC_Transmit_FS(lkOut, (uint16_t) pos);
	}
}

static void lkRunCommands(uint32_t now)
{
	// One key at a time: pressed for as long as the remote asked, then released,
	// so the keyboard code sees an ordinary press.
	if ((lkKeyState == 1) && ((int32_t) (now - lkKeyUntil) >= 0))
	{
		linkVirtualKey = KEY_NONE;
		lkKeyUntil = now + 80;
		lkKeyState = 2;
	}
	else if ((lkKeyState == 2) && ((int32_t) (now - lkKeyUntil) >= 0))
	{
		linkVirtualButtons = 0;
		lkKeyUntil = now + 80; // a short gap before the next key
		lkKeyState = 3;
	}
	else if ((lkKeyState == 3) && ((int32_t) (now - lkKeyUntil) >= 0))
	{
		lkKeyState = 0;
	}

	if ((lkRotary != 0) && (rotaryData.Direction == 0))
	{
		int step = ((lkRotary > 0) ? 1 : -1);

		rotaryData.Direction = step;
		lkRotary -= step;
	}

	while (lkCmdOut != lkCmdIn)
	{
		linkCommand_t *c = &lkCmd[lkCmdOut];

		if ((c->type == LK_H_KEY) && (lkKeyState != 0))
		{
			break; // the last key is still held: this one waits
		}

		switch (c->type)
		{
			case LK_H_KEY:
				if (c->len >= 3)
				{
					linkVirtualButtons = ((c->data[1] & 0x01) ? BUTTON_SK1 : 0) | ((c->data[1] & 0x02) ? BUTTON_SK2 : 0) |
							((c->data[1] & 0x04) ? BUTTON_ORANGE : 0);
					linkVirtualKey = c->data[0];
					lkKeyUntil = now + ((c->data[2] < 5) ? 50 : (c->data[2] * 10));
					lkKeyState = 1;
				}
				break;
			case LK_H_ROTARY:
				if (c->len >= 1)
				{
					lkRotary += (int8_t) c->data[0];
				}
				break;
			case LK_H_FREQ:
				if ((c->len >= 4) && !trxTransmissionEnabled && (menuSystemGetCurrentMenuNumber() == UI_VFO_MODE))
				{
					uint32_t f;

					memcpy(&f, c->data, 4);
					uiVFOModeLinkSetFrequency((int) f);
				}
				break;
			case LK_H_AB:
				if (uiAbKeysActive() && (trxTransmissionEnabled == false))
				{
					uiAbToggle();
				}
				else
				{
					soundSetMelody(MELODY_ERROR_BEEP); // a menu is open, or A/B is off
				}
				break;
			case LK_H_BYE:
				lkByeSaid = true;
				lkLastRxMs = now - LK_IDLE_MS - 1; // closes in linkTick()
				break;
		}

		lkCmdOut = (lkCmdOut + 1) % LK_CMD_QUEUE;
	}
}

static void lkClose(void)
{
	linkActive = false;
	lkPtt = false;
	lkPttRequest = false;
	lkPttLatchedOff = false;
	linkVirtualKey = KEY_NONE;
	linkVirtualButtons = 0;
	lkKeyState = 0;
	lkRotary = 0;
	lkScreenSending = false;
	lkScreenRequest = false;
	lkPacketLen = 0;
	uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, 2000, "USB link off", false);
}

static void lkWatchdogStart(void)
{
	IWDG->KR = 0xCCCC; // start (this also switches the LSI on)
	IWDG->KR = 0x5555; // unlock PR and RLR
	IWDG->PR = 6;      // LSI / 256
	IWDG->RLR = LK_WDOG_RELOAD;
	for (uint32_t i = 0; (i < 100000) && (IWDG->SR != 0); i++)
	{
		// the new values crossing into the LSI clock domain
	}
	IWDG->KR = 0xAAAA;
	lkWdogOn = true;
}

void linkWatchdogFeed(void)
{
	if (lkWdogOn)
	{
		IWDG->KR = 0xAAAA;
	}
}

// Called from HardFault_Handler with the stacked exception frame.
void linkFaultReset(uint32_t *frame, uint32_t reason)
{
	lkCrash[1] = reason;
	lkCrash[2] = frame[6]; // PC
	lkCrash[3] = frame[5]; // LR
	lkCrash[0] = LK_CRASH_MAGIC;
	NVIC_SystemReset();
}

static void lkCheckLastReset(void)
{
	if (lkCrash[0] == LK_CRASH_MAGIC)
	{
		lkResetReason = 1;
		lkResetPc = lkCrash[2];
		lkResetLr = lkCrash[3];
	}
	else if (RCC->CSR & RCC_CSR_IWDGRSTF)
	{
		lkResetReason = 2;
	}
	lkCrash[0] = 0;
	RCC->CSR |= RCC_CSR_RMVF;
}

void linkTick(bool hasSignal)
{
	static bool wasActive = false;
	static bool bootChecked = false;
	uint32_t now = ticksGetMillis();

	if (!bootChecked)
	{
		bootChecked = true;
		lkCheckLastReset();
	}

	if (linkActive && !lkWdogOn)
	{
		lkWatchdogStart(); // from the first link on, until the radio is switched off
	}
	linkWatchdogFeed();

	if (linkActive && !wasActive)
	{
		uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, 2000, "USB link on", false);
	}
	wasActive = linkActive;

	if (linkActive && ((int32_t)(now - lkLastRxMs) > (int32_t) LK_IDLE_MS)) // signed: the interrupt can have set it after now was read
	{
		bool bye = lkByeSaid;

		lkClose(); // the computer went away (or said BYE)
		wasActive = false;
		if (!bye)
		{
			MX_USB_DEVICE_DeInit(); // disconnects from the bus
			lkUsbRestartAt = (now + LK_USB_RESTART_GAP_MS) | 1U;
		}
	}
	if (lkUsbRestartAt && ((int32_t)(now - lkUsbRestartAt) >= 0))
	{
		lkUsbRestartAt = 0;
		MX_USB_DEVICE_Init(); // a fresh USB core: the PC sees the radio plugged in again
	}

	// PTT: only while the remote keeps asking, and never past the hard limit.
	{
		bool want = (linkActive && lkPttRequest && ((int32_t)(now - lkLastPttMs) < (int32_t) LK_PTT_HOLD_MS));

		if (!want)
		{
			lkPttLatchedOff = false;
		}
		else if (!lkPtt && !lkPttLatchedOff)
		{
			lkPttStartMs = now;
		}

		if (want && ((now - lkPttStartMs) > LK_MAX_TX_MS))
		{
			lkPttLatchedOff = true;
		}

		lkPtt = (want && !lkPttLatchedOff);
	}

	// While transmitting for the remote, or a sound of our own: play its audio out of PC8 and have the
	// C6000 listen to that instead of the microphone. The setting is repeated
	// because the transmit code writes its own value when it keys up.
	if (trxTransmissionEnabled && (lkPtt || (lkSource != NULL)))
	{
		if (!lkPwmOn)
		{
			lkPwmStart();
		}

		if (!lkCodecTouched || ((now - lkCodecMs) >= LK_CODEC_MS))
		{
			SPI0WritePageRegByte(0x04, 0xE0, LK_C6000_CODEC_PTT);
			if (lkSource != NULL)
			{
				HRC6000SetMicGainFM(lkSourceGain);
				lkGainTouched = true;
			}
			lkCodecTouched = true;
			lkCodecMs = now;
		}
	}
	else
	{
		if (lkPwmOn)
		{
			lkPwmStop();
		}

		if (lkGainTouched)
		{
			HRC6000SetMicGainFM(nonVolatileSettings.micGainFM);
			lkGainTouched = false;
		}

		// FM receive sets its own value (HRC6000SetFMRx); DMR keeps whatever is
		// there, so give the microphone back for the next local PTT.
		if (lkCodecTouched && !trxTransmissionEnabled)
		{
			if (trxGetMode() == RADIO_MODE_DIGITAL)
			{
				SPI0WritePageRegByte(0x04, 0xE0, LK_C6000_CODEC_DMR);
			}
			lkCodecTouched = false;
		}
	}

	if (!linkActive)
	{
		return;
	}

	// Keep the radio awake enough for USB, as the CPS does.
	if ((now - lkEcoMs) >= 1000)
	{
		lkEcoMs = now;
		rxPowerSavingSetState(ECOPHASE_POWERSAVE_INACTIVE);
	}

	lkRunCommands(now);
	lkSend(hasSignal, now);
}

#endif
