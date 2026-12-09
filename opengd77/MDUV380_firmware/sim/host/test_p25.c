// TA8BMO simulation: P25 end to end, with the radio's own code on both sides.
//   transmit: speech -> IMBE encoder (rfImbeEnc) -> the call transmitter (rfP25CallTx: HDU, LDU1/LDU2, TDULC)
//   channel:  C4FM at 4800 baud -> the FM receive copy at 8 kHz (sim_c4fm: noise, DC offset, clock error)
//   receive:  soft modem (rfAirSoftmodem) -> framer (rfAirFramer) -> P25 units (rfP25Rx/rfP25Unit) -> IMBE decoder
// Every voice frame received is compared bit for bit with the one sent. Also: a call joined late, the NAC filter, and
// the FM copies captured from the radio (sim/testdata) played through the same receive chain.
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "sim_common.h"
#include "sim_c4fm.h"
#include "main.h"
#include "functions/rfAirSoftmodem.h"
#include "functions/rfAirFramer.h"
#include "functions/rfAirSyms.h"
#include "functions/rfP25.h"
#include "functions/rfImbe.h"
#include "functions/rfMbeEst.h"

#define MAX_FRAMES 4096

// ---------------------------------------------------------------------------------------------------------------------
// Speech: a voice-like test signal (a pitch pulse train through three formants, in syllables with pauses)
// ---------------------------------------------------------------------------------------------------------------------
typedef struct { double y1, y2; } reso_t;

static double resonate(reso_t *r, double x, double f, double bw)
{
	double rr = exp(-M_PI * bw / 8000.0);
	double a1 = 2.0 * rr * cos(2.0 * M_PI * f / 8000.0), a2 = -rr * rr;
	double y = x + (a1 * r->y1) + (a2 * r->y2);

	r->y2 = r->y1;
	r->y1 = y;
	return y * (1.0 - rr);
}

