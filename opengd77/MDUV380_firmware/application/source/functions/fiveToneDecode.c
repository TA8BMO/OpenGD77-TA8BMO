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
// CCIR-1 five-tone (Select-5 / ANI) receive decoder.
//
// This is the file the whole project started from. Everyone, me included,
// thought this radio could not decode anything from received audio, because the
// demodulated audio supposedly never reaches the MCU. Turns out it does. The
// HR-C6000's codec digitises its line input and sends it to the MCU over I2S -
// the same path that carries the microphone to the software AMBE encoder for
// DMR transmit. On FM it just sits unused, because bit 7 of C6000 register
// 0x04/0xE0 (the firmware's own comments call it "CPU Controls Codec") is clear
// in normal receive, so the codec is not running and I2S is not clocked.
//
// Set that bit, clear bit 6 (that one puts the microphone on Line in 1), and the
// received FM audio shows up as 8kHz PCM. I checked it on air: on a bare carrier
// the level drops to the FM quieting floor, and a real selective call from an
// Aselsan set decodes to the right digits. That was a good evening.
//
// The tones are found with one Goertzel filter per frequency, run straight from
// the I2S interrupt. 256-sample blocks give 32ms and 31.25Hz of resolution; the
// closest pair of digit tones, 1124 and 1197Hz, are 73Hz apart, so they come
// apart cleanly. It costs well under 1% of the CPU.
//
// I only take the codec over while the squelch is open and hand it straight back
// otherwise, so an idle radio behaves exactly like stock, power saving included.
// Transmit, DMR and voice prompts also make it let go, since they need the codec
// or the I2S link themselves.
// ---------------------------------------------------------------------------
#include <math.h>
#include "user_interface/uiAbMode.h"
#include "functions/fiveToneDecode.h"
#include "functions/callLog.h"
#include "functions/dtmfDecode.h"
#include "functions/morseDecode.h"
#include "functions/sstv.h"
#include "functions/aprsDecode.h"
#include "functions/trx.h"
#include "functions/sound.h"
#include "functions/ticks.h"
#include "functions/voicePrompts.h"
#include "functions/voiceRecorder.h"
#include "hardware/HR-C6000.h"
#include "interfaces/hr-c6000_spi.h"
#include "interfaces/i2s.h"
#include "user_interface/menuSystem.h"
#include "user_interface/uiGlobals.h"

#define FT_C6000_PAGE        0x04
#define FT_C6000_CODEC_REG   0xE0
#define FT_CODEC_CPU_BIT     0x80   // "CPU Controls Codec" - starts the codec and the I2S clock
#define FT_CODEC_MIC_BIT     0x40   // "Mic Input to Line in 1" - must be off to hear the receiver

#define FT_SAMPLE_RATE       8000.0f
#define FT_TONE_COUNT        16
#define FT_REPEAT_TONE_IDX   14     // 'E' in every standard, sent in place of a repeated digit

#define FT_MIN_BLOCKS        2      // a tone must hold for 2 blocks to count
#define FT_BURST_GAP_MS      250    // silence this long ends a burst
#define FT_WS_PROBE_MS       6      // I2S word clock check, one frame is 125us

