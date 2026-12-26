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
// All Mode: the P25 Phase 1 mode (FM -> DMR -> P25 -> FM), receive and transmit.
//
// The receive path is RadioFoundry's (https://github.com/RadioFoundry/RadioFoundry,
// MIT licence, LICENSE.RadioFoundry next to this file), taken over as it is:
//   FM copy           the HR-C6000's FM receive RAM, the discriminator at 8 kHz
//                     (modem-hrc6000.md 10.6, as the UV380 family's air_tap); read
//                     here, the same set-up as the raw capture below
//   rfAirSoftmodem.c  discriminator samples to symbol chunks (core/air/air_softmodem.c).
//                     Replaced the chip's correlator records (rfHrc6000AirRx.c) on
//                     8 Dec 2026: the same hotspot signal, captured raw, decoded on the
//                     PC with no bit errors while the correlator path locked badly
//   rfAirFramer.c     sync search with a level fit, frames cut from the chunks
//                     (core/air/air_framer.c)
//   rfP25Rx.c         the P25 mode for the framer: the NID read behind each sync
//                     gives the unit's length (core/p25/p25_rx.c)
//   rfP25Unit.c       NID, link control, header, terminator (core/p25/p25_unit.c)
//   rfFec*.c          BCH, Golay, Hamming, Reed-Solomon (core/fec)
// Voice: RadioFoundry's IMBE decoder (rfImbe*.c) to the speaker, its encoder
// (rfImbeEnc.c, rfMbeEst.c) and call transmitter (rfP25CallTx.c) from the mic.
// D-STAR is not in this source: it is only in the official releases of TA8BMO All Mode.
// C4FM and NXDN: rfYsf.c, rfNxdn.c and the DMR vocoder. M17: rfM17.c (link layer)
// and Codec2 3200 (rfCodec2.c, LGPL-2.1: LICENSE.codec2 next to it) both ways.
// ---------------------------------------------------------------------------

#include "functions/p25RxTest.h"
#include "user_interface/uiLocalisation.h"
#include "functions/rfHrc6000AirRx.h"
#include "functions/rfAirFramer.h"
#include "functions/rfAirSoftmodem.h"
#include "functions/rfP25.h"
#include "functions/rfImbe.h"
#include "functions/rfMbeEst.h"
#include "functions/rfMbeDsp.h"
#include "functions/rfYsf.h"
#include "functions/rfNxdn.h"
#include "functions/rfM17.h"
#include "functions/rfModeHunt.h"
#include "functions/allMode.h"
#include "functions/rptList.h"
#include "functions/rfCodec2.h"
#include "hardware/AT1846S.h"
#include "dmr_codec/codec.h"
#include "functions/fiveToneDecode.h"
#include "functions/link.h"
#include "functions/modeArena.h"
#include "functions/digModes.h"
#include "functions/p25Trunk.h"
#include "functions/voiceRecorder.h"
#include "interfaces/i2s.h"
#include "functions/trx.h"
#include "functions/codeplug.h"
#include "functions/settings.h"
#include "functions/ticks.h"
#include "functions/rxPowerSaving.h"
#include "interfaces/batteryAndPowerManagement.h"
#include "functions/voicePrompts.h"
#include "hardware/HR-C6000.h"
#include "hardware/radioHardwareInterface.h"
#include "interfaces/hr-c6000_spi.h"
#include "interfaces/interrupts.h"
#include "io/keyboard.h"
#include "io/buttons.h"
#include "functions/sound.h"
#include "io/LEDs.h"
#include "user_interface/uiUtilities.h"
#include "user_interface/menuSystem.h"
#include "main.h"
#include "usbd_cdc_if.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

#define P25M_ACTIVE_MS       1500u     // a call counts as being heard this long after its last unit
#define P25T_RUN_MAX_MS      (10u * 60u * 1000u)
#define P25T_COPY_HZ         8000u     // the FM copy's sample rate
#define P25T_SAMPLE_US       125u
#define CAP_HALF             256u      // samples in one half of the FM receive RAM

typedef struct
{
	// The soft modem, and one half of the FM copy as samples for it
	air_softmodem_t sm;
	int16_t samples[CAP_HALF];
	uint16_t rms;        // the last 250 ms: about 18000 on FM noise, the P25 signal about 15600 (8 Dec)
	uint32_t idxBase;    // added to the FM copy's sample index: it starts again at 0 after each transmission
	uint32_t idxLast;
	// The framer and the P25 mode's context, and the framer's unit buffer
	air_framer_t fr;
	union
	{
		struct
		{
			p25_rx_t rx;       // P25: the framer's mode context
			p25Trunk_t trk;    // ... and the trunked system listened to (Dijital Modlar: P25 Trunk)
			uint8_t trkWant;   // the setting trk was started with
			uint8_t trkSkip;   // halves of the FM copy still of the channel left
			uint32_t trkHz;    // where the receiver is, 0: not known (the channel's)
			uint8_t trkShown;  // the state the screen shows (p25ModeUiTick)
			bool enc;          // the call says it is encrypted: not played (p25tCipher)
			bool encKnown;     // ... or that it is not: one word against it is not enough
			uint8_t encOnce;   // the ALGID that spoke against it last, 0: none
		};
		struct
		{
			ysf_fich_t fich;   // the last FICH read (or counted on, see ysfRxFrame)
			bool fichOk;
			bool ended;        // a terminator came: the call is over
			bool srcOk;
			uint8_t src[YSF_CALLSIGN_LEN + 1u];
			uint8_t dst[YSF_CALLSIGN_LEN + 1u];
			uint32_t frames;
			uint32_t fichBad;
		} y;                  // C4FM
		struct
		{
			nxdn_lich_t lich;  // the last LICH read (a frame whose LICH was hit goes by it)
			bool lichOk;
			bool ended;        // the end (TX_REL) came: the call is over
			bool idOk;         // src / dst from a VCALL (header, superframe or a stolen FACCH1)
			bool ranOk;
			bool group;
			uint8_t ran;
			uint8_t sfMask;    // the superframe's quarters in hand (bit 0 the first)
			uint8_t sf[NXDN_L3_BYTES];
			uint16_t src;
			uint16_t dst;
			uint32_t frames;
			uint32_t lichBad;
			uint32_t voiceMs;  // NXDN96: when the last voice frame came
			uint8_t efr;       // NXDN96: full rate voice when over NXDN_EFR_SURE; not ours to play
			bool enc;          // the VCALL says it is encrypted: not played
		} n;                  // NXDN
		struct
		{
			uint8_t lsf[M17_LSF_BYTES];   // the call's LSF: its own frame, or put together from the stream frames' LICH
			m17_lich_acc_t acc;
			bool lsfOk;
			bool ended;        // the last stream frame (EOS) or the end marker came: the call is over
			bool mute;         // the LSF says encrypted, or Codec2 1600: not played
			bool enc;          // the first of the two
			uint8_t can;
			bool srcMeta;      // src is out of the META field: the station behind a repeater or a hotspot
			char src[M17_CALL_CHARS + 2u];
			char dst[M17_CALL_CHARS + 2u];
			uint32_t frames;
			uint32_t skipped;  // stream frames too damaged to play
		} m;                  // M17
	};
	uint8_t hard[P25_UNIT_BYTES_MAX];
	int8_t soft[P25_UNIT_SYMS_MAX];

	// What the screen shows
	uint32_t units[16];
	uint32_t coasted;    // LDUs placed by the call's order (their NID lost)
	uint32_t lost;       // signal lost
	uint32_t lcOk;
	uint32_t lcBad;
	uint32_t lastUnitMs;
	uint16_t lastNac;
	uint8_t lastDuid;
	int8_t lastNidErrs;
	bool any;
	bool lcValid;
	bool tgOnly;         // the talk group from a header, no caller yet
	uint8_t lcf;
	uint16_t tg;
	uint32_t dst;
	uint32_t src;
} p25t_t;

// p25t, pv and p25ov (below) lie one after the other in the mode arena (modeArena.h, RAM plan stage 3), which the mode
// holds from digModeStart() until p25ModeStop() or p25ModeUiTick() gives it back: nothing here touches them outside
// that. The arena is not cleared at start-up, and the last owner's leftovers are in it: digModeStart() clears p25t,
// p25vInit() pv; p25ov is set up by capChipOn() and p25TxRun() before it is read
#define P25A_ALIGN(n)        ((((uint32_t)(n)) + 7u) & ~7u)
#define P25A_PV_OFF          P25A_ALIGN(sizeof(p25t_t))
#define p25t                 (*(p25t_t *)(void *)&modeArenaMem[0])
// The flag the interrupt handlers ask: in .bss, so it is false from power on
static volatile bool p25tActive = false;
// The chip is in the FM copy set-up (both the receive test and the raw capture use it): the system interrupt is the
// copy's
static volatile bool p25tCapture = false;
// A P25 transmission from the receive test (PTT): the interrupts are the transmitter's (the TX section below)
static volatile bool p25tTx = false;
// Which digital mode is on: P25, or C4FM (System Fusion) or NXDN - the same chain with their framer modes and the DMR
// vocoder (AMBE+2) in place of IMBE - or M17 (Codec2 3200 in its place)
#define DIG_P25              0u
#define DIG_YSF              1u
#define DIG_NXDN             2u
#define DIG_M17              3u
#define DIG_DSTAR            4u        // MBE at 2400 bit/s
#define DIG_HUNT             5u        // none yet: which one is on the frequency is being looked for (rfModeHunt.c)
static volatile bool p25mOn = false;        // the mode is on
static volatile bool p25mSvcRun;            // the service may run (below)
static volatile uint8_t p25mKind = DIG_P25;
static volatile bool p25mHunting = false;   // the engine is on, but no mode is: for the screens the radio is on DMR
static volatile uint8_t huntFound;          // digModeHuntFound()
static volatile uint16_t huntSounds;        // digModeHuntSounds()
static volatile uint16_t huntQuiet;         // ... and digModeHuntQuietMs()
#define p25mUp               (p25mOn && (p25mHunting == false))
#define p25mP25              (p25mKind == DIG_P25)
#define p25mYsf              (p25mKind == DIG_YSF)
#define p25mNxdn             (p25mKind == DIG_NXDN)
#define p25mM17              (p25mKind == DIG_M17)
#define p25mAmbe             (p25mYsf || p25mNxdn)   // the modes on the DMR vocoder
static void p25TxSysISR(void);
static void p25TxSlotISR(void);
static bool p25TxRun(void);

// The FM copy (the capture section below)
#define CAP_RING           4u        // halves ISR -> task (a power of two)
static void capChipOn(void);
static void capChipOff(void);
static bool capTake(int16_t *dst, uint32_t *sampleIdx);
static int16_t *huntSamples(void);

// ---------------------------------------------------------------------------
// The interrupt side: the records are RadioFoundry's driver's
// ---------------------------------------------------------------------------
bool p25RxTestIsActive(void)
{
	return p25tActive;
}

static void p25CaptureSysISR(void);

void p25RxTestSysISR(void)
{
	if (p25tTx)
	{
		p25TxSysISR();
		return;
	}
	if (p25tCapture)
	{
		p25CaptureSysISR();
		return;
	}
	rfAirRxIsrSys();
}

void p25RxTestTimeslotISR(void)
{
	if (p25tTx)
	{
		p25TxSlotISR();
		return;
	}
	rfAirRxIsrTimeslot();
}

// ---------------------------------------------------------------------------
// The task side: units from the framer
// ---------------------------------------------------------------------------
// ---------------------------------------------------------------------------
// The voice (step 2): each LDU's nine IMBE frames (rfP25Unit.c p25_ldu_voice_get: FEC and descrambling) are
// queued, decoded by the full-rate decoder (rfImbeDec.c, RadioFoundry core/mbe) to 160 samples at 8 kHz, and played
// through the HR-C6000's prompt tone FIFO: the chip stays in FM for the FM copy, and in FM only that FIFO reaches the
// line out, not I2S (modem-hrc6000.md 8 and 8.1). The FIFO holds 64 samples (8 ms) and drains at 8 kHz on the chip's
// clock: 4:0x88 bit 0 says full, 32 samples a write to page 3 address 0x00.
// The task decodes up to three frames ahead into a ring; TIM7 (unused elsewhere) interrupts every 2 ms and moves the
// ring into the FIFO, so the screen and the soft modem don't starve it (the first build fed it from the task loop and
// stuttered). Playback starts once one LDU is queued and two frames of silence lead (RadioFoundry p25Voice.c).
// ---------------------------------------------------------------------------
#define P25V_QUEUE           32u       // frames, a power of two: two LDUs and room for jitter
#define P25V_PRIME           9u        // frames queued before playback starts: one LDU
#define P25V_LEAD            2u        // frames of silence first
#define P25V_IDLE_STOP       10u       // frames in a row with nothing queued (200 ms): the call is over
#define P25V_CHUNK           32u       // samples per FIFO write
#define P25V_RING            (3u * MBE_FRAME_LEN)   // decoded samples ahead (60 ms); whole frames and chunks fit it
#define P25V_TICK_US         2000u     // TIM7 period
#define YSFR_BAD_FIXES       6u        // C4FM: repetition code corrections past which a voice frame counts as bad

typedef struct
{
	uint8_t q[P25V_QUEUE][P25_IMBE_BYTES];
	uint8_t qErrs[P25V_QUEUE];
	uint8_t qHead;       // the unit hook and the decoder both run in the task
	uint8_t qTail;
	union
	{
		// P25: the IMBE decoder's kept and scratch memory (rfImbe.h, rfMbe.h). D-STAR: the 2400 bit/s decoder's, on the
		// same synthesis core
		struct
		{
			union
			{
				imbe_dec_state_t st;
			};
			mbe_params_t pr;
			mbe_state_t ms;
			mbe_frame_t prev;
			mbe_frame_t cur;
			int32_t buf[MBE_BUF_WORDS];
		};
		// M17: the Codec2 decoder's state, and the scratch that Codec2 (both ways) and rfM17's frame decoding share:
		// they take turns in the HR-C6000 task, and the transmitter's encoder has it while the receiver is off
		struct
		{
			c2_dec_t c2;
			uint32_t m17Scratch[C2_SCRATCH_BYTES / 4u];
		};
	};
	// Decoded samples: the task writes whole frames at wr, TIM7 reads chunks at rd (free-running counts)
	int16_t ring[P25V_RING];
	volatile uint32_t wr;
	volatile uint32_t rd;
	uint8_t chunk[2u * P25V_CHUNK];   // TIM7's
	volatile bool playing;            // TIM7 feeds the FIFO
	bool ending;                      // the call is over: stop once the ring is empty
	uint8_t lead;
	uint8_t idle;
	uint8_t saved06;
	// What the screen shows
	uint32_t frames;     // frames decoded from the queue
	uint32_t bad;        // of them, ones the FEC could not trust (the decoder repeats the last good one)
	uint32_t empty;      // frames with nothing queued during a call (concealed)
	volatile uint32_t late;   // TIM7 found the ring empty while playing: 32 samples of silence went out
	uint32_t overflow;   // frames dropped, the queue full
} p25voice_t;

#define P25A_OV_OFF          (P25A_PV_OFF + P25A_ALIGN(sizeof(p25voice_t)))
#define pv                   (*(p25voice_t *)(void *)&modeArenaMem[P25A_PV_OFF])
// The hunt has the voice's place, and its last samples the transmitter's: neither runs during it. The samples stay there
// when the mode found starts and its voice takes the hunt's place back
#define huntMem              (*(modeHunt_t *)(void *)&modeArenaMem[P25A_PV_OFF])
_Static_assert(sizeof(modeHunt_t) <= sizeof(p25voice_t), "the mode hunt no longer fits the voice's memory");
_Static_assert((P25T_COPY_HZ == MODEHUNT_HZ) && (CAP_HALF <= MODEHUNT_FEED), "the mode hunt is made for the capture's samples");
static imbe_mem_t pvMem;
static uint32_t yvImbe;            // C4FM: the queue's places that hold a VW frame (IMBE), not a DN one (AMBE+2)
_Static_assert(P25V_QUEUE <= 32u, "yvImbe has one bit for each place of the queue");
_Static_assert((C2_SCRATCH_BYTES % 4u) == 0u, "the Codec2 scratch is kept as words");
_Static_assert(M17_WORK_BYTES <= C2_SCRATCH_BYTES, "rfM17's decoding memory must fit the Codec2 scratch");
#define M17_WORK             ((void *)pv.m17Scratch)

// A key beep (sound.c's beep task) goes through the same prompt tone FIFO, and turns it off (4:0x06 bit 1) when it
// ends. While a beep or a melody plays the voice is not written (the beep would stutter and the two mix); it runs on,
// dropped, so the call keeps its time. Then, once the beep task has been quiet a while, the FIFO goes on again: the
// call goes on being heard (it was silent after a beep until the next call)
extern volatile int16_t sine_beep_duration;
// The line out's own lowest step (4:0x37) is still loud in a quiet room. FM has the AT1846S's volume under it in the lower
// half of the knob (applicationMain.c updateVolumeGain); these modes have this, at the FIFO: 0 dB in the middle, -12 dB at
// the bottom. Not in the ring, which the USB link takes its voice from
static volatile uint16_t pvSpkGain = 256u;     // in 1/256

void digModeSetVolume(int8_t volume)
{
	int32_t down = (((volume < 0) && (volume >= -31)) ? -(int32_t) volume : 0);

	// 2^(-2 x down / 31): 6 dB for a halving, two of them at the bottom
	pvSpkGain = (uint16_t) mbe_exp2_q11((8 << 11) - ((2 * 2048 * down) / 31));
}

#define P25V_BEEP_HOLD       10u       // TIM7 ticks (20 ms) of quiet after a beep before the voice takes the FIFO back
static volatile uint8_t pvBeepHold;
static uint8_t pvBeepOdd;

// TIM7: up to two chunks into the FIFO while it has room
void TIM7_IRQHandler(void)
{
	TIM7->SR = 0;
	if (pv.playing == false)
	{
		pvBeepHold = 0;
		return;
	}
	if ((sine_beep_duration > 0) || soundMelodyIsPlaying())
	{
		pvBeepHold = P25V_BEEP_HOLD;
		pvBeepOdd ^= 1u;
		if ((pvBeepOdd != 0u) && ((pv.wr - pv.rd) >= P25V_CHUNK))
		{
#if defined(LINK_EDITION)
			linkVoiceChunk(&pv.ring[pv.rd % P25V_RING], P25V_CHUNK);
#endif
			pv.rd += P25V_CHUNK;   // 32 samples every other 2 ms tick: 8 kHz, as the FIFO would have taken them
		}
		return;
	}
	if (pvBeepHold != 0u)
	{
		pvBeepHold--;
		if (pvBeepHold != 0u)
		{
			return;
		}
		if (SPI0WritePageRegByte(0x04, 0x06, (uint8_t)(pv.saved06 | 0x02)) != 0)   // the FIFO on again
		{
			pvBeepHold = 1u;
			return;
		}
	}
	for (uint8_t n = 0; n < 2u; n++)
	{
		uint8_t full = 0;

		if ((SPI0ReadPageRegByte(0x04, 0x88, &full) != 0) || (full & 0x01))
		{
			return;
		}
		uint32_t rd = pv.rd;

		if ((pv.wr - rd) >= P25V_CHUNK)
		{
			const int16_t *src = &pv.ring[rd % P25V_RING];

			for (uint16_t k = 0; k < P25V_CHUNK; k++)
			{
				uint16_t v = (uint16_t)(int16_t)(((int32_t) src[k] * (int32_t) pvSpkGain) / 256);

				pv.chunk[2u * k] = (uint8_t)(v >> 8);
				pv.chunk[2u * k + 1u] = (uint8_t)v;
			}
		}
		else
		{
			memset(pv.chunk, 0, sizeof(pv.chunk));
			pv.late++;
		}
		if (SPI0WritePageRegByteArray(0x03, 0x00, pv.chunk, (uint8_t)sizeof(pv.chunk)) != 0)
		{
			return;
		}
		if ((pv.wr - rd) >= P25V_CHUNK)
		{
#if defined(LINK_EDITION)
			linkVoiceChunk(&pv.ring[rd % P25V_RING], P25V_CHUNK);
#endif
			pv.rd = rd + P25V_CHUNK;
		}
	}
}

static void p25vTimer(bool on)
{
	if (on)
	{
		uint32_t clk = HAL_RCC_GetPCLK1Freq();

		if ((RCC->CFGR & RCC_CFGR_PPRE1) != RCC_CFGR_PPRE1_DIV1)
		{
			clk *= 2u;   // APB1 timers run at twice a divided bus clock
		}
		__HAL_RCC_TIM7_CLK_ENABLE();
		TIM7->CR1 = 0;
		TIM7->PSC = (uint16_t)((clk / 1000000u) - 1u);   // 1 MHz
		TIM7->ARR = P25V_TICK_US - 1u;
		TIM7->CNT = 0;
		TIM7->EGR = TIM_EGR_UG;
		TIM7->SR = 0;
		TIM7->DIER = TIM_DIER_UIE;
		HAL_NVIC_SetPriority(TIM7_IRQn, 5, 0);   // the FreeRTOS-aware level: the SPI functions mask it
		HAL_NVIC_EnableIRQ(TIM7_IRQn);
		TIM7->CR1 = TIM_CR1_CEN;
	}
	else
	{
		TIM7->CR1 = 0;
		TIM7->DIER = 0;
		HAL_NVIC_DisableIRQ(TIM7_IRQn);
		TIM7->SR = 0;
	}
}

// The voice decoder from the start: Codec2's for M17, else the IMBE decoder's (C4FM and NXDN use the DMR vocoder: its
// own start is codecInitInternalBuffers()). The two share their memory, so only the mode's own is touched
static void pvDecReset(void)
{
	if (p25mM17)
	{
		c2_dec_init(&pv.c2);
	}
	else
	{
		imbe_dec_init(&pvMem);
	}
}

static void p25vInit(void)
{
	memset((void *)&pv, 0, sizeof(pv));
	pvMem.s = &pv.st;
	pvMem.p = &pv.pr;
	pvMem.mbe.s = &pv.ms;
	pvMem.mbe.prev = &pv.prev;
	pvMem.mbe.cur = &pv.cur;
	pvMem.mbe.buf = pv.buf;
	pvDecReset();
}

// The nine voice frames of an LDU into the queue
static void p25vQueueLdu(const uint8_t *unit)
{
	for (uint8_t n = 0; n < 9u; n++)
	{
		if ((uint8_t)(pv.qHead - pv.qTail) >= P25V_QUEUE)
		{
			pv.overflow++;
			continue;
		}
		uint8_t i = (uint8_t)(pv.qHead % P25V_QUEUE);

		pv.qErrs[i] = (uint8_t)p25_ldu_voice_get(unit, n, pv.q[i]);
		pv.qHead++;
	}
}

static void p25vStop(void)
{
	if (p25mHunting)
	{
		return;                                               // no voice, and its memory is the hunt's
	}
	if (pv.playing)
	{
		pv.playing = false;                                   // TIM7 stops feeding
		SPI0WritePageRegByte(0x04, 0x06, pv.saved06);         // the prompt tone FIFO off
		disableAudioAmp(AUDIO_AMP_MODE_RF);
	}
	pv.ending = false;
	pv.wr = pv.rd = 0;
	pvDecReset();                                             // the next call starts with no prediction
}

// A voice frame that was lost on the air, in the modes whose decoder does not see to it itself (M17's Codec2, the DMR
// vocoder): the last good one again, half as loud each time, then silence
#define VOICE_REPEATS        3u

// The gain over a frame, from after `before` repeats to after `now` of them: no clicks at a loss and behind it
static void voiceFade(int16_t *pcm, uint8_t before, uint8_t now)
{
	int32_t start = ((before >= VOICE_REPEATS) ? 0 : (256 >> before));
	int32_t end = ((now >= VOICE_REPEATS) ? 0 : (256 >> now));

	if ((start == 256) && (end == 256))
	{
		return;
	}
	for (uint16_t i = 0; i < MBE_FRAME_LEN; i++)
	{
		int32_t gain = start + (((end - start) * (i + 1)) / (int32_t)MBE_FRAME_LEN);

		pcm[i] = (int16_t)((pcm[i] * gain) / 256);
	}
}

// C4FM DN and NXDN: 49 AMBE+2 bits (DMR's vocoder) to 160 samples; NULL: a frame too damaged to play. Silence while a
// voice prompt plays: the prompts use the same decoder memory
static uint8_t ambeLast[7];
static uint8_t ambeRepeat = VOICE_REPEATS;   // how often it was repeated (VOICE_REPEATS: nothing to repeat)

static void ambevDecode(const uint8_t *ambe7, int16_t *pcm)
{
	uint16_t bits[49];
	uint8_t before = ambeRepeat;

	if (ambe7 != NULL)
	{
		memcpy(ambeLast, ambe7, sizeof(ambeLast));
		ambeRepeat = 0;
	}
	else if (ambeRepeat < VOICE_REPEATS)
	{
		ambeRepeat++;
	}
	if (voicePromptsIsPlaying() || ((ambe7 == NULL) && (before >= VOICE_REPEATS)))
	{
		memset(pcm, 0, MBE_FRAME_LEN * sizeof(int16_t));
		return;
	}
	for (uint8_t i = 0; i < 49u; i++)
	{
		bits[i] = (uint16_t)((ambeLast[i >> 3] >> (7u - (i & 7u))) & 1u);
	}
	codecDecodeAmbe49ToPcm(bits, pcm);
	voiceFade(pcm, before, ambeRepeat);
}

// NXDN: one voice channel (72 bits as DMR's AMBE+2 frames) through DMR's own FEC (initFrame) to 160 samples
_Static_assert(NXDN_VCH_BYTES <= P25_IMBE_BYTES, "an NXDN voice channel must fit the voice queue");
static void ytxPack(const uint16_t *bits49, uint8_t *ambe7);
static void nxdnvDecode(const uint8_t *vch, int16_t *pcm)
{
	uint16_t bits[49];
	uint8_t ambe7[7];

	initFrame((uint8_t *)vch, bits);
	ytxPack(bits, ambe7);
	ambevDecode(ambe7, pcm);
}

// M17: one Codec2 3200 frame (8 bytes, half a stream frame's payload) to 160 samples
_Static_assert(C2_FRAME_BYTES <= P25_IMBE_BYTES, "a Codec2 frame must fit the voice queue");
_Static_assert(C2_FRAME_SAMPLES == MBE_FRAME_LEN, "a Codec2 3200 frame must be the voice ring's 20 ms");
static uint8_t m17vLast[C2_FRAME_BYTES];
static uint8_t m17vRepeat = VOICE_REPEATS;   // how often it was repeated (VOICE_REPEATS: nothing to repeat)

// c2 NULL: a frame that was lost on the air, or is not here in time
static void m17vDecode(const uint8_t *c2, int16_t *pcm)
{
	uint8_t previous = m17vRepeat;

	if (c2 != NULL)
	{
		memcpy(m17vLast, c2, C2_FRAME_BYTES);
		m17vRepeat = 0;
	}
	else if (m17vRepeat >= VOICE_REPEATS)
	{
		memset(pcm, 0, MBE_FRAME_LEN * sizeof(int16_t));
		return;
	}
	else
	{
		m17vRepeat++;
	}
	c2_decode(&pv.c2, pcm, m17vLast, pv.m17Scratch);
	voiceFade(pcm, previous, m17vRepeat);
}

static bool yvWasImbe;             // C4FM: the last one played was VW

