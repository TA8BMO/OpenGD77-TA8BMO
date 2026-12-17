// TA8BMO simulation: System Fusion (C4FM, DN = V/D mode 2) end to end with the radio's own rfYsf.c on both sides.
// The frames are built as p25RxTest.c's transmitter builds them (ytxSyncFich / ytxHeadTail / ytxVoice): a header, the
// communications frames with five AMBE+2 voice channels and the callsign data each, a terminator. They go through the
// C4FM channel (sim_c4fm) into the soft modem and the framer with the YSF mode table the radio uses, and each frame's
// FICH, callsigns and voice bits are compared with what was sent.
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "sim_common.h"
#include "sim_c4fm.h"
#include "main.h"
#include "functions/rfAirSoftmodem.h"
#include "functions/rfAirFramer.h"
#include "functions/rfAirSyms.h"
#include "functions/rfYsf.h"
#include "functions/rfP25.h"

#define MAX_YFRAMES 256
#define CALLSIGN    "TA8BMO    "
#define DGID        5u

// ---------------------------------------------------------------------------------------------------------------------
// The receiver. The mode table is p25RxTest.c's ysf_air_mode (static there): keep the two the same.
// ---------------------------------------------------------------------------------------------------------------------
static void yRxFrame(const air_frame_t *f, void *ctx);
static void yRxLost(void *ctx);

