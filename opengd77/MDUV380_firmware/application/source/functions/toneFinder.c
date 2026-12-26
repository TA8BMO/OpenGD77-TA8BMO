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
// Tone finder: which CTCSS or DCS is that station on this frequency using?
//
// The tones sit below the audio the radio passes on - its own high-pass filter
// takes them out before anything here could hear them - so the AT1846S's own
// detector does the work. All you can ask it is "is it this one?", so I ask it
// about every tone in turn: the 50 CTCSS tones, then the 83 DCS codes, then the
// same codes inverted. Unlike the VFO's tone scan, the detector is armed without
// making the tone the squelch (trxArmRxCSSDetector), so you keep hearing the
// station the whole time and nothing gets changed: the tone is only shown, on
// the line under the channel name.
//
// A tone is only there while the station is transmitting, so the search waits
// whenever the carrier drops and carries on when it comes back. A hit is checked
// a second time before I believe it. Each CTCSS tone takes 200ms and each DCS
// code 300ms - the detector needs that long to lock - so CTCSS turns up within
// 10 seconds of carrier and DCS within another 50. A bit of patience, that's all.
// ---------------------------------------------------------------------------
#include "functions/toneFinder.h"
#include "functions/codeplug.h"
#include "functions/settings.h"
#include "functions/sound.h"
#include "functions/ticks.h"
#include "functions/trx.h"
#include "user_interface/menuSystem.h"
#include "user_interface/uiGlobals.h"
#include "user_interface/uiLocalisation.h"
#include "user_interface/uiUtilities.h"
#include <string.h>

#define TF_CTCSS_STEP_MS  200
#define TF_DCS_STEP_MS    300
#define TF_REDRAW_EVERY   5   // candidates between repaints of the progress

enum
{
	TF_OFF = 0,
	TF_SEARCHING,
	TF_CONFIRMING,   // the detector said yes once; asking again
	TF_FOUND,
	TF_NOT_FOUND
};

static struct
{
	uint32_t stepStartMs;
	uint32_t watchedFreq;    // the search and its answer belong to this frequency
	uint32_t resultMs;
	uint16_t result;         // tone found, in codeplug form
	uint8_t  index;          // candidate: CTCSS, then DCS, then inverted DCS
	uint8_t  state;
	uint8_t  restorePending; // stopped by a transmission: put the squelch tone back after it
	uint8_t  carrier;        // last pass had a carrier, for repainting when that changes
} tf;

#define TF(tr, en, es, ru, de, fr, pt, pl, it) LANG7((tr), (en), (es), (ru), (de), (fr), (pt), (pl), (it)) // Turkish, English, Spanish, Russian, German, French, Portuguese

int tfCandidateCount(void)
{
	return (TRX_NUM_CTCSS + (2 * TRX_NUM_DCS));
}

uint16_t tfCandidate(int i)
{
	if (i < TRX_NUM_CTCSS)
	{
		return TRX_CTCSSTones[i];
	}

	i -= TRX_NUM_CTCSS;

	if (i < TRX_NUM_DCS)
	{
		return (TRX_DCSCodes[i] | CSS_TYPE_DCS);
	}

	return (TRX_DCSCodes[i - TRX_NUM_DCS] | CSS_TYPE_DCS | CSS_TYPE_DCS_INVERTED);
}

static bool tfSearching(void)
{
	return ((tf.state == TF_SEARCHING) || (tf.state == TF_CONFIRMING));
}

// Puts the channel's own squelch tone back (or none) in the detector.
static void tfRestore(void)
{
	if (currentChannelData != NULL)
	{
		trxSetRxCSS(RADIO_DEVICE_PRIMARY, currentChannelData->rxTone);
	}
}

static void tfRepaint(void)
{
	uiDataGlobal.displayQSOState = QSO_DISPLAY_DEFAULT_SCREEN;
}