// The next 160 samples into pcm: silence first, then the queue; false once the call is over. *asSent: they are what the
// station sent, not a repeat or silence in place of a frame that was damaged or is missing
static bool p25vNextFrame(int16_t *pcm, bool *asSent)
{
	*asSent = false;
	if (pv.lead != 0)
	{
		pv.lead--;
		memset(pcm, 0, MBE_FRAME_LEN * sizeof(int16_t));
		return true;
	}
	if (pv.qHead != pv.qTail)
	{
		uint8_t i = (uint8_t)(pv.qTail % P25V_QUEUE);
		uint32_t badBefore = pv.bad;

		if (p25mM17)
		{
			if (pv.qErrs[i] != 0u)
			{
				pv.bad++;
			}
			m17vDecode(((pv.qErrs[i] != 0u) ? NULL : pv.q[i]), pcm);
		}
		else if (p25mNxdn)
		{
			if (pv.qErrs[i] != 0u)
			{
				pv.bad++;
				ambevDecode(NULL, pcm);
			}
			else
			{
				nxdnvDecode(pv.q[i], pcm);
			}
		}
		else if (p25mYsf)
		{
			yvWasImbe = ((yvImbe & (1uL << i)) != 0u);
			if (yvWasImbe)
			{
				if (IMBE_ERRS_REPEAT(pv.qErrs[i]))
				{
					pv.bad++;
				}
				imbe_dec_frame(&pvMem, pv.q[i], pv.qErrs[i], pcm);
			}
			else
			{
				if (pv.qErrs[i] > YSFR_BAD_FIXES)
				{
					pv.bad++;
					ambevDecode(NULL, pcm);
				}
				else
				{
					ambevDecode(pv.q[i], pcm);
				}
			}
		}
		else
		{
			if (IMBE_ERRS_REPEAT(pv.qErrs[i]))
			{
				pv.bad++;
			}
			imbe_dec_frame(&pvMem, pv.q[i], pv.qErrs[i], pcm);
		}
		pv.qTail++;
		pv.frames++;
		pv.idle = 0;
		*asSent = ((pv.bad == badBefore) && (IMBE_ERRS_TOTAL(pv.qErrs[i]) <= YSFR_BAD_FIXES));
		return true;
	}
	if (++pv.idle > P25V_IDLE_STOP)
	{
		return false;
	}
	pv.empty++;
	if (p25mM17)
	{
		if (p25t.m.ended)
		{
			m17vRepeat = VOICE_REPEATS;   // the call is over: nothing is missing
		}
		m17vDecode(NULL, pcm);
	}
	else if ((p25mP25 == false) && ((p25mYsf && yvWasImbe) == false))
	{
		memset(pcm, 0, MBE_FRAME_LEN * sizeof(int16_t));
	}
	else
	{
		imbe_dec_frame(&pvMem, imbe_silence, IMBE_ERRS_LOST, pcm);   // concealed: the last frame, then silence
	}
	return true;
}

// ---------------------------------------------------------------------------
// The talkers' levels. The decoders give out what the station sent, and stations differ by 20 dB and more: one shouts,
// the next can hardly be heard. Slow, so that nothing moves inside a word: the mean level (in dB) of the last second of
// speech is brought to VLV_TARGET. Pauses, noise, and frames that were damaged or repeated move nothing. Frame by frame,
// 160 samples, before the ring: the USB link gets it as well
// ---------------------------------------------------------------------------
#define VLV_TARGET_Q11       47875         // log2(3300^2) x 2048: speech at -20 dBFS, D-STAR's transmit level too
#define VLV_DB(d)            ((int32_t)(((d) * 2048.0f) / 3.0103f))   // dB of power in log2 x 2048
#define VLV_FLOOR            8000.0f       // mean square under which nothing is speech: RMS 90
#define VLV_MAX              8.0f          // +18 dB
#define VLV_MIN              0.2f          // -14 dB
#define VLV_START_MAX        2.0f          // a new call starts between these: the last one's gain is no more than a guess
#define VLV_START_MIN        0.5f
#define VLV_LIMIT            28000.0f      // no frame's peak past this
#define VLV_FRAMES           50u           // the mean's length in frames of speech: 1 s

typedef struct
{
	int32_t level;                    // the mean, log2 x 2048 of the mean square
	float top;                        // the loudest lately, falling slowly
	float quiet;                      // the quietest lately, rising slowly
	float gain;
	float applied;                    // at the end of the last frame
	uint8_t n;                        // frames in the mean, VLV_FRAMES at most
} voiceLevel_t;
static voiceLevel_t vlv = { .gain = 1.0f, .applied = 1.0f };

// Somebody else, or a new call: measured from the start, the gain goes on from about where it was
static void vlvTalker(void)
{
	float g = SAFE_MIN(vlv.gain, VLV_START_MAX);

	memset(&vlv, 0, sizeof(vlv));
	vlv.gain = vlv.applied = ((g < VLV_START_MIN) ? VLV_START_MIN : g);
}

static void vlvFrame(int16_t *s, bool asSent)
{
	float p = 0;
	int32_t peak = 0;

	for (uint16_t i = 0; i < MBE_FRAME_LEN; i++)
	{
		int32_t a = ((s[i] < 0) ? -(int32_t) s[i] : s[i]);

		p += (float)(a * a);
		peak = ((a > peak) ? a : peak);
	}
	p /= (float) MBE_FRAME_LEN;

	if (asSent)
	{
		vlv.top = ((p > vlv.top) ? p : (vlv.top * 0.985f));
		if (p > 100.0f)
		{
			vlv.quiet = (((vlv.quiet <= 0.0f) || (p < vlv.quiet)) ? p : ((vlv.quiet * 1.01f) + 1.0f));
		}
		if ((p > VLV_FLOOR) && (p > (vlv.top * 0.01f)) && (p > (vlv.quiet * 8.0f)))
		{
			int32_t d = mbe_log2_q11((uint32_t) p);
			float want;

			vlv.n += ((vlv.n < VLV_FRAMES) ? 1u : 0u);
			vlv.level += ((d - vlv.level) / (int32_t) vlv.n);
			if (d > (vlv.level + VLV_DB(6)))
			{
				vlv.level = d - VLV_DB(6);         // louder than thought: at once
				vlv.n = SAFE_MIN(vlv.n, 10u);
			}
			// 2^(half the difference): the mean is of power, the gain is for samples. In 1/1024
			want = ((float) mbe_exp2_q11(((VLV_TARGET_Q11 - vlv.level) / 2) + (10 << 11))) / 1024.0f;
			want = ((want > VLV_MAX) ? VLV_MAX : ((want < VLV_MIN) ? VLV_MIN : want));
			if (want < vlv.gain)
			{
				float down = vlv.gain * 0.7f;      // 3 dB a frame

				vlv.gain = ((down > want) ? down : want);
			}
			else if (vlv.n >= 3u)
			{
				float up = vlv.gain * ((vlv.n < VLV_FRAMES) ? 1.08f : 1.012f);   // 0.7 dB a frame, after a second 0.1

				vlv.gain = ((up < want) ? up : want);
			}
		}
	}

	float g = vlv.gain;
	float g0 = vlv.applied;

	if ((g * (float) peak) > VLV_LIMIT)
	{
		g = VLV_LIMIT / (float) peak;
	}
	g0 = ((g < g0) ? g : g0);                  // falling: at once; rising: over the frame
	for (uint16_t i = 0; i < MBE_FRAME_LEN; i++)
	{
		s[i] = (int16_t)((float) s[i] * (g0 + (((g - g0) * (float)(i + 1u)) / (float) MBE_FRAME_LEN)));
	}
	vlv.applied = g;
}

// Task side, as often as the loop runs: start a call's playback, keep the ring decoded ahead, stop at its end
static void p25vService(void)
{
	if (pv.playing && ((getAudioAmpStatus() & AUDIO_AMP_MODE_RF) == 0))
	{
		// Coming back from a menu sets the channel up again, and that turns the loudspeaker off (trx.c, HR-C6000.c
		// HRC6000ResetTimeSlotDetection): the rest of the call was silent. DMR's engine opens it with each frame, too
		enableAudioAmp(AUDIO_AMP_MODE_RF);
	}
	if (pv.playing == false)
	{
		if ((uint8_t)(pv.qHead - pv.qTail) < P25V_PRIME)
		{
			// Too little to play, and no more of it is coming: it was heard at the beginning of the next call, minutes later
			if ((pv.qHead != pv.qTail) && ((ticksGetMillis() - p25t.lastUnitMs) > 300u))
			{
				pv.qTail = pv.qHead;
			}
			return;
		}
		uint8_t v = 0;

		if (SPI0ReadPageRegByte(0x04, 0x06, &v) != 0)
		{
			return;
		}
		pv.saved06 = v;
		if (p25mAmbe && (voicePromptsIsPlaying() == false))
		{
			codecInitInternalBuffers();   // the DMR vocoder starts the call with no history (DMR's codecInit())
			ambeRepeat = VOICE_REPEATS;
		}
		else if (p25mM17)
		{
			c2_dec_init(&pv.c2);          // Codec2 the same
			m17vRepeat = VOICE_REPEATS;
		}
		pv.wr = pv.rd = 0;
		pv.lead = P25V_LEAD;
		pv.idle = 0;
		pv.ending = false;
		vlvTalker();
		SPI0WritePageRegByte(0x04, 0x06, (uint8_t)(v | 0x02));   // the prompt tone FIFO on (OpenMusic)
		enableAudioAmp(AUDIO_AMP_MODE_RF);
	}

	// At most a ring's worth a call: a decoder slower than the speaker takes the samples must not keep the task here.
	// Nor when the main loop waits for the service to stop (p25mSvcPause)
	for (uint8_t n = 0; (n < (P25V_RING / MBE_FRAME_LEN)) && p25mSvcRun && (pv.ending == false) &&
			((P25V_RING - (pv.wr - pv.rd)) >= MBE_FRAME_LEN); n++)
	{
		int16_t *pcm = &pv.ring[pv.wr % P25V_RING];
		bool asSent;

		if (p25vNextFrame(pcm, &asSent) == false)
		{
			pv.ending = true;
			break;
		}
		if (digModesLevelOn())
		{
			vlvFrame(pcm, asSent);
		}
		__atomic_thread_fence(__ATOMIC_RELEASE);
		pv.wr += MBE_FRAME_LEN;
		if (pv.playing == false)
		{
			pv.playing = true;   // TIM7 starts with a frame in hand
		}
	}

	if (pv.ending && ((pv.wr - pv.rd) < P25V_CHUNK))
	{
		p25vStop();
	}
}

static void trkUnit(const p25_rx_unit_t *u);

// What the call says of its encryption (0x80: none; bridges that leave the field empty send 0). Only a field that was read
// whole comes here. A call that said it is clear is not silenced by one word against it: a damaged one can pass for good
static void p25tCipher(uint8_t algid)
{
	if ((algid == P25_ALGID_CLEAR) || (algid == 0u))
	{
		p25t.enc = false;
		p25t.encKnown = true;
		p25t.encOnce = 0;
		return;
	}
	if ((p25t.encKnown == false) || (p25t.encOnce == algid))
	{
		p25t.enc = true;
	}
	p25t.encOnce = algid;
}

static uint32_t vlvSrc;                // whose level vlv has

// A new call: nothing of the last one's caller, it was on the screen until this one's was read
static void p25tNewCall(void)
{
	p25t.lcValid = false;
	p25t.tgOnly = false;
	p25t.src = 0;
	p25t.enc = false;
	p25t.encKnown = false;
	p25t.encOnce = 0;
}

static void p25tLc(const uint8_t raw[P25_LC_BYTES])
{
	p25_lc_t lc;

	if (p25_lc_parse(raw, &lc))
	{
		if (lc.src != vlvSrc)
		{
			vlvTalker();       // another station, maybe with no pause between the two
			vlvSrc = lc.src;
		}
		p25t.lcf = lc.lcf;
		p25t.tg = lc.tgid;
		p25t.dst = lc.dst;
		p25t.src = lc.src;
		p25t.lcValid = true;
		p25t.tgOnly = false;
	}
}

static void p25tUnit(const p25_rx_unit_t *u, void *ctx)
{
	(void) ctx;
	uint8_t buf[P25_HDR_BYTES];

	p25t.any = true;
	p25t.units[u->duid & 15u]++;
	p25t.lastNac = u->nac;
	p25t.lastDuid = u->duid;
	p25t.lastNidErrs = u->nid_errs;
	if (u->nid_errs < 0)
	{
		p25t.coasted++;
	}
	if (p25TrunkIsOn(&p25t.trk))
	{
		trkUnit(u);
		return;
	}
	if ((u->duid == P25_DUID_HDU) || ((ticksGetMillis() - p25t.lastUnitMs) >= P25M_ACTIVE_MS))
	{
		p25tNewCall();
	}
	p25t.lastUnitMs = ticksGetMillis();

	switch (u->duid)
	{
		case P25_DUID_LDU1:
			if (p25t.enc == false)
			{
				p25vQueueLdu(u->air);
			}
			if (p25_ldu_lc_get(u->air, buf) >= 0)
			{
				p25t.lcOk++;
				p25tLc(buf);
			}
			else
			{
				p25t.lcBad++;
			}
			break;
		case P25_DUID_LDU2:
			if (p25_ldu_es_get(u->air, buf) >= 0)
			{
				p25tCipher(buf[9]);
			}
			if (p25t.enc == false)
			{
				p25vQueueLdu(u->air);
			}
			break;
		case P25_DUID_TDULC:
			if (p25_tdulc_get(u->air, buf) >= 0)
			{
				p25t.lcOk++;
				p25tLc(buf);
			}
			else
			{
				p25t.lcBad++;
			}
			break;
		case P25_DUID_HDU:
			// MI 9, MFID 1, ALGID 1, KID 2, TGID 2: the talk group before the first LDU1
			if (p25_hdu_get(u->air, buf) >= 0)
			{
				p25tCipher(buf[10]);
				p25t.tg = (uint16_t)((buf[13] << 8) | buf[14]);
				p25t.lcf = P25_LCF_GROUP;
				p25t.tgOnly = true;
				p25t.lcValid = true;
			}
			break;
		default:
			break;
	}
}

static void p25tLost(void *ctx)
{
	(void) ctx;
	p25t.lost++;
}

// ---------------------------------------------------------------------------
// P25 trunking, listening only (p25Trunk.c). The channel's frequency is the control channel; the AT1846S alone moves to
// a voice channel and back, the radio's own frequency (trx.c, the screen) stays the channel's, so every way out of the
// mode that sets the receiver up again brings it back there. All of it runs in the HR-C6000 task.
// ---------------------------------------------------------------------------
#define TRK_HI(name)         __attribute__((section(".hiconst.trk." name)))   // above the DMR codec, not in .text

static bool trkOn(void)
{
	return (p25mOn && p25mP25 && p25TrunkIsOn(&p25t.trk));
}

TRK_HI("frq") static void trkTune(uint32_t hz)
{
	uint32_t f = hz / 10u;

	if ((p25t.trkHz != hz) && (trxGetBandFromFrequency(f) != FREQUENCY_OUT_OF_BAND))
	{
		taskENTER_CRITICAL();
		radioSetFrequency(f, false);
		taskEXIT_CRITICAL();
		p25t.trkHz = hz;
	}
}

// The receiver back on the channel
TRK_HI("home") static void trkHome(void)
{
	if (p25mP25 && (p25t.trkHz != 0u))
	{
		p25t.trkHz = 0u;
		taskENTER_CRITICAL();
		radioSetFrequency(currentRadioDevice->currentRxFrequency, false);
		taskEXIT_CRITICAL();
	}
}

TRK_HI("fresh") static void trkFramerFresh(void)
{
	air_softmodem_rx_reset(&p25t.sm);
	p25_rx_init(&p25t.rx, P25_NAC_ANY, p25tUnit, p25tLost, NULL);
	p25t.rx.trunk = p25TrunkIsOn(&p25t.trk);
	air_framer_init(&p25t.fr, &p25_air_mode, &p25t.rx, p25t.hard, p25t.soft, P25_UNIT_SYMS_MAX);
}

// The half of the FM copy just taken is not to be used: the receiver was moving
TRK_HI("skip") static bool trkSkipHalf(void)
{
	if ((p25mP25 == false) || (p25t.trkSkip == 0u))
	{
		return false;
	}
	if (--p25t.trkSkip == 0u)
	{
		trkFramerFresh();
		p25TrunkTuned(&p25t.trk, ticksGetMillis());
	}
	return true;
}

// Every tick, outside the receive chain: the setting followed, the timers, and the tune the follower asked for
TRK_HI("svc") static void trkService(void)
{
	uint32_t now = ticksGetMillis();
	uint32_t hz;
	uint8_t want;

	if (p25mP25 == false)
	{
		return;
	}
	want = digModesP25Trunk();
	if (want != p25t.trkWant)
	{
		p25t.trkWant = want;
		p25t.trkSkip = 0;
		p25t.lcValid = false;
		if (want != P25_TRUNK_OFF)
		{
			p25TrunkBegin(&p25t.trk, want, (currentRadioDevice->currentRxFrequency * 10u), digModesGet()->p25Tg, now);
		}
		else
		{
			p25TrunkEnd(&p25t.trk);
			trkHome();
			trkFramerFresh();
		}
	}
	if (want == P25_TRUNK_OFF)
	{
		return;
	}
	p25TrunkSetTg(&p25t.trk, digModesGet()->p25Tg);
	p25TrunkTick(&p25t.trk, now);
	if ((p25t.trkSkip == 0u) && p25TrunkTuneWanted(&p25t.trk, &hz))
	{
		uint32_t idx;

		p25t.lcValid = false;
		trkTune(hz);
		while (capTake(p25t.samples, &idx))   // what is waiting is of the channel left
		{
			p25t.idxLast = idx;
		}
		p25t.trkSkip = 1;                     // ... and so is the start of the half coming in
	}
}

// A unit while trunking: the follower has it first, the voice only of a call known to be clear
TRK_HI("unit") static void trkUnit(const p25_rx_unit_t *u)
{
	const p25_follow_view_t *w = &p25t.trk.fo.view;

	if (p25TrunkUnit(&p25t.trk, u, ticksGetMillis()))
	{
		const p25_call_t *c = &p25t.trk.call;

		p25vQueueLdu(u->air);
		p25t.lcf = P25_LCF_GROUP;
		p25t.tg = w->tg;
		p25t.dst = 0;
		p25t.src = (c->have_lc ? c->lc.src : w->src);
		p25t.tgOnly = (p25t.src == 0u);
		p25t.lcValid = true;
		p25t.lastUnitMs = ticksGetMillis();
	}
	else if (p25TrunkInVoice(&p25t.trk) == false)
	{
		p25t.lcValid = false;
	}
}

static void p25tChunk(const air_chunk_t *c, void *ctx)
{
	(void) ctx;
	air_framer_rx(&p25t.fr, c);
}

// ---------------------------------------------------------------------------
// The P25 mode (FM -> DMR -> P25 -> FM, SK2 + star as for the other modes). The
// radio stays on DMR's screens - the VFO or the channel, the frequency, the
// talk group, the menus - and in DMR's receive set-up, but the DMR engine stands
// aside: the HR-C6000 task runs p25ModeService() in place of its DMR tick, and
// the chip's interrupts come here (p25tActive). The talk group the PTT sends to
// is the DMR screen's own (contact, # entry), a call heard goes into the Last
// Heard list and so onto the screen as a DMR caller would.
//
// Whatever sets the chip up for DMR again under the mode (a new frequency or
// channel: trxSetFrequency -> HRC6000InitDigital) is seen by the service through
// HRC6000GetInitCount(), and the FM copy is set up again; a channel or VFO that
// is not digital (or the CPS) ends the mode.
// ---------------------------------------------------------------------------
#define PTX_NAC_DEFAULT      0x293u    // what the PTT sends before a NAC is set or heard

// ---------------------------------------------------------------------------
// C4FM (System Fusion) receive: the framer finds the YSF sync (20 symbols) in the soft modem's symbols and cuts the
// 480 symbol frames; rfYsf.c reads each one's FICH, the callsign data and the DN (V/D mode 2) voice. DN's AMBE+2
// frames are DMR's: they go through the DMR vocoder (ysfvDecode) and the same queue, ring and FIFO as P25's voice.
// VW (voice full rate) carries P25's IMBE frames: the same queue, and P25's decoder (yvImbe says which a frame is).
// Data frames are framed but not played.
// ---------------------------------------------------------------------------
static void ysfRxFrame(const air_frame_t *f, void *ctx);
static void ysfRxLost(void *ctx);

static const air_mode_t ysf_air_mode = {
	.name = "YSF",
	.profile = {
		.sym_rate = 4800,
		.levels = 4,
		.shape = AIR_SHAPE_C4FM,
		.shape_param = 20,
		.dev_outer_hz = 2700,          // MMDVM's YSF levels (the soft modem takes the level from each sync)
		.timing = AIR_TIMING_CONTINUOUS,
		.bw = 0,                       // RADIO_BW_12K5
		.sync_every_syms = 0,          // no 24 symbol pattern
		.sync_any_syms = YSF_FRAME_SYMS,   // the 20 symbol sync opens every frame
		.idle = 0x5F,
		.nsyncs = 1,
		.sync = { {
			.id = 0,
			.nsyms = YSF_SYNC_SYMS,
			.max_errs = 3,
			.frame_at = 0,
			.syms = { 0xD4, 0x71, 0xC9, 0x63, 0x4D },
		} },
	},
	.frame_syms = YSF_FRAME_SYMS,
	.head_syms = 0,
	.lost_frames = 3,
	.head = NULL,
	.rx_frame = ysfRxFrame,
	.rx_lost = ysfRxLost,
};

// Ten callsign characters to a string, the trailing spaces off
static void ysfCallsign(uint8_t *dst, const uint8_t *src)
{
	uint8_t n = YSF_CALLSIGN_LEN;

	for (uint8_t k = 0; k < n; k++)
	{
		dst[k] = (((src[k] < 0x20u) || (src[k] > 0x7Eu)) ? (uint8_t)' ' : src[k]);
	}
	while ((n > 0u) && (dst[n - 1u] == (uint8_t)' '))
	{
		n--;
	}
	dst[n] = 0;
}

// Wires-X: a reply is put together where the mode ALL keeps its samples (huntSamples), which nothing else uses while a
// channel's own mode is on. A transmission takes that place too, and it starts empty after one
static volatile bool wxListen;
static const ywxTx_t *wxTx;               // the request being sent
static ywxRx_t *wxRx(void);

static void ysfRxFrame(const air_frame_t *f, void *ctx)
{
	(void) ctx;
	const uint8_t *fr = f->hard;
	uint32_t now = ticksGetMillis();
	bool inCall = (p25t.any && (p25t.y.ended == false) && ((now - p25t.lastUnitMs) < P25M_ACTIVE_MS));
	ysf_fich_t fich;
	bool fichRead;

	if ((f->offset != 0u) || (f->nsyms < YSF_FRAME_SYMS))
	{
		return;
	}
	fichRead = ysf_fich_decode(fr, &fich);
	if (fichRead)
	{
		p25t.y.fich = fich;
		p25t.y.fichOk = true;
	}
	else if (inCall && p25t.y.fichOk && (p25t.y.fich.fi == YSF_FI_COMMS))
	{
		// A frame of the call whose FICH was lost: the one before it, the next frame number
		fich = p25t.y.fich;
		fich.fn = (uint8_t)((fich.fn >= fich.ft) ? 0u : (fich.fn + 1u));
		p25t.y.fich = fich;
		p25t.y.fichBad++;
	}
	else
	{
		p25t.y.fichBad++;
		return;
	}

	if (inCall == false)
	{
		// A new call: nothing of the last one's callsigns
		p25t.y.srcOk = false;
		p25t.y.src[0] = 0;
		p25t.y.dst[0] = 0;
	}
	p25t.any = true;
	p25t.y.ended = false;
	p25t.y.frames++;
	p25t.lastUnitMs = now;
	p25t.units[fich.fi & 3u]++;
	if (wxListen && fichRead && (digModeIsAll(currentChannelData) == false)) // a frame number that was made up could put its piece in another's place
	{
		ywxRxFrame(wxRx(), &fich, fr, now);
	}

	if ((fich.fi == YSF_FI_HEADER) || (fich.fi == YSF_FI_TERMINATOR))
	{
		uint8_t csd[20];

		if (ysf_csd_decode(fr, 0, csd))
		{
			ysfCallsign(p25t.y.dst, csd);
			ysfCallsign(p25t.y.src, &csd[YSF_CALLSIGN_LEN]);
			p25t.y.srcOk = (p25t.y.src[0] != 0u);
			p25t.lcOk++;
		}
		else
		{
			p25t.lcBad++;
		}
		if (fich.fi == YSF_FI_TERMINATOR)
		{
			p25t.y.ended = true;
		}
	}
	else if ((fich.fi == YSF_FI_COMMS) && (fich.dt == YSF_DT_VD2))
	{
		// The data channel: frame 0 the destination, frame 1 the source (late entry without the header)
		if (fich.fn <= 1u)
		{
			uint8_t dch[YSF_CALLSIGN_LEN];

			if (ysf_vd2_dch_decode(fr, dch))
			{
				if (fich.fn == 0u)
				{
					ysfCallsign(p25t.y.dst, dch);
				}
				else
				{
					ysfCallsign(p25t.y.src, dch);
					p25t.y.srcOk = (p25t.y.src[0] != 0u);
				}
				p25t.lcOk++;
			}
			else
			{
				p25t.lcBad++;
			}
		}

		for (uint8_t v = 0; v < YSF_VCH_PER_FRAME; v++)
		{
			if ((uint8_t)(pv.qHead - pv.qTail) >= P25V_QUEUE)
			{
				pv.overflow++;
				continue;
			}
			uint8_t i = (uint8_t)(pv.qHead % P25V_QUEUE);

			pv.qErrs[i] = ysf_vd2_vch_decode(fr, v, pv.q[i]);
			yvImbe &= ~(1uL << i);
			pv.qHead++;
		}
	}
	else if ((fich.fi == YSF_FI_COMMS) && (fich.dt == YSF_DT_VOICE_FR))
	{
		// With the FICH made up from the last one's the frame is taken as an ordinary one
		for (uint8_t v = (fichRead ? YSF_VW_FIRST_VCH(&fich) : 0u); v < YSF_VCH_PER_FRAME; v++)
		{
			if ((uint8_t)(pv.qHead - pv.qTail) >= P25V_QUEUE)
			{
				pv.overflow++;
				continue;
			}
			uint8_t i = (uint8_t)(pv.qHead % P25V_QUEUE);

			pv.qErrs[i] = (uint8_t) p25_voice_code_get(&fr[YSF_VW_VCH_AT(v)], pv.q[i]);
			yvImbe |= (1uL << i);
			pv.qHead++;
		}
	}
	p25t.lcValid = p25t.y.srcOk;
}

static void ysfRxLost(void *ctx)
{
	(void) ctx;
	p25t.lost++;
}

// ---------------------------------------------------------------------------
// NXDN receive (NXDN48: 2400 symbols/s, 6.25 kHz, as MMDVM hotspots send it): the framer finds the frame sync word
// (10 symbols) in the soft modem's symbols and cuts the 192 symbol (80 ms) frames; a sync is taken when the LICH
// behind it is a voice call's (nxdnHead: ten symbols turn up in noise and payload). rfNxdn.c reads the LICH, the SACCH
// (the RAN; the VCALL from a superframe's four), FACCH1 (the header's VCALL, the end's TX_REL) and the four voice
// channels, which are DMR's AMBE+2 frames: initFrame and the DMR vocoder (nxdnvDecode), the same queue, ring and FIFO
// as the other modes' voice. The soft modem takes 8 kHz to 2400 symbols/s as it takes 4800.
// ---------------------------------------------------------------------------
#define NXDN_RAN_DEFAULT     1u        // what the PTT sends before a RAN is heard (Pi-Star's default)