static const air_mode_t ysf_air_mode = {
	.name = "YSF",
	.profile = {
		.sym_rate = 4800,
		.levels = 4,
		.shape = AIR_SHAPE_C4FM,
		.shape_param = 20,
		.dev_outer_hz = 2700,
		.timing = AIR_TIMING_CONTINUOUS,
		.bw = 0,
		.sync_every_syms = 0,
		.sync_any_syms = YSF_FRAME_SYMS,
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
	.rx_frame = yRxFrame,
	.rx_lost = yRxLost,
};

typedef struct
{
	uint8_t fi, fn, dgid;
	bool fichOk;
	bool csdOk;
	uint8_t csd[20];
	bool dchOk;
	uint8_t dch[10];
	uint8_t ambe[YSF_VCH_PER_FRAME][YSF_AMBE_BYTES];
	uint8_t vchErrs[YSF_VCH_PER_FRAME];
	uint8_t imbe[YSF_VCH_PER_FRAME][P25_IMBE_BYTES];   // VW
	uint8_t vwFirst;
} yFrame_t;

static struct
{
	air_softmodem_t sm;
	air_framer_t fr;
	uint8_t hard[(YSF_FRAME_SYMS + 3) / 4];
	int8_t soft[YSF_FRAME_SYMS];
	uint32_t n, lost, fichBad;
	yFrame_t f[MAX_YFRAMES];
} yr;

static void yRxFrame(const air_frame_t *f, void *ctx)
{
	ysf_fich_t fich;
	yFrame_t *y;

	(void) ctx;
	if ((f->offset != 0u) || (f->nsyms < YSF_FRAME_SYMS) || (yr.n >= MAX_YFRAMES))
	{
		return;
	}
	y = &yr.f[yr.n++];
	memset(y, 0, sizeof(*y));
	y->fichOk = ysf_fich_decode(f->hard, &fich);
	if (!y->fichOk)
	{
		yr.fichBad++;
		return;
	}
	y->fi = fich.fi;
	y->fn = fich.fn;
	y->dgid = fich.dgid;
	if ((fich.fi == YSF_FI_HEADER) || (fich.fi == YSF_FI_TERMINATOR))
	{
		y->csdOk = ysf_csd_decode(f->hard, 0, y->csd);
	}
	else if ((fich.fi == YSF_FI_COMMS) && (fich.dt == YSF_DT_VD2))
	{
		y->dchOk = ysf_vd2_dch_decode(f->hard, y->dch);
		for (uint8_t k = 0; k < YSF_VCH_PER_FRAME; k++)
		{
			y->vchErrs[k] = ysf_vd2_vch_decode(f->hard, k, y->ambe[k]);
		}
	}
	else if ((fich.fi == YSF_FI_COMMS) && (fich.dt == YSF_DT_VOICE_FR))
	{
		y->vwFirst = YSF_VW_FIRST_VCH(&fich);
		for (uint8_t k = y->vwFirst; k < YSF_VCH_PER_FRAME; k++)
		{
			y->vchErrs[k] = (uint8_t) p25_voice_code_get(&f->hard[YSF_VW_VCH_AT(k)], y->imbe[k]);
		}
	}
}

static void yRxLost(void *ctx)
{
	(void) ctx;
	yr.lost++;
}

static void yRxChunk(const air_chunk_t *c, void *ctx)
{
	(void) ctx;
	air_framer_rx(&yr.fr, c);
}

// ---------------------------------------------------------------------------------------------------------------------
// The transmitter, as ytxSyncFich / ytxHeadTail / ytxVoice
// ---------------------------------------------------------------------------------------------------------------------
static uint8_t txAmbe[MAX_YFRAMES][YSF_VCH_PER_FRAME][YSF_AMBE_BYTES];
static uint32_t txComms;

static void yFich(uint8_t *fr, uint8_t fi, uint8_t fn)
{
	ysf_fich_t f;

	memset(&f, 0, sizeof(f));
	f.fi = fi;
	f.cs = 2u;
	f.fn = fn;
	f.ft = YSF_TX_FT;
	f.dt = YSF_DT_VD2;
	f.dgid = DGID;
	ysf_sync_put(fr);
	ysf_fich_encode(fr, &f);
}

static void yHeadTail(simSyms_t *air, uint8_t fi)
{
	uint8_t fr[YSF_FRAME_BYTES];
	uint8_t csd1[20], blank[20];

	memset(fr, 0, sizeof(fr));
	memset(csd1, '*', 10);
	memcpy(csd1 + 10, CALLSIGN, 10);
	memset(blank, ' ', sizeof(blank));
	yFich(fr, fi, 0u);
	ysf_csd_encode(fr, 0u, csd1);
	ysf_csd_encode(fr, 1u, blank);
	simSymsCopy(air, fr, 0, YSF_FRAME_SYMS);
}

static void yMakeCall(simSyms_t *air, uint32_t nComms)
{
	simSymsIdle(air, 480, 0x77);
	yHeadTail(air, YSF_FI_HEADER);
	for (txComms = 0; txComms < nComms; txComms++)
	{
		uint8_t fr[YSF_FRAME_BYTES];
		uint8_t dch[10];
		uint8_t fn = (uint8_t)(txComms % (YSF_TX_FT + 1u));

		memset(fr, 0, sizeof(fr));
		for (uint8_t k = 0; k < YSF_VCH_PER_FRAME; k++)
		{
			uint8_t *a = txAmbe[txComms][k];

			for (int b = 0; b < YSF_AMBE_BYTES; b++)
			{
				a[b] = (uint8_t) simRand();
			}
			a[6] &= 0x80u;   // 49 bits
			ysf_vd2_vch_encode(fr, k, a);
		}
		if (fn == 0u)
		{
			memset(dch, '*', sizeof(dch));
		}
		else if (fn == 1u)
		{
			memcpy(dch, CALLSIGN, sizeof(dch));
		}
		else if (fn == 5u)
		{
			memcpy(dch, YSF_TX_REM34, sizeof(dch));
		}
		else if (fn == 6u)
		{
			static const uint8_t dt1[10] = YSF_TX_DT1;

			memcpy(dch, dt1, sizeof(dch));
		}
		else
		{
			memset(dch, ' ', sizeof(dch));
		}
		yFich(fr, YSF_FI_COMMS, fn);
		ysf_vd2_dch_encode(fr, dch);
		simSymsCopy(air, fr, 0, YSF_FRAME_SYMS);
	}
	yHeadTail(air, YSF_FI_TERMINATOR);
	simSymsIdle(air, 480, 0x77);
}

typedef struct
{
	uint32_t header, term, comms, fichBad, vchExact, vchTotal, dgidOk, callOk, csdOk;
} yScore_t;

static yScore_t yRun(const simC4fm_t *ch, uint32_t nComms, const char *wav)
{
	simSyms_t air = { 0 };
	uint32_t n = 0;
	yScore_t s;

	yMakeCall(&air, nComms);
	int16_t *pcm = simC4fmModulate(ch, air.p, air.n, &n);

	memset(&yr, 0, sizeof(yr));
	air_framer_init(&yr.fr, &ysf_air_mode, NULL, yr.hard, yr.soft, YSF_FRAME_SYMS);
	air_softmodem_rx_open(&yr.sm, &ysf_air_mode.profile, 8000, 0, yRxChunk, NULL);
	for (uint32_t k = 0; k < n; k += 256)
	{
		uint32_t m = ((n - k) < 256) ? (n - k) : 256;

		air_softmodem_rx(&yr.sm, pcm + k, (uint16_t) m, k * 125u);
	}
	if (wav != NULL)
	{
		simWavWrite(simOutPath(wav), pcm, n, 8000);
	}
	free(pcm);
	simSymsFree(&air);

	memset(&s, 0, sizeof(s));
	s.fichBad = yr.fichBad;
	s.vchTotal = nComms * YSF_VCH_PER_FRAME;
	uint32_t ci = 0;   // the communications frame expected next: frames are matched by order and frame number

	for (uint32_t i = 0; i < yr.n; i++)
	{
		yFrame_t *y = &yr.f[i];

		if (!y->fichOk)
		{
			ci++;   // most likely a communications frame whose FICH was hit
			continue;
		}
		s.dgidOk += (y->dgid == DGID);
		if (y->fi == YSF_FI_HEADER)
		{
			s.header++;
			s.csdOk += (y->csdOk && (memcmp(y->csd + 10, CALLSIGN, 10) == 0));
		}
		else if (y->fi == YSF_FI_TERMINATOR)
		{
			s.term++;
			s.csdOk += (y->csdOk && (memcmp(y->csd + 10, CALLSIGN, 10) == 0));
		}
		else if (y->fi == YSF_FI_COMMS)
		{
			while ((ci < nComms) && ((ci % (YSF_TX_FT + 1u)) != y->fn))
			{
				ci++;
			}
			if (ci >= nComms)
			{
				continue;
			}
			s.comms++;
			if ((y->fn == 1u) && y->dchOk && (memcmp(y->dch, CALLSIGN, 10) == 0))
			{
				s.callOk++;
			}
			for (uint8_t k = 0; k < YSF_VCH_PER_FRAME; k++)
			{
				s.vchExact += (memcmp(y->ambe[k], txAmbe[ci][k], YSF_AMBE_BYTES) == 0);
			}
			ci++;
		}
	}
	return s;
}

static void testClean(void)
{
	simC4fm_t ch;

	simC4fmDefaults(&ch);
	yScore_t s = yRun(&ch, 40, "ysf_air_clean.wav");

	simNote("clean: frames %u (header %u, comms %u/40, terminator %u), FICH bad %u, voice channels exact %u/%u", yr.n, s.header, s.comms, s.term,
		s.fichBad, s.vchExact, s.vchTotal);
	CHECK(s.header == 1, "the header is received", "%u", s.header);
	CHECK(s.comms == 40, "every communications frame is received", "%u/40", s.comms);
	CHECK(s.term == 1, "the terminator is received", "%u", s.term);
	CHECK(s.csdOk == 2, "header and terminator carry the callsign (CSD1)", "%u/2", s.csdOk);
	CHECK(s.callOk == 6, "the callsign in the DN data channel (frame number 1 of each 7)", "%u/6", s.callOk);
	CHECK(s.dgidOk == (s.header + s.comms + s.term), "DG-ID 5 in every FICH", "%u", s.dgidOk);
	CHECK(s.vchExact == s.vchTotal, "every AMBE+2 voice channel bit-exact", "%u/%u", s.vchExact, s.vchTotal);
}

static void testNoise(void)
{
	static const float noise[] = { 400.0f, 800.0f, 1100.0f, 1400.0f, 1700.0f };

	for (unsigned i = 0; i < sizeof(noise) / sizeof(noise[0]); i++)
	{
		simC4fm_t ch;

		simC4fmDefaults(&ch);
		ch.noise = noise[i];
		yScore_t s = yRun(&ch, 40, NULL);
		float snr = 20.0f * log10f((ch.outer * 0.745f) / ch.noise);

		simNote("noise %4.0f (SNR %4.1f dB): comms %2u/40, FICH bad %2u, voice channels exact %3u/%u, lost %u", ch.noise, snr, s.comms, s.fichBad,
			s.vchExact, s.vchTotal, yr.lost);
		if (i == 0)
		{
			CHECK(s.vchExact == s.vchTotal, "SNR 21 dB: every voice channel exact", "%u/%u", s.vchExact, s.vchTotal);
		}
		// DN protects only 27 of the 49 voice bits (three times over); the other 22 take the channel's errors as they
		// come, so fewer channels are exact than P25's at the same SNR. The limit is a little under today's (9 Dec).
		if (i == 1)
		{
			CHECK(s.vchExact >= ((s.vchTotal * 85u) / 100u), "SNR 15 dB: at least 85% of voice channels exact", "%u/%u", s.vchExact, s.vchTotal);
		}
		if (i == 2)
		{
			CHECK(s.comms == 40u, "SNR 12 dB: every frame still found (FICH)", "%u/40", s.comms);
		}
	}
}

static void testFaults(void)
{
	static const struct { float dc, ppm; const char *what; } cases[] = {
		{ 900.0f, 0.0f, "DC offset +15%" },
		{ 0.0f, 150.0f, "transmitter clock +150 ppm" },
		{ 0.0f, -150.0f, "transmitter clock -150 ppm" },
	};

	for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
	{
		simC4fm_t ch;

		simC4fmDefaults(&ch);
		ch.dc = cases[i].dc;
		ch.clockPpm = cases[i].ppm;
		yScore_t s = yRun(&ch, 40, NULL);

		CHECK(s.vchExact >= ((s.vchTotal * 97u) / 100u), cases[i].what, "voice channels exact %u/%u", s.vchExact, s.vchTotal);
	}
}

// VW (voice full rate): P25's voice code words, five in a frame, the first frame's first three places callsign data.
// Their bits were compared with MMDVM's own code as well (CAMBEFEC::regenerateIMBE: unchanged, no errors)
static void testVw(float noise)
{
	enum { FRAMES = 60 };
	static uint8_t tx[FRAMES][YSF_VCH_PER_FRAME][P25_IMBE_BYTES];
	simSyms_t air = { 0 };
	simC4fm_t ch;
	uint32_t n = 0, exact = 0, total = 0, comms = 0;

	simSymsIdle(&air, 480, 0x77);
	yHeadTail(&air, YSF_FI_HEADER);
	for (uint32_t i = 0; i < FRAMES; i++)
	{
		uint8_t fr[YSF_FRAME_BYTES];
		ysf_fich_t f;

		memset(fr, 0, sizeof(fr));
		memset(&f, 0, sizeof(f));
		f.fi = YSF_FI_COMMS;
		f.cs = 2u;
		f.fn = ((i == 0u) ? 0u : 1u);
		f.ft = 1u;
		f.dt = YSF_DT_VOICE_FR;
		ysf_sync_put(fr);
		ysf_fich_encode(fr, &f);
		for (uint8_t k = YSF_VW_FIRST_VCH(&f); k < YSF_VCH_PER_FRAME; k++)
		{
			for (int b = 0; b < P25_IMBE_BYTES; b++)
			{
				tx[i][k][b] = (uint8_t) simRand();
			}
			p25_voice_code_put(&fr[YSF_VW_VCH_AT(k)], tx[i][k]);
			total++;
		}
		simSymsCopy(&air, fr, 0, YSF_FRAME_SYMS);
	}
	yHeadTail(&air, YSF_FI_TERMINATOR);
	simSymsIdle(&air, 480, 0x77);

	simC4fmDefaults(&ch);
	ch.noise = noise;
	int16_t *pcm = simC4fmModulate(&ch, air.p, air.n, &n);

	memset(&yr, 0, sizeof(yr));
	air_framer_init(&yr.fr, &ysf_air_mode, NULL, yr.hard, yr.soft, YSF_FRAME_SYMS);
	air_softmodem_rx_open(&yr.sm, &ysf_air_mode.profile, 8000, 0, yRxChunk, NULL);
	for (uint32_t k = 0; k < n; k += 256)
	{
		air_softmodem_rx(&yr.sm, pcm + k, (uint16_t)(((n - k) < 256) ? (n - k) : 256), k * 125u);
	}
	free(pcm);
	simSymsFree(&air);

	for (uint32_t i = 0; i < yr.n; i++)
	{
		yFrame_t *y = &yr.f[i];

		if (!y->fichOk || (y->fi != YSF_FI_COMMS) || (i < 1u) || (i > FRAMES))
		{
			continue;
		}
		comms++;
		for (uint8_t k = y->vwFirst; k < YSF_VCH_PER_FRAME; k++)
		{
			exact += (memcmp(y->imbe[k], tx[i - 1u][k], P25_IMBE_BYTES) == 0);
		}
	}
	simNote("VW, noise %.0f: frames %u/%u, voice frames exact %u/%u", noise, comms, (unsigned) FRAMES, exact, total);
	CHECK(comms == FRAMES, "VW: every communications frame is received", "%u/%u", comms, (unsigned) FRAMES);
	CHECK(exact >= ((noise == 0.0f) ? total : ((total * 95u) / 100u)), "VW: the voice frames are exact", "%u/%u", exact, total);
}

int main(void)
{
	simBegin("ysf");
	simSeed(77);
	testClean();
	testNoise();
	testFaults();
	testVw(0.0f);
	testVw(400.0f);
	return simEnd();
}