// The standards, in the order General Options lists them. Frequencies as the
// Wikipedia selcall table and the Signal Identification Wiki agree on them
// (ZVEI-3 and DZVEI are left out: the two disagree on their digits, and EEA's
// 40ms tones on CCIR's 73Hz spacing are too much for this decoder).
//
// The block size has to let two blocks fit inside one tone even when the tone
// starts half way through a block, so roughly a third of the tone or less: 32ms
// for CCIR's 100ms, 20ms for CCIR-70 (still fine enough for its 73Hz spacing),
// 16ms for the ZVEI family (100Hz apart), 10ms for EIA's 33ms tones (141Hz apart).
static const fiveToneStandard_t FIVE_TONE_STANDARDS[FIVETONE_STANDARD_COUNT] =
{
	{ "CCIR",    { 1981, 1124, 1197, 1275, 1358, 1446, 1540, 1640, 1747, 1860,  2400,  930, 2247,  991, 2110, 1055 }, 100, 256 },
	{ "CCIR-70", { 1981, 1124, 1197, 1275, 1358, 1446, 1540, 1640, 1747, 1860,  2400,  930, 2247,  991, 2110, 1055 },  70, 160 },
	{ "ZVEI-1",  { 2400, 1060, 1160, 1270, 1400, 1530, 1670, 1830, 2000, 2200,  2800,  810,  970,  885, 2600,  680 },  70, 128 },
	{ "ZVEI-2",  { 2400, 1060, 1160, 1270, 1400, 1530, 1670, 1830, 2000, 2200,   885,  825,  740,  680,  970, 2600 },  70, 128 },
	{ "PZVEI",   { 2400, 1060, 1160, 1270, 1400, 1530, 1670, 1830, 2000, 2200,   970,  810, 2800,  885, 2600,  680 },  70, 128 },
	{ "EIA",     {  600,  741,  882, 1023, 1164, 1305, 1446, 1587, 1728, 1869,  2151, 2433, 2010, 2292,  459, 1091 },  33,  80 },
};

// Kept in the settings' spare UNUSED_1 field as 0xA500 + index: older firmware
// may have left something there, so anything without the 0xA5 mark means CCIR.
#define FT_STANDARD_MARK     0xA500

int fiveToneStandardIndex(void)
{
	uint16_t v = (uint16_t) nonVolatileSettings.UNUSED_1;

	return ((((v & 0xFF00) == FT_STANDARD_MARK) && ((v & 0x00FF) < FIVETONE_STANDARD_COUNT)) ? (v & 0x00FF) : 0);
}

const fiveToneStandard_t *fiveToneStandard(void)
{
	return &FIVE_TONE_STANDARDS[fiveToneStandardIndex()];
}

const char *fiveToneStandardName(int index)
{
	return FIVE_TONE_STANDARDS[((index >= 0) && (index < FIVETONE_STANDARD_COUNT)) ? index : 0].name;
}

void fiveToneSetStandardIndex(int index)
{
	if ((index >= 0) && (index < FIVETONE_STANDARD_COUNT))
	{
		settingsSet(nonVolatileSettings.UNUSED_1, (int16_t) (FT_STANDARD_MARK | index));
	}
}

static const char ftToneChar[FT_TONE_COUNT + 1] = "0123456789ABCDEF";

// Taken from the chosen standard each time the capture starts (ftStart), so a
// new choice applies from the next opening of the squelch.
static const uint16_t *ftToneFreq = FIVE_TONE_STANDARDS[0].toneFreq;
static int     ftBlockN = 256;
static float   ftMinMag = 5.0e8f; // the silence floor, which grows with the square of the block size

static float   ftCoeff[FT_TONE_COUNT];
static float   ftS1[FT_TONE_COUNT];
static float   ftS2[FT_TONE_COUNT];
static int     ftCoeffStandard = -1; // which standard ftCoeff[] was worked out for
static int     ftBlockPos = 0;

static volatile int   ftBestIdx = -1;
static volatile int   ftBestRatio = 0;

static int      ftCandidateIdx = -1;
static int      ftCandidateRuns = 0;
static int      ftStableIdx = -1;

static uint8_t  ftBurst[FIVETONE_TRACE_LEN];
static int      ftBurstLen = 0;
static uint32_t ftLastToneMs = 0;

// A real sequence changes tone from one to the next - the sender puts the
// repeat tone in place of a doubled digit, so it never sends the same tone
// twice running. Morse, on one pitch, is the same tone again and again. Our own
// radio sends it at 700Hz, which ZVEI-1 and PZVEI read as their 680Hz tone and
// EIA as its 741Hz digit 1: every element was logged as a tone, so the Morse
// decoder stood down for two seconds after each one and decoded nothing, and on
// EIA the elements even added up to a false "11111" code. So only a change of
// tone counts as five-tone activity, and a burst with no change in it is no code.
static uint32_t ftSequenceMs = 0;  // when the last change of tone was heard
static int      ftPrevPushIdx = -1;
static bool     ftBurstChanged = false;