static uint16_t nxdnHead(const air_frame_t *f, void *ctx);
static void nxdnRxFrame(const air_frame_t *f, void *ctx);
static void nxdnRxLost(void *ctx);

// sim/host/test_nxdn.c has a copy: keep the two the same
static const air_mode_t nxdn_air_mode = {
	.name = "NXDN",
	.profile = {
		.sym_rate = 2400,
		.levels = 4,
		.shape = AIR_SHAPE_C4FM,       // NXDN's transmit filter is C4FM's kind (raised cosine and x / sin x)
		.shape_param = 20,
		.dev_outer_hz = 1050,          // NXDN48: +-1050 / +-350 Hz (the soft modem takes the level from each sync)
		.timing = AIR_TIMING_CONTINUOUS,
		.bw = 0,
		.sync_every_syms = 0,
		.sync_any_syms = NXDN_FRAME_SYMS,  // the frame sync word opens every frame
		.idle = 0x77,
		.nsyncs = 1,
		.sync = { {
			.id = 0,
			.nsyms = NXDN_FSW_SYMS,
			.max_errs = 1,
			.frame_at = 0,
			.syms = { 0xCD, 0xF5, 0x90 },
		} },
	},
	.frame_syms = NXDN_FRAME_SYMS,
	.head_syms = NXDN_HEAD_SYMS,
	.lost_frames = 3,
	.head = nxdnHead,
	.rx_frame = nxdnRxFrame,
	.rx_lost = nxdnRxLost,
};

// NXDN96: 9600 bit/s, the same frame at 4800 symbols/s (40 ms). Half rate voice (EHR) comes in every other frame; full
// rate voice (EFR) in every one, and is another vocoder's. Its air is C4FM's and P25's kind and speed
#define NXDN96_DEV_HZ        2400u     // the outer symbol: +-2400 / +-800 Hz
#define NXDN_EFR_SURE        2u        // so many voice frames without one between them
#define NXDN_EFR_GAP_MS      60u       // between the starts of voice frames: 80 ms for EHR, 40 for EFR

static const air_mode_t nxdn96_air_mode = {
	.name = "NXDN96",
	.profile = {
		.sym_rate = 4800,
		.levels = 4,
		.shape = AIR_SHAPE_C4FM,
		.shape_param = 20,
		.dev_outer_hz = NXDN96_DEV_HZ,
		.timing = AIR_TIMING_CONTINUOUS,
		.bw = 0,
		.sync_every_syms = 0,
		.sync_any_syms = NXDN_FRAME_SYMS,
		.idle = 0x77,
		.nsyncs = 1,
		.sync = { {
			.id = 0,
			.nsyms = NXDN_FSW_SYMS,
			.max_errs = 1,
			.frame_at = 0,
			.syms = { 0xCD, 0xF5, 0x90 },
		} },
	},
	.frame_syms = NXDN_FRAME_SYMS,
	.head_syms = NXDN_HEAD_SYMS,
	.lost_frames = 5,
	.head = nxdnHead,
	.rx_frame = nxdnRxFrame,
	.rx_lost = nxdnRxLost,
};

// Of the receiver that is on (digModeSetUp); the transmitter goes by it too
static bool p25mNx96 = false;

bool nxdnModeIsFast(void)
{
	return (nxdnModeIsOn() && p25mNx96);
}

// A new lock is taken only with a clean voice call LICH behind the sync; once confirmed, every frame is (a LICH hit by
// noise must not lose the call: nxdnRxFrame goes by the last one)
static uint16_t nxdnHead(const air_frame_t *f, void *ctx)
{
	(void) ctx;
	return ((p25t.fr.confirmed || nxdn_head_ok(f->hard)) ? (uint16_t) NXDN_FRAME_SYMS : 0u);
}

// A VCALL or TX_REL: who calls whom
static bool nxdnCall(const uint8_t *l3)
{
	nxdn_call_t c;

	if ((nxdn_call_parse(l3, &c) == false) || (c.src == 0u))
	{
		return false;
	}
	p25t.n.src = c.src;
	p25t.n.dst = c.dst;
	p25t.n.group = c.group;
	p25t.n.idOk = true;
	if (p25mNx96 && (c.type == NXDN_MSG_VCALL))
	{
		p25t.n.efr = (uint8_t)((c.rate == NXDN_RATE_96_EFR) ? (2u * NXDN_EFR_SURE) : 0u);
	}
	if (c.type == NXDN_MSG_VCALL)
	{
		p25t.n.enc = ((l3[7] & 0xC0u) != 0u);   // the cipher type; the key's number is behind it
	}
	p25t.lcOk++;
	return (c.type == NXDN_MSG_TX_REL);
}

static void nxdnRxFrame(const air_frame_t *f, void *ctx)
{
	(void) ctx;
	uint8_t fr[NXDN_FRAME_BYTES];
	uint32_t now = ticksGetMillis();
	bool inCall = (p25t.any && (p25t.n.ended == false) && ((now - p25t.lastUnitMs) < P25M_ACTIVE_MS));
	bool end = false;
	bool noise = ((f->flags & AIR_FRAME_NO_SYNC) != 0u);   // no sync, and then neither a LICH and SACCH: nothing was sent
	nxdn_lich_t l;
	nxdn_sacch_t s;
	bool lichRead;

	if ((f->offset != 0u) || (f->nsyms < NXDN_FRAME_SYMS))
	{
		return;
	}
	if ((inCall == false) && ((f->flags & AIR_FRAME_NO_SYNC) != 0u))
	{
		return;   // behind the end of a call the framer cuts on for a few frames: noise, which now and then looks like a LICH
	}
	memcpy(fr, f->hard, sizeof(fr));
	nxdn_scramble(fr);
	lichRead = nxdn_lich_decode(fr, &l);
	if (lichRead)
	{
		p25t.n.lich = l;
		p25t.n.lichOk = true;
	}
	else if (inCall && p25t.n.lichOk)
	{
		l = p25t.n.lich;
		p25t.n.lichBad++;
		if (p25mNx96 && (p25t.n.efr == 0u) && ((l.usc == NXDN_USC_SACCH_SS) || (l.usc == NXDN_USC_SACCH_IDLE)))
		{
			// Half rate: a frame with voice and one without take turns, so this one is not like the last
			l.usc = ((l.usc == NXDN_USC_SACCH_IDLE) ? NXDN_USC_SACCH_SS : NXDN_USC_SACCH_IDLE);
			l.opt = NXDN_OPT_NONE;
			p25t.n.lich = l;
		}
	}
	else
	{
		p25t.n.lichBad++;
		return;
	}
	bool between = (p25mNx96 && (l.usc == NXDN_USC_SACCH_IDLE));   // NXDN96: the frame without voice after one with it

	if (((l.rfct != NXDN_RFCT_RDCH) && (l.rfct != NXDN_RFCT_RTCH)) || ((l.usc != NXDN_USC_SACCH_NS) && (l.usc != NXDN_USC_SACCH_SS) && (between == false)))
	{
		return;   // control or data channel: not a voice call
	}

	if (inCall == false)
	{
		// A new call: nothing of the last one's caller
		p25t.n.idOk = false;
		p25t.n.enc = false;
		p25t.n.sfMask = 0;
		p25t.n.efr = 0;
		p25t.n.voiceMs = 0;
	}
	p25t.any = true;
	p25t.n.ended = false;
	p25t.n.frames++;
	p25t.lastUnitMs = now;
	p25t.units[l.usc & 3u]++;

	if (nxdn_sacch_decode(fr, &s))
	{
		noise = (noise && (lichRead == false));
		p25t.n.ran = s.ran;
		p25t.n.ranOk = true;
		if ((l.usc == NXDN_USC_SACCH_SS) || between)
		{
			// The superframe: the VCALL in four quarters (late entry, without the header)
			if (s.sr == NXDN_SR_1_4)
			{
				memset(p25t.n.sf, 0, sizeof(p25t.n.sf));
				p25t.n.sfMask = 0;
			}
			nxdn_sf_put(p25t.n.sf, s.sr, s.data);
			p25t.n.sfMask |= (uint8_t)(1u << (3u - s.sr));
			if ((s.sr == NXDN_SR_4_4) && (p25t.n.sfMask == 0x0Fu))
			{
				(void) nxdnCall(p25t.n.sf);
				p25t.n.sfMask = 0;
			}
		}
	}

	// FACCH1: both halves in a header or the end, one half in a voice frame that steals it
	uint8_t l3[NXDN_L3_BYTES];
	uint8_t first = 0;   // voice channels from
	uint8_t last = 0;    // up to, not including

	if (l.usc == NXDN_USC_SACCH_NS)
	{
		if (nxdn_facch1_decode(fr, 0u, l3) || nxdn_facch1_decode(fr, 1u, l3))
		{
			end = nxdnCall(l3);
		}
		else
		{
			p25t.lcBad++;
		}
	}
	else if (between)
	{
		if (nxdn_facch1_decode(fr, 0u, l3) || nxdn_facch1_decode(fr, 1u, l3)) // else what is in it is not known, and nothing is lost
		{
			end = nxdnCall(l3);
		}
	}
	else if (l.opt == NXDN_OPT_NONE)
	{
		last = NXDN_VCH_PER_FRAME;
	}
	else if (l.opt == NXDN_OPT_FACCH1_1)
	{
		first = 2u;
		last = NXDN_VCH_PER_FRAME;
		if (nxdn_facch1_decode(fr, 0u, l3))
		{
			end = nxdnCall(l3);
		}
	}
	else if (l.opt == NXDN_OPT_FACCH1_2)
	{
		last = 2u;
		if (nxdn_facch1_decode(fr, 1u, l3))
		{
			end = nxdnCall(l3);
		}
	}
	else if (nxdn_facch1_decode(fr, 0u, l3) || nxdn_facch1_decode(fr, 1u, l3))
	{
		end = nxdnCall(l3);
	}

	if (p25mNx96 && (last != 0u))
	{
		// Voice in frame after frame is full rate, whatever the call said (or when its start was missed): through the half
		// rate vocoder it would be noise
		if ((p25t.n.voiceMs != 0u) && ((now - p25t.n.voiceMs) < NXDN_EFR_GAP_MS))
		{
			p25t.n.efr += (uint8_t)((p25t.n.efr < (2u * NXDN_EFR_SURE)) ? 1u : 0u);
		}
		else if (p25t.n.efr != 0u)
		{
			p25t.n.efr--;
		}
		p25t.n.voiceMs = now;
		if (p25t.n.efr >= NXDN_EFR_SURE)
		{
			last = 0u;
		}
	}
	for (uint8_t v = first; (end == false) && (p25t.n.enc == false) && (v < last); v++)
	{
		if ((uint8_t)(pv.qHead - pv.qTail) >= P25V_QUEUE)
		{
			pv.overflow++;
			continue;
		}
		uint8_t i = (uint8_t)(pv.qHead % P25V_QUEUE);

		nxdn_vch_get(fr, v, pv.q[i]);
		pv.qErrs[i] = ((noise || nxdn_vch_is_bad(pv.q[i])) ? 1u : 0u);   // nxdnvDecode() is not for these
		pv.qHead++;
	}
	if (end)
	{
		p25t.n.ended = true;
	}
	p25t.lcValid = p25t.n.idOk;
}

static void nxdnRxLost(void *ctx)
{
	(void) ctx;
	p25t.lost++;
}

// ---------------------------------------------------------------------------
// M17 receive (4800 symbols/s, +-2.4 kHz, as MMDVM hotspots send it): the framer finds the 8-symbol sync words of the
// LSF, the stream frames and the end marker in the soft modem's symbols and cuts the 192 symbol (40 ms) frames. A sync
// is taken only when the frame behind it is one (m17Head: the LSF's CRC, the stream frame's LICH and code, the end
// marker's symbols - eight symbols turn up in noise and payload). rfM17.c decodes the frames from the soft values;
// each stream frame's two Codec2 3200 frames go through the same queue, ring and FIFO as the other modes' voice
// (m17vDecode). The caller comes from the LSF, or from six stream frames' LICH for a receiver that came in late.
// ---------------------------------------------------------------------------
static uint16_t m17Head(const air_frame_t *f, void *ctx);
static void m17RxFrame(const air_frame_t *f, void *ctx);
static void m17RxLost(void *ctx);

// sim/host/test_m17.c has a copy: keep the two the same
static const air_mode_t m17_air_mode = {
	.name = "M17",
	.profile = {
		.sym_rate = 4800,
		.levels = 4,
		.shape = AIR_SHAPE_RRC,
		.shape_param = 50,             // M17's root raised cosine, 0.5
		.dev_outer_hz = 2400,          // +-2400 / +-800 Hz (the soft modem takes the level from each sync)
		.timing = AIR_TIMING_CONTINUOUS,
		.bw = 0,
		.sync_every_syms = 0,
		.sync_any_syms = M17_FRAME_SYMS,   // a sync word opens every frame
		.idle = M17_PREAMBLE_BYTE,
		.nsyncs = 3,
		.sync = {
			{ .id = M17_SYNC_ID_STR, .nsyms = M17_SYNC_SYMS, .max_errs = 1, .frame_at = 0, .syms = { 0xFF, 0x5D } },
			{ .id = M17_SYNC_ID_LSF, .nsyms = M17_SYNC_SYMS, .max_errs = 1, .frame_at = 0, .syms = { 0x55, 0xF7 } },
			{ .id = M17_SYNC_ID_EOT, .nsyms = M17_SYNC_SYMS, .max_errs = 1, .frame_at = 0, .syms = { 0x55, 0x5D } },
		},
	},
	.frame_syms = M17_FRAME_SYMS,
	.head_syms = M17_FRAME_SYMS,
	.lost_frames = 3,
	.head = m17Head,
	.rx_frame = m17RxFrame,
	.rx_lost = m17RxLost,
};

// The frame's soft values (the framer keeps them; from the hard dibits if it did not)
static const int8_t *m17Soft(const air_frame_t *f, int8_t *tmp)
{
	if (f->soft != NULL)
	{
		return f->soft;
	}
	m17_soft_from_hard(f->hard, tmp, M17_FRAME_SYMS);
	return tmp;
}

// A new lock is taken only when the frame behind the sync is one; once confirmed, every frame is (a frame hit by noise
// must not lose the call: m17RxFrame skips what it can't decode)
static uint16_t m17Head(const air_frame_t *f, void *ctx)
{
	int8_t tmp[M17_FRAME_SYMS];

	(void) ctx;
	return ((p25t.fr.confirmed || ((f->nsyms >= M17_FRAME_SYMS) && m17_frame_ok(f->sync_id, m17Soft(f, tmp), M17_WORK))) ?
			(uint16_t) M17_FRAME_SYMS : 0u);
}

// The call's LSF (its own frame, or the LICH's): the caller, the destination, the CAN, whether its voice is played.
// TYPE: bit 0 a stream, bits 1-2 the data type (2 voice: Codec2 3200; 3 voice and data: Codec2 1600), bits 3-4 the
// encryption. Any other data type is taken for 3200, so a station on a later spec's TYPE is heard all the same
static void m17Lsf(const uint8_t *lsf)
{
	uint16_t type = m17_lsf_type(lsf);
	bool extended;
	const uint8_t *caller = m17_lsf_caller(lsf, &extended);
	// META may hold something else (a text, a position) later in the call: the caller it named stays
	bool keep = ((extended == false) && p25t.m.lsfOk && p25t.m.srcMeta &&
			(memcmp(&lsf[M17_ADDR_BYTES], &p25t.m.lsf[M17_ADDR_BYTES], M17_ADDR_BYTES) == 0));

	memcpy(p25t.m.lsf, lsf, M17_LSF_BYTES);
	m17_call_decode(&lsf[0], p25t.m.dst);
	if (keep == false)
	{
		m17_call_decode(caller, p25t.m.src);
		p25t.m.srcMeta = extended;
	}
	p25t.m.can = (uint8_t)((type >> M17_CAN_SHIFT) & 0x0Fu);
	p25t.m.enc = (((type >> 3) & 3u) != 0u);
	p25t.m.mute = (p25t.m.enc || (((type >> 1) & 3u) == 3u));
	p25t.m.lsfOk = true;
	p25t.lcOk++;
}

// The end of a transmission (the end marker, or the signal lost): the next one starts with nothing of this one
static void m17End(void)
{
	p25t.m.ended = true;
	p25t.m.lsfOk = false;
	p25t.m.srcMeta = false;
	p25t.m.mute = false;
	p25t.m.enc = false;
	m17_lich_acc_reset(&p25t.m.acc);
}

static void m17RxFrame(const air_frame_t *f, void *ctx)
{
	int8_t tmp[M17_FRAME_SYMS];
	uint8_t id = f->sync_id;
	uint32_t now = ticksGetMillis();

	(void) ctx;
	if ((f->offset != 0u) || (f->nsyms < M17_FRAME_SYMS))
	{
		return;
	}
	const int8_t *soft = m17Soft(f, tmp);

	if ((f->flags & AIR_FRAME_NO_SYNC) != 0u)
	{
		if (p25t.m.ended)
		{
			return;
		}
		id = M17_SYNC_ID_STR;      // a stream frame of the call whose sync was hit
	}
	switch (id)
	{
		case M17_SYNC_ID_LSF:
		{
			uint8_t lsf[M17_LSF_BYTES];

			if (m17_lsf_decode(soft, lsf, NULL, M17_WORK))
			{
				m17_lich_acc_reset(&p25t.m.acc);
				p25t.m.srcMeta = false;   // a new transmission: not the last one's caller
				m17Lsf(lsf);
				p25t.m.ended = false;
				p25t.any = true;
				p25t.lastUnitMs = now;
				p25t.units[0]++;
			}
			else
			{
				p25t.lcBad++;
			}
			break;
		}
		case M17_SYNC_ID_STR:
		{
			uint8_t lich[M17_LICH_BYTES];
			uint8_t payload[M17_PAYLOAD_BYTES];
			uint16_t fn;
			uint16_t errs;
			uint8_t bad = m17_stream_decode(soft, &fn, payload, lich, &errs, M17_WORK);

			if (errs > M17_ERRS_BAD)
			{
				p25t.m.skipped++;      // as good as random: nothing of it is played
				// Its place in a call is kept, so that what follows is not played early and the queue does not run
				// dry a little more with each one: m17vDecode conceals the two voice frames
				for (uint8_t v = 0; (p25t.m.ended == false) && (p25t.m.mute == false) && pv.playing && (v < 2u); v++)
				{
					if ((uint8_t)(pv.qHead - pv.qTail) < P25V_QUEUE)
					{
						pv.qErrs[pv.qHead % P25V_QUEUE] = 1u;
						pv.qHead++;
					}
				}
				break;
			}
			p25t.m.ended = false;
			p25t.any = true;
			p25t.lastUnitMs = now;
			p25t.m.frames++;
			p25t.units[1]++;
			if ((bad == 0u) && m17_lich_update(&p25t.m.acc, lich, p25t.m.lsfOk ? p25t.m.lsf : NULL))
			{
				m17Lsf(p25t.m.acc.lsf);
			}
			for (uint8_t v = 0; (p25t.m.mute == false) && (v < 2u); v++)
			{
				if ((uint8_t)(pv.qHead - pv.qTail) >= P25V_QUEUE)
				{
					pv.overflow++;
					continue;
				}
				uint8_t i = (uint8_t)(pv.qHead % P25V_QUEUE);

				memcpy(pv.q[i], &payload[v * C2_FRAME_BYTES], C2_FRAME_BYTES);
				pv.qErrs[i] = 0;
				pv.qHead++;
			}
			if ((fn & M17_FN_EOS) != 0u)
			{
				p25t.m.ended = true;   // the last frame: the end marker follows
			}
			break;
		}
		case M17_SYNC_ID_EOT:
			p25t.units[2]++;
			m17End();
			break;
		default:
			break;
	}
	p25t.lcValid = p25t.m.lsfOk;
}

static void m17RxLost(void *ctx)
{
	(void) ctx;
	p25t.lost++;
	m17End();
	p25t.lcValid = false;
}

static volatile bool p25mSvcRun = false;    // the service may run (paused while the UI task works the chip)
static volatile bool p25mSvcBusy = false;   // the service is running now
static uint32_t p25mGen;                    // HRC6000GetInitCount() when the FM copy was last set up
static uint32_t p25mPathGen;                // ... and HRC6000GetDmrPathCount()
static uint32_t p25mLhSrc;                  // the caller and talk group last put into the Last Heard list
static uint32_t p25mLhTg;
static bool p25mWasInCall;

// A keypad key or the PTT. Not buttonsRead(): it also runs the side buttons'
// short/long press state machine and reports SK1's release as a press. SK1 and
// SK2 are left out.
static bool pttDown(void)
{
	return ((HAL_GPIO_ReadPin(PTT_GPIO_Port, PTT_Pin) == GPIO_PIN_RESET) ||
			(HAL_GPIO_ReadPin(PTT_EXTERNAL_GPIO_Port, PTT_EXTERNAL_Pin) == GPIO_PIN_RESET)
#if defined(LINK_EDITION)
			|| linkPttIsDown() // the remote's, while it keeps asking (link.c)
#endif
			);
}

// The loops below hold the main loop, which is where the USB link runs: it has to go on from here. Without it a remote
// PTT would never be let go, its audio would not reach the C6000 and the link's watchdog would restart the radio.
static void p25LinkTick(void)
{
#if defined(LINK_EDITION)
	linkTick(false);
#endif
}

static void p25LinkFeed(void)
{
#if defined(LINK_EDITION)
	linkWatchdogFeed();
#endif
}

static bool anyKeyDown(void)
{
	return ((keyboardRead() != 0) || pttDown());
}

bool p25ModeIsOn(void)
{
	return p25mUp;
}

bool digModeEngineIsOn(void)
{
	return p25mOn;
}

bool p25ModeInCall(void)
{
	bool ended = (p25mYsf ? p25t.y.ended : (p25mNxdn ? p25t.n.ended : (p25mM17 ? p25t.m.ended : false)));

	return (p25mUp && p25t.lcValid && (ended == false) && ((ticksGetMillis() - p25t.lastUnitMs) < P25M_ACTIVE_MS));
}

bool c4fmModeIsOn(void)
{
	return (p25mUp && p25mYsf);
}

bool nxdnModeIsOn(void)
{
	return (p25mUp && p25mNxdn);
}

bool m17ModeIsOn(void)
{
	return (p25mUp && p25mM17);
}

bool dstarModeIsOn(void)
{
	return false;
}

// M17's own settings, in bits no setting uses. The CAN: the battery calibration byte's top four bits, which nothing
// reads (7 on every radio, so kept as CAN ^ 7: 0 until it is set). The destination: the options' bits 8, 22 and 23
// (other platforms' options, never set on this radio)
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

#define M17_DST_COUNT        5u
#define M17_DST_UNLINK       2u
#define M17_DST_INFO         3u
#define M17_DST_CHANNEL      4u        // the channel's name: a reflector and its module ("M17-XXX A"), as it is named
static const char *const m17DstNames[M17_DST_COUNT] = { "@ALL", "ECHO", "UNLINK", "INFO", LANG7C("Kanal ad\x93", "Ch. name", "Nombre canal", "\xC8\xEC\xFF \xEA\xE0\xED\xE0\xEB\xE0", "Kanalname", "Nom canal", "Nome canal", "Nazwa kan.", "Nome can.") };

uint8_t m17Can(void)
{
	if (channelDigital.mode == 5u)
	{
		return channelDigital.m17Can;
	}
	return (uint8_t)(((nonVolatileSettings.batteryCalibration >> 4) ^ 7u) & 0x0Fu);
}

void m17CanSet(uint8_t can)
{
	if (channelDigital.mode == 5u)
	{
		channelDigital.m17Can = can & 15u;
		return;
	}
	settingsSet(nonVolatileSettings.batteryCalibration,
			(uint8_t)((nonVolatileSettings.batteryCalibration & 0x0Fu) | ((((uint32_t) can ^ 7u) & 0x0Fu) << 4)));
}

uint8_t m17ModeCan(void)
{
	return ((p25mOn && p25mM17 && p25t.any && p25t.m.lsfOk) ? p25t.m.can : m17Can());
}

uint8_t m17DstIndex(void)
{
	if (channelDigital.mode == 5u)
	{
		return channelDigital.m17Destination;
	}
	uint32_t o = nonVolatileSettings.bitfieldOptions;
	uint32_t i = ((o >> 8) & 1u) | (((o >> 22) & 3u) << 1);

	return (uint8_t)((i < M17_DST_COUNT) ? i : 0u);
}

// The destination before a command was chosen: a command is sent once, and what follows it is a conversation again
#define M17_DST_IS_COMMAND(i)  (((i) == M17_DST_UNLINK) || ((i) == M17_DST_INFO))
static uint8_t m17DstBack;

static void m17DstBefore(uint8_t now)
{
	if (M17_DST_IS_COMMAND(now) == false)
	{
		m17DstBack = now;
	}
}

void m17DstIndexSet(uint8_t i)
{
	uint32_t o = nonVolatileSettings.bitfieldOptions & ~((1u << 8) | (3u << 22));

	if (i >= M17_DST_COUNT)
	{
		i = 0;
	}
	if (channelDigital.mode == 5u)
	{
		m17DstBefore((uint8_t) channelDigital.m17Destination);
		channelDigital.m17Destination = i;
		return;
	}
	m17DstBefore(m17DstIndex());
	settingsSet(nonVolatileSettings.bitfieldOptions, (uint32_t)(o | (((uint32_t) i & 1u) << 8) | ((((uint32_t) i >> 1) & 3u) << 22)));
}

uint8_t m17DstCount(void)
{
	return M17_DST_COUNT;
}

const char *m17DstText(uint8_t i)
{
	return m17DstNames[(i < M17_DST_COUNT) ? i : 0u];
}

// D-STAR is not in this source: what the menus ask for
uint8_t dstarDstIndex(void)
{
	return 0;
}

void dstarDstIndexSet(uint8_t i)
{
	(void) i;
}

uint8_t dstarDstCount(void)
{
	return 1;
}

const char *dstarReflTypeText(uint8_t type)
{
	(void) type;
	return "-";
}

void dstarDstText(uint8_t i, char *buf, size_t len)
{
	(void) i;
	snprintf(buf, len, "%s", "D-STAR");
}

// The RAN the PTT sends: the one set (Dijital Modlar: NXDN RAN), else the one heard last, else 1
static uint8_t nxdnTxRan(void)
{
	uint8_t set = digModesGet()->nxdnRan;

	if (set != DIGM_RAN_AUTO)
	{
		return set;
	}
	return ((p25mOn && p25mNxdn && p25t.any && p25t.n.ranOk) ? p25t.n.ran : (uint8_t) NXDN_RAN_DEFAULT);
}

uint8_t nxdnModeRan(void)
{
	return ((p25ModeInCall() && p25mNxdn && p25t.n.ranOk) ? p25t.n.ran : nxdnTxRan());
}