static void speechFrame(uint32_t frame, int16_t pcm[MBE_FRAME_LEN])
{
	static double phase = 0.0;
	static reso_t r1, r2, r3;
	bool on = ((frame % 25u) < 19u);
	double f0 = 105.0 + (25.0 * sin(2.0 * M_PI * frame / 60.0));
	double f1 = 650.0 + (150.0 * sin(2.0 * M_PI * frame / 37.0));

	for (int i = 0; i < MBE_FRAME_LEN; i++)
	{
		double x = 0.0;

		phase += f0 / 8000.0;
		if (phase >= 1.0)
		{
			phase -= 1.0;
			x = on ? 6000.0 : 0.0;
		}
		double y = resonate(&r1, x, f1, 90.0) + (0.6 * resonate(&r2, x, 1200.0, 110.0)) + (0.3 * resonate(&r3, x, 2500.0, 160.0));

		y *= 6.0;
		pcm[i] = (int16_t)((y > 30000.0) ? 30000 : ((y < -30000.0) ? -30000 : y));
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// The transmitter
// ---------------------------------------------------------------------------------------------------------------------
static uint8_t txImbe[MAX_FRAMES][P25_IMBE_BYTES];
static uint32_t txFrames;

static imbe_state_t encQ;
static mbe_est_state_t encEst;
static mbe_params_t encP;
static int32_t encBuf[MBE_BUF_WORDS];
static imbe_enc_mem_t encMem = { &encQ, &encEst, &encP, encBuf };

static const p25_lc_t txLc = { .lcf = P25_LCF_GROUP, .mfid = 0, .emergency = false, .tgid = 2861, .dst = 0, .src = 2860123 };

// A whole call of nVoice speech frames (plus the silence that fills the last LDU), with idle before and after
static void p25MakeCall(simSyms_t *air, uint16_t nac, uint32_t nVoice)
{
	static p25_call_tx_t tx;
	uint32_t made = 0;
	bool ending = false;

	imbe_enc_init(&encMem);
	txFrames = 0;
	simSymsIdle(air, 480, 0x77);
	p25_call_tx_begin(&tx, nac, &txLc, P25_SS_UNKNOWN);
	for (;;)
	{
		uint16_t first = 0;
		uint16_t n = p25_call_tx_ready(&tx, &first);

		if (n > 0)
		{
			simSymsCopy(air, tx.unit, first, n);
			p25_call_tx_sent(&tx, n);
			continue;
		}
		if (p25_call_tx_done(&tx))
		{
			break;
		}
		if ((made < nVoice) && p25_call_tx_wants_voice(&tx))
		{
			int16_t pcm[MBE_FRAME_LEN];

			speechFrame(made, pcm);
			imbe_enc_frame(&encMem, pcm, txImbe[txFrames]);
			p25_call_tx_voice(&tx, txImbe[txFrames]);
			made++;
			txFrames++;
			continue;
		}
		if ((made >= nVoice) && !ending)
		{
			p25_call_tx_end(&tx, imbe_silence);
			ending = true;
			continue;
		}
		break;   // nothing to do and not done: the transmitter is stuck (the check below fails)
	}
	// What the end filled the last LDU with
	while ((txFrames % P25_VOICE_FRAMES) != 0u)
	{
		memcpy(txImbe[txFrames++], imbe_silence, P25_IMBE_BYTES);
	}
	CHECK(p25_call_tx_done(&tx), "the call transmitter finishes its call (terminator sent)", "voice frames %u", txFrames);
	simSymsIdle(air, 480, 0x77);
}

// ---------------------------------------------------------------------------------------------------------------------
// The receiver, as p25RxTest.c sets it up on the radio
// ---------------------------------------------------------------------------------------------------------------------
typedef struct
{
	air_softmodem_t sm;
	air_framer_t fr;
	p25_rx_t rx;
	uint8_t hard[P25_UNIT_BYTES_MAX];
	int8_t soft[P25_UNIT_SYMS_MAX];
	uint32_t units[16];
	uint32_t lost, lcOk, lcBad, coasted;
	bool lcSeen;
	p25_lc_t lc;
	bool hduTg;
	uint16_t hduTgid;
	uint16_t lastNac;
	uint32_t nFrames;
	uint8_t imbe[MAX_FRAMES][P25_IMBE_BYTES];
	uint8_t errs[MAX_FRAMES];
} rxBench_t;

static rxBench_t rb;

static void rxUnit(const p25_rx_unit_t *u, void *ctx)
{
	uint8_t buf[P25_HDR_BYTES];

	(void) ctx;
	rb.units[u->duid & 15u]++;
	rb.lastNac = u->nac;
	if (u->nid_errs < 0)
	{
		rb.coasted++;
	}
	if ((u->duid == P25_DUID_LDU1) || (u->duid == P25_DUID_LDU2))
	{
		for (uint8_t n = 0; n < P25_VOICE_FRAMES; n++)
		{
			if (rb.nFrames < MAX_FRAMES)
			{
				int e = p25_ldu_voice_get(u->air, n, rb.imbe[rb.nFrames]);

				rb.errs[rb.nFrames++] = (uint8_t)((e < 0) ? 0xFF : e);
			}
		}
	}
	if ((u->duid == P25_DUID_LDU1) || (u->duid == P25_DUID_TDULC))
	{
		int ok = (u->duid == P25_DUID_LDU1) ? p25_ldu_lc_get(u->air, buf) : p25_tdulc_get(u->air, buf);

		if ((ok >= 0) && p25_lc_parse(buf, &rb.lc))
		{
			rb.lcOk++;
			rb.lcSeen = true;
		}
		else
		{
			rb.lcBad++;
		}
	}
	if ((u->duid == P25_DUID_HDU) && (p25_hdu_get(u->air, buf) >= 0))
	{
		rb.hduTg = true;
		rb.hduTgid = (uint16_t)((buf[13] << 8) | buf[14]);
	}
}

static void rxLost(void *ctx)
{
	(void) ctx;
	rb.lost++;
}

static void rxChunk(const air_chunk_t *c, void *ctx)
{
	(void) ctx;
	air_framer_rx(&rb.fr, c);
}

static void rxOpen(uint16_t nac)
{
	memset(&rb, 0, sizeof(rb));
	p25_rx_init(&rb.rx, nac, rxUnit, rxLost, NULL);
	air_framer_init(&rb.fr, &p25_air_mode, &rb.rx, rb.hard, rb.soft, P25_UNIT_SYMS_MAX);
	air_softmodem_rx_open(&rb.sm, &p25_air_mode.profile, 8000, 0, rxChunk, NULL);
}

// The FM copy comes in halves of 256 samples on the radio
static void rxFeed(const int16_t *s, uint32_t n)
{
	for (uint32_t k = 0; k < n; k += 256)
	{
		uint32_t m = ((n - k) < 256) ? (n - k) : 256;

		air_softmodem_rx(&rb.sm, s + k, (uint16_t) m, k * 125u);
	}
}

static int bitDiff(const uint8_t *a, const uint8_t *b, int nBytes)
{
	int d = 0;

	for (int i = 0; i < nBytes; i++)
	{
		d += __builtin_popcount((unsigned)(a[i] ^ b[i]));
	}
	return d;
}

typedef struct
{
	uint32_t exact, wrong, missing, bitErrs;
} voiceScore_t;

// Received frames against sent: received frame r is sent frame r + off, the off that matches most (a call joined
// late starts some frames in)
static voiceScore_t score(void)
{
	voiceScore_t best = { 0, 0, txFrames, 0 };

	for (uint32_t off = 0; off < txFrames; off += 1)
	{
		voiceScore_t v = { 0, 0, 0, 0 };

		for (uint32_t t = 0; t < txFrames; t++)
		{
			if ((t < off) || ((t - off) >= rb.nFrames))
			{
				v.missing++;
				continue;
			}
			int d = bitDiff(txImbe[t], rb.imbe[t - off], P25_IMBE_BYTES);

			if (d == 0)
			{
				v.exact++;
			}
			else
			{
				v.wrong++;
				v.bitErrs += (uint32_t) d;
			}
		}
		if (v.exact > best.exact)
		{
			best = v;
		}
	}
	return best;
}

static void runCall(const simC4fm_t *ch, uint16_t txNac, uint16_t rxNac, uint32_t nVoice, uint32_t skipSyms, const char *wavName)
{
	simSyms_t air = { 0 };
	uint32_t n = 0;

	p25MakeCall(&air, txNac, nVoice);
	skipSyms &= ~3u;
	int16_t *s = simC4fmModulate(ch, air.p + (skipSyms >> 2), air.n - skipSyms, &n);

	rxOpen(rxNac);
	rxFeed(s, n);
	if (wavName != NULL)
	{
		simWavWrite(simOutPath(wavName), s, n, 8000);
	}
	free(s);
	simSymsFree(&air);
}

// ---------------------------------------------------------------------------------------------------------------------
static void testClean(void)
{
	simC4fm_t ch;

	simC4fmDefaults(&ch);
	runCall(&ch, 0x293, P25_NAC_ANY, 180, 0, "p25_air_clean.wav");
	voiceScore_t v = score();

	simNote("clean: HDU %u LDU1 %u LDU2 %u TDULC %u TDU %u, voice sent %u received %u", rb.units[P25_DUID_HDU], rb.units[P25_DUID_LDU1],
		rb.units[P25_DUID_LDU2], rb.units[P25_DUID_TDULC], rb.units[P25_DUID_TDU], txFrames, rb.nFrames);
	CHECK(rb.units[P25_DUID_HDU] == 1, "the header (HDU) is received", "%u", rb.units[P25_DUID_HDU]);
	CHECK(rb.hduTg && (rb.hduTgid == txLc.tgid), "the header's talk group", "%u", rb.hduTgid);
	CHECK((rb.units[P25_DUID_LDU1] + rb.units[P25_DUID_LDU2]) == (txFrames / P25_VOICE_FRAMES), "every LDU is received",
	      "%u of %u", rb.units[P25_DUID_LDU1] + rb.units[P25_DUID_LDU2], txFrames / P25_VOICE_FRAMES);
	CHECK((rb.units[P25_DUID_TDULC] + rb.units[P25_DUID_TDU]) >= 1, "the terminator is received", "TDULC %u TDU %u", rb.units[P25_DUID_TDULC],
	      rb.units[P25_DUID_TDU]);
	CHECK(rb.lcSeen && (rb.lc.tgid == txLc.tgid) && (rb.lc.src == txLc.src), "link control: talk group and caller ID", "tg %u src %u (bad %u)",
	      rb.lc.tgid, rb.lc.src, rb.lcBad);
	CHECK(rb.lastNac == 0x293, "NAC", "%03X", rb.lastNac);
	CHECK((v.exact == txFrames) && (v.missing == 0), "every voice frame arrives bit-exact", "exact %u wrong %u missing %u", v.exact, v.wrong,
	      v.missing);

	// What the received call sounds like: the radio's IMBE decoder on what came in
	{
		static imbe_dec_state_t st;
		static mbe_params_t pr;
		static mbe_state_t ms;
		static mbe_frame_t prev, cur;
		static int32_t buf[MBE_BUF_WORDS];
		imbe_mem_t m = { &st, &pr, { &ms, &prev, &cur, buf } };
		int16_t *pcm = malloc(sizeof(int16_t) * MBE_FRAME_LEN * (rb.nFrames + 1));
		int16_t *src = malloc(sizeof(int16_t) * MBE_FRAME_LEN * (txFrames + 1));
		double eSpeech = 0.0, eOut = 0.0;

		imbe_dec_init(&m);
		for (uint32_t f = 0; f < rb.nFrames; f++)
		{
			imbe_dec_frame(&m, rb.imbe[f], rb.errs[f], pcm + (f * MBE_FRAME_LEN));
		}
		for (uint32_t f = 0; f < txFrames; f++)
		{
			speechFrame(f, src + (f * MBE_FRAME_LEN));
		}
		for (uint32_t i = 0; i < (rb.nFrames * MBE_FRAME_LEN); i++)
		{
			eOut += (double) pcm[i] * pcm[i];
		}
		for (uint32_t i = 0; i < (txFrames * MBE_FRAME_LEN); i++)
		{
			eSpeech += (double) src[i] * src[i];
		}
		simWavWrite(simOutPath("p25_speech_in.wav"), src, txFrames * MBE_FRAME_LEN, 8000);
		simWavWrite(simOutPath("p25_speech_out.wav"), pcm, rb.nFrames * MBE_FRAME_LEN, 8000);
		double lvl = 10.0 * log10((eOut + 1.0) / (eSpeech + 1.0));

		simNote("speech level through the vocoder: %.1f dB (in: p25_speech_in.wav, out: p25_speech_out.wav)", lvl);
		CHECK(lvl > -20.0, "the decoder makes sound from the received voice (not silence)", "%.1f dB", lvl);
		free(pcm);
		free(src);
	}
}

static void testNoise(void)
{
	static const float noise[] = { 400.0f, 800.0f, 1100.0f, 1400.0f, 1700.0f, 2000.0f };

	for (unsigned i = 0; i < sizeof(noise) / sizeof(noise[0]); i++)
	{
		simC4fm_t ch;

		simC4fmDefaults(&ch);
		ch.noise = noise[i];
		runCall(&ch, 0x293, P25_NAC_ANY, 180, 0, NULL);
		voiceScore_t v = score();
		uint32_t ldus = rb.units[P25_DUID_LDU1] + rb.units[P25_DUID_LDU2];
		float snr = 20.0f * log10f((ch.outer * 0.745f) / ch.noise);   // rms of the four levels against the noise

		simNote("noise %4.0f (SNR %4.1f dB): LDU %2u/%u, voice exact %3u wrong %2u missing %3u, LC ok %u bad %u, lost %u", ch.noise, snr, ldus,
			txFrames / P25_VOICE_FRAMES, v.exact, v.wrong, v.missing, rb.lcOk, rb.lcBad, rb.lost);
		// The limits sit a little under what the code does today (9 Dec): a change that makes the receiver worse fails
		// here. A "wrong" frame is not a lost one: the bits IMBE leaves without FEC (u7) take the channel's errors.
		if (i == 0)
		{
			CHECK(v.exact == txFrames, "SNR 21 dB: every voice frame exact", "%u/%u", v.exact, txFrames);
		}
		if (i == 1)
		{
			CHECK(v.exact >= ((txFrames * 95u) / 100u), "SNR 15 dB: at least 95% of voice frames exact", "%u/%u", v.exact, txFrames);
		}
		if (i == 3)
		{
			CHECK(ldus >= 18u, "SNR 10 dB: at least 18 of the 20 LDUs found", "%u/20", ldus);
		}
	}
}

static void testChannelFaults(void)
{
	static const struct { float dc, ppm, noise; const char *what; } cases[] = {
		{ 900.0f, 0.0f, 0.0f, "DC offset +15% of the outer deviation (receiver ~270 Hz off)" },
		{ -900.0f, 0.0f, 0.0f, "DC offset -15%" },
		{ 0.0f, 150.0f, 0.0f, "transmitter clock +150 ppm" },
		{ 0.0f, -150.0f, 0.0f, "transmitter clock -150 ppm" },
		{ 600.0f, 100.0f, 600.0f, "DC offset +10%, clock +100 ppm and noise together" },
	};

	for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
	{
		simC4fm_t ch;

		simC4fmDefaults(&ch);
		ch.dc = cases[i].dc;
		ch.clockPpm = cases[i].ppm;
		ch.noise = cases[i].noise;
		runCall(&ch, 0x293, P25_NAC_ANY, 180, 0, NULL);
		voiceScore_t v = score();

		CHECK(v.exact >= ((txFrames * 97u) / 100u), cases[i].what, "voice exact %u/%u, LC ok %u", v.exact, txFrames, rb.lcOk);
	}
}

static void testLateEntry(void)
{
	simC4fm_t ch;

	simC4fmDefaults(&ch);
	// The idle, the header (396 symbols), the first LDU1 and part of the LDU2 are missed
	runCall(&ch, 0x293, P25_NAC_ANY, 180, 480 + 396 + 864 + 400, NULL);
	CHECK(rb.units[P25_DUID_HDU] == 0, "late entry: no header seen", "%u", rb.units[P25_DUID_HDU]);
	CHECK(rb.lcSeen && (rb.lc.tgid == txLc.tgid), "late entry: the talk group from a later LDU1", "tg %u", rb.lc.tgid);
	CHECK(rb.nFrames >= (txFrames - 18u), "late entry: the voice from there on", "%u of %u", rb.nFrames, txFrames);
}

static void testNac(void)
{
	simC4fm_t ch;

	simC4fmDefaults(&ch);
	runCall(&ch, 0x111, 0x293, 90, 0, NULL);
	uint32_t other = rb.units[P25_DUID_LDU1] + rb.units[P25_DUID_LDU2] + rb.units[P25_DUID_HDU];

	runCall(&ch, 0x293, 0x293, 90, 0, NULL);
	uint32_t mine = rb.units[P25_DUID_LDU1] + rb.units[P25_DUID_LDU2] + rb.units[P25_DUID_HDU];

	CHECK(other == 0, "NAC filter: a call on another NAC (111) is not taken", "%u units", other);
	CHECK(mine > 0, "NAC filter: a call on our NAC (293) is", "%u units", mine);
}

// The radio's own FM copies (captured over USB on 8 Dec) through the receive chain
static void testCaptures(void)
{
	static const char *files[] = { "p25_cap1.wav", "p25_cap2_sig.wav" };
	const char *dir = getenv("SIM_TESTDATA");

	for (unsigned i = 0; i < 2; i++)
	{
		char path[1024];
		uint32_t n = 0, rate = 0;

		snprintf(path, sizeof(path), "%s/%s", (dir && dir[0]) ? dir : "testdata", files[i]);
		int16_t *s = simWavRead(path, &n, &rate);

		if (s == NULL)
		{
			simNote("%s: not found, skipped", path);
			continue;
		}
		rxOpen(P25_NAC_ANY);
		rxFeed(s, n);
		uint32_t bad = 0;

		for (uint32_t f = 0; f < rb.nFrames; f++)
		{
			bad += P25_VOICE_ERRS_BAD(rb.errs[f]) ? 1u : 0u;
		}
		simNote("%s (%.1f s): HDU %u LDU1 %u LDU2 %u TDULC %u TDU %u, NAC %03X, LC ok %u bad %u, tg %u src %u, voice %u (FEC gave up %u), lost %u",
			files[i], n / 8000.0, rb.units[P25_DUID_HDU], rb.units[P25_DUID_LDU1], rb.units[P25_DUID_LDU2], rb.units[P25_DUID_TDULC],
			rb.units[P25_DUID_TDU], rb.lastNac, rb.lcOk, rb.lcBad, rb.lc.tgid, rb.lc.src, rb.nFrames, bad, rb.lost);
		if (i == 1)
		{
			// A real call off air, two overs: what the receive chain got from it on 9 Dec must not get worse
			uint32_t ldus = rb.units[P25_DUID_LDU1] + rb.units[P25_DUID_LDU2];

			CHECK((ldus >= 16u) && (rb.lc.tgid == 10200u) && (bad == 0u), "the radio's own capture (cap2): 16 LDUs, TG 10200, no voice frame lost",
			      "LDU %u tg %u gave up %u", ldus, rb.lc.tgid, bad);
		}
		free(s);
	}
}

int main(void)
{
	simBegin("p25");
	simSeed(25);
	testClean();
	testNoise();
	testChannelFaults();
	testLateEntry();
	testNac();
	testCaptures();
	return simEnd();
}