static char     ftTrace[FIVETONE_TRACE_LEN + 1] = "";
static int      ftTraceLen = 0;

static char     ftLastCode[FIVETONE_CODE_LEN + 1] = "";
static bool     ftHaveCode = false;
static uint32_t ftLastCodeMs = 0;
static volatile bool ftBurstPending = false; // set by the ISR, consumed by the tick

// Automatic answer. The delay lets the caller unkey first. The hold-off is only
// long enough to cover our own transmission, so somebody calling repeatedly gets
// answered every time.
#define FT_REPLY_DELAY_MS    1200
#define FT_REPLY_HOLDOFF_MS  2000

// Runaway guard, the backstop under the hold-off above. Two radios sharing an
// ANI code with answering enabled would otherwise answer each other forever,
// and a radio holding a channel open unattended is a real problem.
//
// Answers closer together than this are treated as one chain. Anything a person
// actually does - even calling three times in a row - leaves far bigger gaps
// than a machine bouncing off another machine, so a genuine caller never trips
// it however many times they call. A loop trips it within seconds and answering
// latches off until the operator changes channel or restarts the radio.
#define FT_RUNAWAY_CHAIN_MS  8000
#define FT_RUNAWAY_LIMIT     4

static bool     ftReplyPending = false;
static uint32_t ftReplyReadyMs = 0;
static uint32_t ftReplySentMs = 0;

static int      ftReplyCount = 0;
static bool     ftRunawayLatched = false;

static bool     ftRunning = false;
static uint8_t  ftSavedE0 = 0;
static bool     ftHaveSavedE0 = false;

static void ftResetDetector(void)
{
	for (int i = 0; i < FT_TONE_COUNT; i++)
	{
		ftS1[i] = 0.0f;
		ftS2[i] = 0.0f;
	}

	ftBlockPos = 0;
	ftBestIdx = -1;
	ftBestRatio = 0;
	ftCandidateIdx = -1;
	ftCandidateRuns = 0;
	ftStableIdx = -1;
	ftBurstLen = 0;
	ftPrevPushIdx = -1;
	ftBurstChanged = false;
}

// Turn the collected tones into digits. The transmitter substitutes the repeat
// tone whenever a digit would repeat the previous one, so undo that here. The
// last five tones are used, which drops any leading group tone.
static void ftFinishBurst(void)
{
	int start;
	char out[FIVETONE_CODE_LEN + 1];
	int prev = -1;
	bool changed = ftBurstChanged;

	ftBurstChanged = false;
	ftPrevPushIdx = -1;

	if ((ftBurstLen < FIVETONE_CODE_LEN) || (changed == false)) // one tone throughout is Morse, not a code
	{
		ftBurstLen = 0;
		return;
	}

	start = (ftBurstLen - FIVETONE_CODE_LEN);

	for (int i = 0; i < FIVETONE_CODE_LEN; i++)
	{
		int t = (int) ftBurst[start + i];

		if (t == FT_REPEAT_TONE_IDX)
		{
			if (prev < 0)
			{
				ftBurstLen = 0; // repeat tone with nothing to repeat - not a valid code
				return;
			}
			t = prev;
		}

		if (t > 9)
		{
			ftBurstLen = 0; // only plain digits make up an ANI code
			return;
		}

		out[i] = (char)('0' + t);
		prev = t;
	}
	out[FIVETONE_CODE_LEN] = 0;

	memcpy(ftLastCode, out, sizeof(out));
	ftHaveCode = true;
	ftLastCodeMs = ticksGetMillis();
	ftBurstPending = true;
	ftBurstLen = 0;
}