// NXDN's transmit frequency correction (Options > Radio > NXDN Frk). NXDN48's inner symbol is only 350 Hz: a hotspot's
// fixed 4FSK slicer (MMDVM_HS, ADF7021 with no AFC) loses every frame once the carrier is about 300 Hz off its receive
// frequency, where DMR, P25 and C4FM still decode cleanly. The UV380's transmit carrier is set with a fixed +3 kHz
// (radioSetFrequency, "hack to fix the -3 kHz offset"), so its true error is whatever that hack leaves. Measured with
// the sweep below, kept as a signed count of the AT1846S's 62.5 Hz steps (digModes.c digModesTxFrq). M17 and D-STAR
// use it too
#define NXDN_FRQ_MAX         DIGM_FRQ_MAX
// The sweep (Options > Radio > NXDN Tara). The first one (10 Dec, frequency only, 1050 Hz) had the hotspot decode a
// header only at +125 and +250 Hz, BER 2 to 11 %, and lose the call right after it. This one tries each deviation at
// each correction near there, a short call each. The talk group tells the hotspot's log both: deviation x 10 + steps,
// so 11503 is 1150 Hz at +3 x 62.5 = +188 Hz. Every call starts with NXDN's pre-roll (ntxPreroll)
#define NXDN_SWEEP_FRQ_FIRST 1         // corrections +1 .. +5 steps of 62.5 Hz
#define NXDN_SWEEP_FRQ_N     5u
#define NXDN_SWEEP_DEV_N     6u
#define NXDN_SWEEP_STEPS     (NXDN_SWEEP_FRQ_N * NXDN_SWEEP_DEV_N)
#define NXDN_SWEEP_VOICE     6u        // silent voice frames per call
#define NXDN_PREROLL_BYTES   240u      // FIFO bytes (200 ms, MMDVM's NXDN TX delay) before a call; the sweep retunes early in it

static const uint16_t nxdnSweepDevHz[NXDN_SWEEP_DEV_N] = { 850u, 1000u, 1150u, 1300u, 1450u, 1600u };

static bool nxdnSweepArmed;

int8_t nxdnTxFreqUnits(void)
{
	if ((channelDigital.mode == 4u) && (channelDigital.nxdnCorrection != 0))
	{
		return channelDigital.nxdnCorrection;
	}
	return digModesTxFrq();                       // the radio's own, also on a channel that was given none
}

void nxdnTxFreqSetUnits(int8_t u)
{
	if (u > NXDN_FRQ_MAX)
	{
		u = NXDN_FRQ_MAX;
	}
	else if (u < -NXDN_FRQ_MAX)
	{
		u = -NXDN_FRQ_MAX;
	}
	if (channelDigital.mode == 4u)
	{
		channelDigital.nxdnCorrection = u;
		return;
	}
	digModesSetTxFrq(u);
}

int16_t nxdnTxFreqHz(void)
{
	int32_t u = nxdnTxFreqUnits();

	return (int16_t)((u * 125) / 2);
}

bool nxdnSweepIsArmed(void)
{
	return nxdnSweepArmed;
}

void nxdnSweepArm(bool on)
{
	nxdnSweepArmed = on;
}

// The transmit frequency (10 Hz units, as radioSetFrequency takes it) with a correction of u steps of 62.5 Hz
static uint32_t ptxTxFreq(int32_t u)
{
	int32_t d = u * 25;

	d = (d >= 0) ? ((d + 2) / 4) : -((-d + 2) / 4);
	return (uint32_t)((int32_t) currentRadioDevice->currentTxFrequency + d);
}

// Kept in the settings' spare UNUSED_2 field (0 before it is set, as every older firmware left it): Options > Radio >
// NXDN ID. Until then the DMR ID's low 16 bits (a DMR ID under 65536 is itself)
uint16_t nxdnOwnId(void)
{
	uint16_t v = (channelDigital.mode == 4u) ? channelDigital.extra : 0u;

	if (v == 0u)
	{
		v = (uint16_t)nonVolatileSettings.UNUSED_2;   // the channel has none of its own: the radio's
	}
	return ((v != 0u) ? v : (uint16_t)(trxDMRID & 0xFFFFu));
}

uint8_t c4fmModeDgid(void)
{
	return ((p25ModeInCall() && p25mYsf && p25t.y.fichOk) ? p25t.y.fich.dgid : digModesGet()->ysfDgid);
}

// The NAC the PTT sends: the one set (Dijital Modlar: P25 NAC), else the one heard last, else 293
static uint16_t p25TxNac(void)
{
	uint16_t set = digModesGet()->p25Nac;

	if (set != DIGM_NAC_AUTO)
	{
		return set;
	}
	return ((p25mOn && p25t.any) ? p25t.lastNac : (uint16_t) PTX_NAC_DEFAULT);
}

uint16_t p25ModeNac(void)
{
	return ((p25ModeInCall() || (trkOn() && p25TrunkHasControl(&p25t.trk))) ? p25t.lastNac : p25TxNac());
}

// ---------------------------------------------------------------------------
// Where the mode that is on sends: each has its own (digModes.c), DMR's talk group is not touched and not used.
// ---------------------------------------------------------------------------
digModeKind_t digModeKind(void)
{
	return ((p25mUp == false) ? DIGMODE_NONE : (p25mYsf ? DIGMODE_YSF : (p25mNxdn ? DIGMODE_NXDN : (p25mM17 ? DIGMODE_M17 : DIGMODE_P25))));
}

// P25 and NXDN: the mode's talk group, 0 when none was chosen yet
static uint16_t digModeTg(void)
{
	return (p25mNxdn ? digModesGet()->nxdnTg : digModesGet()->p25Tg);
}

static void digModeSay(const char *text) // up to 15 characters
{
	uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, 2000, text, false);
}

void digModeTargetText(char *buf, size_t len)
{
	if (p25mHunting)
	{
		snprintf(buf, len, "ALL  TX:%s", allModeTxName());
		return;
	}
	switch (digModeKind())
	{
		case DIGMODE_P25:
			if (trkOn())
			{
				uint16_t encTg;

				// All Mode: listening to a trunked system: what it is doing between the calls
				if (p25TrunkEncNote(&p25t.trk, ticksGetMillis(), &encTg))
				{
					snprintf(buf, len, LANG7("TG %u \x96ifreli", "TG %u encrypted", "TG %u cifrado", "TG %u \xF8\xE8\xF4\xF0", "TG %u verschl.", "TG %u chiffr\xE9", "TG %u cifrado", "TG %u szyfrowana", "TG %u cifrato"), (unsigned) encTg);
				}
				else if (p25TrunkHasControl(&p25t.trk) == false)
				{
					snprintf(buf, len, "%s", LANG7("Trunk: aran\x93yor", "Trunk: scanning", "Trunk: buscando", "\xD2\xF0\xE0\xED\xEA: \xEF\xEE\xE8\xF1\xEA", "Trunk: suche", "Trunk: cherche", "Trunk: buscando", "Trunk: skanuje", "Trunk: scansione"));
				}
				else if (p25t.trk.mode == P25_TRUNK_ALL)
				{
					snprintf(buf, len, "%s", LANG7("Trunk: t\xFCm TG", "Trunk: all TGs", "Trunk: todos TG", "\xD2\xF0\xE0\xED\xEA: \xE2\xF1\xE5 TG", "Trunk: alle TG", "Trunk: tous TG", "Trunk: todos TG", "Trunk: wsz. TG", "Trunk: tutti i TG"));
				}
				else if (digModeTg() != 0u)
				{
					snprintf(buf, len, "Trunk TG %u", (unsigned) digModeTg());
				}
				else
				{
					snprintf(buf, len, "%s", LANG7("TG se\xE7 (#)", "Pick TG (#)", "Elegir TG (#)", "\xC2\xFB\xE1\xEE\xF0 TG (#)", "TG w\xE4hlen (#)", "Choix TG (#)", "Selec. TG (#)", "Wybierz TG (#)", "Scegli TG (#)"));
				}
				break;
			}
			// fall through
		case DIGMODE_NXDN:
			if (digModeTg() != 0u)
			{
				snprintf(buf, len, "TG %u", (unsigned) digModeTg());
			}
			else
			{
				snprintf(buf, len, "%s", LANG7("TG se\xE7 (#)", "Pick TG (#)", "Elegir TG (#)", "\xC2\xFB\xE1\xEE\xF0 TG (#)", "TG w\xE4hlen (#)", "Choix TG (#)", "Selec. TG (#)", "Wybierz TG (#)", "Scegli TG (#)"));
			}
			break;
		case DIGMODE_YSF:
			if (digModesGet()->ysfDgid != 0u)
			{
				snprintf(buf, len, "DG-ID %u", (unsigned) digModesGet()->ysfDgid);
			}
			else
			{
				snprintf(buf, len, "%s", LANG7("Herkes", "All", "Todos", "\xC2\xF1\xE5", "Alle", "Tous", "Todos", "Wszystko", "Tutti"));
			}
			break;
		case DIGMODE_M17:
			if (m17DstIndex() == M17_DST_CHANNEL)
			{
				char name[17];

				memset(name, 0, sizeof(name));
				codeplugUtilConvertBufToString(currentChannelData->name, name, 16);
				snprintf(buf, len, "%s", name);
			}
			else
			{
				snprintf(buf, len, "%s", m17DstText(m17DstIndex()));
			}
			break;
		case DIGMODE_DSTAR:
			dstarDstText(dstarDstIndex(), buf, len);
			break;
		default:
			buf[0] = 0;
			break;
	}
}

// The same for a channel or a VFO whose decoder is not on: A/B listening starts it only where there is a signal. mode: 2 P25
// ... 6 D-STAR. dst: M17's or D-STAR's destination when another than the stored one was chosen, else -1
__attribute__((section(".hiconst.channelMode"), noinline))
void digModeStoredText(const struct_codeplugChannel_t *ch, uint8_t mode, int dst, char *target, size_t len, char *code, size_t codeLen)
{
	bool own = (codeplugChannelDigitalMode(ch) == mode);
	const digModes_t *s = digModesGlobal();
	uint32_t value = ch->VFOoffsetFreq;
	uint32_t extra = (ch->rxSignaling | ((uint32_t) ch->artsInterval << 8));
	uint32_t number;

	target[0] = 0;
	code[0] = 0;
	switch (mode)
	{
		case 2:
		case 4:
			number = (own ? value : ((mode == 2u) ? s->p25Tg : s->nxdnTg));
			if (number != 0u)
			{
				snprintf(target, len, "TG %u", (unsigned) number);
			}
			else
			{
				snprintf(target, len, "%s", LANG7("TG se\xE7 (#)", "Pick TG (#)", "Elegir TG (#)", "\xC2\xFB\xE1\xEE\xF0 TG (#)", "TG w\xE4hlen (#)", "Choix TG (#)", "Selec. TG (#)", "Wybierz TG (#)", "Scegli TG (#)"));
			}
			number = (own ? ((mode == 2u) ? extra : ch->encrypt) : ((mode == 2u) ? s->p25Nac : s->nxdnRan));
			if (mode == 2u)
			{
				snprintf(code, codeLen, "N%03X", (unsigned) ((number <= DIGM_NAC_MAX) ? number : PTX_NAC_DEFAULT));
			}
			else
			{
				snprintf(code, codeLen, "RAN%u", (unsigned) ((number <= DIGM_RAN_MAX) ? number : NXDN_RAN_DEFAULT));
			}
			break;
		case 3:
			number = (own ? value : s->ysfDgid);
			if ((number != 0u) && (number <= DIGM_DGID_MAX))
			{
				snprintf(target, len, "DG-ID %u", (unsigned) number);
			}
			else
			{
				snprintf(target, len, "%s", LANG7("Herkes", "All", "Todos", "\xC2\xF1\xE5", "Alle", "Tous", "Todos", "Wszystko", "Tutti"));
				number = 0;
			}
			snprintf(code, codeLen, "DG%02u", (unsigned) number);
			break;
		case 5:
		{
			uint32_t o = nonVolatileSettings.bitfieldOptions;

			number = ((dst >= 0) ? (uint32_t) dst : (own ? ch->encrypt : (((o >> 8) & 1u) | (((o >> 22) & 3u) << 1))));
			if (number == M17_DST_CHANNEL)
			{
				char name[17];

				memset(name, 0, sizeof(name));
				codeplugUtilConvertBufToString((char *) ch->name, name, 16);
				snprintf(target, len, "%s", name);
			}
			else
			{
				snprintf(target, len, "%s", m17DstText((uint8_t) number));
			}
			snprintf(code, codeLen, "CAN%u", (unsigned) (own ? (value & 15u) : (((nonVolatileSettings.batteryCalibration >> 4) ^ 7u) & 0x0Fu)));
			break;
		}
		case 6:
		{
			snprintf(target, len, "%s", "D-STAR");
			break;
		}
		default:
			break;
	}
}

// Frames of the mode that is on are coming in: what it hears is that mode's, not another's or noise
// The caller need not be known. A P25 unit comes every 180 ms, the others sooner
bool digModeCallIsEncrypted(void)
{
	bool enc = (p25mP25 ? p25t.enc : (p25mNxdn ? (p25t.n.enc && (p25t.n.ended == false)) : (p25mM17 && p25t.m.enc && (p25t.m.ended == false))));

	return (p25mUp && (trkOn() == false) && p25t.any && enc && ((ticksGetMillis() - p25t.lastUnitMs) < 600u));
}

bool digModeHasSync(void)
{
	return (p25mUp && (air_framer_locked(&p25t.fr) && p25t.fr.confirmed));
}

digModeKind_t digModeTargetKind(void)
{
	return (digModeHuntIsOn() ? (digModeKind_t) allModeTxKind() : digModeKind());
}

bool digModeSetTarget(uint32_t tgOrPc, bool privateCall)
{
	uint32_t tg = (tgOrPc & 0xFFFFFFu);
	digModeKind_t kind = digModeTargetKind();

	if (kind == DIGMODE_NONE)
	{
		return false;
	}
	if ((kind == DIGMODE_YSF) || (kind == DIGMODE_M17) || (kind == DIGMODE_DSTAR))
	{
		digModeSay(LANG7("Bu modda TG yok", "No TG in mode", "Sin TG aqu\xED", "\xCD\xE5\xF2 TG \xE2 \xF0\xE5\xE6\xE8\xEC\xE5", "Hier kein TG", "Pas de TG ici", "Sem TG aqui", "Brak TG w trybie", "Nessun TG in modo"));
	}
	else if (privateCall || ((tgOrPc >> 24) == PC_CALL_FLAG) || (tg == 0u) || (tg > DIGM_TG_MAX))
	{
		digModeSay("TG: 1 - 65535");
	}
	else
	{
		if (kind == DIGMODE_NXDN)
		{
			digModesSetNxdnTg(tg);
		}
		else
		{
			digModesSetP25Tg(tg);
		}
		(void) digModesSave();
	}
	return true;
}

// The call in the Last Heard list's first place is not one the PTT would answer: another talk group, or a private call
bool digModeCallIsOther(uint32_t tgOrPc)
{
	digModeKind_t kind = digModeKind();

	return (((kind == DIGMODE_P25) || (kind == DIGMODE_NXDN)) && (tgOrPc != digModeTg()));
}

// The left and right keys: M17's and D-STAR's destinations one by one. The other modes' targets are numbers: the # key
void digModeStepTarget(bool up)
{
	if (digModeKind() == DIGMODE_M17)
	{
		m17DstIndexSet((uint8_t)((m17DstIndex() + (up ? 1u : (M17_DST_COUNT - 1u))) % M17_DST_COUNT));
	}
	else
	{
		digModeSay((digModeKind() == DIGMODE_YSF) ? LANG7("DG-ID i\xE7in #", "# for DG-ID", "# para DG-ID", "# \xE4\xEB\xFF DG-ID", "# f\xFCr DG-ID", "# pour DG-ID", "# para DG-ID", "# dla DG-ID", "# per DG-ID") : LANG7("TG i\xE7in #", "# for TG", "# para TG", "# \xE4\xEB\xFF TG", "# f\xFCr TG", "# pour TG", "# para TG", "# dla TG", "# per TG"));
	}
}

// The UI task, before it works the chip itself: the service is not running when this returns, and does not start
static void p25mSvcPause(void)
{
	p25mSvcRun = false;
	__atomic_thread_fence(__ATOMIC_SEQ_CST);
	while (p25mSvcBusy)
	{
		vTaskDelay(1);
	}
}

static void p25mSvcResume(void)
{
	__atomic_thread_fence(__ATOMIC_SEQ_CST);
	p25mSvcRun = true;
}

// The receiver of one mode from the start: its framer, its voice and the soft modem. False: the modem has no such mode
static bool digModeSetUp(uint8_t kind)
{
	memset((void *)&p25t, 0, sizeof(p25t));
	p25mNx96 = ((kind == DIG_NXDN) && digModesNxdn96() && (digModeIsAll(currentChannelData) == false));   // the mode ALL finds NXDN48 only
	const air_mode_t *am = ((kind == DIG_YSF) ? &ysf_air_mode : ((kind == DIG_NXDN) ? (p25mNx96 ? &nxdn96_air_mode : &nxdn_air_mode) :
			((kind == DIG_M17) ? &m17_air_mode : &p25_air_mode)));

	if (kind != DIG_P25)
	{
		air_framer_init(&p25t.fr, am, NULL, p25t.hard, p25t.soft, P25_UNIT_SYMS_MAX);
	}
	else
	{
		p25_rx_init(&p25t.rx, P25_NAC_ANY, p25tUnit, p25tLost, NULL);
		air_framer_init(&p25t.fr, am, &p25t.rx, p25t.hard, p25t.soft, P25_UNIT_SYMS_MAX);
	}
	p25mKind = kind;                          // before p25vInit: the voice decoder is the mode's
	p25vInit();
	p25mLhSrc = 0;
	p25mLhTg = 0;
	p25mWasInCall = false;

	// The soft modem on the FM copy (modem-hrc6000.md 10.6): the tap's scale is not known, the modem takes the level
	// from each sync
	return air_softmodem_rx_open(&p25t.sm, &am->profile, P25T_COPY_HZ, 0, p25tChunk, NULL);
}

static bool digModeStart(uint8_t kind)
{
	if (p25mHunting)
	{
		p25ModeStop();
	}
	if (p25mOn || p25tActive || trxTransmissionEnabled || trxIsTransmitting || (trxGetMode() != RADIO_MODE_DIGITAL) ||
			(((kind == DIG_YSF) || (kind == DIG_NXDN)) && (codecIsAvailable() == false)))
	{
		return false;
	}
	if (modeArenaAcquire(MODE_ARENA_DIGITAL) == false)
	{
		// The FM recorder still has it: a recording on the channel just left that the main loop has not closed yet
		voiceRecorderYieldArena();
		if (modeArenaAcquire(MODE_ARENA_DIGITAL) == false)
		{
			return false;
		}
	}

	if (kind != DIG_HUNT)
	{
		voicePromptsTerminateNoTail();
	}
	rxPowerSavingSetState(ECOPHASE_POWERSAVE_INACTIVE); // the receiver must stay on (rxPowerSavingTick keeps it so)
	HRC6000ClearIsWakingState();

	// Nothing of the DMR engine may run under us from here on
	interruptsDisableC6000Interrupts();
	while (HRC6000IRQHandlerIsRunning());

	if (kind == DIG_HUNT)
	{
		memset((void *)&p25t, 0, sizeof(p25t));
		p25mKind = DIG_HUNT;
		huntFound = MODEHUNT_NONE;
		huntQuiet = 0;
		huntSounds = 0;
		modeHuntOpen(&huntMem, huntSamples());
	}
	else if (digModeSetUp(kind) == false)
	{
		interruptsEnableC6000Interrupts();
		modeArenaRelease(MODE_ARENA_DIGITAL);
		return false;
	}
	capChipOn();
	if (kind != DIG_HUNT)
	{
		p25vTimer(true);
	}

	p25tCapture = true;
	p25tActive = true;
	p25mGen = HRC6000GetInitCount();
	p25mPathGen = HRC6000GetDmrPathCount();
	interruptsEnableC6000Interrupts();

	p25mHunting = (kind == DIG_HUNT);
	p25mOn = true;
	p25mSvcResume();
	return true;
}

// ---------------------------------------------------------------------------
// The "ALL" mode's receiver (allMode.c decides what the radio does with what it hears): the FM copy goes to the hunt, and
// one of this file's modes, once found, is started right here in the HR-C6000 task. The chip stays as it is, and the new
// decoder gets the samples from the found pattern on: nothing of the call is lost to the looking.
// ---------------------------------------------------------------------------
bool digModeHuntStart(void)
{
	return digModeStart(DIG_HUNT);
}

bool digModeHuntIsOn(void)
{
	return (p25mOn && p25mHunting);
}

// 6: DMR is on the frequency (the caller starts its receiver), 0: nothing yet
uint8_t digModeHuntFound(void)
{
	return (digModeHuntIsOn() ? huntFound : 0u);
}

// How long the carrier has had nothing on it: no digital mode's does, so it is FM
uint32_t digModeHuntQuietMs(void)
{
	return (digModeHuntIsOn() ? huntQuiet : 0u);
}

uint16_t digModeHuntSounds(void)
{
	return huntSounds;
}

static void huntToMode(uint8_t kind)
{
	uint16_t at;
	uint32_t t;
	uint32_t n = modeHuntReplay(&huntMem, &at, &t);
	uint32_t base = p25t.idxBase;
	uint32_t last = p25t.idxLast;

	(void) digModeSetUp(kind);                // over the hunt's memory; the samples are elsewhere
	p25t.idxBase = base;
	p25t.idxLast = last;
	while (n != 0u)
	{
		uint16_t k = (uint16_t)((n > CAP_HALF) ? CAP_HALF : n);

		for (uint16_t i = 0; i < k; i++)
		{
			p25t.samples[i] = huntSamples()[(at + i) % MODEHUNT_KEEP];
		}
		air_softmodem_rx(&p25t.sm, p25t.samples, k, t);
		t += (k * P25T_SAMPLE_US);
		at = (uint16_t)((at + k) % MODEHUNT_KEEP);
		n -= k;
	}
	p25vTimer(true);
	__atomic_thread_fence(__ATOMIC_SEQ_CST);
	p25mHunting = false;                      // the main loop sees the mode from here on
}

static void huntService(void)
{
	uint32_t sampleIdx;

	for (uint8_t n = 0; (n < CAP_RING) && p25mSvcRun && capTake(p25t.samples, &sampleIdx); n++)
	{
		p25t.idxLast = sampleIdx;

		uint8_t found = (uint8_t)modeHuntFeed(&huntMem, p25t.samples, CAP_HALF, (p25t.idxBase + sampleIdx) * P25T_SAMPLE_US);

		huntSounds = huntMem.sounds;
		huntQuiet = (uint16_t)SAFE_MIN(modeHuntQuietMs(&huntMem), 60000u);
		if (found == MODEHUNT_NONE)
		{
			continue;
		}
		if ((found == MODEHUNT_DMR) || (((found == MODEHUNT_YSF) || (found == MODEHUNT_NXDN)) && (codecIsAvailable() == false)))
		{
			huntFound = ((found == MODEHUNT_DMR) ? found : huntFound);
			modeHuntReset(&huntMem);
			continue;
		}
		huntToMode((uint8_t)(found - 1u));    // the hunt's numbers are digModeKind_t's
		return;
	}
	LedWrite(LED_GREEN, 0);
}

bool p25ModeStart(void)
{
	return digModeStart(DIG_P25);
}

// C4FM: needs the DMR vocoder (codecIsAvailable)
bool c4fmModeStart(void)
{
	return digModeStart(DIG_YSF);
}

// NXDN: the same
bool nxdnModeStart(void)
{
	return digModeStart(DIG_NXDN);
}

void nxdnModeSetFast(bool fast)
{
	if (digModesNxdn96() == fast)
	{
		return;
	}
	digModesSetNxdn96(fast);
	if (nxdnModeIsOn())
	{
		p25ModeStop();
		(void) nxdnModeStart();
	}
}

// M17: Codec2 is its own, no DMR vocoder needed
bool m17ModeStart(void)
{
	return digModeStart(DIG_M17);
}

// D-STAR: only in the official releases. The mode never starts in this source
bool dstarModeStart(void)
{
	return false;
}

// Store the same extension as Web CPS. Only a real channel can own it.
// The original RX-only setting lives in bit 6 while the legacy bit stays set.
__attribute__((section(".hiconst.channelMode"), noinline))
void digModeChannelEncode(struct_codeplugChannel_t *ch, uint8_t mode)
{
	if ((ch->NOT_IN_CODEPLUG_flag & 1u) || mode < 2 || mode > 6)
	{
		return;
	}
	const digModes_t *s = digModesGet();
	uint16_t value = 0, extra = 0;
	uint8_t option = 0, aux = 0;
	switch (mode)
	{
		case 2:
			value = s->p25Tg;
			extra = s->p25Nac;
			option = s->p25Trunk;
			break;
		case 3: value = s->ysfDgid; break;
		case 4:
			value = s->nxdnTg;
			extra = (uint16_t)nonVolatileSettings.UNUSED_2;
			option = s->nxdnRan;
			aux = (uint8_t)(nxdnTxFreqUnits() + 31) & 63u;
			break;
		case 5: value = m17Can(); option = m17DstIndex(); break;
		case 6:
			value = s->ds.reflNum;
			extra = s->ds.reflModule | (s->ds.module << 5) | (s->ds.reflType << 8);
			option = 0;
			break;
	}
	bool rxOnly = codeplugChannelDigitalMode(ch) ? (ch->_UNUSED_1 & 0x40u) : (ch->flag4 & CODEPLUG_CHANNEL_FLAG4_RX_ONLY);
	ch->chMode = RADIO_MODE_DIGITAL;
	ch->_UNUSED_1 = 0x80u | (rxOnly ? 0x40u : 0u) | aux;
	ch->_UNUSED_2 = (ch->_UNUSED_2 & 3u) | 0xA0u | (mode << 2);
	ch->LibreDMR_flag1 &= ~CODEPLUG_CHANNEL_LIBREDMR_FLAG1_OPTIONAL_DMRID;
	ch->flag4 |= CODEPLUG_CHANNEL_FLAG4_RX_ONLY;
	ch->rxSignaling = extra;
	ch->artsInterval = extra >> 8;
	ch->encrypt = option;
	ch->VFOoffsetFreq = value;
}

// Each VFO keeps the digital mode it was left in, saved with the VFO. The tag is 0x60 and not a channel's 0xA0, so a
// channel made from a VFO, or the VFO taken for a channel (A/B), is never read as a channel with settings of its own.
__attribute__((section(".hiconst.channelMode"), noinline))
uint8_t digModeVfoMode(const struct_codeplugChannel_t *vfo)
{
	uint8_t mode = (vfo->_UNUSED_2 >> 2) & 7u;
	return ((vfo->chMode == RADIO_MODE_DIGITAL) && ((vfo->_UNUSED_2 & 0xE0u) == 0x60u) && (mode >= 2u) && (mode <= 6u)) ? mode : 0u;
}

// "ALL": the radio finds out the mode by itself (allMode.c). The mark is the VFO's with the number 7, on a channel too: it
// has no settings of its own but DMR's, and is an ordinary DMR channel for everything else and for other firmware
__attribute__((section(".hiconst.channelMode"), noinline))
bool digModeIsAll(const struct_codeplugChannel_t *ch)
{
	return ((ch->chMode == RADIO_MODE_DIGITAL) && ((ch->_UNUSED_2 & 0xFCu) == (0x60u | (DIGMODE_ALL << 2))));
}

__attribute__((section(".hiconst.channelMode"), noinline))
void digModeVfoSetMode(struct_codeplugChannel_t *vfo, uint8_t mode)
{
	if ((mode >= 2u) && (mode <= DIGMODE_ALL))
	{
		vfo->_UNUSED_2 = (vfo->_UNUSED_2 & 3u) | 0x60u | (mode << 2);
	}
	else if ((vfo->_UNUSED_2 & 0xE0u) == 0x60u)
	{
		vfo->_UNUSED_2 &= 3u;
	}
}