void tfFormatTone(char *out, size_t len, uint16_t tone)
{
	if (codeplugGetCSSType(tone) == CSS_TYPE_CTCSS)
	{
		snprintf(out, len, "%u.%uHz", (unsigned) (tone / 10), (unsigned) (tone % 10));
	}
	else
	{
		dcsPrintf(out, len, (char *) "", tone);
	}
}

// ---------------------------------------------------------------------------
// Repeater input tone test: which tone opens that repeater?
//
// The finder above can only hear the tone the repeater sends. The one it needs
// to be sent can only be found by sending: the radio keys up for a moment with
// a tone (TP_KEY_MS, the carrier and the tone, nothing from the microphone),
// lets go, and listens on the receive frequency. A repeater that opened goes on
// sending for a moment after - its tail or courtesy beep - and that carrier is
// the answer. One that stays quiet did not open, and the next tone is tried. A
// hit is only believed when the same tone opens it a second time, as anyone
// starting to talk just then would look the same.
//
// It only keys up once the repeater has been quiet for TP_CLEAR_MS, so it never
// sends over anyone - except straight after a try that heard nothing at all:
// that listen was the quiet time, so the next tone goes out at once, and a try
// takes about 1.4 seconds. The tone the repeater itself sends (if the finder found
// it), the channel's own TX and RX tones and 88.5Hz are tried first - most
// repeaters use one of those - then the rest of the 50 CTCSS tones; DCS would
// take hundreds of tries and is left out. It stops at the first tone that
// works, at the end of the list, when PTT is pressed (the operator takes
// over), with 0, from Channel Details, or on another channel. It only keys up
// from the channel or VFO screen or Channel Details, and never during a scan.
// The transmit frequency, power and timeouts are the channel's, through the
// same sequence as the selective call (uiTxScreenSendToneProbe).
//
// A repeater with no tail at all drops the instant the radio lets go, so it
// looks as if it never opened: such a repeater cannot be tested this way.
// ---------------------------------------------------------------------------
#define TP_KEY_MS       600 // each try; repeater CTCSS decoders want 200-300ms of it
#define TP_CLEAR_MS    1500 // the repeater must have been quiet this long before a try
#define TP_IGNORE_MS    100 // just after a try: the receiver is still settling
#define TP_LISTEN_MS    700 // then this long for the repeater's tail to show
#define TP_HEARD_MS     150 // that much carrier in the window counts as an answer
#define TP_FIRST_MAX      4

enum
{
	TP_WAIT_CLEAR = (TONE_PROBE_WAITING + 1),
	TP_LISTEN
};

static struct
{
	uint32_t watchedFreq;
	uint32_t markMs;       // quiet since, or listening since
	uint32_t lastMs;
	uint32_t carrierMs;    // carrier heard while listening
	uint32_t resultMs;
	uint16_t first[TP_FIRST_MAX];
	uint16_t tone;         // being tried, or found
	uint8_t  firstCount;
	uint8_t  index;
	uint8_t  state;        // TONE_PROBE_OFF, _FOUND, _NOT_FOUND, or the two above
	uint8_t  confirming;   // the repeater answered once: the same tone again
	uint8_t  busy;         // waiting: something is on the repeater
} tp;

static bool tpRunning(void)
{
	return ((tp.state == TP_WAIT_CLEAR) || (tp.state == TP_LISTEN));
}

bool toneFinderIsBusy(void)
{
	return (tfSearching() || tpRunning());
}

static void tpAddFirst(uint16_t tone)
{
	if ((codeplugGetCSSType(tone) != CSS_TYPE_CTCSS) || (tp.firstCount >= TP_FIRST_MAX))
	{
		return;
	}
	for (int i = 0; i < tp.firstCount; i++)
	{
		if (tp.first[i] == tone)
		{
			return;
		}
	}
	for (int i = 0; i < TRX_NUM_CTCSS; i++)
	{
		if (TRX_CTCSSTones[i] == tone)
		{
			tp.first[tp.firstCount++] = tone;
			return;
		}
	}
}

static bool tpIsFirst(uint16_t tone)
{
	for (int i = 0; i < tp.firstCount; i++)
	{
		if (tp.first[i] == tone)
		{
			return true;
		}
	}
	return false;
}