static void ftPushTone(int toneIdx)
{
	if (ftBurstLen < FIVETONE_TRACE_LEN)
	{
		ftBurst[ftBurstLen++] = (uint8_t) toneIdx;
	}
	else
	{
		for (int i = 0; i < (FIVETONE_TRACE_LEN - 1); i++)
		{
			ftBurst[i] = ftBurst[i + 1];
		}
		ftBurst[FIVETONE_TRACE_LEN - 1] = (uint8_t) toneIdx;
	}

	if (ftTraceLen >= FIVETONE_TRACE_LEN)
	{
		for (int i = 0; i < (FIVETONE_TRACE_LEN - 1); i++)
		{
			ftTrace[i] = ftTrace[i + 1];
		}
		ftTraceLen = (FIVETONE_TRACE_LEN - 1);
	}
	ftTrace[ftTraceLen++] = ftToneChar[toneIdx];
	ftTrace[ftTraceLen] = 0;

	{
		uint32_t now = ticksGetMillis();

		if ((ftPrevPushIdx >= 0) && (toneIdx != ftPrevPushIdx) && ((uint32_t)(now - ftLastToneMs) <= FT_BURST_GAP_MS))
		{
			ftSequenceMs = now;
			ftBurstChanged = true;
		}
		ftPrevPushIdx = toneIdx;
		ftLastToneMs = now;
	}
}

// End of one analysis block. Interrupt context - kept to plain arithmetic.
static void ftEndBlock(void)
{
	float bestMag = 0.0f;
	float secondMag = 0.0f;
	int bestIdx = -1;
	int detected = -1;

	for (int i = 0; i < FT_TONE_COUNT; i++)
	{
		float m = ((ftS1[i] * ftS1[i]) + (ftS2[i] * ftS2[i])) - (ftCoeff[i] * ftS1[i] * ftS2[i]);

		ftS1[i] = 0.0f;
		ftS2[i] = 0.0f;

		if (m > bestMag)
		{
			secondMag = bestMag;
			bestMag = m;
			bestIdx = i;
		}
		else if (m > secondMag)
		{
			secondMag = m;
		}
	}

	// Noise spreads its energy over every bin, so requiring the winner to stand
	// well clear of the runner-up rejects it without needing an absolute level
	// that would have to be calibrated per radio. The floor just keeps silence
	// from producing a winner at all.
	ftBestIdx = bestIdx;
	ftBestRatio = (int)((secondMag > 1.0f) ? (bestMag / secondMag) : 999.0f);

	// Nothing counts while DTMF is on the air: 1209, 1477 and 1633Hz are within
	// a bin of the CCIR tones for 2, 5 and 7, so a DTMF string would otherwise
	// leave a false five-tone code behind it.
	if ((bestIdx >= 0) && (bestMag > ftMinMag) && (bestMag > (secondMag * 5.0f)) && (dtmfDecodeToneRecentlyActive() == false))
	{
		detected = bestIdx;
	}

	if ((detected >= 0) && (detected == ftCandidateIdx))
	{
		ftCandidateRuns++;
	}
	else
	{
		ftCandidateIdx = detected;
		ftCandidateRuns = 1;
	}

	if ((ftCandidateIdx >= 0) && (ftCandidateRuns == FT_MIN_BLOCKS) && (ftCandidateIdx != ftStableIdx))
	{
		ftStableIdx = ftCandidateIdx;
		ftPushTone(ftStableIdx);
	}
	else if (detected < 0)
	{
		ftStableIdx = -1; // silence, so an identical tone next time still counts
	}
}