__attribute__((section(".hiconst.channelMode"), noinline))
void digModeVfoToChannel(struct_codeplugChannel_t *ch)
{
	uint8_t mode;

	codeplugChannelClearDigitalMode(ch);          // a mark of the channel this one is written over
	if (digModeIsAll(ch))
	{
		return;                                   // the same mark on a channel
	}
	mode = digModeVfoMode(ch);
	digModeVfoSetMode(ch, 0);
	if (mode != 0u)
	{
		digModeChannelPrepare(NULL, 0);           // the settings are the radio's, not those of the channel in use
		digModeChannelEncode(ch, mode);
	}
}

__attribute__((section(".hiconst.channelMode"), noinline))
void digModeStopUnless(uint8_t mode)
{
	if (p25mOn && (((uint8_t)digModeKind() + 1u) != mode)) // the hunt too
	{
		p25ModeStop();
	}
}

// Mode numbers match Channel Details and Web CPS.
__attribute__((section(".hiconst.channelMode"), noinline))
void digModeChannelSetMode(struct_codeplugChannel_t *ch, uint8_t mode)
{
	uint8_t saved = codeplugChannelDigitalMode(ch);

	digModeVfoSetMode(ch, 0); // the ALL mark
	if (mode == DIGMODE_ALL)
	{
		if (ch->chMode == RADIO_MODE_ANALOG)
		{
			codeplugChannelSetFlag(ch, CHANNEL_FLAG_BW_25K, 0);
		}
		codeplugChannelClearDigitalMode(ch);
		ch->chMode = RADIO_MODE_DIGITAL;
		digModeVfoSetMode(ch, DIGMODE_ALL);
	}
	else if (mode >= 2)
	{
		if (mode != saved)
		{
			if (ch->chMode == RADIO_MODE_ANALOG)
			{
				codeplugChannelSetFlag(ch, CHANNEL_FLAG_BW_25K, 0);
			}
			digModeChannelEncode(ch, mode);
		}
	}
	else
	{
		codeplugChannelClearDigitalMode(ch);
		ch->chMode = (mode == 0) ? RADIO_MODE_ANALOG : RADIO_MODE_DIGITAL;
	}
}

// The byte layout is shared with Web CPS model.js. Settings in the radio's
// global All Mode record remain available when leaving a programmed channel.
__attribute__((section(".hiconst.channelMode"), noinline))
void digModeChannelPrepare(const struct_codeplugChannel_t *channel, int channelNumber)
{
	uint8_t mode = (channel == NULL || channelNumber <= 0) ? 0 : codeplugChannelDigitalMode(channel);
	if ((mode == 0) && (channelDigital.mode == 0))
	{
		return;
	}

	uint16_t value = (mode != 0) ? channel->VFOoffsetFreq : 0;
	uint16_t extra = (mode != 0) ? (channel->rxSignaling | ((uint16_t)channel->artsInterval << 8)) : 0;
	uint8_t option = (mode != 0) ? channel->encrypt : 0;
	uint8_t aux = (mode != 0) ? (channel->_UNUSED_1 & 0x3Fu) : 0;
	if ((mode == channelDigital.mode) && (channelNumber == channelDigital.number) &&
		(value == channelDigital.value) && (extra == channelDigital.extra) &&
		(option == channelDigital.option) && (aux == channelDigital.aux))
	{
		return;
	}

	p25ModeStop();
	digModesUseChannel(NULL);
	channelDigital.mode = mode;
	channelDigital.number = channelNumber;
	channelDigital.value = value;
	channelDigital.extra = extra;
	channelDigital.option = option;
	channelDigital.aux = aux;
	if (mode == 0)
	{
		return;
	}

	digModes_t settings = *digModesGet();
	switch (mode)
	{
		case 2:
			settings.p25Tg = value;
			settings.p25Nac = (extra <= DIGM_NAC_MAX) ? extra : DIGM_NAC_AUTO;
			settings.p25Trunk = (option < P25_TRUNK_MODES) ? option : P25_TRUNK_OFF;
			break;
		case 3:
			settings.ysfDgid = (value <= DIGM_DGID_MAX) ? value : 0;
			break;
		case 4:
			settings.nxdnTg = value;
			settings.nxdnRan = (option <= DIGM_RAN_MAX) ? option : DIGM_RAN_AUTO;
			channelDigital.nxdnCorrection = (aux <= 62u) ? ((int)aux - 31) : 0;
			break;
		case 5:
			channelDigital.m17Can = value & 15u;
			channelDigital.m17Destination = (option < M17_DST_COUNT) ? option : 0;
			break;
		case 6:
			settings.ds.reflNum = (value <= DIGM_DST_NUM_MAX) ? value : 0;
			settings.ds.reflType = (extra >> 8) & 3u;
			settings.ds.reflModule = (extra & 31u) < 26u ? (extra & 31u) : 0;
			settings.ds.module = ((extra >> 5) & 7u) < DIGM_DST_MODULES ? ((extra >> 5) & 7u) : 0;
			break;
	}
	digModesUseChannel(&settings);
}

// What was set on a channel with a mode of its own is that channel's: the target, and the rest of what the Digital Modes
// menu keeps with it, written back into it. It stayed in RAM only and the channel's own came back (GitHub #31).
__attribute__((section(".hiconst.channelMode"), noinline))
bool digModeChannelSave(void)
{
	int number = channelDigital.number;
	uint8_t mode = channelDigital.mode;
	if ((mode < 2u) || (mode > 6u) || (number < 1) || !codeplugAllChannelsIndexIsInUse(number))
	{
		return false;
	}

	struct_codeplugChannel_t stored;
	codeplugChannelGetDataForIndex(number, &stored);
	if (codeplugChannelDigitalMode(&stored) != mode)
	{
		return false;
	}

	const digModes_t *s = digModesGet();
	uint16_t value = channelDigital.value;
	uint16_t extra = channelDigital.extra;
	uint8_t option = channelDigital.option;
	uint8_t aux = channelDigital.aux;
	switch (mode)
	{
		case 2: value = s->p25Tg; extra = s->p25Nac; option = s->p25Trunk; break;
		case 3: value = s->ysfDgid; break;
		case 4: value = s->nxdnTg; option = s->nxdnRan; aux = (uint8_t)(channelDigital.nxdnCorrection + 31) & 63u; break; // extra: its NXDN ID
		case 5: value = channelDigital.m17Can; option = ((channelDigital.m17Destination == M17_DST_UNLINK) ? option : channelDigital.m17Destination); break; // unlink is for now
		default:
			value = s->ds.reflNum;
			extra = s->ds.reflModule | (s->ds.module << 5) | (s->ds.reflType << 8);
			break;                     // option: link and unlink are for now
	}
	if ((stored.VFOoffsetFreq != value) || ((stored.rxSignaling | ((uint16_t)stored.artsInterval << 8)) != extra) ||
			(stored.encrypt != option) || ((stored._UNUSED_1 & 0x3Fu) != aux))
	{
		stored.VFOoffsetFreq = value;
		stored.rxSignaling = extra & 0xFFu;
		stored.artsInterval = extra >> 8;
		stored.encrypt = option;
		stored._UNUSED_1 = (stored._UNUSED_1 & 0xC0u) | aux;
		if (!codeplugChannelSaveDataForIndex(number, &stored))
		{
			return false;
		}
	}
	// The channel in RAM and the copy digModeChannelPrepare() compares with: the next call keeps these settings
	if ((currentChannelData != NULL) && (uiDataGlobal.currentSelectedChannelNumber == number))
	{
		currentChannelData->VFOoffsetFreq = value;
		currentChannelData->rxSignaling = extra & 0xFFu;
		currentChannelData->artsInterval = extra >> 8;
		currentChannelData->encrypt = option;
		currentChannelData->_UNUSED_1 = (currentChannelData->_UNUSED_1 & 0xC0u) | aux;
	}
	channelDigital.value = value;
	channelDigital.extra = extra;
	channelDigital.option = option;
	channelDigital.aux = aux;
	return true;
}

__attribute__((section(".hiconst.channelMode"), noinline))
void digModeChannelStart(void)
{
	if (channelDigital.mode == 0 || trxGetMode() != RADIO_MODE_DIGITAL)
	{
		return;
	}
	if (digModeKind() == (digModeKind_t)(channelDigital.mode - 1u))
	{
		return;
	}
	p25ModeStop();
	switch (channelDigital.mode)
	{
		case 2: p25ModeStart(); break;
		case 3: c4fmModeStart(); break;
		case 4: nxdnModeStart(); break;
		case 5: m17ModeStart(); break;
		case 6:
			if (dstarModeStart())
			{
				dstarDstIndexSet(channelDigital.option);
			}
			break;
	}
}

__attribute__((section(".hiconst.channelMode"), noinline))
void digModeRestart(digModeKind_t kind, uint8_t dst)
{
	switch (kind)
	{
		case DIGMODE_P25:  p25ModeStart();  break;
		case DIGMODE_YSF:  c4fmModeStart(); break;
		case DIGMODE_NXDN: nxdnModeStart(); break;
		case DIGMODE_M17:  m17ModeStart();  break;
		case DIGMODE_DSTAR:
			if (dstarModeStart())
			{
				dstarDstIndexSet(dst);
			}
			break;
		default:
			break;
	}
}

// Back to DMR receive (the caller goes on to FM)
void p25ModeStop(void)
{
	if (p25mOn == false)
	{
		if (p25tActive == false)
		{
			modeArenaRelease(MODE_ARENA_DIGITAL);   // p25mDrop() / p25mHandBack() ended it; the main loop gives it back
		}
		return;
	}
	p25mSvcPause();
	p25mOn = false;

	interruptsDisableC6000Interrupts();
	while (HRC6000IRQHandlerIsRunning());
	p25tActive = false;
	p25tCapture = false;
	p25vTimer(false);
	p25vStop();
	p25mHunting = false;
	capChipOff();
	LedWrite(LED_GREEN, 0);
	trxActivateRx(true);                      // AT1846S receive and the HR-C6000's DMR set-up
	HRC6000InitDigital();                     // DMR receive set-up, interrupts on again
	modeArenaRelease(MODE_ARENA_DIGITAL);
}

static void p25mDrop(void);
static void p25mHandBack(void);
static void p25mReapply(void);

// The HR-C6000 task, every millisecond while the mode is on, in place of the DMR tick: each half of the FM copy
// through the soft modem into the framer (the P25 mode's hooks run from inside), the voice to the speaker
void p25ModeService(void)
{
	uint32_t sampleIdx;

	p25mSvcBusy = true;
	__atomic_thread_fence(__ATOMIC_SEQ_CST);
	if (p25mSvcRun && p25mOn)
	{
		if (trxGetMode() != RADIO_MODE_DIGITAL)
		{
			p25mDrop();
		}
		else if (settingsUsbMode == USB_MODE_HOTSPOT)
		{
			p25mHandBack();   // the USB hotspot needs the DMR engine
		}
		else
		{
			// Set up again when the chip was set up for DMR, or its audio path was (a voice prompt, a recording played:
			// 0x10 is not FM behind them, and nothing more was heard until the next channel). Not while a prompt plays:
			// in FM the chip does not let it out
			if (((HRC6000GetInitCount() != p25mGen) || (HRC6000GetDmrPathCount() != p25mPathGen)) &&
					(voicePromptsIsPlaying() == false) && (voiceRecorderIsPlaying() == false))
			{
				p25mReapply();
			}
			if (p25mHunting)
			{
				huntService();
				__atomic_thread_fence(__ATOMIC_SEQ_CST);
				p25mSvcBusy = false;
				return;
			}
			trkService();

			p25vService();
			// A ring's worth of halves at most, then the task sleeps its millisecond. Without the limit a mode whose work
			// does not fit the processor's time never came out of here: the main loop, waiting in p25mSvcPause, stood
			// still for good and only taking the battery out helped (M17, GitHub issue #8)
			for (uint8_t n = 0; (n < CAP_RING) && p25mSvcRun && capTake(p25t.samples, &sampleIdx); n++)
			{
				p25t.idxLast = sampleIdx;
				if (trkSkipHalf())
				{
					continue;
				}
				air_softmodem_rx(&p25t.sm, p25t.samples, CAP_HALF, (p25t.idxBase + sampleIdx) * P25T_SAMPLE_US);
				trkService();
				p25vService();
			}

			// The green LED while P25 units are being framed (trunking: while a call is heard, the control channel never stops)
			LedWrite(LED_GREEN, (trkOn() ? p25ModeInCall() : (air_framer_locked(&p25t.fr) && p25t.fr.confirmed) ? 1 : 0));
		}
	}
	__atomic_thread_fence(__ATOMIC_SEQ_CST);
	p25mSvcBusy = false;
}

// C4FM: the caller has a callsign, no DMR ID. The Last Heard list takes an ID made from the callsign (0xE00000 and
// up: past every DMR ID, no database has it) and the callsign as its text, so the DMR screen shows it as a caller
static void ysfLastHeard(bool inCall)
{
	if ((inCall == false) || (p25t.y.srcOk == false))
	{
		return;
	}
	uint32_t h = 2166136261u;

	for (const uint8_t *c = p25t.y.src; *c != 0u; c++)
	{
		h = (h ^ *c) * 16777619u;
	}
	uint32_t id = 0xE00000u | (h & 0x0FFFFFu);
	uint32_t tg = trxTalkGroupOrPcId & 0xFFFFFFu;
	uint8_t flag = (((trxTalkGroupOrPcId >> 24) == PC_CALL_FLAG) ? PC_CALL_FLAG : TG_CALL_FLAG);

	if (tg == 0u)
	{
		tg = 1u;
	}
	if ((id == p25mLhSrc) && (tg == p25mLhTg))
	{
		return;
	}
	uint8_t lc[12];

	memset(lc, 0, sizeof(lc));
	lc[0] = flag;
	lc[3] = (uint8_t)(tg >> 16);
	lc[4] = (uint8_t)(tg >> 8);
	lc[5] = (uint8_t)tg;
	lc[6] = (uint8_t)(id >> 16);
	lc[7] = (uint8_t)(id >> 8);
	lc[8] = (uint8_t)id;
	lastHeardListUpdate(lc, true);
	if ((LinkHead != NULL) && (LinkHead->id == id))
	{
		snprintf(LinkHead->contact, sizeof(LinkHead->contact), "%s", (const char *)p25t.y.src);
		snprintf(LinkHead->talkerAlias, sizeof(LinkHead->talkerAlias), "%s", (const char *)p25t.y.src);
		snprintf(LinkHead->talkgroup, sizeof(LinkHead->talkgroup), "YSF DG-ID %u", (unsigned) p25t.y.fich.dgid);
		uiDataGlobal.displayQSOState = QSO_DISPLAY_CALLER_DATA;
	}
	p25mLhSrc = id;
	p25mLhTg = tg;
}

// NXDN: the caller has a 16-bit unit ID, no DMR ID (and no database here). The Last Heard list takes an ID made from
// it (0xD00000 and up: past every DMR ID, under C4FM's 0xE00000) and "NXDN <id>" as its text; the talk group is the
// call's own
static void nxdnLastHeard(bool inCall)
{
	if ((inCall == false) || (p25t.n.idOk == false))
	{
		return;
	}
	uint32_t id = 0xD00000u | p25t.n.src;
	uint32_t tg = (p25t.n.dst != 0u) ? p25t.n.dst : 1u;
	uint8_t flag = (p25t.n.group ? TG_CALL_FLAG : PC_CALL_FLAG);

	if ((id == p25mLhSrc) && (tg == p25mLhTg))
	{
		return;
	}
	uint8_t lc[12];

	memset(lc, 0, sizeof(lc));
	lc[0] = flag;
	lc[3] = (uint8_t)(tg >> 16);
	lc[4] = (uint8_t)(tg >> 8);
	lc[5] = (uint8_t)tg;
	lc[6] = (uint8_t)(id >> 16);
	lc[7] = (uint8_t)(id >> 8);
	lc[8] = (uint8_t)id;
	lastHeardListUpdate(lc, true);
	if ((LinkHead != NULL) && (LinkHead->id == id))
	{
		snprintf(LinkHead->contact, sizeof(LinkHead->contact), "NXDN %u", (unsigned) p25t.n.src);
		snprintf(LinkHead->talkerAlias, sizeof(LinkHead->talkerAlias), "NXDN %u", (unsigned) p25t.n.src);
		snprintf(LinkHead->talkgroup, sizeof(LinkHead->talkgroup), "NXDN %s %u", (p25t.n.group ? "TG" : "ID"), (unsigned) p25t.n.dst);
		uiDataGlobal.displayQSOState = QSO_DISPLAY_CALLER_DATA;
	}
	p25mLhSrc = id;
	p25mLhTg = tg;
}

// M17: the caller has a callsign, no DMR ID. As C4FM's (ysfLastHeard): an ID made from the callsign (0xF00000 and up,
// past C4FM's), the callsign as its text, the destination as the talk group's
static void m17LastHeard(bool inCall)
{
	if ((inCall == false) || (p25t.m.lsfOk == false) || (p25t.m.src[0] == 0))
	{
		return;
	}
	uint32_t h = 2166136261u;

	for (const char *c = p25t.m.src; *c != 0; c++)
	{
		h = (h ^ (uint8_t) *c) * 16777619u;
	}
	uint32_t id = 0xF00000u | (h % 0x0FFFFFu);
	uint32_t tg = trxTalkGroupOrPcId & 0xFFFFFFu;
	uint8_t flag = (((trxTalkGroupOrPcId >> 24) == PC_CALL_FLAG) ? PC_CALL_FLAG : TG_CALL_FLAG);

	if (tg == 0u)
	{
		tg = 1u;
	}
	if ((id == p25mLhSrc) && (tg == p25mLhTg))
	{
		return;
	}
	uint8_t lc[12];

	memset(lc, 0, sizeof(lc));
	lc[0] = flag;
	lc[3] = (uint8_t)(tg >> 16);
	lc[4] = (uint8_t)(tg >> 8);
	lc[5] = (uint8_t)tg;
	lc[6] = (uint8_t)(id >> 16);
	lc[7] = (uint8_t)(id >> 8);
	lc[8] = (uint8_t)id;
	lastHeardListUpdate(lc, true);
	if ((LinkHead != NULL) && (LinkHead->id == id))
	{
		snprintf(LinkHead->contact, sizeof(LinkHead->contact), "%s", p25t.m.src);
		snprintf(LinkHead->talkerAlias, sizeof(LinkHead->talkerAlias), "%s", p25t.m.src);
		snprintf(LinkHead->talkgroup, sizeof(LinkHead->talkgroup), "M17 %s", p25t.m.dst);
		uiDataGlobal.displayQSOState = QSO_DISPLAY_CALLER_DATA;
	}
	p25mLhSrc = id;
	p25mLhTg = tg;
}

// The UI task (main loop): a call heard goes into the Last Heard list, as a DMR call's link control does - the screen
// takes the caller from there - and the screen is told when a call starts and ends
void p25ModeUiTick(void)
{
	if (p25mOn == false)
	{
		// Ended by the HR-C6000 task (p25mDrop / p25mHandBack, which run there and do not give the arena back
		// themselves): the main loop does, now that it is between its own reads of p25t
		if ((p25tActive == false) && (modeArenaOwner() == MODE_ARENA_DIGITAL))
		{
			modeArenaRelease(MODE_ARENA_DIGITAL);
		}
		return;
	}

	if (p25mHunting)
	{
		return;
	}

	bool inCall = p25ModeInCall();

	if (p25mYsf)
	{
		ysfLastHeard(inCall);
	}
	else if (p25mNxdn)
	{
		nxdnLastHeard(inCall);
	}
	else if (p25mM17)
	{
		m17LastHeard(inCall);
	}
	else if (inCall && (p25t.tgOnly == false) && (p25t.src != 0u))
	{
		bool unit = (p25t.lcf == P25_LCF_UNIT);
		uint32_t tgOrPc = (unit ? p25t.dst : p25t.tg) & 0xFFFFFFu;
		uint32_t src = p25t.src & 0xFFFFFFu;

		if ((tgOrPc != 0u) && ((src != p25mLhSrc) || (tgOrPc != p25mLhTg)))
		{
			uint8_t lc[12];

			memset(lc, 0, sizeof(lc));
			lc[0] = (unit ? PC_CALL_FLAG : TG_CALL_FLAG);
			lc[3] = (uint8_t)(tgOrPc >> 16);
			lc[4] = (uint8_t)(tgOrPc >> 8);
			lc[5] = (uint8_t)tgOrPc;
			lc[6] = (uint8_t)(src >> 16);
			lc[7] = (uint8_t)(src >> 8);
			lc[8] = (uint8_t)src;
			lastHeardListUpdate(lc, true);
			p25mLhSrc = src;
			p25mLhTg = tgOrPc;
		}
	}

	if (trkOn())
	{
		uint16_t encTg;
		uint8_t shown = (uint8_t)(1u + (p25TrunkHasControl(&p25t.trk) ? 1u : 0u) + (p25TrunkEncNote(&p25t.trk, ticksGetMillis(), &encTg) ? 2u : 0u));

		if (shown != p25t.trkShown)
		{
			p25t.trkShown = shown;
			if (inCall == false)
			{
				uiDataGlobal.displayQSOState = QSO_DISPLAY_DEFAULT_SCREEN;
			}
		}
	}

	if (inCall != p25mWasInCall)
	{
		p25mWasInCall = inCall;
		uiDataGlobal.displayQSOState = (inCall ? QSO_DISPLAY_CALLER_DATA : QSO_DISPLAY_DEFAULT_SCREEN);
		if (inCall == false)
		{
			p25mLhSrc = 0;   // the same station again later is a new call
			p25mLhTg = 0;
		}
	}
}

static bool p25TxRun(void);

// The main loop's PTT while the mode is on: a P25 call until the PTT is let go, then the receiver again
void p25ModeTransmit(void)
{
	if (p25mUp == false)
	{
		return;
	}
	p25mSvcPause();
	(void) p25TxRun();
	if (wxListen)
	{
		ywxRxStart(wxRx());               // the call was where it is
	}
	p25mGen = HRC6000GetInitCount();          // p25TxRun set the FM copy up again itself
	p25mSvcResume();
}

// ---------------------------------------------------------------------------
// Wires-X: a request instead of a call, and what came back
// ---------------------------------------------------------------------------
bool c4fmWiresxCan(void)
{
	return (p25mUp && c4fmModeIsOn() && (digModeIsAll(currentChannelData) == false));
}

bool c4fmWiresxBusy(void)
{
	return (c4fmWiresxCan() && p25t.any && (p25t.y.ended == false) && ((ticksGetMillis() - p25t.lastUnitMs) < P25M_ACTIVE_MS));
}

void c4fmWiresxListen(bool on)
{
	if (on && c4fmWiresxCan())
	{
		p25mSvcPause();
		ywxRxStart(wxRx());
		p25mSvcResume();
	}
	wxListen = on;
}

static bool ytxCallsign(uint8_t cs[YSF_CALLSIGN_LEN]);

bool c4fmWiresxAsk(ywxAsk_t what, uint16_t first, const char *text)
{
	ywxTx_t t;
	uint8_t call[YSF_CALLSIGN_LEN];
	bool sent;

	if (c4fmWiresxCan() == false)
	{
		return false;
	}
	(void) ytxCallsign(call);                 // none: p25TxRun refuses, as it does a call
	ywxAsk(&t, what, first, text, call);
	rxPowerSavingSetState(ECOPHASE_POWERSAVE_INACTIVE);
	p25mSvcPause();
	wxTx = &t;
	sent = p25TxRun();
	wxTx = NULL;
	p25mGen = HRC6000GetInitCount();
	ywxRxStart(wxRx());
	p25mSvcResume();
	return sent;
}

bool c4fmWiresxReply(ywxReply_t *r)
{
	ywxRx_t *x = wxRx();
	bool good;

	if ((c4fmWiresxCan() == false) || (x->any == false) || ((x->ended == false) && ((ticksGetMillis() - x->lastMs) < YWX_QUIET_MS)))
	{
		return false;
	}
	p25mSvcPause();
	good = ywxRxRead(x, r);                   // false: a node may send an empty call first
	ywxRxStart(x);
	p25mSvcResume();
	return good;
}

// ---------------------------------------------------------------------------
// P25 raw capture (SK1+0): the HR-C6000's FM copy (RadioFoundry modem-hrc6000.md
// 10.6) to the PC over the USB serial port, so the signal can be looked at and
// decoded there. The AT1846S stays in its DMR set-up, which gives the HR-C6000
// the discriminator; the chip goes to FM receive with every audio filter off
// (0x34 = 0) and nothing to the line out (0x36 = 0), and each 256-sample half of
// its FM receive RAM (8 kHz, big endian, page 2 from 0x030) is read at its
// interrupt (0x82 bit 1). Packets on the port: A5 5A, sequence (16 bit, little
// endian), flags (bit 0: samples lost before this half), three zero bytes, then
// the half's 512 bytes as the chip holds them.
// ---------------------------------------------------------------------------
#define CAP_HALF_BYTES     (2u * CAP_HALF)
#define CAP_RAM            0x030u
#define CAP_CHUNK          128u      // bytes per SPI read
#define CAP_HDR            8u

typedef struct
{
	uint8_t spiTx[3u + CAP_CHUNK];
	uint8_t spiRx[3u + CAP_CHUNK];
	uint8_t ring[CAP_RING][CAP_HALF_BYTES];
	uint8_t ringFlags[CAP_RING];
	uint32_t ringIdx[CAP_RING];  // the half's first sample, counted from the start (dropped halves counted too)
	uint32_t sampleIdx;
	volatile uint8_t head;
	volatile uint8_t tail;
	uint8_t ramHalf;
	bool lastAny;
	bool gap;
	uint16_t lastWord[2];
	volatile uint32_t halves;
	volatile uint32_t overruns;
	volatile uint32_t halfFixes;
	uint32_t sent;
	uint16_t seq;
	int16_t peak;
	uint16_t rms;              // the last 500 ms: about 18000 on FM noise (no carrier), lower once a carrier quiets it
	uint8_t saved34;
	uint8_t saved81;
	uint8_t pkt[CAP_HDR + CAP_HALF_BYTES];
} p25cap_t;

// The transmitter's state (the TX section below) takes the raw capture's place: the two never run together, and the
// CCM has no room for both
#define PTX_FIFO             512u      // symbol bytes ahead of the air (4 symbols a byte, 1200 a second): 427 ms
#define PTX_MIC_FRAMES       4u        // 20 ms microphone frames between the I2S interrupt and the encoder

// C4FM transmit (ytx below): the DN call being built
typedef struct
{
	uint8_t frame[YSF_FRAME_BYTES];   // the communications frame being filled
	uint8_t csd1[20];                 // destination and source, for the header and the terminator
	uint8_t cs[YSF_CALLSIGN_LEN];     // the radio's callsign
	uint8_t silence[YSF_AMBE_BYTES];  // DMR's silence frame as AMBE+2 bits
	bool vw;                          // latched for the entire PTT
	uint8_t nv;                       // voice channels in frame
	uint8_t fn;                       // the next frame number
} ysftx_t;