// The ones tried first, then the other CTCSS tones in order.
static uint16_t tpCandidate(int i)
{
	if (i < tp.firstCount)
	{
		return tp.first[i];
	}

	i -= tp.firstCount;
	for (int n = 0; n < TRX_NUM_CTCSS; n++)
	{
		if (tpIsFirst(TRX_CTCSSTones[n]) == false)
		{
			if (i == 0)
			{
				return TRX_CTCSSTones[n];
			}
			i--;
		}
	}
	return TRX_CTCSSTones[0];
}

static bool tpMayRun(void)
{
	int menu = menuSystemGetCurrentMenuNumber();

	return (((menu == UI_CHANNEL_MODE) || (menu == UI_VFO_MODE) || (menu == MENU_CHANNEL_DETAILS)) &&
			(uiDataGlobal.Scan.active == false) && (uiDataGlobal.Scan.toneActive == false));
}

static void tpEnd(uint8_t state, const char *message)
{
	tp.state = state;
	tp.resultMs = ticksGetMillis();
	if (message != NULL)
	{
		uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, 2500, message, false);
	}
	tfRepaint();
}

bool toneProbeStart(void)
{
	if ((currentChannelData == NULL) || (trxGetMode() != RADIO_MODE_ANALOG) || trxTransmissionEnabled || trxIsTransmitting ||
			(currentChannelData->txFreq == currentChannelData->rxFreq) || (codeplugChannelGetFlag(currentChannelData, CHANNEL_FLAG_RX_ONLY) != 0))
	{
		return false;
	}

	// One at a time: the finder's detector and this would get in each other's way.
	if (tfSearching())
	{
		tf.state = TF_OFF;
		tfRestore();
	}

	memset(&tp, 0, sizeof(tp));
	if (tf.state == TF_FOUND)
	{
		tpAddFirst(tf.result); // the repeater sends this one; most want it back
	}
	tpAddFirst(currentChannelData->txTone);
	tpAddFirst(currentChannelData->rxTone);
	tpAddFirst(885);

	tp.watchedFreq = currentChannelData->rxFreq;
	tp.state = TP_WAIT_CLEAR;
	tp.markMs = ticksGetMillis();
	tp.lastMs = tp.markMs;
	tp.resultMs = tp.markMs;
	tp.tone = tpCandidate(0);
	tfRepaint();
	return true;
}

void toneProbeStop(void)
{
	if (tpRunning())
	{
		tp.state = TONE_PROBE_OFF;
		tp.resultMs = ticksGetMillis();
		tfRepaint();
	}
}

int toneProbeStatus(uint16_t *tone, int *tried, int *count)
{
	*tone = tp.tone;
	*tried = (tp.index + 1);
	*count = TRX_NUM_CTCSS;

	return (tpRunning() ? (tp.busy ? TONE_PROBE_WAITING : TONE_PROBE_RUNNING) : tp.state);
}