// I2S receive tap: one call is WAV_BUFFER_SIZE left-channel samples, 20ms.
//
// This module owns the capture, so it also hands the same samples to the Morse
// decoder. Both analysers therefore run off one takeover of the codec, and
// there is never a fight over the hardware.
static void ftAudioTap(uint32_t bufNum)
{
	// The SSTV screen is open: the others stand aside
	if (sstvIsOpen())
	{
		for (int h = 0; h < 2; h++)
		{
			sstvAudio((const int16_t *) &i2s_Rx_Buffer[bufNum][h][0], WAV_BUFFER_SIZE, 2);
		}
		return;
	}

	// The receive recorder takes its copy first. While it records, the APRS
	// decoder - by far the heaviest, and of no use on a voice channel - stands
	// aside, leaving the encoder the time it needs. DTMF, five-tone and Morse go
	// on: Morse is sent on voice channels, and with the recorder on it used to
	// decode nothing at all. It costs six filters, less than five-tone's sixteen.
	bool recording = voiceRecorderAudioBlock(bufNum);

	dtmfDecodeAudioBlock(bufNum); // first, so the others below already know if this is DTMF
	morseDecodeAudioBlock(bufNum);
	if (!recording)
	{
		aprsDecodeAudioBlock(bufNum);
	}

	for (int h = 0; h < 2; h++)
	{
		for (int i = 0; i < WAV_BUFFER_SIZE; i += 2)
		{
			float x = (float)(int16_t) i2s_Rx_Buffer[bufNum][h][i];

			for (int t = 0; t < FT_TONE_COUNT; t++)
			{
				float s0 = ((ftCoeff[t] * ftS1[t]) - ftS2[t]) + x;

				ftS2[t] = ftS1[t];
				ftS1[t] = s0;
			}

			if (++ftBlockPos >= ftBlockN)
			{
				ftBlockPos = 0;
				ftEndBlock();
			}
		}
	}
}

// i2s.c waits for the word clock in an unbounded loop before starting its DMA,
// which would hang the radio if the C6000 is not clocking. Check it first.
static bool ftI2SClockIsRunning(void)
{
	GPIO_PinState first = HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_15);
	uint32_t start = ticksGetMillis();

	while ((uint32_t)(ticksGetMillis() - start) < FT_WS_PROBE_MS)
	{
		if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_15) != first)
		{
			return true;
		}
	}

	return false;
}

static void ftStop(void)
{
	if (!ftRunning)
	{
		return;
	}

	i2sRxTapCallback = NULL;
	I2STerminateTransfers();

	if (ftHaveSavedE0)
	{
		// The saved value belongs to FM receive. Once the radio is transmitting, or
		// has gone over to DMR, the register has been set up afresh for that, with
		// the microphone on: putting the old value back would cut it off.
		if ((trxGetMode() == RADIO_MODE_ANALOG) && (trxTransmissionEnabled == false))
		{
			SPI0WritePageRegByte(FT_C6000_PAGE, FT_C6000_CODEC_REG, ftSavedE0);
		}
		ftHaveSavedE0 = false;
	}

	ftRunning = false;
}

static void ftStart(void)
{
	volatile uint8_t cur = 0;
	uint8_t want;

	if (ftRunning)
	{
		return;
	}

	if (ftCoeffStandard != fiveToneStandardIndex())
	{
		const fiveToneStandard_t *std = fiveToneStandard();

		ftToneFreq = std->toneFreq;
		ftBlockN = std->decodeBlockN;
		ftMinMag = (5.0e8f * (((float) ftBlockN * (float) ftBlockN) / (256.0f * 256.0f))); // 5e8 was set for 256 samples
		for (int i = 0; i < FT_TONE_COUNT; i++)
		{
			ftCoeff[i] = 2.0f * cosf((2.0f * (float) M_PI * (float) ftToneFreq[i]) / FT_SAMPLE_RATE);
		}
		ftCoeffStandard = fiveToneStandardIndex();
		ftResetDetector();
	}

	if (SPI0ReadPageRegByte(FT_C6000_PAGE, FT_C6000_CODEC_REG, &cur) != 0)
	{
		return;
	}

	ftSavedE0 = (uint8_t) cur;
	ftHaveSavedE0 = true;

	// Run the codec, and take the microphone off its input so what gets
	// digitised is the receiver rather than the operator.
	want = (uint8_t)((ftSavedE0 | FT_CODEC_CPU_BIT) & (uint8_t)~FT_CODEC_MIC_BIT);
	SPI0WritePageRegByte(FT_C6000_PAGE, FT_C6000_CODEC_REG, want);

	if (!ftI2SClockIsRunning())
	{
		// Codec did not come up - put the register back and try again later.
		SPI0WritePageRegByte(FT_C6000_PAGE, FT_C6000_CODEC_REG, ftSavedE0);
		ftHaveSavedE0 = false;
		return;
	}

	// Both flags clear so the sound system's own callbacks leave the data alone;
	// the transmit half is cleared so nothing stale is sent back to the C6000.
	isSending = false;
	isReceiving = false;
	memset((void *)i2s_Rx_Buffer, 0, sizeof(i2s_Rx_Buffer));
	memset((void *)i2s_Tx_Buffer, 0, sizeof(i2s_Tx_Buffer));

	ftResetDetector();
	dtmfDecodeReset();
	soundStartDMA();
	i2sRxTapCallback = ftAudioTap;
	ftRunning = true;
}

