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
// ---------------------------------------------------------------------------

#include "functions/p25RxTest.h"
#include "functions/rfHrc6000AirRx.h"
#include "functions/rfAirFramer.h"
#include "functions/rfAirSoftmodem.h"
#include "functions/rfP25.h"
#include "functions/rfImbe.h"
#include "functions/rfMbeEst.h"
#include "functions/rfYsf.h"
#include "dmr_codec/codec.h"
#include "functions/fiveToneDecode.h"
#include "functions/modeArena.h"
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
		p25_rx_t rx;          // P25: the framer's mode context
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
// The mode is C4FM (System Fusion), not P25: the same chain with the YSF framer mode and the DMR vocoder
static volatile bool p25mYsf = false;
static void p25TxSysISR(void);
static void p25TxSlotISR(void);
static bool p25TxRun(void);

// The FM copy (the capture section below)
static void capChipOn(void);
static void capChipOff(void);
static bool capTake(int16_t *dst, uint32_t *sampleIdx);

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
	// The decoder's kept and scratch memory (rfImbe.h, rfMbe.h)
	imbe_dec_state_t st;
	mbe_params_t pr;
	mbe_state_t ms;
	mbe_frame_t prev;
	mbe_frame_t cur;
	int32_t buf[MBE_BUF_WORDS];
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
static imbe_mem_t pvMem;