// NXDN transmit (ntx below): the call being built
typedef struct
{
	uint8_t frame[NXDN_FRAME_BYTES];  // the voice frame being filled
	uint8_t l3[NXDN_L3_BYTES];        // the VCALL: the header's, and the superframes' in the voice frames' SACCHs
	uint8_t silence[NXDN_VCH_BYTES];  // DMR's silence frame
	uint8_t nv;                       // voice channels in frame
	uint8_t sr;                       // the next SACCH's quarter of the VCALL
	uint8_t ran;
	// The sweep (Options > Radio > NXDN Tara): a short call at each deviation and correction in turn
	bool sweep;
	uint8_t swStep;                   // the call being queued
	uint8_t swPart;                   // its next part: 0 its pre-roll, 1 header, 2 .. 1 + NXDN_SWEEP_VOICE voice, then the end
	bool swRetune;                    // the call's frequency and deviation are due once the air is in its pre-roll
	uint32_t swGapAt;                 // the FIFO position the pre-roll starts at
	uint8_t swDevI;                   // the call's modulation pair (0x45, 0x46), for the timeslot interrupt to write:
	uint8_t swDevQ;                   // the HR-C6000's SPI is the interrupt's while it transmits
	volatile bool swDevPend;
} nxdntx_t;

// M17 transmit (mtx below): the stream being built
typedef struct
{
	uint8_t lsf[M17_LSF_BYTES];
	uint8_t payload[M17_PAYLOAD_BYTES];   // the stream frame being filled: two Codec2 frames
	uint8_t nv;                           // Codec2 frames in it
	uint16_t fn;                          // the next stream frame's number
} m17tx_t;

typedef struct
{
	union
	{
		p25_call_tx_t call;
		ysftx_t y;
		nxdntx_t n;
		m17tx_t m;
	};
	union
	{
		struct
		{
			mbe_est_state_t est;          // P25: the IMBE encoder's; D-STAR: the 2400 bit/s one's
			imbe_state_t enc;
		};
		c2_enc_t c2enc;                   // M17: Codec2's (its scratch is the receiver's, pv.m17Scratch)
	};
	int16_t mic[PTX_MIC_FRAMES][MBE_FRAME_LEN];
	volatile uint8_t micHead;            // the I2S interrupt's
	uint8_t micTail;
	volatile uint16_t micPeak;
	volatile uint32_t micDrops;
	uint8_t fifo[PTX_FIFO];
	volatile uint32_t fHead;             // the task writes
	volatile uint32_t fTail;             // the timeslot interrupt reads
	volatile bool fifoDone;              // the call's last symbol is in the FIFO
	volatile uint8_t state;
	volatile uint32_t slot;
	volatile uint8_t tail;
	volatile bool pa;
	volatile uint32_t lastIsrMs;
	volatile uint32_t underruns;
	uint32_t frames;
	uint16_t nac;
	uint16_t tg;
	float agcGain;                       // the microphone level control's gain (ptxLevel)
	float hpZ[2][2];                     // the microphone high-pass's state (ptxLevel)
	float gainMax;                       // the gain ptxLevel goes back to: 1, D-STAR: the speech level control's
	float hpPower;                       // the last frame's mean square after the high-pass (dtxLevel)
	uint32_t skipped;                    // microphone frames the call had no room for (not sent)
	uint32_t encMaxMs;                   // the longest encoder run, ms (20 is the budget)
	uint16_t outPeak;                    // the encoder's input peak after the level control
} p25tx_t;

typedef union
{
	p25cap_t cap;
	p25tx_t tx;
} p25ov_t;

#define p25ov                (*(p25ov_t *)(void *)&modeArenaMem[P25A_OV_OFF])
static int16_t *huntSamples(void)
{
	return (int16_t *)(void *)&modeArenaMem[P25A_OV_OFF + P25A_ALIGN(sizeof(p25cap_t))];
}
_Static_assert((P25A_ALIGN(sizeof(p25cap_t)) + (2u * MODEHUNT_KEEP)) <= sizeof(p25ov_t), "the mode hunt's samples no longer fit beside the capture");
static ywxRx_t *wxRx(void)
{
	return (ywxRx_t *)(void *)huntSamples();
}
_Static_assert(sizeof(ywxRx_t) <= (2u * MODEHUNT_KEEP), "a Wires-X reply no longer fits the mode hunt's samples");
_Static_assert((P25A_OV_OFF + sizeof(p25ov_t)) <= MODE_ARENA_SIZE, "P25 / YSF / NXDN / M17 / D-STAR no longer fit the mode arena");

extern volatile bool SPI0inUse;

// n bytes (CAP_CHUNK at most) of page 2 from addr, extended (11 bit) address form. Interrupt context
static void capRead(uint16_t addr, uint8_t *dst, uint8_t n)
{
	UBaseType_t saved = taskENTER_CRITICAL_FROM_ISR();

	SPI0inUse = true;
	memset(p25ov.cap.spiTx, 0, (size_t)(3u + n));
	p25ov.cap.spiTx[0] = 0x80u | 0x40u | 0x02u;
	p25ov.cap.spiTx[1] = (uint8_t)(addr & 0xFFu);
	p25ov.cap.spiTx[2] = (uint8_t)((addr >> 8) & 7u);
	SPI0Read(p25ov.cap.spiTx, p25ov.cap.spiRx, (uint8_t)(3u + n));
	memcpy(dst, &p25ov.cap.spiRx[3], n);
	SPI0inUse = false;
	taskEXIT_CRITICAL_FROM_ISR(saved);
}

// A RAM half is full (0x82 bit 1). Which half: the one whose last sample changed since the last interrupt; when both
// or neither did, the other half than the last one (RadioFoundry hrc6000_air.c take_half)
static void p25CaptureSysISR(void)
{
	uint8_t flags = 0;

	SPI0ReadPageRegByte(0x04, 0x82, &flags);
	if (flags != 0)
	{
		SPI0WritePageRegByte(0x04, 0x83, flags); // else the line stays low and no later interrupt comes
	}
	if ((flags & 0x02) == 0)
	{
		return;
	}

	uint16_t last[2];
	for (uint8_t i = 0; i < 2u; i++)
	{
		uint8_t b[2];

		capRead((uint16_t)(CAP_RAM + i * CAP_HALF_BYTES + CAP_HALF_BYTES - 2u), b, 2);
		last[i] = (uint16_t)((b[0] << 8) | b[1]);
	}

	bool first = (p25ov.cap.lastAny == false);
	uint8_t h = p25ov.cap.ramHalf;

	if ((first == false) && ((last[0] != p25ov.cap.lastWord[0]) != (last[1] != p25ov.cap.lastWord[1])))
	{
		uint8_t seen = (last[1] != p25ov.cap.lastWord[1]) ? 1u : 0u;

		if (seen != h)
		{
			p25ov.cap.halfFixes++;
			h = seen;
		}
	}
	p25ov.cap.lastWord[0] = last[0];
	p25ov.cap.lastWord[1] = last[1];
	p25ov.cap.lastAny = true;
	p25ov.cap.ramHalf = (uint8_t)(h ^ 1u);
	if (first)
	{
		return;
	}
	uint32_t idx = p25ov.cap.sampleIdx;
	p25ov.cap.sampleIdx += CAP_HALF;

	if ((uint8_t)(p25ov.cap.head - p25ov.cap.tail) >= CAP_RING)
	{
		p25ov.cap.overruns++;
		p25ov.cap.gap = true;
		return;
	}

	uint8_t *dst = p25ov.cap.ring[p25ov.cap.head % CAP_RING];
	for (uint16_t o = 0; o < CAP_HALF_BYTES; o += CAP_CHUNK)
	{
		capRead((uint16_t)(CAP_RAM + h * CAP_HALF_BYTES + o), &dst[o], CAP_CHUNK);
	}
	p25ov.cap.ringFlags[p25ov.cap.head % CAP_RING] = p25ov.cap.gap ? 1u : 0u;
	p25ov.cap.ringIdx[p25ov.cap.head % CAP_RING] = idx;
	p25ov.cap.gap = false;
	__atomic_thread_fence(__ATOMIC_RELEASE);
	p25ov.cap.head++;
	p25ov.cap.halves++;
}

// The chip to the FM copy set-up (modem-hrc6000.md 10.6): FM receive, every receive filter off, nothing to the line
// out, the FM receive RAM's interrupt on. 0x34 and 0x81 are kept for capChipOff. The HR-C6000 interrupts must be off
static void capChipOn(void)
{
	memset((void *)&p25ov.cap, 0, sizeof(p25ov.cap));
	p25ov.cap.gap = true;
	SPI0ReadPageRegByte(0x04, 0x34, &p25ov.cap.saved34);
	SPI0ReadPageRegByte(0x04, 0x81, &p25ov.cap.saved81);

	SPI0WritePageRegByte(0x04, 0x41, 0x00);
	SPI0WritePageRegByte(0x04, 0x36, 0x00);
	SPI0WritePageRegByte(0x04, 0x60, 0x00);
	SPI0WritePageRegByte(0x04, 0x34, 0x00);
	SPI0WritePageRegByte(0x04, 0x10, 0x80);
	SPI0WritePageRegByte(0x04, 0x81, (uint8_t)(p25ov.cap.saved81 | 0x02));
	SPI0WritePageRegByte(0x04, 0x83, 0xFF);
}

// The registers capChipOn changed back; the caller then puts the chip in its DMR set-up (HRC6000InitDigital)
static void capChipOff(void)
{
	SPI0WritePageRegByte(0x04, 0x81, p25ov.cap.saved81);
	SPI0WritePageRegByte(0x04, 0x34, p25ov.cap.saved34);
	SPI0WritePageRegByte(0x04, 0x83, 0xFF);
}

// The oldest half in the ring as samples (the chip's big endian words), and its first sample's index. Task level
static bool capTake(int16_t *dst, uint32_t *sampleIdx)
{
	if (p25ov.cap.tail == p25ov.cap.head)
	{
		return false;
	}
	__atomic_thread_fence(__ATOMIC_ACQUIRE);
	uint8_t i = (uint8_t)(p25ov.cap.tail % CAP_RING);
	const uint8_t *b = p25ov.cap.ring[i];

	for (uint16_t k = 0; k < CAP_HALF; k++)
	{
		dst[k] = (int16_t)(uint16_t)((b[2u * k] << 8) | b[2u * k + 1u]);
	}
	*sampleIdx = p25ov.cap.ringIdx[i];
	__atomic_thread_fence(__ATOMIC_RELEASE);
	p25ov.cap.tail++;
	return true;
}

// The P25 mode's (above) helpers that work the raw capture's registers (p25ov)
// The HR-C6000 task: the radio left DMR under the mode (an FM channel, the CPS). Its new set-up is already done, so
// only what is the mode's own is taken back
static void p25mDrop(void)
{
	interruptsDisableC6000Interrupts();
	while (HRC6000IRQHandlerIsRunning());
	p25tActive = false;
	p25tCapture = false;
	p25vTimer(false);
	p25vStop();
	SPI0WritePageRegByte(0x04, 0x81, p25ov.cap.saved81);   // the RAM half interrupt off again
	SPI0WritePageRegByte(0x04, 0x83, 0xFF);
	LedWrite(LED_GREEN, 0);
	trkHome();
	p25mOn = false;
	p25mHunting = false;
	interruptsEnableC6000Interrupts();
}

// The HR-C6000 task: the mode ends with the radio still on DMR (the USB hotspot started): DMR receive again, as
// p25ModeStop() leaves it
static void p25mHandBack(void)
{
	interruptsDisableC6000Interrupts();
	while (HRC6000IRQHandlerIsRunning());
	p25tActive = false;
	p25tCapture = false;
	p25vTimer(false);
	p25vStop();
	capChipOff();
	LedWrite(LED_GREEN, 0);
	p25mOn = false;
	p25mHunting = false;
	trxActivateRx(true);
	HRC6000InitDigital();                     // interrupts on again
}

// The HR-C6000 task: the chip was set up for DMR again (a new frequency): the FM copy again, keeping the registers
// as the first set-up found them for the end of the mode. The modem's time jumps, which restarts it
static void p25mReapply(void)
{
	interruptsDisableC6000Interrupts();
	while (HRC6000IRQHandlerIsRunning());
	p25mGen = HRC6000GetInitCount();
	p25mPathGen = HRC6000GetDmrPathCount();
	p25vStop();

	uint8_t s34 = p25ov.cap.saved34;
	uint8_t s81 = p25ov.cap.saved81;

	capChipOn();
	p25ov.cap.saved34 = s34;
	p25ov.cap.saved81 = s81;
	p25t.idxBase += p25t.idxLast + P25T_COPY_HZ;
	p25t.idxLast = 0;
	if (p25mHunting)
	{
		modeHuntReset(&huntMem);
		huntFound = MODEHUNT_NONE;
		huntQuiet = 0;
	}
	if (p25mP25)
	{
		p25t.trkHz = 0;                           // a new channel, its own frequency: the trunk starts over from there
		p25t.trkWant = P25_TRUNK_MODES;
	}
	interruptsEnableC6000Interrupts();
}

// ---------------------------------------------------------------------------
// P25 transmit (step 3): the PTT in the receive test sends a P25 Phase 1 voice call.
//   microphone   the HR-C6000's codec ADC over I2S (the DMR set-up has the mic on), 160 samples at 8 kHz every
//                20 ms through the I2S receive tap, as the five-tone decoder takes the receiver's audio
//   encoder      RadioFoundry's full-rate vocoder encoder (rfImbeEnc.c, rfMbeEst.c: core/mbe), the decoder's
//                scratch memory shared (it does not decode meanwhile)
//   units        RadioFoundry's call transmitter (rfP25CallTx.c: core/p25/p25_call.c): header, LDU1 and LDU2
//                in turn while the PTT is held, the terminator after; NAC the last one heard (else 293), talk
//                group from the P25 screen, source ID the radio's DMR ID
//   air          the HR-C6000's physical layer transmit, as allModeTest.c: 144 symbols (36 bytes) a 30 ms slot
//                from the TX RAM halves, the DMR dibit mapping, which is P25's. The PA through radioFastTx() at
//                the operator's power level; the modulation pair scaled from the DMR calibration to P25's 1800 Hz
//                for the time of the call only (put back by the receive set-up). Nothing of the calibration changes
// ---------------------------------------------------------------------------
#define ptx                  (p25ov.tx)
#define PTX_HALF_BYTES       36u
#define PTX_HALF0            0x00u
#define PTX_HALF1            0x24u
#define PTX_IDLE             0x77u     // +3 -3 +3 -3 ... between and after the units
// Bytes queued before the first unit goes out: the header and five slots (about 150 ms of voice in hand; it was one
// slot, 30 ms, and a late encode put idle symbols in the middle of an LDU)
#define PTX_PREBUF           (99u + (5u * 36u))
// C4FM queues 120 bytes at a time (a frame every 100 ms, once its fifth voice frame is encoded): the header and two
// frames first, so the air has 200 ms or so in hand. With P25's 135 it had 80 ms, a late encode or a screen redraw
// emptied the FIFO, an idle slot went out in the middle of a frame and the hotspot lost the sync (robotic voice)
#define PTX_YSF_PREBUF       (3u * YSF_FRAME_BYTES)
#define PTX_YSF_LOW          (YSF_FRAME_BYTES / 2u)  // less than this queued: the frame being filled goes out now
#define PTX_CAL_DEV_HZ       1944u     // the outer deviation the DMR calibration gives
#define PTX_P25_DEV_HZ       1800u
#define PTX_YSF_DEV_HZ       2700u     // C4FM (System Fusion): MMDVM's YSF levels are 1893 to DMR's 1362 (1944 Hz)
#define PTX_NXDN_DEV_HZ      1050u     // NXDN48's outer symbol (MMDVM_HS sends 1097)
#define PTX_NXDN_AIR_BYTES   (2u * NXDN_FRAME_BYTES)   // an NXDN frame on the 4800 symbol/s air: each symbol twice
#define PTX_NXDN_PREBUF      (2u * PTX_NXDN_AIR_BYTES)
#define PTX_NXDN_LOW         (PTX_NXDN_AIR_BYTES / 2u)
#define PTX_M17_DEV_HZ       2400u     // M17's outer symbol
// M17: the preamble, the LSF and three stream frames (120 ms of voice) queued before the air takes them; less than two
// slots queued in a call and the frame being filled goes out now, filled up with silence
#define PTX_M17_PREBUF       (5u * M17_FRAME_BYTES)
#define PTX_M17_LOW          (2u * PTX_HALF_BYTES)
#define PTX_MAX_MS           (180u * 1000u)   // the longest over, whatever the channel says
#define PTX_TOT_UNIT_MS      (15u * 1000u)    // the channel's TOT
#define PTX_STALL_MS         200u

enum { PTX_OFF = 0, PTX_START, PTX_RUN, PTX_LAST, PTX_TAIL, PTX_DONE };

static imbe_enc_mem_t ptxMem;

// I2S receive tap (interrupt): one call is 20 ms, the left channel's 160 samples
static void ptxMicTap(uint32_t bufNum)
{
	uint8_t h = ptx.micHead;

	if ((uint8_t)(h - ptx.micTail) >= PTX_MIC_FRAMES)
	{
		ptx.micDrops++;
		return;
	}
	int16_t *d = ptx.mic[h % PTX_MIC_FRAMES];
	uint16_t peak = ptx.micPeak;

	for (uint8_t j = 0; j < 2u; j++)
	{
		for (uint16_t i = 0; i < (WAV_BUFFER_SIZE / 2u); i++)
		{
			int16_t v = (int16_t)i2s_Rx_Buffer[bufNum][j][i * 2u];
			uint16_t a = (uint16_t)((v < 0) ? -(int32_t)v : v);

			*d++ = v;
			if (a > peak)
			{
				peak = a;
			}
		}
	}
	ptx.micPeak = peak;
	__atomic_thread_fence(__ATOMIC_RELEASE);
	ptx.micHead = (uint8_t)(h + 1u);
}

// The microphone level for the encoder, frame by frame: a limiter only. The samples go through as they come (gain 1)
// unless a frame's peak would pass PTX_LVL_LIMIT: then the gain falls at once so nothing clips, and comes back to 1
// in about half a second, ramped across each frame. A clipped edge is what the vocoder turns into a buzz (RadioFoundry
// p25Voice.c keeps a limiter for the same reason). (8 Dec 20:28 build lifted quiet speech up to x4 as well: on air it
// was worse than none, so the level is the DMR mic gain's again)
#define PTX_LVL_TARGET       26000.0f
#define PTX_LVL_LIMIT        26000.0f
#define PTX_LVL_MAX_GAIN     1.0f
#define PTX_LVL_MIN_GAIN     0.25f
#define PTX_LVL_FLOOR        400u
#define PTX_LVL_RISE         0.04f

// Before the level: a 4th order Butterworth high-pass at 200 Hz (two biquads, scipy butter(4, 200, fs = 8000)). Hum
// and rumble under the voice (50 to 150 Hz) take the pitch search's periodicity: in the host simulation of this
// encoder (8 Dec, the firmware's own sources) a hum of a fifth of the speech peak turned 57 % of the voiced frames
// into noise frames, which is the hoarse, robotic sound; with the filter 96 % stayed right, and clean speech came out
// as before (no pitch error, the same spectral distance). 150 Hz 2nd order removed too little, 250 Hz and up lost
// the low male voice's pitch
static const float PTX_HP[2][5] =
{
	{ 0.814254557f, -1.628509114f, 0.814254557f, -1.725933395f, 0.747447372f },   // b0 b1 b2 a1 a2
	{ 1.0f, -2.0f, 1.0f, -1.863800492f, 0.887033000f }
};
static void ptxLevel(const int16_t *raw, int16_t *out)
{
	int16_t in[MBE_FRAME_LEN];
	uint16_t peak = 0;
	float power = 0.0f;

	for (uint16_t k = 0; k < MBE_FRAME_LEN; k++)
	{
		float v = (float)raw[k];

		for (uint8_t sct = 0; sct < 2u; sct++)
		{
			const float *c = PTX_HP[sct];
			float y = (c[0] * v) + ptx.hpZ[sct][0];

			ptx.hpZ[sct][0] = (c[1] * v) - (c[3] * y) + ptx.hpZ[sct][1];
			ptx.hpZ[sct][1] = (c[2] * v) - (c[4] * y);
			v = y;
		}
		power += v * v;
		in[k] = (int16_t)((v > 32767.0f) ? 32767 : ((v < -32767.0f) ? -32767 : (int32_t)lrintf(v)));
	}

	for (uint16_t k = 0; k < MBE_FRAME_LEN; k++)
	{
		uint16_t a = (uint16_t)((in[k] < 0) ? -(int32_t)in[k] : in[k]);

		if (a > peak)
		{
			peak = a;
		}
	}

	ptx.hpPower = power / (float)MBE_FRAME_LEN;

	float g0 = ptx.agcGain;
	float g1 = g0;

	if (peak >= PTX_LVL_FLOOR)
	{
		float want = PTX_LVL_TARGET / (float)peak;

		if (want > ptx.gainMax)
		{
			want = ptx.gainMax;
		}
		if (want < PTX_LVL_MIN_GAIN)
		{
			want = PTX_LVL_MIN_GAIN;
		}
		g1 = (want < g0) ? want : (g0 + ((want - g0) * PTX_LVL_RISE));
	}
	// Never over the limit anywhere in the frame
	if ((peak != 0u) && ((g1 * (float)peak) > PTX_LVL_LIMIT))
	{
		g1 = PTX_LVL_LIMIT / (float)peak;
	}
	if (g1 < g0)
	{
		g0 = g1;                                  // falling: the new gain for the whole frame
	}

	uint16_t outPeak = 0;

	for (uint16_t k = 0; k < MBE_FRAME_LEN; k++)
	{
		float g = g0 + (((g1 - g0) * (float)k) / (float)MBE_FRAME_LEN);
		int32_t v = (int32_t)((float)in[k] * g);

		if (v > 32767)
		{
			v = 32767;
		}
		else if (v < -32767)
		{
			v = -32767;
		}
		out[k] = (int16_t)v;
		uint16_t a = (uint16_t)((v < 0) ? -v : v);

		if (a > outPeak)
		{
			outPeak = a;
		}
	}
	ptx.agcGain = g1;
	if (outPeak > ptx.outPeak)
	{
		ptx.outPeak = outPeak;
	}
}

static uint32_t ptxFifoCount(void)
{
	return ptx.fHead - ptx.fTail;
}

// One TX RAM half: n bytes from the FIFO, idle after them
static void ptxWriteHalf(uint8_t addr, uint32_t n)
{
	uint8_t half[PTX_HALF_BYTES];

	memset(half, PTX_IDLE, sizeof(half));   // D-STAR: in step with the preamble after it
	if (n > PTX_HALF_BYTES)
	{
		n = PTX_HALF_BYTES;
	}
	__atomic_thread_fence(__ATOMIC_ACQUIRE);
	for (uint32_t k = 0; k < n; k++)
	{
		half[k] = ptx.fifo[(ptx.fTail + k) % PTX_FIFO];
	}
	ptx.fTail += n;
	SPI0WritePageRegByteArray(0x02, addr, half, PTX_HALF_BYTES);
}

// Slot n starts (the chip's own timing): set slot n + 1 up, in the half it reads. The PA comes up as slot 2 starts;
// the call goes out from slot 3, once the header and a slot more are queued. A slot with too little queued in the
// middle of the call goes out idle and takes nothing, so the units after it stay whole. D-STAR's frames have no sync of
// their own and an idle slot is 1.5 of them: there whole silent frames go out instead, and the receiver stays in step
static void p25TxSlotISR(void)
{
	ptx.lastIsrMs = ticksGetMillis();
	ptx.slot++;

	uint8_t addr = (((ptx.slot + 1u) & 1u) == 0u) ? PTX_HALF0 : PTX_HALF1;
	uint32_t n = ptxFifoCount();


	// The sweep's next deviation (nswRetune), while that call's pre-roll is on air
	if (p25mNxdn && ptx.n.sweep && ptx.n.swDevPend)
	{
		__atomic_thread_fence(__ATOMIC_ACQUIRE);
		SPI0WritePageRegByte(0x04, 0x45, ptx.n.swDevI); // MOD2
		SPI0WritePageRegByte(0x04, 0x46, ptx.n.swDevQ); // MOD1
		ptx.n.swDevPend = false;
	}

	switch (ptx.state)
	{
		case PTX_START:
			if (ptx.slot == 1u)
			{
				ptxWriteHalf(addr, 0);
				SPI0WritePageRegByte(0x04, 0x41, 0x80);
				return;
			}
			if (ptx.pa == false)
			{
				radioFastTx(true);
				ptx.pa = true;
			}
			if ((n < (p25mYsf ? PTX_YSF_PREBUF : (p25mNxdn ? PTX_NXDN_PREBUF : (p25mM17 ? PTX_M17_PREBUF : PTX_PREBUF)))) &&
					(ptx.fifoDone == false))
			{
				ptxWriteHalf(addr, 0);
				SPI0WritePageRegByte(0x04, 0x41, 0x80);
				return;
			}
			ptx.state = PTX_RUN;
			// Falls through
		case PTX_RUN:
			if (n >= PTX_HALF_BYTES)
			{
				ptxWriteHalf(addr, PTX_HALF_BYTES);
				if (ptx.fifoDone && (ptxFifoCount() == 0u))
				{
					ptx.state = PTX_LAST;
				}
			}
			else if (ptx.fifoDone)
			{
				ptxWriteHalf(addr, n);       // the terminator's end, idle after it
				ptx.state = PTX_LAST;
			}
			else
			{
				ptx.underruns++;
				ptxWriteHalf(addr, 0);
			}
			SPI0WritePageRegByte(0x04, 0x41, 0x80);
			return;

		case PTX_LAST:
			ptxWriteHalf(addr, 0);           // one idle slot while the last bytes are on air
			SPI0WritePageRegByte(0x04, 0x41, 0x80);
			ptx.state = PTX_TAIL;
			ptx.tail = 0;
			return;

		case PTX_TAIL:
			if (ptx.tail >= 1u)
			{
				if (ptx.pa)
				{
					radioFastTx(false);
					ptx.pa = false;
				}
				ptx.state = PTX_DONE;
				return;
			}
			ptxWriteHalf(addr, 0);
			SPI0WritePageRegByte(0x04, 0x41, 0x80);
			ptx.tail++;
			return;

		default:
			return;
	}
}

static void p25TxSysISR(void)
{
	uint8_t flags = 0;

	if (SPI0ReadPageRegByte(0x04, 0x82, &flags) == kStatus_Success)
	{
		SPI0WritePageRegByte(0x04, 0x83, flags);
	}
}

// What the call transmitter has final, into the FIFO (whole bytes: the units are whole bytes long)
static void ptxPump(void)
{
	if (p25mP25 == false)
	{
		return;   // the others queue whole frames themselves (ytxPush, ntxPush, mtxPush, dtxPush)
	}
	for (;;)
	{
		uint16_t first;
		uint16_t n = (uint16_t)(p25_call_tx_ready(&ptx.call, &first) & ~3u);
		uint32_t space = PTX_FIFO - ptxFifoCount();

		if ((uint32_t)(n / 4u) > space)
		{
			n = (uint16_t)(space * 4u);
		}
		if (n == 0u)
		{
			break;
		}
		for (uint16_t k = 0; k < (n / 4u); k++)
		{
			ptx.fifo[(ptx.fHead + k) % PTX_FIFO] = ptx.call.unit[(first / 4u) + k];
		}
		__atomic_thread_fence(__ATOMIC_RELEASE);
		ptx.fHead += (n / 4u);
		p25_call_tx_sent(&ptx.call, n);
	}
	if (p25_call_tx_done(&ptx.call))
	{
		ptx.fifoDone = true;
	}
}