void fiveToneDecodeTick(bool hasSignal)
{
	// Drop the displayed code when the operator moves somewhere else. Keying off
	// the tuned frequency catches a channel step, a zone change and a hop to VFO
	// alike, without having to hook each of those paths.
	if (currentChannelData != NULL)
	{
		static uint32_t ftWatchedRxFreq = 0;

		if (uiAbWatchedRxFreq() != ftWatchedRxFreq)
		{
			char dtmfCode[DTMF_DECODE_CODE_LEN + 1];
			bool wasShowing = (ftHaveCode || dtmfDecodeGetLast(dtmfCode, NULL));

			ftWatchedRxFreq = uiAbWatchedRxFreq();
			fiveToneDecodeClearLast();
			dtmfDecodeClearLast();

			// Moving channel is the operator showing up, so release the guard.
			ftRunawayLatched = false;
			ftReplyCount = 0;


			// The screen is painted before this runs, so on the pass where the
			// channel changes it has already drawn the old code. Ask for another
			// paint, or the stale text sits there until something else redraws.
			if (wasShowing)
			{
				uiDataGlobal.displayQSOState = QSO_DISPLAY_DEFAULT_SCREEN;
			}
		}
	}

	// Everything that needs the codec or the I2S link for itself takes priority.
	bool allowed = ((hasSignal || sstvIsOpen()) && // a picture goes on through a fade that shuts the squelch
			(trxGetMode() == RADIO_MODE_ANALOG) &&
			(trxTransmissionEnabled == false) &&
			(trxIsTransmitting == false) &&
			(voicePromptsIsPlaying() == false) &&
			(voiceRecorderIsPlaying() == false));

	if (allowed)
	{
		if (!ftRunning)
		{
			ftStart();
		}
		else if (!ftI2SClockIsRunning())
		{
			// The C6000 stopped clocking, most likely because it was powered
			// down and re-initialised. Drop everything and pick it up again.
			ftStop();
		}
	}
	else
	{
		if (ftRunning)
		{
			// Close out anything still in progress before handing the codec back.
			if ((ftBurstLen >= FIVETONE_CODE_LEN))
			{
				ftFinishBurst();
			}
			ftStop();
		}
	}

	// A burst ends on silence rather than on a tone count, so a leading group
	// tone does not shift the code.
	if ((ftBurstLen > 0) && ((uint32_t)(ticksGetMillis() - ftLastToneMs) > FT_BURST_GAP_MS))
	{
		ftFinishBurst();
	}

	dtmfDecodeTick(); // DTMF digits are shown as they arrive

	// A new code just landed: nudge the screen so it repaints. The code itself
	// stays on display until the channel changes, the radio is switched off, or
	// somebody else calls - the point is to be able to see who called last.
	if (ftBurstPending)
	{
		ftBurstPending = false;
		uiDataGlobal.displayQSOState = QSO_DISPLAY_DEFAULT_SCREEN;
		callLogAdd(CALL_LOG_TYPE_5T, ftLastCode); // here, not where the code lands: that is an interrupt

		// Was that call addressed to us?
		if ((currentChannelData != NULL) && codeplugChannelGetFiveToneReply(currentChannelData))
		{
			uint8_t mine[FIVETONE_CODE_LEN];
			bool match = true;

			(void) codeplugChannelGetFiveTone(currentChannelData, mine);

			for (int i = 0; i < FIVETONE_CODE_LEN; i++)
			{
				if (ftLastCode[i] != (char)('0' + mine[i]))
				{
					match = false;
					break;
				}
			}

			if (match && (ftRunawayLatched == false) && ((ftReplySentMs == 0) ||
					((uint32_t)(ticksGetMillis() - ftReplySentMs) > FT_REPLY_HOLDOFF_MS)))
			{
				ftReplyPending = true;
			}
		}
	}

	// Answer only once the caller has unkeyed, otherwise we would transmit on
	// top of them and they would never hear it.
	if (ftReplyPending && (hasSignal == false) && (trxTransmissionEnabled == false) && (trxIsTransmitting == false))
	{
		if (ftReplyReadyMs == 0)
		{
			ftReplyReadyMs = ticksGetMillis();
		}
		else if ((uint32_t)(ticksGetMillis() - ftReplyReadyMs) > FT_REPLY_DELAY_MS)
		{
			uint8_t mine[FIVETONE_CODE_LEN];

			ftReplyPending = false;
			ftReplyReadyMs = 0;

			(void) codeplugChannelGetFiveTone(currentChannelData, mine);

			// Hand the codec back before keying up - transmit needs the
			// microphone on the codec input, which is exactly what we took away.
			ftStop();

			if (uiTxScreenSendFiveToneReply(mine))
			{
				uint32_t now = ticksGetMillis();
				bool chained = ((ftReplySentMs != 0) && ((uint32_t)(now - ftReplySentMs) < FT_RUNAWAY_CHAIN_MS));

				ftReplySentMs = now;
				ftReplyCount = (chained ? (ftReplyCount + 1) : 1);

				if (ftReplyCount >= FT_RUNAWAY_LIMIT)
				{
					ftRunawayLatched = true;
				}
			}
		}
	}
	else if (hasSignal)
	{
		ftReplyReadyMs = 0; // still talking, restart the wait
	}
}