// TIM7: up to two chunks into the FIFO while it has room
void TIM7_IRQHandler(void)
{
	TIM7->SR = 0;
	if (pv.playing == false)
	{
		return;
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
				uint16_t v = (uint16_t)src[k];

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

static void p25vInit(void)
{
	memset((void *)&pv, 0, sizeof(pv));
	pvMem.s = &pv.st;
	pvMem.p = &pv.pr;
	pvMem.mbe.s = &pv.ms;
	pvMem.mbe.prev = &pv.prev;
	pvMem.mbe.cur = &pv.cur;
	pvMem.mbe.buf = pv.buf;
	imbe_dec_init(&pvMem);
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
	if (pv.playing)
	{
		pv.playing = false;                                   // TIM7 stops feeding
		SPI0WritePageRegByte(0x04, 0x06, pv.saved06);         // the prompt tone FIFO off
		disableAudioAmp(AUDIO_AMP_MODE_RF);
	}
	pv.ending = false;
	pv.wr = pv.rd = 0;
	imbe_dec_init(&pvMem);                                    // the next call starts with no prediction
}

// C4FM: one DN voice frame (49 AMBE+2 bits, DMR's vocoder) to 160 samples. Silence while a voice prompt plays: the
// prompts use the same decoder memory
static void ysfvDecode(const uint8_t *ambe7, int16_t *pcm)
{
	uint16_t bits[49];

	if (voicePromptsIsPlaying())
	{
		memset(pcm, 0, MBE_FRAME_LEN * sizeof(int16_t));
		return;
	}
	for (uint8_t i = 0; i < 49u; i++)
	{
		bits[i] = (uint16_t)((ambe7[i >> 3] >> (7u - (i & 7u))) & 1u);
	}
	codecDecodeAmbe49ToPcm(bits, pcm);
}

// The next 160 samples into pcm: silence first, then the queue; false once the call is over
static bool p25vNextFrame(int16_t *pcm)
{
	if (pv.lead != 0)
	{
		pv.lead--;
		memset(pcm, 0, MBE_FRAME_LEN * sizeof(int16_t));
		return true;
	}
	if (pv.qHead != pv.qTail)
	{
		uint8_t i = (uint8_t)(pv.qTail % P25V_QUEUE);

		if (p25mYsf)
		{
			if (pv.qErrs[i] > YSFR_BAD_FIXES)
			{
				pv.bad++;
			}
			ysfvDecode(pv.q[i], pcm);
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
		return true;
	}
	if (++pv.idle > P25V_IDLE_STOP)
	{
		return false;
	}
	pv.empty++;
	if (p25mYsf)
	{
		memset(pcm, 0, MBE_FRAME_LEN * sizeof(int16_t));
	}
	else
	{
		imbe_dec_frame(&pvMem, imbe_silence, IMBE_ERRS_LOST, pcm);   // concealed: the last frame, then silence
	}
	return true;
}

// Task side, as often as the loop runs: start a call's playback, keep the ring decoded ahead, stop at its end
static void p25vService(void)
{
	if (pv.playing == false)
	{
		if ((uint8_t)(pv.qHead - pv.qTail) < P25V_PRIME)
		{
			return;
		}
		uint8_t v = 0;

		if (SPI0ReadPageRegByte(0x04, 0x06, &v) != 0)
		{
			return;
		}
		pv.saved06 = v;
		if (p25mYsf && (voicePromptsIsPlaying() == false))
		{
			codecInitInternalBuffers();   // the DMR vocoder starts the call with no history (DMR's codecInit())
		}
		pv.wr = pv.rd = 0;
		pv.lead = P25V_LEAD;
		pv.idle = 0;
		pv.ending = false;
		SPI0WritePageRegByte(0x04, 0x06, (uint8_t)(v | 0x02));   // the prompt tone FIFO on (OpenMusic)
		enableAudioAmp(AUDIO_AMP_MODE_RF);
	}

	while ((pv.ending == false) && ((P25V_RING - (pv.wr - pv.rd)) >= MBE_FRAME_LEN))
	{
		if (p25vNextFrame(&pv.ring[pv.wr % P25V_RING]) == false)
		{
			pv.ending = true;
			break;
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

static void p25tLc(const uint8_t raw[P25_LC_BYTES])
{
	p25_lc_t lc;

	if (p25_lc_parse(raw, &lc))
	{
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
	p25t.lastUnitMs = ticksGetMillis();
	if (u->nid_errs < 0)
	{
		p25t.coasted++;
	}

	switch (u->duid)
	{
		case P25_DUID_LDU1:
			p25vQueueLdu(u->air);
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
			p25vQueueLdu(u->air);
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
			if ((p25_hdu_get(u->air, buf) >= 0) && (p25t.lcValid == false))
			{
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
#define P25M_ACTIVE_MS       1500u     // a call counts as being heard this long after its last unit
#define P25M_TG_MAX          0xFFFFu   // P25 talk groups are 16 bit

// ---------------------------------------------------------------------------
// C4FM (System Fusion) receive: the framer finds the YSF sync (20 symbols) in the soft modem's symbols and cuts the
// 480 symbol frames; rfYsf.c reads each one's FICH, the callsign data and the DN (V/D mode 2) voice. DN's AMBE+2
// frames are DMR's: they go through the DMR vocoder (ysfvDecode) and the same queue, ring and FIFO as P25's voice.
// VW (voice full rate, IMBE) and data frames are framed but not played.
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

static void ysfRxFrame(const air_frame_t *f, void *ctx)
{
	(void) ctx;
	const uint8_t *fr = f->hard;
	uint32_t now = ticksGetMillis();
	bool inCall = (p25t.any && (p25t.y.ended == false) && ((now - p25t.lastUnitMs) < P25M_ACTIVE_MS));
	ysf_fich_t fich;

	if ((f->offset != 0u) || (f->nsyms < YSF_FRAME_SYMS))
	{
		return;
	}
	if (ysf_fich_decode(fr, &fich))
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

static volatile bool p25mOn = false;        // the mode is on
static volatile bool p25mSvcRun = false;    // the service may run (paused while the UI task works the chip)
static volatile bool p25mSvcBusy = false;   // the service is running now
static uint32_t p25mGen;                    // HRC6000GetInitCount() when the FM copy was last set up
static uint32_t p25mLhSrc;                  // the caller and talk group last put into the Last Heard list
static uint32_t p25mLhTg;
static bool p25mWasInCall;

// A keypad key or the PTT. Not buttonsRead(): it also runs the side buttons'
// short/long press state machine and reports SK1's release as a press. SK1 and
// SK2 are left out.
static bool pttDown(void)
{
	return ((HAL_GPIO_ReadPin(PTT_GPIO_Port, PTT_Pin) == GPIO_PIN_RESET) ||
			(HAL_GPIO_ReadPin(PTT_EXTERNAL_GPIO_Port, PTT_EXTERNAL_Pin) == GPIO_PIN_RESET));
}

static bool anyKeyDown(void)
{
	return ((keyboardRead() != 0) || pttDown());
}

bool p25ModeIsOn(void)
{
	return p25mOn;
}

bool p25ModeInCall(void)
{
	return (p25mOn && p25t.lcValid && ((p25mYsf == false) || (p25t.y.ended == false)) &&
			((ticksGetMillis() - p25t.lastUnitMs) < P25M_ACTIVE_MS));
}

bool c4fmModeIsOn(void)
{
	return (p25mOn && p25mYsf);
}

uint8_t c4fmModeDgid(void)
{
	return ((p25mOn && p25mYsf && p25t.any && p25t.y.fichOk) ? p25t.y.fich.dgid : 0u);
}

uint16_t p25ModeNac(void)
{
	return ((p25mOn && p25t.any) ? p25t.lastNac : 0x293u);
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

static bool digModeStart(bool ysf)
{
	if (p25mOn || p25tActive || trxTransmissionEnabled || trxIsTransmitting || (trxGetMode() != RADIO_MODE_DIGITAL) ||
			(ysf && (codecIsAvailable() == false)))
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

	voicePromptsTerminateNoTail();
	rxPowerSavingSetState(ECOPHASE_POWERSAVE_INACTIVE); // the receiver must stay on (rxPowerSavingTick keeps it so)
	HRC6000ClearIsWakingState();

	// Nothing of the DMR engine may run under us from here on
	interruptsDisableC6000Interrupts();
	while (HRC6000IRQHandlerIsRunning());

	memset((void *)&p25t, 0, sizeof(p25t));
	const air_mode_t *am = (ysf ? &ysf_air_mode : &p25_air_mode);

	if (ysf)
	{
		air_framer_init(&p25t.fr, am, NULL, p25t.hard, p25t.soft, P25_UNIT_SYMS_MAX);
	}
	else
	{
		p25_rx_init(&p25t.rx, P25_NAC_ANY, p25tUnit, p25tLost, NULL);
		air_framer_init(&p25t.fr, am, &p25t.rx, p25t.hard, p25t.soft, P25_UNIT_SYMS_MAX);
	}
	p25vInit();
	p25mYsf = ysf;

	// The soft modem on the FM copy (modem-hrc6000.md 10.6): the tap's scale is not known, the modem takes the level
	// from each sync
	if (air_softmodem_rx_open(&p25t.sm, &am->profile, P25T_COPY_HZ, 0, p25tChunk, NULL) == false)
	{
		interruptsEnableC6000Interrupts();
		modeArenaRelease(MODE_ARENA_DIGITAL);
		return false;
	}
	capChipOn();
	p25vTimer(true);

	p25tCapture = true;
	p25tActive = true;
	p25mGen = HRC6000GetInitCount();
	p25mLhSrc = 0;
	p25mLhTg = 0;
	p25mWasInCall = false;
	interruptsEnableC6000Interrupts();

	p25mOn = true;
	p25mSvcResume();
	return true;
}

bool p25ModeStart(void)
{
	return digModeStart(false);
}

// C4FM: needs the DMR vocoder (codecIsAvailable)
bool c4fmModeStart(void)
{
	return digModeStart(true);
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
			if (HRC6000GetInitCount() != p25mGen)
			{
				p25mReapply();
			}

			p25vService();
			while (capTake(p25t.samples, &sampleIdx))
			{
				p25t.idxLast = sampleIdx;
				air_softmodem_rx(&p25t.sm, p25t.samples, CAP_HALF, (p25t.idxBase + sampleIdx) * P25T_SAMPLE_US);
				p25vService();
			}

			// The green LED while P25 units are being framed
			LedWrite(LED_GREEN, (air_framer_locked(&p25t.fr) && p25t.fr.confirmed) ? 1 : 0);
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

	bool inCall = p25ModeInCall();

	if (p25mYsf)
	{
		ysfLastHeard(inCall);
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
	if (p25mOn == false)
	{
		return;
	}
	p25mSvcPause();
	(void) p25TxRun();
	p25mGen = HRC6000GetInitCount();          // p25TxRun set the FM copy up again itself
	p25mSvcResume();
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
#define CAP_RING           4u        // halves ISR -> task (a power of two)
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
	uint8_t nv;                       // voice channels in frame
	uint8_t fn;                       // the next frame number
} ysftx_t;

typedef struct
{
	union
	{
		p25_call_tx_t call;
		ysftx_t y;
	};
	mbe_est_state_t est;
	imbe_state_t enc;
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
_Static_assert((P25A_OV_OFF + sizeof(p25ov_t)) <= MODE_ARENA_SIZE, "P25 / YSF no longer fit the mode arena");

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
	p25mOn = false;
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
	p25vStop();

	uint8_t s34 = p25ov.cap.saved34;
	uint8_t s81 = p25ov.cap.saved81;

	capChipOn();
	p25ov.cap.saved34 = s34;
	p25ov.cap.saved81 = s81;
	p25t.idxBase += p25t.idxLast + P25T_COPY_HZ;
	p25t.idxLast = 0;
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
#define PTX_MAX_MS           (180u * 1000u)
#define PTX_STALL_MS         200u
#define PTX_NAC_DEFAULT      0x293u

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

	float g0 = ptx.agcGain;
	float g1 = g0;

	if (peak >= PTX_LVL_FLOOR)
	{
		float want = PTX_LVL_TARGET / (float)peak;

		if (want > PTX_LVL_MAX_GAIN)
		{
			want = PTX_LVL_MAX_GAIN;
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

	memset(half, PTX_IDLE, sizeof(half));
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
// middle of the call goes out idle and takes nothing, so the units after it stay whole
static void p25TxSlotISR(void)
{
	ptx.lastIsrMs = ticksGetMillis();
	ptx.slot++;

	uint8_t addr = (((ptx.slot + 1u) & 1u) == 0u) ? PTX_HALF0 : PTX_HALF1;
	uint32_t n = ptxFifoCount();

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
			if ((n < (p25mYsf ? PTX_YSF_PREBUF : PTX_PREBUF)) && (ptx.fifoDone == false))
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
	if (p25mYsf)
	{
		return;   // C4FM queues whole frames itself (ytxPush)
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
// (0 the destination, 1 the source, the rest blank); the terminator (FI 2) after. DG-ID 0, direct. The air is P25's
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
	f.ft = 7u;
	f.dt = YSF_DT_VD2;
	ysf_sync_put(fr);
	ysf_fich_encode(fr, &f);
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

static void ytxBegin(void)
{
	char call[17];
	uint16_t bits[49];
	uint8_t n = 0;

	memset(call, 0, sizeof(call));
	codeplugGetRadioName(call);
	memset(ptx.y.cs, ' ', sizeof(ptx.y.cs));
	for (uint8_t i = 0; (call[i] != 0) && (n < YSF_CALLSIGN_LEN); i++)
	{
		char c = call[i];

		if (c == ' ')
		{
			continue;
		}
		ptx.y.cs[n++] = (uint8_t)(((c >= 'a') && (c <= 'z')) ? (c - 'a' + 'A') : c);
	}
	memset(ptx.y.csd1, '*', YSF_CALLSIGN_LEN);
	memcpy(&ptx.y.csd1[YSF_CALLSIGN_LEN], ptx.y.cs, YSF_CALLSIGN_LEN);
	initFrame((uint8_t *)YTX_DMR_SILENCE, bits);
	ytxPack(bits, ptx.y.silence);
	ptx.y.nv = 0;
	ptx.y.fn = 0;
	ytxHeadTail(YSF_FI_HEADER);
}

// One 20 ms voice frame into the frame being filled; the fifth sends it
static void ytxVoice(const uint8_t *ambe7)
{
	if (ptx.y.nv == 0u)
	{
		memset(ptx.y.frame, 0, sizeof(ptx.y.frame));
	}
	ysf_vd2_vch_encode(ptx.y.frame, ptx.y.nv, ambe7);
	ptx.y.nv++;
	if (ptx.y.nv < YSF_VCH_PER_FRAME)
	{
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
	else
	{
		memset(dch, ' ', sizeof(dch));
	}
	ytxSyncFich(ptx.y.frame, YSF_FI_COMMS, ptx.y.fn);
	ysf_vd2_dch_encode(ptx.y.frame, dch);
	ytxPush(ptx.y.frame);
	ptx.frames++;
	ptx.y.nv = 0;
	ptx.y.fn = (uint8_t)((ptx.y.fn + 1u) & 7u);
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
	while (ptx.y.nv != 0u)
	{
		ytxVoice(ptx.y.silence);
	}
	ytxHeadTail(YSF_FI_TERMINATOR);
	ptx.fifoDone = true;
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

// The VFO or channel screen as DMR draws it while transmitting: the TX frequency, the talk group, the talk time
static void ptxDraw(bool mic, bool ending)
{
	int secs = (int)((ticksGetMillis() - ptxStartMs) / 1000u);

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

// From the main loop's PTT while the P25 mode is on (p25ModeTransmit): transmit until it is let go, then back to the FM copy receive.
// False (and nothing sent) on an RX only channel or outside the band limits
static bool p25TxRun(void)
{
	// The talk group: the DMR screen's (contact, override, # entry); a private call or one past 16 bit can't go
	uint32_t tg = trxTalkGroupOrPcId;

	if ((codeplugChannelGetFlag(currentChannelData, CHANNEL_FLAG_RX_ONLY) != 0) ||
			((nonVolatileSettings.txFreqLimited != BAND_LIMITS_NONE) && (trxCheckFrequencyInAmateurBand(currentChannelData->txFreq) == false)) ||
			((p25mYsf == false) && (((tg >> 24) != TG_CALL_FLAG) || ((tg & 0xFFFFFFu) == 0u) || ((tg & 0xFFFFFFu) > P25M_TG_MAX))))
	{
		soundSetMelody(MELODY_ERROR_BEEP);
		while (pttDown())
		{
			vTaskDelay((10 / portTICK_PERIOD_MS));
		}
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
	ptx.nac = p25t.any ? p25t.lastNac : PTX_NAC_DEFAULT;
	ptx.tg = (uint16_t)(tg & P25M_TG_MAX);
	ptx.agcGain = 1.0f;

	trxIsTransmitting = true;
	trxTransmissionEnabled = true;                     // the DMR screen draws itself as transmitting (ptxDraw)
	ptxStartMs = ticksGetMillis();
	LedWrite(LED_RED, 1);

	// Frequency, power level and band switches as for a DMR transmission, PA off (allModeTest.c amtPrepareTx)
	trxConfigurePA_DAC_ForFrequencyBand();
	radioSetFrequency(currentRadioDevice->currentTxFrequency, true);
	HAL_GPIO_WritePin(R5_V_SW_GPIO_Port, R5_V_SW_Pin, GPIO_PIN_RESET);
	HAL_GPIO_WritePin(R5_U_SW_GPIO_Port, R5_U_SW_Pin, GPIO_PIN_RESET);
	HRC6000SetDMR();                                   // also the codec: mic on (0xE0 = 0xC9), the DMR mic gain
	HAL_GPIO_WritePin(PA_SEL_SW_GPIO_Port, PA_SEL_SW_Pin,
			((currentRadioDevice->trxCurrentBand[TRX_TX_FREQ_BAND] == RADIO_BAND_VHF) ? GPIO_PIN_RESET : GPIO_PIN_SET));
	SPI0WritePageRegByte(0x04, 0x45, ptxScale(digitalIGain, (p25mYsf ? PTX_YSF_DEV_HZ : PTX_P25_DEV_HZ))); // MOD2
	SPI0WritePageRegByte(0x04, 0x46, ptxScale(digitalQGain, (p25mYsf ? PTX_YSF_DEV_HZ : PTX_P25_DEV_HZ))); // MOD1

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

	if (p25mYsf)
	{
		// C4FM: the DMR vocoder from the start (DMR's codecInit()), the header
		voicePromptsTerminateNoTail();
		codecInitInternalBuffers();
		ytxBegin();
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
	uint8_t imbe[P25_IMBE_BYTES];

	ptxDraw(mic, false);
	while ((ptx.state != PTX_DONE) && ((ticksGetMillis() - ptx.lastIsrMs) < PTX_STALL_MS))
	{
		if ((ending == false) && ((pttDown() == false) || ((ticksGetMillis() - startMs) >= PTX_MAX_MS)))
		{
			if (p25mYsf)
			{
				ytxEnd();
			}
			else
			{
				p25_call_tx_end(&ptx.call, imbe_silence);
			}
			ending = true;
		}

		if (mic)
		{
			while (ptx.micTail != ptx.micHead)
			{
				__atomic_thread_fence(__ATOMIC_ACQUIRE);
				if (p25mYsf)
				{
					// C4FM: the samples as DMR takes them (the codec's mic gain, no level control)
					if (ending == false)
					{
						uint8_t ambe[YSF_AMBE_BYTES];
						uint32_t t0 = ticksGetMillis();

						ytxEncode(ptx.mic[ptx.micTail % PTX_MIC_FRAMES], ambe);
						if ((ticksGetMillis() - t0) > ptx.encMaxMs)
						{
							ptx.encMaxMs = ticksGetMillis() - t0;
						}
						ytxVoice(ambe);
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
			if ((ending == false) && p25mYsf)
			{
				ytxVoice(ptx.y.silence);
			}
			else if ((ending == false) && (p25mYsf == false) && p25_call_tx_wants_voice(&ptx.call))
			{
				p25_call_tx_voice(&ptx.call, imbe_silence);
				ptx.frames++;
			}
		}
		ptxPump();

		// C4FM, the air about to run dry (the microphone or the encoder behind): the frame being filled goes out now,
		// its missing voice frames silent, so the air never gets idle in the middle of a frame. The microphone frames
		// that come in late make the FIFO full later, and ytxPush() drops a whole frame then: the sync holds either way
		if (p25mYsf && (ending == false) && (ptx.state == PTX_RUN) && (ptxFifoCount() < PTX_YSF_LOW))
		{
			do
			{
				ytxVoice(ptx.y.silence);
			} while (ptx.y.nv != 0u);
			ptx.underruns++;
		}
		// P25, the same: less than a slot queued and the LDU waiting for voice, a silent voice frame now. The microphone
		// frame it stands for finds the LDU full later, and is skipped
		else if ((p25mYsf == false) && (ending == false) && (ptx.state == PTX_RUN) &&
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
	imbe_dec_init(&pvMem);                            // its scratch was the encoder's
	p25t.idxBase += p25t.idxLast + P25T_COPY_HZ;
	p25t.idxLast = 0;
	capChipOn();
	p25vTimer(true);
	p25tCapture = true;
	p25tTx = false;
	interruptsEnableC6000Interrupts();

	while (pttDown())
	{
		vTaskDelay((10 / portTICK_PERIOD_MS));
	}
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
	displayPrintAt(2, 120, "Cikis: herhangi bir tus", FONT_SIZE_1);
	displayRender();
}

bool p25CaptureRun(void)
{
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
		vTaskDelay((10 / portTICK_PERIOD_MS));
	}

	uint32_t drawMs = 0;
	int16_t peak = 0;
	uint64_t powSum = 0;
	uint32_t powN = 0;

	startMs = ticksGetMillis();
	while (((ticksGetMillis() - startMs) < P25T_RUN_MAX_MS) && (anyKeyDown() == false))
	{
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