// ---------------------------------------------------------------------------
// C4FM transmit: a DN call. Header (FI 0, CSD1 = "**********" + the radio's callsign), then communications frames
// (FI 1, V/D mode 2) while the PTT is held: five 20 ms voice frames each, from the microphone through the DMR
// vocoder (codecEncodeBlockFromPCM, then initFrame for the 49 AMBE+2 bits), and the data channel by frame number
// (0 the destination, 1 the source, 5 and 6 as rfYsf.h's YSF_TX_..., the rest blank); the terminator (FI 2) after. Direct, with the DG-ID that is set. The air is P25's
// (the same slots, FIFO, deviation): only the frames differ.
// ---------------------------------------------------------------------------
static const uint8_t YTX_DMR_SILENCE[9] = { 0xB9, 0xE8, 0x81, 0x52, 0x61, 0x73, 0x00, 0x2A, 0x6B };

static void ytxPack(const uint16_t *bits49, uint8_t *ambe7)
{
	memset(ambe7, 0, YSF_AMBE_BYTES);
	for (uint8_t i = 0; i < 49u; i++)
	{
		if (bits49[i] & 1u)
		{
			ambe7[i >> 3] |= (uint8_t)(0x80u >> (i & 7u));
		}
	}
}

// A whole frame into the FIFO; dropped when it has no room (the air takes a frame in the time the microphone makes one)
static void ytxPush(const uint8_t *fr)
{
	if ((PTX_FIFO - ptxFifoCount()) < YSF_FRAME_BYTES)
	{
		ptx.skipped++;
		return;
	}
	for (uint32_t k = 0; k < YSF_FRAME_BYTES; k++)
	{
		ptx.fifo[(ptx.fHead + k) % PTX_FIFO] = fr[k];
	}
	__atomic_thread_fence(__ATOMIC_RELEASE);
	ptx.fHead += YSF_FRAME_BYTES;
}

static void ytxSyncFich(uint8_t *fr, uint8_t fi, uint8_t fn)
{
	ysf_fich_t f;

	memset(&f, 0, sizeof(f));
	f.fi = fi;
	f.cs = 2u;
	f.fn = fn;
	f.ft = ptx.y.vw ? 1u : YSF_TX_FT;
	f.dt = ptx.y.vw ? YSF_DT_VOICE_FR : YSF_DT_VD2;
	f.dgid = digModesGet()->ysfDgid;
	ysf_sync_put(fr);
	ysf_fich_encode(fr, &f);
}

// The end of a call must not be dropped: wait until the FIFO has room for its last bytes. The air makes it within a slot or
// two (M17, D-STAR, C4FM and NXDN; without it a receiver, hotspot or repeater never heard that the call was over)
static void ptxWaitRoom(uint32_t bytes)
{
	uint32_t t0 = ticksGetMillis();

	while (((PTX_FIFO - ptxFifoCount()) < bytes) && ((ticksGetMillis() - t0) < PTX_STALL_MS))
	{
		vTaskDelay(1);
	}
}

// Header or terminator
static void ytxHeadTail(uint8_t fi)
{
	uint8_t fr[YSF_FRAME_BYTES];
	uint8_t blank[20];

	memset(fr, 0, sizeof(fr));
	memset(blank, ' ', sizeof(blank));
	ytxSyncFich(fr, fi, 0u);
	ysf_csd_encode(fr, 0u, ptx.y.csd1);
	ysf_csd_encode(fr, 1u, blank);
	ytxPush(fr);
}

// The radio's name as a callsign: "TA1ABC ALI" is TA1ABC, "TA 1ABC" is TA1ABC as well. A first word that is a callsign by
// itself (a digit in it, a letter after that) is all of it: the name went out behind it, or nothing did
static void radioCallsign(char call[17])
{
	char name[17];
	bool digit = false;
	bool whole = false;
	uint8_t n = 0;

	memset(name, 0, sizeof(name));
	codeplugGetRadioName(name);
	memset(call, 0, 17u);
	for (uint8_t i = 0; name[i] != 0; i++)
	{
		if (name[i] == ' ')
		{
			if (whole && (n >= 3u))
			{
				break;
			}
			continue;
		}
		call[n++] = (char)(((name[i] >= 'a') && (name[i] <= 'z')) ? (name[i] - 'a' + 'A') : name[i]);
		whole = (digit && (call[n - 1u] >= 'A') && (call[n - 1u] <= 'Z'));
		digit = (digit || ((n >= 2u) && (name[i] >= '0') && (name[i] <= '9')));
	}
}

// The radio's callsign, capitals without spaces, filled up with blanks; false: it has none
static bool ytxCallsign(uint8_t cs[YSF_CALLSIGN_LEN])
{
	char call[17];
	uint8_t n = 0;

	radioCallsign(call);
	memset(cs, ' ', YSF_CALLSIGN_LEN);
	for (uint8_t i = 0; (call[i] != 0) && (n < YSF_CALLSIGN_LEN); i++)
	{
		char c = call[i];

		if (c == ' ')
		{
			continue;
		}
		cs[n++] = (uint8_t)(((c >= 'a') && (c <= 'z')) ? (c - 'a' + 'A') : c);
	}
	return (n != 0u);
}

static void ytxBegin(void)
{
	uint16_t bits[49];

	(void) ytxCallsign(ptx.y.cs);
	memset(ptx.y.csd1, '*', YSF_CALLSIGN_LEN);
	memcpy(&ptx.y.csd1[YSF_CALLSIGN_LEN], ptx.y.cs, YSF_CALLSIGN_LEN);
	ptx.y.vw = ((digModesDstarRpt()->ysfVw & DIGM_OPT_YSF_VW) != 0u);
	if (ptx.y.vw)
	{
		ptxMem.s = &ptx.enc;
		ptxMem.est = &ptx.est;
		ptxMem.p = &pv.pr;
		ptxMem.buf = pv.buf;
		imbe_enc_init(&ptxMem);
	}
	else
	{
		initFrame((uint8_t *)YTX_DMR_SILENCE, bits);
		ytxPack(bits, ptx.y.silence);
	}
	ptx.y.nv = 0;
	ptx.y.fn = 0;
	ytxHeadTail(YSF_FI_HEADER);
	if (ptx.y.vw)
	{
		// First VW communications frame carries CSD before the two voice words.
		ysf_vw_start(ptx.y.frame, ptx.y.csd1);
		ptx.y.nv = 3u;
	}
}

// One 20 ms voice frame into the frame being filled; the fifth sends it
static void ytxVoice(const uint8_t *voice)
{
	if (ptx.y.nv == 0u)
	{
		memset(ptx.y.frame, 0, sizeof(ptx.y.frame));
	}
	if (ptx.y.vw)
	{
		p25_voice_code_put(&ptx.y.frame[YSF_VW_VCH_AT(ptx.y.nv)], voice);
	}
	else
	{
		ysf_vd2_vch_encode(ptx.y.frame, ptx.y.nv, voice);
	}
	ptx.y.nv++;
	if (ptx.y.nv < YSF_VCH_PER_FRAME)
	{
		return;
	}

	if (ptx.y.vw)
	{
		ytxSyncFich(ptx.y.frame, YSF_FI_COMMS, ptx.y.fn);
		ytxPush(ptx.y.frame);
		ptx.frames++;
		ptx.y.fn = 1u;
		ptx.y.nv = 0;
		return;
	}

	uint8_t dch[YSF_CALLSIGN_LEN];

	if (ptx.y.fn == 0u)
	{
		memset(dch, '*', sizeof(dch));
	}
	else if (ptx.y.fn == 1u)
	{
		memcpy(dch, ptx.y.cs, sizeof(dch));
	}
	else if (ptx.y.fn == 5u)
	{
		memcpy(dch, YSF_TX_REM34, sizeof(dch));
	}
	else if (ptx.y.fn == 6u)
	{
		static const uint8_t dt1[YSF_CALLSIGN_LEN] = YSF_TX_DT1;

		memcpy(dch, dt1, sizeof(dch));
	}
	else
	{
		memset(dch, ' ', sizeof(dch));
	}
	ytxSyncFich(ptx.y.frame, YSF_FI_COMMS, ptx.y.fn);
	ysf_vd2_dch_encode(ptx.y.frame, dch);
	ytxPush(ptx.y.frame);
	ptx.frames++;
	ptx.y.nv = 0;
	ptx.y.fn = (uint8_t)((ptx.y.fn >= YSF_TX_FT) ? 0u : (ptx.y.fn + 1u));
}

// A Wires-X request in place of a call: its few frames as the FIFO has room, nothing from the microphone
static uint8_t wxAt;

static void wxFeed(void)
{
	while ((ptx.fifoDone == false) && ((PTX_FIFO - ptxFifoCount()) >= YSF_FRAME_BYTES))
	{
		uint8_t fr[YSF_FRAME_BYTES];

		ywxTxFrame(wxTx, wxAt, fr);
		ytxPush(fr);
		wxAt++;
		if (wxAt >= ywxTxFrames(wxTx))
		{
			ptx.fifoDone = true;
		}
	}
}

// 160 microphone samples to 49 AMBE+2 bits
static void ytxEncode(const int16_t *pcm, uint8_t *ambe7)
{
	uint8_t dmr[9];
	uint16_t bits[49];

	codecEncodeBlockFromPCM(dmr, (const uint8_t *)pcm);
	initFrame(dmr, bits);
	ytxPack(bits, ambe7);
}

// The last frame filled up with silence, the terminator, the end
static void ytxEnd(void)
{
	if (ptx.y.nv != 0u)
	{
		ptxWaitRoom(YSF_FRAME_BYTES);
	}
	while (ptx.y.nv != 0u)
	{
		ytxVoice(ptx.y.vw ? imbe_silence : ptx.y.silence);
	}
	ptxWaitRoom(YSF_FRAME_BYTES);
	ytxHeadTail(YSF_FI_TERMINATOR);
	ptx.fifoDone = true;
}

// ---------------------------------------------------------------------------
// NXDN transmit: a call as an NXDN radio sends it to a repeater or an MMDVM hotspot (conventional, inbound, RAN the
// last heard, else 1): the header (FACCH1 VCALL: source the NXDN ID, the DMR screen's talk group), voice frames while
// the PTT is held - four 20 ms voice channels each from the microphone through the DMR vocoder
// (codecEncodeBlockFromPCM: DMR's 72-bit AMBE+2 frame is NXDN's voice channel as it is), the VCALL in the SACCHs'
// superframe - then the end (FACCH1 TX_REL). NXDN48 is 2400 symbols/s; the HR-C6000 sends 4800, so each symbol goes
// out twice (rfHalAir.h AIR_FIT_RATE_DOUBLED): the slots, FIFO and PA are P25's, the deviation NXDN's 1050 Hz.
// NXDN96 is 4800 symbols/s: each once, and behind each voice frame one without voice (ntxVoice), so that 80 ms of
// voice are as many bytes in the FIFO as NXDN48's.
// ---------------------------------------------------------------------------
// A whole frame into the FIFO, each symbol twice (NXDN96: once); dropped when it has no room
static void ntxPush(const uint8_t *fr)
{
	uint32_t airBytes = (p25mNx96 ? NXDN_FRAME_BYTES : PTX_NXDN_AIR_BYTES);

	if ((PTX_FIFO - ptxFifoCount()) < airBytes)
	{
		ptx.skipped++;
		return;
	}
	for (uint32_t k = 0; k < NXDN_FRAME_BYTES; k++)
	{
		if (p25mNx96)
		{
			ptx.fifo[(ptx.fHead + k) % PTX_FIFO] = fr[k];
			continue;
		}
		uint8_t b = fr[k];
		uint8_t s0 = (uint8_t)(b >> 6);
		uint8_t s1 = (uint8_t)((b >> 4) & 3u);
		uint8_t s2 = (uint8_t)((b >> 2) & 3u);
		uint8_t s3 = (uint8_t)(b & 3u);

		ptx.fifo[(ptx.fHead + (2u * k)) % PTX_FIFO] = (uint8_t)((s0 << 6) | (s0 << 4) | (s1 << 2) | s1);
		ptx.fifo[(ptx.fHead + (2u * k) + 1u) % PTX_FIFO] = (uint8_t)((s2 << 6) | (s2 << 4) | (s3 << 2) | s3);
	}
	__atomic_thread_fence(__ATOMIC_RELEASE);
	ptx.fHead += airBytes;
}

// NXDN's pre-roll as MMDVM's NXDN transmitter sends it before a call (NXDNTX.cpp: the TX delay in 0x5F, then the
// preamble 0x57 0x75 0xFD): +3 +3 -3 -3 ... for the receiver's clock recovery to lock on before the first frame sync,
// which an MMDVM_HS hotspot must see with no bit error. airBytes (even, 6 or more) on the 4800 symbol/s air, each
// symbol twice as in ntxPush; the caller has made room
static void ntxPreroll(uint32_t airBytes)
{
	static const uint8_t preamble[3] = { 0x57u, 0x75u, 0xFDu };
	uint32_t n = (p25mNx96 ? airBytes : (airBytes / 2u));

	for (uint32_t k = 0; k < n; k++)
	{
		uint8_t b = (k >= (n - 3u)) ? preamble[k - (n - 3u)] : 0x5Fu;

		if (p25mNx96)
		{
			ptx.fifo[(ptx.fHead + k) % PTX_FIFO] = b;
			continue;
		}
		uint8_t s0 = (uint8_t)(b >> 6);
		uint8_t s1 = (uint8_t)((b >> 4) & 3u);
		uint8_t s2 = (uint8_t)((b >> 2) & 3u);
		uint8_t s3 = (uint8_t)(b & 3u);

		ptx.fifo[(ptx.fHead + (2u * k)) % PTX_FIFO] = (uint8_t)((s0 << 6) | (s0 << 4) | (s1 << 2) | s1);
		ptx.fifo[(ptx.fHead + (2u * k) + 1u) % PTX_FIFO] = (uint8_t)((s2 << 6) | (s2 << 4) | (s3 << 2) | s3);
	}
	__atomic_thread_fence(__ATOMIC_RELEASE);
	ptx.fHead += (p25mNx96 ? n : (2u * n));
}

static void ntxBegin(uint16_t tg)
{
	nxdn_call_t c;
	uint8_t fr[NXDN_FRAME_BYTES];

	c.type = NXDN_MSG_VCALL;
	c.group = true;
	c.src = nxdnOwnId();
	c.dst = tg;
	c.rate = (p25mNx96 ? NXDN_RATE_96_EHR : NXDN_RATE_48);
	nxdn_call_build(ptx.n.l3, &c);
	memcpy(ptx.n.silence, YTX_DMR_SILENCE, NXDN_VCH_BYTES);
	ptx.n.ran = nxdnTxRan();
	ptx.n.nv = 0;
	ptx.n.sr = NXDN_SR_1_4;
	nxdn_build_control(fr, ptx.n.ran, ptx.n.l3);
	ntxPush(fr);
}

// One 20 ms voice channel (DMR's 72-bit AMBE+2 frame) into the frame being filled; the fourth sends it
static void ntxVoice(const uint8_t *vch)
{
	if (ptx.n.nv == 0u)
	{
		memset(ptx.n.frame, 0, sizeof(ptx.n.frame));
	}
	nxdn_vch_put(ptx.n.frame, ptx.n.nv, vch);
	ptx.n.nv++;
	if (ptx.n.nv < NXDN_VCH_PER_FRAME)
	{
		return;
	}
	nxdn_build_voice(ptx.n.frame, ptx.n.ran, ptx.n.sr, ptx.n.l3);
	ntxPush(ptx.n.frame);
	ptx.frames++;
	ptx.n.nv = 0;
	ptx.n.sr = (uint8_t)((ptx.n.sr == NXDN_SR_4_4) ? NXDN_SR_1_4 : (ptx.n.sr - 1u));
	if (p25mNx96)
	{
		nxdn_build_between(ptx.n.frame, ptx.n.ran, ptx.n.sr, ptx.n.l3);
		ntxPush(ptx.n.frame);
		ptx.n.sr = (uint8_t)((ptx.n.sr == NXDN_SR_4_4) ? NXDN_SR_1_4 : (ptx.n.sr - 1u));
	}
}

// The last frame filled up with silence, the end (TX_REL), done
static void ntxEnd(void)
{
	uint8_t l3[NXDN_L3_BYTES];
	uint8_t fr[NXDN_FRAME_BYTES];

	if (ptx.n.nv != 0u)
	{
		ptxWaitRoom(PTX_NXDN_AIR_BYTES);   // NXDN96: the frame and the one between
	}
	while (ptx.n.nv != 0u)
	{
		ntxVoice(ptx.n.silence);
	}
	ptxWaitRoom(PTX_NXDN_AIR_BYTES);
	memcpy(l3, ptx.n.l3, sizeof(l3));
	l3[0] = (uint8_t)((l3[0] & 0xC0u) | NXDN_MSG_TX_REL);
	nxdn_build_control(fr, ptx.n.ran, l3);
	ntxPush(fr);
	ptx.fifoDone = true;
}

static int32_t nswUnits(uint8_t step)
{
	return (NXDN_SWEEP_FRQ_FIRST + (int32_t)(step % NXDN_SWEEP_FRQ_N));
}

static uint32_t nswDevHz(uint8_t step)
{
	return nxdnSweepDevHz[(step / NXDN_SWEEP_FRQ_N) % NXDN_SWEEP_DEV_N];
}

// The sweep's parts into the FIFO as it has room: per call its pre-roll, a header, silent voice frames and the end
// (TX_REL); the talk group tells the hotspot's log the call's deviation and correction. Done: the FIFO's end
static void nswFeed(void)
{
	while ((ptx.fifoDone == false) && ((PTX_FIFO - ptxFifoCount()) >= NXDN_PREROLL_BYTES))
	{
		uint8_t fr[NXDN_FRAME_BYTES];

		if (ptx.n.swPart == 0u)
		{
			ptx.n.swGapAt = ptx.fHead;
			ntxPreroll(NXDN_PREROLL_BYTES);
			ptx.n.swRetune = (ptx.n.swStep != 0u);   // the first call's are set as the transmission starts
		}
		else if (ptx.n.swPart == 1u)
		{
			ntxBegin((uint16_t)((nswDevHz(ptx.n.swStep) * 10u) + (uint32_t) nswUnits(ptx.n.swStep)));
		}
		else if (ptx.n.swPart <= (1u + NXDN_SWEEP_VOICE))
		{
			for (uint8_t k = 0; k < NXDN_VCH_PER_FRAME; k++)
			{
				ntxVoice(ptx.n.silence);
			}
		}
		else
		{
			uint8_t l3[NXDN_L3_BYTES];

			memcpy(l3, ptx.n.l3, sizeof(l3));
			l3[0] = (uint8_t)((l3[0] & 0xC0u) | NXDN_MSG_TX_REL);
			nxdn_build_control(fr, ptx.n.ran, l3);
			ntxPush(fr);
			if ((ptx.n.swStep + 1u) >= NXDN_SWEEP_STEPS)
			{
				ptx.fifoDone = true;
				return;
			}
			ptx.n.swStep++;
			ptx.n.swPart = 0u;
			continue;
		}
		ptx.n.swPart++;
	}
}

static uint8_t ptxScale(uint8_t cal, uint32_t targetHz);

// The air in the call's pre-roll (the slot interrupt has taken 72 bytes of it: the call before is out, two slots at
// most are queued): the carrier to the call's frequency, the AT1846S back to transmit (radioSetFrequency leaves it
// receiving), and the call's deviation for the interrupt to write as its next slot starts
static void nswRetune(void)
{
	if ((ptx.n.swRetune == false) || ((int32_t)(ptx.fTail - (ptx.n.swGapAt + (2u * PTX_HALF_BYTES))) < 0))
	{
		return;
	}
	radioSetFrequency(ptxTxFreq(nswUnits(ptx.n.swStep)), true);
	radioWriteReg2byte(0x30, 0x60, 0xC6);
	ptx.n.swDevI = ptxScale(digitalIGain, nswDevHz(ptx.n.swStep));
	ptx.n.swDevQ = ptxScale(digitalQGain, nswDevHz(ptx.n.swStep));
	__atomic_thread_fence(__ATOMIC_RELEASE);
	ptx.n.swDevPend = true;
	ptx.n.swRetune = false;
}

// C4FM and NXDN, the modes on the DMR vocoder: a voice frame from 160 microphone samples, a silent one, the end
static void atxVoiceFromPcm(const int16_t *pcm)
{
	if (p25mNxdn)
	{
		uint8_t dmr[NXDN_VCH_BYTES];

		codecEncodeBlockFromPCM(dmr, (const uint8_t *)pcm);
		ntxVoice(dmr);
	}
	else if (ptx.y.vw)
	{
		int16_t lv[MBE_FRAME_LEN];
		uint8_t imbe[P25_IMBE_BYTES];

		ptxLevel(pcm, lv);
		imbe_enc_frame(&ptxMem, lv, imbe);
		ytxVoice(imbe);
	}
	else
	{
		uint8_t ambe[YSF_AMBE_BYTES];

		ytxEncode(pcm, ambe);
		ytxVoice(ambe);
	}
}

static void atxSilence(void)
{
	if (p25mNxdn)
	{
		ntxVoice(ptx.n.silence);
	}
	else
	{
		ytxVoice(ptx.y.vw ? imbe_silence : ptx.y.silence);
	}
}

static bool atxFrameOpen(void)
{
	return (p25mNxdn ? (ptx.n.nv != 0u) : (ptx.y.nv != 0u));
}

// ---------------------------------------------------------------------------
// M17 transmit: a voice stream as an M17 radio sends it to an MMDVM hotspot. The preamble, the LSF (destination from
// Options > Radio > M17 Hedef, source the radio's callsign, TYPE voice stream with the CAN from M17 CAN), stream frames
// while the PTT is held - two 20 ms Codec2 3200 frames each, from the microphone through P25's level control (its
// high-pass keeps hum out of the pitch search here too) and Codec2's encoder, the LSF a sixth at a time in their LICH
// - the last one marked (EOS), then the end marker. 4800 symbols/s and the DMR dibit map, which are M17's: the slots,
// FIFO and PA are P25's, the deviation M17's 2400 Hz, the carrier with the NXDN Frk correction (the radio's own error)
// ---------------------------------------------------------------------------
static const uint8_t M17_C2_SILENCE[C2_FRAME_BYTES] = { 0x01, 0x00, 0x09, 0x43, 0x9C, 0xE4, 0x21, 0x08 };   // Codec2's

// A whole frame into the FIFO; dropped (false) when it has no room
static bool mtxPush(const uint8_t *fr)
{
	if ((PTX_FIFO - ptxFifoCount()) < M17_FRAME_BYTES)
	{
		ptx.skipped++;
		return false;
	}
	for (uint32_t k = 0; k < M17_FRAME_BYTES; k++)
	{
		ptx.fifo[(ptx.fHead + k) % PTX_FIFO] = fr[k];
	}
	__atomic_thread_fence(__ATOMIC_RELEASE);
	ptx.fHead += M17_FRAME_BYTES;
	return true;
}

// A name as an M17 address: capitals, the spaces at its ends off (and every space for the radio's callsign)
static bool mtxAddress(const char *in, bool allSpaces, uint8_t addr[M17_ADDR_BYTES])
{
	char call[17];
	uint8_t n = 0;

	for (uint8_t i = 0; (in[i] != 0) && (n < 16u); i++)
	{
		char c = in[i];

		if ((c == ' ') && (allSpaces || (n == 0u)))
		{
			continue;
		}
		call[n++] = (char)(((c >= 'a') && (c <= 'z')) ? (c - 'a' + 'A') : c);
	}
	while ((n > 0u) && (call[n - 1u] == ' '))
	{
		n--;
	}
	call[n] = 0;
	return ((n != 0u) && m17_call_encode(call, addr));
}

// The call's addresses: false (with a message, nothing sent) when the radio has no callsign or the destination is
// none (the channel's name chosen, and it is not one)
static bool mtxAddresses(uint8_t dst[M17_ADDR_BYTES], uint8_t src[M17_ADDR_BYTES])
{
	char buf[17];
	uint8_t i = m17DstIndex();

	radioCallsign(buf);
	if (mtxAddress(buf, true, src) == false)
	{
		uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, 2000, LANG7("\xC7""a\x98r\x93 ad\x93 yok", "No callsign", "Sin indicativo", "\xCD\xE5\xF2 \xEF\xEE\xE7\xFB\xE2\xED\xEE\xE3\xEE", "Kein Rufzeichen", "Sans indicatif", "Sem indicativo", "Brak znaku", "Nessun nominativo"), true);
		return false;
	}
	if (i == M17_DST_CHANNEL)
	{
		memset(buf, 0, sizeof(buf));
		codeplugUtilConvertBufToString(currentChannelData->name, buf, 16);
	}
	else
	{
		snprintf(buf, sizeof(buf), "%s", m17DstNames[i]);
	}
	if (mtxAddress(buf, false, dst) == false)
	{
		uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, 2000, LANG7("Hedef ge\xE7""ersiz", "Bad destination", "Destino err\xF3neo", "\xCD\xE5\xE2\xE5\xF0\xED\xE0\xFF \xF6\xE5\xEB\xFC", "Ziel ung\xFCltig", "Dest. erron\xE9""e", "Destino errado", "Z\210y cel", "Destinaz. errata"), true);
		return false;
	}
	return true;
}

// The preamble and the LSF; the encoder from the start
static void mtxBegin(const uint8_t *dst, const uint8_t *src)
{
	uint8_t fr[M17_FRAME_BYTES];

	m17_lsf_make(ptx.m.lsf, dst, src, m17Can());
	ptx.m.nv = 0;
	ptx.m.fn = 0;
	c2_enc_init(&ptx.c2enc);
	m17_preamble(fr);
	(void) mtxPush(fr);
	m17_lsf_frame(fr, ptx.m.lsf);
	(void) mtxPush(fr);
}

// One 20 ms Codec2 frame into the stream frame being filled; the second sends it (the last one marked). A frame with
// no room is dropped and keeps its number, so the numbers on air run on
static void mtxVoice(const uint8_t *c2, bool last)
{
	uint8_t fr[M17_FRAME_BYTES];

	memcpy(&ptx.m.payload[ptx.m.nv * C2_FRAME_BYTES], c2, C2_FRAME_BYTES);
	ptx.m.nv++;
	if (ptx.m.nv < 2u)
	{
		return;
	}
	ptx.m.nv = 0;
	m17_stream_frame(fr, ptx.m.lsf, (uint16_t)(ptx.m.fn | (last ? M17_FN_EOS : 0u)), ptx.m.payload);
	if (mtxPush(fr))
	{
		ptx.frames++;
		ptx.m.fn = (uint16_t)((ptx.m.fn + 1u) & M17_FN_MASK);
	}
}

// 160 microphone samples through the level control and Codec2 into the stream
static void mtxVoiceFromPcm(const int16_t *raw)
{
	int16_t lv[MBE_FRAME_LEN];
	uint8_t c2[C2_FRAME_BYTES];

	ptxLevel(raw, lv);
	c2_encode(&ptx.c2enc, c2, lv, pv.m17Scratch);
	mtxVoice(c2, false);
}

// The air about to run dry: the frame being filled goes out now, filled up with silence
static void mtxFlush(void)
{
	do
	{
		mtxVoice(M17_C2_SILENCE, false);
	} while (ptx.m.nv != 0u);
}

// The last stream frame (filled up with silence, marked), the end marker, done. They must not be dropped: the air
// makes room within a slot or two
static void mtxEnd(void)
{
	uint8_t fr[M17_FRAME_BYTES];

	ptxWaitRoom(2u * M17_FRAME_BYTES);
	if (ptx.m.nv == 0u)
	{
		mtxVoice(M17_C2_SILENCE, true);
	}
	mtxVoice(M17_C2_SILENCE, true);
	m17_eot(fr);
	(void) mtxPush(fr);
	ptx.fifoDone = true;
}

