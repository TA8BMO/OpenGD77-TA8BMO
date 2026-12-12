/*
 * Copyright (C) 2026 TA8BMO
 *
 * The physical layer TX sequence follows RadioFoundry's HR_C6000 bench notes
 * (docs/spec/modem-hrc6000.md section 10.3, drivers/modem/hrc_common/hrc6000_air.c),
 * Copyright (c) 2026 The RadioFoundry Authors, MIT licence.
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
// All Mode, phase 1: 4FSK test transmissions (YSF, M17).
//
// The HR-C6000 has a "physical layer" mode (0x10 layer bits = 00): it stops
// framing DMR and sends the 288 bits of a TX RAM half (page 2, 0x00-0x23 or
// 0x24-0x47) in every 30 ms slot, back to back, 4800 symbols a second through
// its own DMR modulator and pulse shaping. YSF, P25, NXDN-4800 and M17 all use
// 4800 symbols a second with the DMR dibit mapping, so a fixed bit stream in
// the TX RAM goes on air as that protocol.
//
// At every timeslot interrupt the half the NEXT slot reads is written (the
// chip reads a half while it sends it). Interrupt 1 sets slot 2 up with idle;
// the PA is keyed at interrupt 2, as that slot starts, and the stream starts
// in slot 3 (keyed earlier, the carrier sits about 3 kHz off the channel).
// After the last chunk two idle slots go out and the PA drops.
//
// The PA goes up and down through radioFastTx(), as in every DMR burst. The
// power is the operator's level from the calibration; nothing in the
// calibration is changed. For M17 the two-point modulation pair (0x45 / 0x46)
// is scaled for the time of the test only, from the channel's DMR values, and
// put back by the receive set-up afterwards.
// ---------------------------------------------------------------------------

#include "functions/allModeTest.h"
#include "functions/link.h"
#include "functions/trx.h"
#include "functions/codeplug.h"
#include "functions/settings.h"
#include "functions/ticks.h"
#include "functions/rxPowerSaving.h"
#include "functions/voicePrompts.h"
#include "hardware/HR-C6000.h"
#include "hardware/radioHardwareInterface.h"
#include "interfaces/hr-c6000_spi.h"
#include "interfaces/interrupts.h"
#include "io/LEDs.h"
#include "main.h"
#include <string.h>

#define AMT_HALF_BYTES       36u       // 144 symbols, one 30 ms slot
#define AMT_TX_HALF0         0x00u
#define AMT_TX_HALF1         0x24u
#define AMT_IDLE             0x77u     // +3 -3 +3 -3 ...
#define AMT_CAL_DEV_HZ       1944u     // the outer deviation the DMR calibration gives
#define AMT_M17_DEV_HZ       2400u
#define AMT_STALL_MS         200u      // no timeslot interrupt for this long: stop

typedef enum
{
	AMT_IDLE_STATE = 0,
	AMT_START,
	AMT_RUN,
	AMT_LAST,
	AMT_TAIL,
	AMT_DONE
} amtState_t;

static struct
{
	volatile bool active;
	volatile amtState_t state;
	volatile uint32_t slot;            // timeslot interrupts since the start
	volatile uint32_t tail;
	volatile bool pa;
	volatile uint32_t lastIsrMs;
	const uint8_t *stream;
	uint32_t length;
	volatile uint32_t pos;
} amt;

bool allModeTestIsActive(void)
{
	return amt.active;
}

static void amtWriteHalf(uint8_t addr, bool withData)
{
	uint8_t half[AMT_HALF_BYTES];

	memset(half, AMT_IDLE, sizeof(half));
	if (withData && (amt.pos < amt.length))
	{
		uint32_t n = amt.length - amt.pos;

		if (n > AMT_HALF_BYTES)
		{
			n = AMT_HALF_BYTES;
		}
		memcpy(half, &amt.stream[amt.pos], n);
		amt.pos += n;
	}
	SPI0WritePageRegByteArray(0x02, addr, half, AMT_HALF_BYTES);
}

// Slot n starts (the chip's own timing): set up slot n + 1, in the half it reads
void allModeTestTimeslotISR(void)
{
	amt.lastIsrMs = ticksGetMillis();
	amt.slot++;

	uint8_t addr = (((amt.slot + 1u) & 1u) == 0u) ? AMT_TX_HALF0 : AMT_TX_HALF1;

	switch (amt.state)
	{
		case AMT_START:
			if (amt.slot == 1u)
			{
				amtWriteHalf(addr, false); // slot 2: idle, the PA comes up as it starts
				SPI0WritePageRegByte(0x04, 0x41, 0x80);
				return;
			}
			// Falls through: slot 3 carries the first chunk
		case AMT_RUN:
			amtWriteHalf(addr, true);
			amt.state = (amt.pos >= amt.length) ? AMT_LAST : AMT_RUN;
			SPI0WritePageRegByte(0x04, 0x41, 0x80);
			if (amt.pa == false)
			{
				radioFastTx(true);
				amt.pa = true;
			}
			return;

		case AMT_LAST:
			amtWriteHalf(addr, false); // one idle slot while the last chunk is on air
			SPI0WritePageRegByte(0x04, 0x41, 0x80);
			amt.state = AMT_TAIL;
			amt.tail = 0;
			return;

		case AMT_TAIL:
			if (amt.tail >= 1u)
			{
				if (amt.pa)
				{
					radioFastTx(false);
					amt.pa = false;
				}
				amt.state = AMT_DONE;
				return;
			}
			amtWriteHalf(addr, false);
			SPI0WritePageRegByte(0x04, 0x41, 0x80);
			amt.tail++;
			return;

		default:
			return;
	}
}

void allModeTestSysISR(void)
{
	uint8_t flags = 0;

	if (SPI0ReadPageRegByte(0x04, 0x82, &flags) == kStatus_Success)
	{
		SPI0WritePageRegByte(0x04, 0x83, flags); // clear whatever came
	}
}

static uint8_t amtScale(uint8_t cal, uint32_t targetHz)
{
	uint32_t v = (((uint32_t)cal * targetHz) + (AMT_CAL_DEV_HZ / 2u)) / AMT_CAL_DEV_HZ;

	return (uint8_t)((v < 1u) ? 1u : ((v > 255u) ? 255u : v));
}

// The transmit side of radioSetTx() for a digital channel, without the PA:
// receiver supplies off, the HR-C6000 in its DMR set-up, the PA band switch.
// The AT1846S goes to transmit and the PA up only with radioFastTx(true).
static void amtPrepareTx(uint8_t band)
{
	HAL_GPIO_WritePin(R5_V_SW_GPIO_Port, R5_V_SW_Pin, GPIO_PIN_RESET);
	HAL_GPIO_WritePin(R5_U_SW_GPIO_Port, R5_U_SW_Pin, GPIO_PIN_RESET);

	HRC6000SetDMR();

	HAL_GPIO_WritePin(PA_SEL_SW_GPIO_Port, PA_SEL_SW_Pin, ((band == RADIO_BAND_VHF) ? GPIO_PIN_RESET : GPIO_PIN_SET));
}

bool allModeTestSend(allModeTest_t which)
{
	if (amt.active || trxTransmissionEnabled || trxIsTransmitting || (trxGetMode() != RADIO_MODE_DIGITAL) ||
			(codeplugChannelGetFlag(currentChannelData, CHANNEL_FLAG_RX_ONLY) != 0) ||
			((nonVolatileSettings.txFreqLimited != BAND_LIMITS_NONE) && (trxCheckFrequencyInAmateurBand(currentChannelData->txFreq) == false)))
	{
		return false;
	}

	voicePromptsTerminateNoTail();
	rxPowerSavingSetState(ECOPHASE_POWERSAVE_INACTIVE);
	HRC6000ClearIsWakingState();

	// Nothing of the DMR engine may run under us from here on
	interruptsDisableC6000Interrupts();
	while (HRC6000IRQHandlerIsRunning());

	trxIsTransmitting = true;
	LedWrite(LED_GREEN, 0);
	LedWrite(LED_RED, 1);

	// Frequency, power level and band switches as for a DMR transmission, PA off
	trxConfigurePA_DAC_ForFrequencyBand();
	radioSetFrequency(currentRadioDevice->currentTxFrequency, true);
	amtPrepareTx(currentRadioDevice->trxCurrentBand[TRX_TX_FREQ_BAND]);

	if (which == ALL_MODE_TEST_M17)
	{
		SPI0WritePageRegByte(0x04, 0x45, amtScale(digitalIGain, AMT_M17_DEV_HZ)); // MOD2
		SPI0WritePageRegByte(0x04, 0x46, amtScale(digitalQGain, AMT_M17_DEV_HZ)); // MOD1
	}
	// YSF keeps the DMR pair: a C4FM receiver reads 0.946 of the chip's outer
	// deviation, so 1944 Hz is within 2 % of the 1800 Hz C4FM target

	memset((void *)&amt, 0, sizeof(amt));
	amt.stream = (which == ALL_MODE_TEST_M17) ? allModeTestM17Stream : allModeTestYsfStream;
	amt.length = (which == ALL_MODE_TEST_M17) ? sizeof(allModeTestM17Stream) : sizeof(allModeTestYsfStream);
	amt.state = AMT_START;

	// Physical layer transmit set-up
	SPI0WritePageRegByte(0x04, 0x41, 0x00);
	SPI0WritePageRegByte(0x04, 0x10, 0x66);   // physical layer (layer bits 4-3 = 00), DMR transmit otherwise
	SPI0WritePageRegByte(0x04, 0x20, 0x00);
	SPI0WritePageRegByte(0x04, 0x21, 0x02);   // impolite access
	SPI0WritePageRegByte(0x04, 0x22, 0x86);   // the chip's transmission start
	amtWriteHalf(AMT_TX_HALF0, false);
	amtWriteHalf(AMT_TX_HALF1, false);
	SPI0WritePageRegByte(0x04, 0x83, 0xFF);   // clear pending interrupt flags

	amt.lastIsrMs = ticksGetMillis();
	amt.active = true;
	SPI0WritePageRegByte(0x04, 0x40, 0xE3);   // TX + RX, own timing: the first timeslot interrupt within 30 ms
	interruptsEnableC6000Interrupts();

	uint32_t maxMs = (((amt.length / AMT_HALF_BYTES) + 8u) * 30u) + 100u;
	uint32_t startMs = ticksGetMillis();

	while ((amt.state != AMT_DONE) &&
			((ticksGetMillis() - startMs) < maxMs) &&
			((ticksGetMillis() - amt.lastIsrMs) < AMT_STALL_MS))
	{
#if defined(LINK_EDITION)
		linkWatchdogFeed(); // this holds the main loop
#endif
		vTaskDelay((1 / portTICK_PERIOD_MS));
	}

	bool completed = (amt.state == AMT_DONE);

	// Back to the DMR receiver
	interruptsDisableC6000Interrupts();
	while (HRC6000IRQHandlerIsRunning());

	if (amt.pa)
	{
		radioFastTx(false);
		amt.pa = false;
	}
	amt.active = false;

	SPI0WritePageRegByte(0x04, 0x40, 0x03);   // the chip's own timing off
	SPI0WritePageRegByte(0x04, 0x41, 0x00);

	LedWrite(LED_RED, 0);
	trxActivateRx(true);                      // AT1846S receive, HR-C6000 DMR set-up and modulation pair back
	HRC6000InitDigital();                     // DMR receive set-up, interrupts on again

	return completed;
}