static void toneProbeTick(void)
{
	uint32_t now;
	bool carrier;

	if (tpRunning() == false)
	{
		return;
	}

	if ((currentChannelData == NULL) || (currentChannelData->rxFreq != tp.watchedFreq) || (trxGetMode() != RADIO_MODE_ANALOG))
	{
		tpEnd(TONE_PROBE_OFF, NULL);
		return;
	}

	if (trxTransmissionEnabled || trxIsTransmitting)
	{
		tpEnd(TONE_PROBE_OFF, NULL); // PTT: the operator takes over
		return;
	}

	now = ticksGetMillis();

	if (tpMayRun() == false)
	{
		tp.state = TP_WAIT_CLEAR; // another screen or a scan: wait, and start the quiet time again
		tp.markMs = now;
		tp.lastMs = now;
		return;
	}

	carrier = trxCarrierDetected(RADIO_DEVICE_PRIMARY);

	if (tp.state == TP_WAIT_CLEAR)
	{
		if (carrier)
		{
			tp.markMs = now; // someone on the repeater (or its tail): never send over it
			if (((uint32_t)(now - tp.lastMs) > TP_CLEAR_MS) && (tp.busy == 0))
			{
				tp.busy = 1; // not just a tail: say so
				tfRepaint();
			}
			return;
		}
		tp.lastMs = now;
		if (tp.busy)
		{
			tp.busy = 0;
			tfRepaint();
		}
		if ((uint32_t)(now - tp.markMs) < TP_CLEAR_MS)
		{
			return;
		}

		tp.tone = tpCandidate(tp.index);
		if (uiTxScreenSendToneProbe(tp.tone, TP_KEY_MS) == false)
		{
			soundSetMelody(MELODY_NACK_BEEP);
			tpEnd(TONE_PROBE_OFF, NULL);
			return;
		}
		trxSetRxCSS(RADIO_DEVICE_PRIMARY, currentChannelData->rxTone); // setting the transmit tone disturbs the receive one

		tp.state = TP_LISTEN;
		tp.markMs = ticksGetMillis();
		tp.lastMs = tp.markMs;
		tp.carrierMs = 0;
		tfRepaint();
		return;
	}

	// TP_LISTEN: did the repeater answer?
	if (carrier && ((uint32_t)(now - tp.markMs) >= TP_IGNORE_MS))
	{
		tp.carrierMs += (uint32_t)(now - tp.lastMs);
	}
	tp.lastMs = now;

	if (tp.carrierMs >= TP_HEARD_MS)
	{
		if (tp.confirming)
		{
			char toneText[12];
			char message[24];

			tfFormatTone(toneText, sizeof(toneText), tp.tone);
			snprintf(message, sizeof(message), "%s %s", TF("Giri\226 tonu", "Input tone", "Tono ent.", "\xC2\xF5. \xF2\xEE\xED", "Eing.-Ton", "Ton entr\xE9""e", "Tom entr.", "Ton wej\215cia", "Tono ingr."), toneText);
			soundSetMelody(MELODY_ACK_BEEP);
			tpEnd(TONE_PROBE_FOUND, message);
			return;
		}

		tp.confirming = 1; // once more with the same tone before believing it
		tp.state = TP_WAIT_CLEAR;
		tp.markMs = now;
		return;
	}

	if ((uint32_t)(now - tp.markMs) >= (TP_IGNORE_MS + TP_LISTEN_MS))
	{
		tp.confirming = 0;
		tp.index++;
		if (tp.index >= TRX_NUM_CTCSS)
		{
			tpEnd(TONE_PROBE_NOT_FOUND, TF("Giri\226 tonu yok", "No input tone", "Sin tono ent.", "\xCD\xE5\xF2 \xF2\xEE\xED\xE0", "Kein Eing.-Ton", "Pas de ton", "Sem tom entr.", "Brak tonu wej.", "No tono ingr."));
			return;
		}
		tp.state = TP_WAIT_CLEAR;
		// Nothing at all on the repeater while listening: that was the quiet
		// time, so the next tone goes out straight away.
		tp.markMs = ((tp.carrierMs == 0) ? (now - TP_CLEAR_MS) : now);
		tfRepaint();
	}
}