// The outer symbol's deviation the mode sends
static uint32_t ptxDevHz(void)
{
	return (p25mYsf ? PTX_YSF_DEV_HZ : (p25mNxdn ? (p25mNx96 ? NXDN96_DEV_HZ : PTX_NXDN_DEV_HZ) : (p25mM17 ? PTX_M17_DEV_HZ : PTX_P25_DEV_HZ)));
}

static uint8_t ptxScale(uint8_t cal, uint32_t targetHz)
{
	uint32_t v = (((uint32_t)cal * targetHz) + (PTX_CAL_DEV_HZ / 2u)) / PTX_CAL_DEV_HZ;

	return (uint8_t)((v < 1u) ? 1u : ((v > 255u) ? 255u : v));
}

// i2s.c waits for the word clock with no time limit before its DMA starts: the codec must be clocking (as
// fiveToneDecode.c checks it)
static bool ptxI2SClockIsRunning(void)
{
	GPIO_PinState first = HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_15);
	uint32_t start = ticksGetMillis();

	while ((uint32_t)(ticksGetMillis() - start) < 6u)
	{
		if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_15) != first)
		{
			return true;
		}
	}
	return false;
}

static uint32_t ptxStartMs;
static uint8_t ptxLeft;                           // seconds to the limit, as last looked at

// How long this over may be: the channel's time limit, as in DMR and FM, and never more than PTX_MAX_MS
static uint32_t ptxLimitMs(void)
{
	uint32_t tot = currentChannelData->tot * PTX_TOT_UNIT_MS;

	return (((tot != 0u) && (tot < PTX_MAX_MS)) ? tot : PTX_MAX_MS);
}

static void ptxBeepOff(void)
{
	if (soundMelodyIsPlaying())
	{
		soundStopMelody();
		vTaskDelay((5 / portTICK_PERIOD_MS)); // the beep's task puts the chip back as it was
	}
}

// As the transmit screen does it for FM and DMR (Options > Sound > Timeout beep): every five seconds in the last ones
static void ptxLimitBeep(void)
{
	uint32_t gone = ticksGetMillis() - ptxStartMs;
	uint32_t limit = ptxLimitMs();
	uint8_t left = (uint8_t) ((gone < limit) ? ((limit - gone + 999u) / 1000u) : 0u); // 180 at the most

	if (left != ptxLeft)
	{
		ptxLeft = left;
		if ((left != 0u) && (left <= (nonVolatileSettings.txTimeoutBeepX5Secs * 5u)) && ((left % 5u) == 0u))
		{
			soundSetMelody(MELODY_KEY_BEEP);
		}
	}
	soundTickMelody();
}

// The main loop waits here for the PTT to be let go: the link runs on, and what is to be heard is (soundTickMelody() is
// the main loop's)
static void ptxAwaitRelease(void)
{
	while (pttDown())
	{
		p25LinkTick();
		soundTickMelody();
		vTaskDelay((10 / portTICK_PERIOD_MS));
	}
}

// The VFO or channel screen as DMR draws it while transmitting: the TX frequency, the talk group, the talk time
static void ptxDraw(bool mic, bool ending)
{
	uint32_t gone = ticksGetMillis() - ptxStartMs;
	uint32_t limit = ptxLimitMs();
	int secs = (int)(((currentChannelData->tot != 0u) ? ((gone < limit) ? (limit - gone + 999u) : 0u) : gone) / 1000u); // counts down with a limit

	(void) mic;
	(void) ending;
	uiDataGlobal.displayQSOState = QSO_DISPLAY_DEFAULT_SCREEN;
	if (menuSystemGetRootMenuNumber() == UI_VFO_MODE)
	{
		uiVFOModeUpdateScreen(secs);
	}
	else
	{
		uiChannelModeUpdateScreen(secs);
	}
}

// Why the PTT can not send, in up to 15 characters; NULL: it can. (M17's addresses: mtxAddresses, with its own message)
static const char *ptxRefusal(void)
{
	uint8_t cs[YSF_CALLSIGN_LEN];

	if (codeplugChannelGetFlag(currentChannelData, CHANNEL_FLAG_RX_ONLY) != 0)
	{
		return LANG7("Sadece dinleme", "RX only", "Solo RX", "\xD2\xEE\xEB\xFC\xEA\xEE \xEF\xF0\xE8\xB8\xEC", "Nur RX", "RX seul", "S\xF3 RX", "Tylko RX", "Solo RX");
	}
	if ((currentChannelData->txFreq == 0U) || (trxMayTransmit(currentChannelData->txFreq) == false)) // 0: as the main loop's PTT has it
	{
		return LANG7("Bant d\x93\x96\x93", "Out of band", "Fuera de banda", "\xC2\xED\xE5 \xE4\xE8\xE0\xEF\xE0\xE7\xEE\xED\xE0", "Ausser Band", "Hors bande", "Fora da banda", "Poza pasmem", "Fuori banda");
	}
	if (p25mP25 && (digModesP25Trunk() != P25_TRUNK_OFF))
	{
		return LANG7("Trunk: dinleme", "Trunk: RX only", "Trunk: solo RX", "\xD2\xF0\xE0\xED\xEA: \xEF\xF0\xE8\xB8\xEC", "Trunk: nur RX", "Trunk: RX seul", "Trunk: s\xF3 RX", "Trunk: tylko RX", "Trunk: solo RX");              // never on a trunked system
	}
	switch (digModeKind())
	{
		case DIGMODE_P25:
			return ((digModeTg() == 0u) ? LANG7("TG se\xE7ilmedi", "No TG selected", "TG no elegido", "TG \xED\xE5 \xE2\xFB\xE1\xF0\xE0\xED\xE0", "Keine TG", "TG non choisi", "Nenhum TG", "Nie wybrano TG", "Nessun TG scelto") : (((trxDMRID & 0xFFFFFFu) == 0u) ? LANG7("DMR ID yok", "No DMR ID", "Sin DMR ID", "\xCD\xE5\xF2 DMR ID", "Keine DMR-ID", "Sans DMR ID", "Sem DMR ID", "Brak DMR ID", "Nessun DMR ID") : NULL));
		case DIGMODE_NXDN:
			return ((digModeTg() == 0u) ? LANG7("TG se\xE7ilmedi", "No TG selected", "TG no elegido", "TG \xED\xE5 \xE2\xFB\xE1\xF0\xE0\xED\xE0", "Keine TG", "TG non choisi", "Nenhum TG", "Nie wybrano TG", "Nessun TG scelto") : ((nxdnOwnId() == 0u) ? LANG7("NXDN ID yok", "No NXDN ID", "Sin NXDN ID", "\xCD\xE5\xF2 NXDN ID", "Keine NXDN-ID", "Sans NXDN ID", "Sem NXDN ID", "Brak NXDN ID", "Nessun NXDN ID") : NULL));
		case DIGMODE_YSF:
			return ((ytxCallsign(cs) == false) ? LANG7("\xC7""a\x98r\x93 ad\x93 yok", "No callsign", "Sin indicativo", "\xCD\xE5\xF2 \xEF\xEE\xE7\xFB\xE2\xED\xEE\xE3\xEE", "Kein Rufzeichen", "Sans indicatif", "Sem indicativo", "Brak znaku", "Nessun nominativo") : NULL);
		default:
			return NULL;
	}
}

// From the main loop's PTT while the P25 mode is on (p25ModeTransmit): transmit until it is let go, then back to the FM copy receive.
// False (nothing sent, the reason on the screen) when it can not go: ptxRefusal
static bool p25TxRun(void)
{
	uint8_t m17Dst[M17_ADDR_BYTES];
	uint8_t m17Src[M17_ADDR_BYTES];
	const char *why = ptxRefusal();

	if (why != NULL)
	{
		uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, 2000, why, true);
	}
	if ((why != NULL) || (p25mM17 && (mtxAddresses(m17Dst, m17Src) == false)))
	{
		soundSetMelody(MELODY_ERROR_BEEP);
		ptxAwaitRelease();
		return false;
	}

	// The receive side off: the interrupts are the transmitter's from here
	interruptsDisableC6000Interrupts();
	while (HRC6000IRQHandlerIsRunning());
	p25tTx = true;
	p25tCapture = false;
	p25vTimer(false);
	p25vStop();
	capChipOff();
	LedWrite(LED_GREEN, 0);

	memset((void *)&ptx, 0, sizeof(ptx));
	ptx.nac = p25TxNac();
	ptx.tg = digModeTg();                              // P25 and NXDN; C4FM and M17 have none
	ptx.agcGain = 1.0f;
	ptx.gainMax = 1.0f;

	trxIsTransmitting = true;
	trxTransmissionEnabled = true;                     // the DMR screen draws itself as transmitting (ptxDraw)
	ptxStartMs = ticksGetMillis();
	ptxLeft = 0u;
	LedWrite(LED_RED, 1);

	// Frequency, power level and band switches as for a DMR transmission, PA off (allModeTest.c amtPrepareTx)
	trxConfigurePA_DAC_ForFrequencyBand();
	// NXDN, M17 and D-STAR with the correction (Options > Radio > NXDN Frk); the sweep starts at its first step
	if (p25mNxdn && nxdnSweepArmed && (p25mNx96 == false)) // the sweep is NXDN48's
	{
		nxdnSweepArmed = false;
		ptx.n.sweep = true;
	}
	radioSetFrequency(ptxTxFreq(p25mNxdn ? (ptx.n.sweep ? nswUnits(0) : nxdnTxFreqUnits()) : (p25mM17 ? nxdnTxFreqUnits() : 0)), true);
	HAL_GPIO_WritePin(R5_V_SW_GPIO_Port, R5_V_SW_Pin, GPIO_PIN_RESET);
	HAL_GPIO_WritePin(R5_U_SW_GPIO_Port, R5_U_SW_Pin, GPIO_PIN_RESET);
	HRC6000SetDMR();                                   // also the codec: mic on (0xE0 = 0xC9), the DMR mic gain
	HRC6000SetMicGainDMR(digModesMicGain((uint32_t) digModeKind())); // then this mode's own; HRC6000InitDigital() below puts DMR's back
	HAL_GPIO_WritePin(PA_SEL_SW_GPIO_Port, PA_SEL_SW_Pin,
			((currentRadioDevice->trxCurrentBand[TRX_TX_FREQ_BAND] == RADIO_BAND_VHF) ? GPIO_PIN_RESET : GPIO_PIN_SET));
	SPI0WritePageRegByte(0x04, 0x45, ptxScale(digitalIGain, ((p25mNxdn && ptx.n.sweep) ? nswDevHz(0) : ptxDevHz()))); // MOD2
	SPI0WritePageRegByte(0x04, 0x46, ptxScale(digitalQGain, ((p25mNxdn && ptx.n.sweep) ? nswDevHz(0) : ptxDevHz()))); // MOD1

	// The microphone
	fiveToneDecodeReleaseCapture();
	i2sRxTapCallback = NULL;
	I2STerminateTransfers();
	bool mic = ptxI2SClockIsRunning();

	if (mic)
	{
		isSending = false;
		isReceiving = false;
		memset((void *)i2s_Rx_Buffer, 0, sizeof(i2s_Rx_Buffer));
		memset((void *)i2s_Tx_Buffer, 0, sizeof(i2s_Tx_Buffer));
		soundStartDMA();
		i2sRxTapCallback = ptxMicTap;
	}

	if (p25mM17)
	{
		mtxBegin(m17Dst, m17Src);
	}
	else if (p25mAmbe)
	{
		// C4FM, NXDN: the DMR vocoder from the start (DMR's codecInit()), the header
		voicePromptsTerminateNoTail();
		codecInitInternalBuffers();
		if (p25mNxdn)
		{
			if (ptx.n.sweep)
			{
				nswFeed();
			}
			else
			{
				ntxPreroll(NXDN_PREROLL_BYTES);   // as MMDVM sends it: the hotspot's clock recovery locks before the header
				ntxBegin(ptx.tg);
			}
		}
		else if (wxTx != NULL)
		{
			wxAt = 0;
			wxFeed();
		}
		else
		{
			ytxBegin();
		}
	}
	else
	{
		// The encoder (the decoder's scratch) and the call
		ptxMem.s = &ptx.enc;
		ptxMem.est = &ptx.est;
		ptxMem.p = &pv.pr;
		ptxMem.buf = pv.buf;
		imbe_enc_init(&ptxMem);

		p25_lc_t lc;

		memset(&lc, 0, sizeof(lc));
		lc.lcf = P25_LCF_GROUP;
		lc.tgid = ptx.tg;
		lc.src = trxDMRID & 0xFFFFFFu;
		p25_call_tx_begin(&ptx.call, ptx.nac, &lc, P25_SS_UNKNOWN);
		ptxPump();
	}

	// Physical layer transmit set-up (allModeTest.c)
	uint8_t idle[PTX_HALF_BYTES];

	memset(idle, PTX_IDLE, sizeof(idle));
	SPI0WritePageRegByte(0x04, 0x41, 0x00);
	SPI0WritePageRegByte(0x04, 0x10, 0x66);
	SPI0WritePageRegByte(0x04, 0x20, 0x00);
	SPI0WritePageRegByte(0x04, 0x21, 0x02);
	SPI0WritePageRegByte(0x04, 0x22, 0x86);
	SPI0WritePageRegByteArray(0x02, PTX_HALF0, idle, PTX_HALF_BYTES);
	SPI0WritePageRegByteArray(0x02, PTX_HALF1, idle, PTX_HALF_BYTES);
	SPI0WritePageRegByte(0x04, 0x83, 0xFF);

	ptx.state = PTX_START;
	ptx.lastIsrMs = ticksGetMillis();
	SPI0WritePageRegByte(0x04, 0x40, 0xE3);           // TX + RX, own timing
	interruptsEnableC6000Interrupts();

	uint32_t startMs = ticksGetMillis();
	uint32_t drawMs = 0;
	uint32_t silentMs = startMs;                      // with no microphone: a silent frame every 20 ms
	bool ending = false;
	bool timedOut = false;
	uint8_t imbe[P25_IMBE_BYTES];

	if (wxTx == NULL)
	{
		ptxDraw(mic, false);
	}
	while ((ptx.state != PTX_DONE) && ((ticksGetMillis() - ptx.lastIsrMs) < PTX_STALL_MS))
	{
		if (wxTx != NULL)
		{
			wxFeed();
			ptx.micTail = ptx.micHead;
			p25LinkFeed();
			vTaskDelay(1);
			continue;
		}
		// The sweep: its calls out one by one, whatever the PTT does (about 19 s), the microphone unused
		if (p25mNxdn && ptx.n.sweep)
		{
			nswRetune();
			nswFeed();
			ptx.micTail = ptx.micHead;
			ending = ptx.fifoDone;
			p25LinkFeed();
			vTaskDelay(1);                // no screen redraw: a slow one could hold a retune past its gap
			continue;
		}
		p25LinkTick();
		if ((ending == false) && ((pttDown() == false) || ((ticksGetMillis() - startMs) >= ptxLimitMs())))
		{
			timedOut = pttDown();
			ptxBeepOff();
			if (p25mM17)
			{
				mtxEnd();
			}
			else if (p25mNxdn)
			{
				ntxEnd();
			}
			else if (p25mYsf)
			{
				ytxEnd();
			}
			else
			{
				p25_call_tx_end(&ptx.call, imbe_silence);
			}
			ending = true;
		}
		if (ending == false)
		{
			ptxLimitBeep();
		}

		if (mic)
		{
			while (ptx.micTail != ptx.micHead)
			{
				__atomic_thread_fence(__ATOMIC_ACQUIRE);
				if (p25mM17)
				{
					// M17, D-STAR: the level control and their encoder (a frame the call has no room for is dropped whole)
					if (ending == false)
					{
						uint32_t t0 = ticksGetMillis();

						mtxVoiceFromPcm(ptx.mic[ptx.micTail % PTX_MIC_FRAMES]);
						if ((ticksGetMillis() - t0) > ptx.encMaxMs)
						{
							ptx.encMaxMs = ticksGetMillis() - t0;
						}
					}
					ptx.micTail++;
					continue;
				}
				if (p25mAmbe)
				{
					// C4FM, NXDN: the samples as DMR takes them (the codec's mic gain, no level control)
					if (ending == false)
					{
						uint32_t t0 = ticksGetMillis();

						atxVoiceFromPcm(ptx.mic[ptx.micTail % PTX_MIC_FRAMES]);
						if ((ticksGetMillis() - t0) > ptx.encMaxMs)
						{
							ptx.encMaxMs = ticksGetMillis() - t0;
						}
					}
					ptx.micTail++;
					continue;
				}
				// Every frame through the level control and the encoder, also one the call has no room for: the
				// encoder's history (pitch, prediction) must follow the speech, or the next frame starts off wrong
				int16_t lv[MBE_FRAME_LEN];
				uint32_t t0 = ticksGetMillis();

				ptxLevel(ptx.mic[ptx.micTail % PTX_MIC_FRAMES], lv);
				ptx.micTail++;
				imbe_enc_frame(&ptxMem, lv, imbe);
				if ((ticksGetMillis() - t0) > ptx.encMaxMs)
				{
					ptx.encMaxMs = ticksGetMillis() - t0;
				}
				if (ending == false)
				{
					if (p25_call_tx_wants_voice(&ptx.call))
					{
						p25_call_tx_voice(&ptx.call, imbe);
						ptx.frames++;
					}
					else
					{
						ptx.skipped++;
					}
				}
				ptxPump();
			}
		}
		else if ((ticksGetMillis() - silentMs) >= 20u)
		{
			silentMs += 20u;
			if ((ending == false) && p25mM17)
			{
				mtxVoice(M17_C2_SILENCE, false);
			}
			else if ((ending == false) && p25mAmbe)
			{
				atxSilence();
			}
			else if ((ending == false) && p25mP25 && p25_call_tx_wants_voice(&ptx.call))
			{
				p25_call_tx_voice(&ptx.call, imbe_silence);
				ptx.frames++;
			}
		}
		ptxPump();

		// C4FM, the air about to run dry (the microphone or the encoder behind): the frame being filled goes out now,
		// its missing voice frames silent, so the air never gets idle in the middle of a frame. The microphone frames
		// that come in late make the FIFO full later, and ytxPush() drops a whole frame then: the sync holds either way
		if (p25mM17 && (ending == false) && (ptx.state == PTX_RUN) && (ptxFifoCount() < PTX_M17_LOW))
		{
			mtxFlush();
			ptx.underruns++;
		}
		else if (p25mAmbe && (ending == false) && (ptx.state == PTX_RUN) && (ptxFifoCount() < (p25mNxdn ? PTX_NXDN_LOW : PTX_YSF_LOW)))
		{
			do
			{
				atxSilence();
			} while (atxFrameOpen());
			ptx.underruns++;
		}
		// P25, the same: less than a slot queued and the LDU waiting for voice, a silent voice frame now. The microphone
		// frame it stands for finds the LDU full later, and is skipped
		else if (p25mP25 && (ending == false) && (ptx.state == PTX_RUN) &&
				(ptxFifoCount() < PTX_HALF_BYTES) && p25_call_tx_wants_voice(&ptx.call))
		{
			p25_call_tx_voice(&ptx.call, imbe_silence);
			ptx.underruns++;
			ptxPump();
		}

		if ((ticksGetMillis() - drawMs) >= 250u)
		{
			drawMs = ticksGetMillis();
			ptxDraw(mic, ending);
		}
		vTaskDelay(1);
	}

	// Back to the receiver
	ptxBeepOff();                                     // its task would switch the interrupts on in the middle of this
	interruptsDisableC6000Interrupts();
	while (HRC6000IRQHandlerIsRunning());
	if (ptx.pa)
	{
		radioFastTx(false);
		ptx.pa = false;
	}
	i2sRxTapCallback = NULL;
	I2STerminateTransfers();
	ptx.state = PTX_DONE;                             // the interrupts from the receive set-up find nothing to do

	SPI0WritePageRegByte(0x04, 0x40, 0x03);           // the chip's own timing off
	SPI0WritePageRegByte(0x04, 0x41, 0x00);
	LedWrite(LED_RED, 0);
	trxTransmissionEnabled = false;
	trxIsTransmitting = false;
	trxActivateRx(true);                              // AT1846S receive, HR-C6000 DMR set-up and modulation pair back
	HRC6000InitDigital();                             // DMR receive set-up (trxIsTransmitting false), interrupts on

	// The FM copy again; the soft modem's time goes on with a gap, which restarts it
	interruptsDisableC6000Interrupts();
	while (HRC6000IRQHandlerIsRunning());
	pvDecReset();                                     // its scratch was the encoder's
	if (p25mM17 && M17_DST_IS_COMMAND(m17DstIndex()))
	{
		m17DstIndexSet(m17DstBack);                   // sent once, as D-STAR's below
	}
	p25t.idxBase += p25t.idxLast + P25T_COPY_HZ;
	p25t.idxLast = 0;
	capChipOn();
	p25vTimer(true);
	p25tCapture = true;
	p25tTx = false;
	interruptsEnableC6000Interrupts();

	if (timedOut)
	{
		// It ended without a word, and whoever held the PTT talked on
		uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, 2000, currentLanguage->timeout, true);
		soundSetMelody(MELODY_TX_TIMEOUT_BEEP);
	}
	ptxAwaitRelease();
	return true;
}

static void capDraw(void)
{
	char buf[32];

	displayClearBuf();
	displayPrintCentered(0, "P25 HAM KAYIT", FONT_SIZE_3);
	snprintf(buf, sizeof(buf), "Yarim:%lu Gonder:%lu", (unsigned long)p25ov.cap.halves, (unsigned long)p25ov.cap.sent);
	displayPrintAt(2, 24, buf, FONT_SIZE_1);
	snprintf(buf, sizeof(buf), "Tasma:%lu Duzelt:%lu", (unsigned long)p25ov.cap.overruns, (unsigned long)p25ov.cap.halfFixes);
	displayPrintAt(2, 36, buf, FONT_SIZE_1);
	snprintf(buf, sizeof(buf), "Tepe:%d Seviye:%u", p25ov.cap.peak, (unsigned)p25ov.cap.rms);
	displayPrintAt(2, 48, buf, FONT_SIZE_1);
	// FM noise without a carrier sits near 18000 (measured 8 Dec); a carrier quiets it
	displayPrintAt(2, 58, ((p25ov.cap.rms != 0) && (p25ov.cap.rms < 12000u)) ? "Sinyal: VAR" : "Sinyal: yok (gurultu)", FONT_SIZE_1);
	displayPrintAt(2, 68, "USB (COM) uzerinden", FONT_SIZE_1);
	displayPrintAt(2, 78, "bilgisayara aktariliyor", FONT_SIZE_1);
	displayPrintAt(2, SCR_SEL(120, 111), "Cikis: herhangi bir tus", FONT_SIZE_1);
	displayRender();
}

bool p25CaptureRun(void)
{
#if defined(LINK_EDITION)
	if (linkActive)
	{
		return false; // the USB port is the link's
	}
#endif
	if (p25tActive || trxTransmissionEnabled || trxIsTransmitting || (trxGetMode() != RADIO_MODE_DIGITAL) ||
			(modeArenaAcquire(MODE_ARENA_DIGITAL) == false))
	{
		return false;
	}

	voicePromptsTerminateNoTail();
	rxPowerSavingSetState(ECOPHASE_POWERSAVE_INACTIVE); // the receiver must stay on
	HRC6000ClearIsWakingState();

	interruptsDisableC6000Interrupts();
	while (HRC6000IRQHandlerIsRunning());

	capChipOn();

	p25tCapture = true;
	p25tActive = true;
	interruptsEnableC6000Interrupts();

	capDraw();
	soundSetMelody(MELODY_ACK_BEEP);

	uint32_t startMs = ticksGetMillis();
	while (anyKeyDown() && ((ticksGetMillis() - startMs) < 3000u))
	{
		p25LinkFeed();
		vTaskDelay((10 / portTICK_PERIOD_MS));
	}

	uint32_t drawMs = 0;
	int16_t peak = 0;
	uint64_t powSum = 0;
	uint32_t powN = 0;

	startMs = ticksGetMillis();
	while (((ticksGetMillis() - startMs) < P25T_RUN_MAX_MS) && (anyKeyDown() == false))
	{
		p25LinkFeed();
		while (p25ov.cap.tail != p25ov.cap.head)
		{
			__atomic_thread_fence(__ATOMIC_ACQUIRE);
			uint8_t i = (uint8_t)(p25ov.cap.tail % CAP_RING);

			p25ov.cap.pkt[0] = 0xA5;
			p25ov.cap.pkt[1] = 0x5A;
			p25ov.cap.pkt[2] = (uint8_t)(p25ov.cap.seq & 0xFFu);
			p25ov.cap.pkt[3] = (uint8_t)(p25ov.cap.seq >> 8);
			p25ov.cap.pkt[4] = p25ov.cap.ringFlags[i];
			p25ov.cap.pkt[5] = p25ov.cap.pkt[6] = p25ov.cap.pkt[7] = 0;
			memcpy(&p25ov.cap.pkt[CAP_HDR], p25ov.cap.ring[i], CAP_HALF_BYTES);
			for (uint16_t k = 0; k < CAP_HALF_BYTES; k += 2u)
			{
				int16_t v = (int16_t)(uint16_t)((p25ov.cap.ring[i][k] << 8) | p25ov.cap.ring[i][k + 1u]);

				powSum += (uint64_t)((int32_t)v * (int32_t)v);
				powN++;
				v = (v < 0) ? (int16_t)-v : v;
				if (v > peak)
				{
					peak = v;
				}
			}
			if (CDC_Transmit_FS(p25ov.cap.pkt, (uint16_t)sizeof(p25ov.cap.pkt)) != USBD_OK)
			{
				break; // the port is busy (or nobody reads it): try again next round, the ring may overrun
			}
			p25ov.cap.seq++;
			p25ov.cap.sent++;
			__atomic_thread_fence(__ATOMIC_RELEASE);
			p25ov.cap.tail++;
		}

		if ((ticksGetMillis() - drawMs) >= 500u)
		{
			drawMs = ticksGetMillis();
			p25ov.cap.peak = peak;
			peak = 0;
			p25ov.cap.rms = (powN != 0) ? (uint16_t)sqrtf((float)(powSum / powN)) : 0u;
			powSum = 0;
			powN = 0;
			capDraw();
		}
		vTaskDelay((2 / portTICK_PERIOD_MS));
	}

	// Back to the DMR receiver
	interruptsDisableC6000Interrupts();
	while (HRC6000IRQHandlerIsRunning());
	p25tActive = false;
	p25tCapture = false;
	capChipOff();
	trxActivateRx(true);                      // AT1846S receive and the HR-C6000's DMR set-up
	HRC6000InitDigital();                     // DMR receive set-up, interrupts on again
	modeArenaRelease(MODE_ARENA_DIGITAL);

	startMs = ticksGetMillis();
	while (anyKeyDown() && ((ticksGetMillis() - startMs) < 3000u))
	{
		p25LinkFeed();
		vTaskDelay((10 / portTICK_PERIOD_MS));
	}
	return true;
}

// Menu > P25 Test is gone: P25 is a mode now (p25ModeStart). The entry stays in the menu table; it only goes back
menuStatus_t menuP25Test(uiEvent_t *ev, bool isFirstRun)
{
	(void) ev;
	if (isFirstRun)
	{
		menuSystemPopPreviousMenu();
	}
	return MENU_STATUS_SUCCESS;
}