bool fiveToneDecodeGetLast(char code[FIVETONE_CODE_LEN + 1], uint32_t *ageMs)
{
	if (!ftHaveCode)
	{
		return false;
	}

	memcpy(code, ftLastCode, (FIVETONE_CODE_LEN + 1));
	if (ageMs != NULL)
	{
		*ageMs = (uint32_t)(ticksGetMillis() - ftLastCodeMs);
	}
	return true;
}

// Called when the operator moves to another channel: the displayed code belongs
// to the channel it arrived on, so it should not follow them around.
void fiveToneDecodeClearLast(void)
{
	ftHaveCode = false;
	ftLastCode[0] = 0;
	ftBurstLen = 0;
}

const char *fiveToneDecodeGetTrace(void)
{
	return ftTrace;
}

void fiveToneDecodeClearTrace(void)
{
	ftTrace[0] = 0;
	ftTraceLen = 0;
}

void fiveToneDecodeGetLevels(int *toneIndex, uint16_t *toneFreq, int *ratio)
{
	int idx = ftBestIdx;

	if (toneIndex != NULL)
	{
		*toneIndex = idx;
	}
	if (toneFreq != NULL)
	{
		*toneFreq = ((idx >= 0) ? ftToneFreq[idx] : 0);
	}
	if (ratio != NULL)
	{
		*ratio = ftBestRatio;
	}
}

bool fiveToneDecodeIsRunning(void)
{
	return ftRunning;
}

bool fiveToneDecodeToneRecentlyActive(void)
{
	// A change of tone, not just a tone: see ftSequenceMs.
	return ((ftSequenceMs != 0) && ((uint32_t)(ticksGetMillis() - ftSequenceMs) < 2000));
}

void fiveToneDecodeReleaseCapture(void)
{
	if (ftRunning)
	{
		ftStop();
	}
}