// The line under the channel name, while the test runs and for as long as its
// answer is newer than the finder's.
static bool tpGetText(char *buf, size_t len, uint32_t *ageMs, bool *active)
{
	char toneText[12];

	if ((tp.state == TONE_PROBE_OFF) || ((tpRunning() == false) && (tfSearching() || ((uint32_t)(tp.resultMs - tf.resultMs) > 0x80000000U))))
	{
		return false;
	}

	if (active != NULL)
	{
		*active = tpRunning();
	}
	if (ageMs != NULL)
	{
		*ageMs = (uint32_t)(ticksGetMillis() - tp.resultMs);
	}

	tfFormatTone(toneText, sizeof(toneText), tp.tone);

	if (tpRunning() && tp.busy)
	{
		snprintf(buf, len, "%s %u/%u", TF("R\366le me\226gul", "Rptr busy", "Rep. ocup.", "Ретр. занят", "Relais belegt", "Relais occ.", "Repet. ocup.", "Przem. zaj\206ty", "Ripet. occup."), (unsigned) (tp.index + 1), (unsigned) TRX_NUM_CTCSS);
	}
	else if (tpRunning())
	{
		snprintf(buf, len, "%s %s %u/%u", TF("Giri\226", "Input", "Entr.", "\xC2\xF5.", "Eing.", "Entr.", "Entr.", "Wej.", "Ingr."), toneText, (unsigned) (tp.index + 1), (unsigned) TRX_NUM_CTCSS);
	}
	else if (tp.state == TONE_PROBE_FOUND)
	{
		snprintf(buf, len, "%s %s", TF("Giri\226 tonu", "Input tone", "Tono ent.", "\xC2\xF5. \xF2\xEE\xED", "Eing.-Ton", "Ton entr\xE9""e", "Tom entr.", "Ton wej\215cia", "Tono ingr."), toneText);
	}
	else
	{
		snprintf(buf, len, "%s", TF("Giri\226 tonu yok", "No input tone", "Sin tono ent.", "\xCD\xE5\xF2 \xF2\xEE\xED\xE0", "Kein Eing.-Ton", "Pas de ton", "Sem tom entr.", "Brak tonu wej.", "No tono ingr."));
	}
	return true;
}

void toneFinderToggle(void)
{
	if (tpRunning())
	{
		toneProbeStop();
		return;
	}

	if (tfSearching())
	{
		tf.state = TF_OFF; // stopped by hand
		tfRestore();
		tfRepaint();
		return;
	}

	if ((currentChannelData == NULL) || (trxGetMode() != RADIO_MODE_ANALOG) || trxTransmissionEnabled || trxIsTransmitting)
	{
		return;
	}

	tf.state = TF_SEARCHING;
	tf.index = 0;
	tf.restorePending = 0;
	tf.carrier = 0;
	tf.watchedFreq = currentChannelData->rxFreq;
	tf.stepStartMs = ticksGetMillis();
	tf.resultMs = tf.stepStartMs;
	trxArmRxCSSDetector(tfCandidate(0));
	tfRepaint();
}

// Both searches off, whatever is running (the near signal finder takes the receiver).
void toneFinderStop(void)
{
	toneProbeStop();
	if (tfSearching())
	{
		tf.state = TF_OFF;
		tfRestore();
		tfRepaint();
	}
}

void toneFinderTick(void)
{
	uint32_t now;
	bool carrier;

	toneProbeTick();

	if ((tf.state == TF_OFF) && (tf.restorePending == 0))
	{
		return;
	}

	bool transmitting = (trxTransmissionEnabled || trxIsTransmitting);

	// Never write the detector during a transmission: setting the receive tone
	// clears the chip's transmit tone register too.
	if (tf.restorePending != 0)
	{
		if (transmitting == false)
		{
			tf.restorePending = 0;
			tfRestore();
		}
		return;
	}

	// Another channel or frequency: the answer was about the old one.
	if ((currentChannelData == NULL) || (currentChannelData->rxFreq != tf.watchedFreq) || (trxGetMode() != RADIO_MODE_ANALOG))
	{
		if (tfSearching() && (transmitting == false))
		{
			tfRestore();
		}
		tf.state = TF_OFF;
		tfRepaint();
		return;
	}

	if (tfSearching() == false)
	{
		return;
	}

	if (transmitting)
	{
		tf.state = TF_OFF; // stop; the squelch tone goes back once the transmission ends
		tf.restorePending = 1;
		tfRepaint();
		return;
	}

	now = ticksGetMillis();
	carrier = trxCarrierDetected(RADIO_DEVICE_PRIMARY);

	if (carrier != (tf.carrier != 0))
	{
		tf.carrier = (carrier ? 1 : 0);
		tfRepaint(); // "waiting for a signal" comes and goes
	}

	// No carrier, no tone: wait on the same candidate, starting its time again.
	if (carrier == false)
	{
		tf.stepStartMs = now;
		tf.state = TF_SEARCHING;
		return;
	}

	if ((uint32_t)(now - tf.stepStartMs) < ((tf.index < TRX_NUM_CTCSS) ? TF_CTCSS_STEP_MS : TF_DCS_STEP_MS))
	{
		return;
	}

	uint16_t candidate = tfCandidate(tf.index);

	if (trxCheckCSSFlag(candidate))
	{
		if (tf.state == TF_CONFIRMING)
		{
			char toneText[12];
			char message[16];

			tf.result = candidate;
			tf.resultMs = now;
			tf.state = TF_FOUND;
			tfRestore();

			tfFormatTone(toneText, sizeof(toneText), candidate);
			snprintf(message, sizeof(message), TF("Ton %s", "Tone %s", "Tono %s", "\xD2\xEE\xED %s", "Ton %s", "Ton %s", "Tom %s", "Ton %s", "Tono %s"), toneText);
			uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, 2500, message, false);
			soundSetMelody(MELODY_ACK_BEEP);
			tfRepaint();
			return;
		}

		tf.state = TF_CONFIRMING; // once more on the same tone before believing it
		tf.stepStartMs = now;
		return;
	}

	tf.state = TF_SEARCHING;
	tf.index++;

	if (tf.index >= tfCandidateCount())
	{
		tf.state = TF_NOT_FOUND;
		tf.resultMs = now;
		tfRestore();
		uiNotificationShow(NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE, 2500, TF("Ton yok", "No tone", "Sin tono", "\xCD\xE5\xF2 \xF2\xEE\xED\xE0", "Kein Ton", "Sans ton", "Sem tom", "Brak tonu", "No tono"), false);
		tfRepaint();
		return;
	}

	trxArmRxCSSDetector(tfCandidate(tf.index));
	tf.stepStartMs = now;

	if (((tf.index % TF_REDRAW_EVERY) == 0) || (tf.index == TRX_NUM_CTCSS))
	{
		tfRepaint(); // progress
	}
}

bool toneFinderGetText(char *buf, size_t len, uint32_t *ageMs, bool *active)
{
	if (tpGetText(buf, len, ageMs, active))
	{
		return true;
	}

	bool searching = tfSearching();

	if (active != NULL)
	{
		*active = searching;
	}
	if (ageMs != NULL)
	{
		*ageMs = (uint32_t)(ticksGetMillis() - tf.resultMs);
	}

	switch (tf.state)
	{
		case TF_SEARCHING:
		case TF_CONFIRMING:
			if (tf.carrier == 0)
			{
				snprintf(buf, len, "%s", TF("Ton: sinyal yok", "Tone: no signal", "Tono: sin se\xF1""al", "\xD2\xEE\xED: \xED\xE5\xF2 \xF1\xE8\xE3\xED.", "Ton: kein Signal", "Ton: sans signal", "Tom: sem sinal", "Ton: brak sygna\210u", "Tono: nessun segn."));
			}
			else
			{
				snprintf(buf, len, "%s %s %d%%", TF("Ton", "Tone", "Tono", "\xD2\xEE\xED", "Ton", "Ton", "Tom", "Ton", "Tono"), ((tf.index < TRX_NUM_CTCSS) ? "CTCSS" : "DCS"),
						((tf.index * 100) / tfCandidateCount()));
			}
			return true;

		case TF_FOUND:
		{
			char toneText[12];

			tfFormatTone(toneText, sizeof(toneText), tf.result);
			snprintf(buf, len, "%s %s", TF("Ton", "Tone", "Tono", "\xD2\xEE\xED", "Ton", "Ton", "Tom", "Ton", "Tono"), toneText);
		}
			return true;

		case TF_NOT_FOUND:
			snprintf(buf, len, "%s", TF("Ton yok", "No tone", "Sin tono", "\xCD\xE5\xF2 \xF2\xEE\xED\xE0", "Kein Ton", "Sans ton", "Sem tom", "Brak tonu", "No tono"));
			return true;

		default:
			return false;
	}
}
