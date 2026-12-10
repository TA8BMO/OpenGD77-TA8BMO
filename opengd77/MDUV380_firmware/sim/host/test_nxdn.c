// TA8BMO simulation: NXDN48 end to end with the radio's own rfNxdn.c on both sides.
//   vectors   a header and a voice frame from rfNxdn.c against the same frames built by an independent model of MMDVM's
//             tables (literal interleave and puncture lists; the hex below)
//   decode    every field back out of them, and the codes' corrections (bit errors put in)
//   air       a call (header, voice frames with the VCALL superframe, the end) through the C4FM channel at 2400
//             symbols/s into the soft modem and the framer with the NXDN mode table the radio uses (p25RxTest.c's)
//   doubled   the same call as the radio sends it: each symbol twice on the HR-C6000's 4800 symbol/s DMR transmitter
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "sim_common.h"
#include "sim_c4fm.h"
#include "main.h"
#include "functions/rfAirSoftmodem.h"
#include "functions/rfAirFramer.h"
#include "functions/rfAirSyms.h"
#include "functions/rfNxdn.h"

#define MAX_FRAMES 256
#define SRC_ID     12345u
#define DST_TG     65000u
#define RAN        1u
#define OUTER_NXDN (6000.0f * 1050.0f / 2700.0f)   // the YSF tests' level at 2700 Hz, scaled to NXDN's 1050 Hz

static const char *HDR_HEX = "CDF59DD7D63C2B42E2A8A2A1CA30232B8B68AAC2F220A26EF60A2246CBEB483801A12160824ADA08A264F488026E49C1";
static const char *VOX_HEX = "CDF59D5DFCFA0A6E8A2356E8931331199B31BBB3932A00A8882A0AAA0A0A333931B1131BB119996466C4ECCE4CE4EE46";

static void hex(const char *s, uint8_t *out)
{
	for (int i = 0; i < NXDN_FRAME_BYTES; i++)
	{
		unsigned v;

		sscanf(&s[2 * i], "%2x", &v);
		out[i] = (uint8_t) v;
	}
}

static void callL3(uint8_t *l3, uint8_t type)
{
	nxdn_call_t c = { type, true, SRC_ID, DST_TG };

	nxdn_call_build(l3, &c);
}

static void testVectors(void)
{
	uint8_t want[NXDN_FRAME_BYTES], fr[NXDN_FRAME_BYTES], l3[NXDN_L3_BYTES];

	callL3(l3, NXDN_MSG_VCALL);
	hex(HDR_HEX, want);
	nxdn_build_control(fr, RAN, l3);
	CHECK(memcmp(fr, want, sizeof(fr)) == 0, "header frame as MMDVM's tables build it", "%s", "");

	hex(VOX_HEX, want);
	memset(fr, 0, sizeof(fr));
	for (uint8_t k = 0; k < 4u; k++)
	{
		uint8_t v[NXDN_VCH_BYTES];

		memset(v, 0x11 * (k + 1), sizeof(v));
		nxdn_vch_put(fr, k, v);
	}
	nxdn_build_voice(fr, RAN, NXDN_SR_1_4, l3);
	CHECK(memcmp(fr, want, sizeof(fr)) == 0, "voice frame (SACCH 1/4 of the VCALL) as MMDVM's tables build it", "%s", "");
}

static void flipBit(uint8_t *fr, uint16_t i)
{
	fr[i >> 3] ^= (uint8_t)(0x80u >> (i & 7u));
}

static void testDecode(void)
{
	uint8_t fr[NXDN_FRAME_BYTES], l3[NXDN_L3_BYTES], got[NXDN_L3_BYTES];
	nxdn_lich_t l;
	nxdn_sacch_t s;
	nxdn_call_t c;

	callL3(l3, NXDN_MSG_VCALL);
	nxdn_build_control(fr, RAN, l3);
	CHECK(nxdn_head_ok(fr), "the header's head (sync word, LICH) passes the framer's check", "%s", "");
	nxdn_scramble(fr);
	bool ok = nxdn_lich_decode(fr, &l);

	CHECK(ok && (l.rfct == NXDN_RFCT_RDCH) && (l.usc == NXDN_USC_SACCH_NS) && (l.opt == NXDN_OPT_FACCH) && (l.dir == NXDN_DIR_INBOUND),
		"header LICH: RDCH, SACCH not superframe, FACCH both halves, inbound", "rfct %u usc %u opt %u dir %u", l.rfct, l.usc, l.opt, l.dir);
	ok = nxdn_sacch_decode(fr, &s);
	CHECK(ok && (s.ran == RAN) && (s.sr == NXDN_SR_SINGLE) && (s.data[0] == NXDN_MSG_IDLE), "header SACCH: RAN 1, idle", "ran %u sr %u", s.ran, s.sr);
	for (uint8_t h = 0; h < 2u; h++)
	{
		ok = nxdn_facch1_decode(fr, h, got) && nxdn_call_parse(got, &c);
		CHECK(ok && (c.type == NXDN_MSG_VCALL) && c.group && (c.src == SRC_ID) && (c.dst == DST_TG), h ? "FACCH1 half 2: VCALL 12345 -> TG 65000" :
			"FACCH1 half 1: VCALL 12345 -> TG 65000", "type %u src %u dst %u", c.type, c.src, c.dst);
	}

	// The codes correct: 6 bits wrong in each FACCH1 half, spread out, and 3 in the SACCH
	for (uint16_t k = 0; k < 6u; k++)
	{
		flipBit(fr, (uint16_t)(96u + 5u + (k * 23u)));
		flipBit(fr, (uint16_t)(240u + 11u + (k * 23u)));
	}
	flipBit(fr, 40u);
	flipBit(fr, 60u);
	flipBit(fr, 85u);
	ok = nxdn_facch1_decode(fr, 0, got) && nxdn_call_parse(got, &c) && (c.src == SRC_ID) && (c.dst == DST_TG);
	CHECK(ok, "FACCH1 with 6 bit errors still decodes", "%s", "");
	ok = nxdn_facch1_decode(fr, 1, got) && nxdn_call_parse(got, &c) && (c.src == SRC_ID) && (c.dst == DST_TG);
	CHECK(ok, "FACCH1 (second half) with 6 bit errors still decodes", "%s", "");
	ok = nxdn_sacch_decode(fr, &s) && (s.ran == RAN);
	CHECK(ok, "SACCH with 3 bit errors still decodes", "%s", "");

	// A burst no code takes: the CRC says no (not a wrong call)
	for (uint16_t k = 0; k < 40u; k++)
	{
		flipBit(fr, (uint16_t)(100u + k));
	}
	ok = nxdn_facch1_decode(fr, 0, got);
	CHECK(!ok, "FACCH1 under a 40 bit burst: refused by its CRC", "%s", "");

	// The superframe: four voice frames' SACCHs give the VCALL back
	uint8_t sf[NXDN_L3_BYTES];
	uint8_t mask = 0;

	memset(sf, 0, sizeof(sf));
	for (int sr = NXDN_SR_1_4; sr >= 0; sr--)
	{
		memset(fr, 0, sizeof(fr));
		nxdn_build_voice(fr, RAN, (uint8_t) sr, l3);
		nxdn_scramble(fr);
		if (nxdn_lich_decode(fr, &l) && (l.usc == NXDN_USC_SACCH_SS) && (l.opt == NXDN_OPT_NONE) && nxdn_sacch_decode(fr, &s) && (s.sr == sr))
		{
			nxdn_sf_put(sf, s.sr, s.data);
			mask |= (uint8_t)(1u << (3 - sr));
		}
	}
	ok = (mask == 0x0Fu) && nxdn_call_parse(sf, &c) && (c.type == NXDN_MSG_VCALL) && (c.src == SRC_ID) && (c.dst == DST_TG);
	CHECK(ok, "the VCALL from a superframe's four SACCHs (late entry)", "mask %X src %u dst %u", mask, c.src, c.dst);
}

// ---------------------------------------------------------------------------------------------------------------------
// The receiver: the mode table is p25RxTest.c's nxdn_air_mode (static there): keep the two the same
// ---------------------------------------------------------------------------------------------------------------------
static uint16_t nHead(const air_frame_t *f, void *ctx);
static void nRxFrame(const air_frame_t *f, void *ctx);
static void nRxLost(void *ctx);

static const air_mode_t nxdn_air_mode = {
	.name = "NXDN",
	.profile = {
		.sym_rate = 2400,
		.levels = 4,
		.shape = AIR_SHAPE_C4FM,
		.shape_param = 20,
		.dev_outer_hz = 1050,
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
	.lost_frames = 3,
	.head = nHead,
	.rx_frame = nRxFrame,
	.rx_lost = nRxLost,
};

typedef struct
{
	bool lichOk;
	uint8_t usc, opt;
	bool sacchOk;
	uint8_t sr, ran;
	uint8_t sacch[3];
	bool facchOk;
	nxdn_call_t call;
	uint8_t vch[NXDN_VCH_PER_FRAME][NXDN_VCH_BYTES];
} nFrame_t;

static struct
{
	air_softmodem_t sm;
	air_framer_t fr;
	uint8_t hard[NXDN_FRAME_BYTES];
	int8_t soft[NXDN_FRAME_SYMS];
	uint32_t n, lost, heads, headNo;
	nxdn_lich_t last;
	bool haveLast;
	nFrame_t f[MAX_FRAMES];
} nr;

// As the radio's: a sync is taken when the LICH behind it is one a voice call has; once the lock is confirmed every
// frame is (a LICH hit by noise must not lose the call)
static uint16_t nHead(const air_frame_t *f, void *ctx)
{
	(void) ctx;
	nr.heads++;
	if (nr.fr.confirmed || nxdn_head_ok(f->hard))
	{
		return NXDN_FRAME_SYMS;
	}
	nr.headNo++;
	return 0;
}

static void nRxFrame(const air_frame_t *f, void *ctx)
{
	uint8_t fr[NXDN_FRAME_BYTES];
	nxdn_lich_t l;
	nxdn_sacch_t s;
	nFrame_t *y;

	(void) ctx;
	if ((f->offset != 0u) || (f->nsyms < NXDN_FRAME_SYMS) || (nr.n >= MAX_FRAMES))
	{
		return;
	}
	y = &nr.f[nr.n++];
	memset(y, 0, sizeof(*y));
	memcpy(fr, f->hard, sizeof(fr));
	nxdn_scramble(fr);
	if (nxdn_lich_decode(fr, &l))
	{
		nr.last = l;
		nr.haveLast = true;
		y->lichOk = true;
	}
	else if (nr.haveLast)
	{
		l = nr.last;
	}
	else
	{
		return;
	}
	y->usc = l.usc;
	y->opt = l.opt;
	y->sacchOk = nxdn_sacch_decode(fr, &s);
	if (y->sacchOk)
	{
		y->sr = s.sr;
		y->ran = s.ran;
		memcpy(y->sacch, s.data, 3);
	}
	if (l.usc == NXDN_USC_SACCH_NS)
	{
		uint8_t l3[NXDN_L3_BYTES];

		y->facchOk = (nxdn_facch1_decode(fr, 0, l3) || nxdn_facch1_decode(fr, 1, l3)) && nxdn_call_parse(l3, &y->call);
	}
	else if ((l.usc == NXDN_USC_SACCH_SS) && (l.opt == NXDN_OPT_NONE))
	{
		for (uint8_t k = 0; k < NXDN_VCH_PER_FRAME; k++)
		{
			nxdn_vch_get(fr, k, y->vch[k]);
		}
	}
}

static void nRxLost(void *ctx)
{
	(void) ctx;
	nr.lost++;
}

static void nRxChunk(const air_chunk_t *c, void *ctx)
{
	(void) ctx;
	air_framer_rx(&nr.fr, c);
}

// ---------------------------------------------------------------------------------------------------------------------
// The transmitter, as p25RxTest.c's ntx: header, voice frames (SACCH 1/4 .. 4/4 of the VCALL in turn), the end
// ---------------------------------------------------------------------------------------------------------------------
static uint8_t txVch[MAX_FRAMES][NXDN_VCH_PER_FRAME][NXDN_VCH_BYTES];

static void putFrame(simSyms_t *air, const uint8_t *fr, bool doubled)
{
	for (uint32_t i = 0; i < NXDN_FRAME_SYMS; i++)
	{
		uint8_t d = air_sym_get(fr + (i >> 2), (uint16_t)(i & 3u));

		simSymsPut(air, d);
		if (doubled)
		{
			simSymsPut(air, d);
		}
	}
}

static void makeCall(simSyms_t *air, uint32_t nVoice, bool doubled)
{
	uint8_t l3[NXDN_L3_BYTES], fr[NXDN_FRAME_BYTES];
	uint8_t sr = NXDN_SR_1_4;

	simSymsIdle(air, doubled ? 960 : 480, 0x77);
	callL3(l3, NXDN_MSG_VCALL);
	nxdn_build_control(fr, RAN, l3);
	putFrame(air, fr, doubled);
	for (uint32_t v = 0; v < nVoice; v++)
	{
		memset(fr, 0, sizeof(fr));
		for (uint8_t k = 0; k < NXDN_VCH_PER_FRAME; k++)
		{
			for (int b = 0; b < NXDN_VCH_BYTES; b++)
			{
				txVch[v][k][b] = (uint8_t) simRand();
			}
			nxdn_vch_put(fr, k, txVch[v][k]);
		}
		nxdn_build_voice(fr, RAN, sr, l3);
		sr = (uint8_t)((sr == NXDN_SR_4_4) ? NXDN_SR_1_4 : (sr - 1u));
		putFrame(air, fr, doubled);
	}
	callL3(l3, NXDN_MSG_TX_REL);
	nxdn_build_control(fr, RAN, l3);
	putFrame(air, fr, doubled);
	simSymsIdle(air, doubled ? 960 : 480, 0x77);
}

typedef struct
{
	uint32_t header, voice, end, sacchOk, vchExact, vchTotal, vchBitErrs, superOk;
} nScore_t;

static nScore_t nRun(const simC4fm_t *ch, uint32_t nVoice, bool doubled, const char *wav)
{
	simSyms_t air = { 0 };
	uint32_t n = 0;
	nScore_t s;

	makeCall(&air, nVoice, doubled);
	int16_t *pcm = simC4fmModulate(ch, air.p, air.n, &n);

	memset(&nr, 0, sizeof(nr));
	air_framer_init(&nr.fr, &nxdn_air_mode, NULL, nr.hard, nr.soft, NXDN_FRAME_SYMS);
	air_softmodem_rx_open(&nr.sm, &nxdn_air_mode.profile, 8000, 0, nRxChunk, NULL);
	for (uint32_t k = 0; k < n; k += 256)
	{
		uint32_t m = ((n - k) < 256) ? (n - k) : 256;

		air_softmodem_rx(&nr.sm, pcm + k, (uint16_t) m, k * 125u);
	}
	if (wav != NULL)
	{
		simWavWrite(simOutPath(wav), pcm, n, 8000);
	}
	free(pcm);
	simSymsFree(&air);

	memset(&s, 0, sizeof(s));
	s.vchTotal = nVoice * NXDN_VCH_PER_FRAME;

	// Frames by order: the first header is frame 0 of the call, the voice frames follow it one by one
	int32_t base = -1;
	uint8_t sf[NXDN_L3_BYTES];
	uint8_t mask = 0;

	memset(sf, 0, sizeof(sf));
	for (uint32_t i = 0; i < nr.n; i++)
	{
		nFrame_t *y = &nr.f[i];

		if ((base < 0) && y->facchOk && (y->call.type == NXDN_MSG_VCALL))
		{
			base = (int32_t) i;
		}
	}
	for (uint32_t i = 0; i < nr.n; i++)
	{
		nFrame_t *y = &nr.f[i];
		int32_t v = (base < 0) ? -1 : ((int32_t) i - base - 1);

		s.sacchOk += (y->sacchOk && (y->ran == RAN));
		if (y->usc == NXDN_USC_SACCH_NS)
		{
			if (y->facchOk && (y->call.src == SRC_ID) && (y->call.dst == DST_TG) && y->call.group)
			{
				s.header += (y->call.type == NXDN_MSG_VCALL);
				s.end += (y->call.type == NXDN_MSG_TX_REL);
			}
		}
		else if ((y->usc == NXDN_USC_SACCH_SS) && (v >= 0) && ((uint32_t) v < nVoice))
		{
			s.voice++;
			for (uint8_t k = 0; k < NXDN_VCH_PER_FRAME; k++)
			{
				s.vchExact += (memcmp(y->vch[k], txVch[v][k], NXDN_VCH_BYTES) == 0);
				for (int b = 0; b < NXDN_VCH_BYTES; b++)
				{
					s.vchBitErrs += (uint32_t) __builtin_popcount((unsigned)(y->vch[k][b] ^ txVch[v][k][b]));
				}
			}
			if (y->sacchOk)
			{
				nxdn_call_t c;

				if (y->sr == NXDN_SR_1_4)
				{
					memset(sf, 0, sizeof(sf));
					mask = 0;
				}
				nxdn_sf_put(sf, y->sr, y->sacch);
				mask |= (uint8_t)(1u << (3u - y->sr));
				if ((y->sr == NXDN_SR_4_4) && (mask == 0x0Fu) && nxdn_call_parse(sf, &c) && (c.src == SRC_ID) && (c.dst == DST_TG))
				{
					s.superOk++;
				}
			}
		}
	}
	return s;
}

static void testAirClean(void)
{
	simC4fm_t ch;

	simC4fmDefaults(&ch);
	ch.symRate = 2400.0f;
	ch.outer = OUTER_NXDN;
	nScore_t s = nRun(&ch, 40, false, "nxdn_air_clean.wav");

	simNote("clean: frames %u (header %u, voice %u/40, end %u), SACCH ok %u, voice channels exact %u/%u, head checks %u (refused %u), lost %u",
		nr.n, s.header, s.voice, s.end, s.sacchOk, s.vchExact, s.vchTotal, nr.heads, nr.headNo, nr.lost);
	CHECK(s.header == 1, "the header (VCALL) is received", "%u", s.header);
	CHECK(s.voice == 40, "every voice frame is received", "%u/40", s.voice);
	CHECK(s.end == 1, "the end (TX_REL) is received", "%u", s.end);
	CHECK(s.vchExact == s.vchTotal, "every AMBE+2 voice channel bit-exact", "%u/%u", s.vchExact, s.vchTotal);
	CHECK(s.superOk == 10, "the VCALL from each superframe (late entry)", "%u/10", s.superOk);
}

static void testAirNoise(void)
{
	static const float noise[] = { 150.0f, 300.0f, 450.0f, 600.0f, 750.0f };

	for (unsigned i = 0; i < sizeof(noise) / sizeof(noise[0]); i++)
	{
		simC4fm_t ch;

		simC4fmDefaults(&ch);
		ch.symRate = 2400.0f;
		ch.outer = OUTER_NXDN;
		ch.noise = noise[i];
		nScore_t s = nRun(&ch, 40, false, NULL);
		float snr = 20.0f * log10f((ch.outer * 0.745f) / ch.noise);

		simNote("noise %3.0f (SNR %4.1f dB): voice %2u/40, header %u, end %u, superframes %2u/10, voice channels exact %3u/%u, voice BER %.4f, lost %u",
			ch.noise, snr, s.voice, s.header, s.end, s.superOk, s.vchExact, s.vchTotal, (double) s.vchBitErrs / (double)(s.vchTotal * 72u), nr.lost);
		if (i == 0)
		{
			CHECK((s.voice == 40u) && (s.vchExact == s.vchTotal), "SNR 21 dB: every voice frame and channel exact", "voice %u, exact %u/%u", s.voice,
				s.vchExact, s.vchTotal);
		}
		if (i == 1)
		{
			CHECK((s.voice == 40u) && (s.header == 1u) && (s.end == 1u), "SNR 15 dB: every frame found, header and end decoded", "voice %u header %u end %u",
				s.voice, s.header, s.end);
		}
	}
}

static void testAirFaults(void)
{
	static const struct { float dc, ppm; const char *what; } cases[] = {
		{ 350.0f, 0.0f, "DC offset +15%" },
		{ 0.0f, 150.0f, "transmitter clock +150 ppm" },
		{ 0.0f, -150.0f, "transmitter clock -150 ppm" },
	};

	for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
	{
		simC4fm_t ch;

		simC4fmDefaults(&ch);
		ch.symRate = 2400.0f;
		ch.outer = OUTER_NXDN;
		ch.dc = cases[i].dc;
		ch.clockPpm = cases[i].ppm;
		nScore_t s = nRun(&ch, 40, false, NULL);

		CHECK((s.voice == 40u) && (s.vchExact >= ((s.vchTotal * 97u) / 100u)), cases[i].what, "voice %u, exact %u/%u", s.voice, s.vchExact, s.vchTotal);
	}
}

// The radio's transmitter: the DMR modulator at 4800 symbols/s, each NXDN symbol twice. Its pulse is the DMR filter's,
// not NXDN's: the receiver here (as an NXDN radio's) integrates over the 2400 symbol/s symbol
static void testDoubled(void)
{
	simC4fm_t ch;

	simC4fmDefaults(&ch);
	ch.symRate = 4800.0f;
	ch.plainRc = true;
	ch.outer = OUTER_NXDN;
	nScore_t s = nRun(&ch, 40, true, "nxdn_air_doubled.wav");

	simNote("doubled, clean: frames %u (header %u, voice %u/40, end %u), voice channels exact %u/%u", nr.n, s.header, s.voice, s.end, s.vchExact,
		s.vchTotal);
	CHECK((s.header == 1u) && (s.voice == 40u) && (s.end == 1u) && (s.vchExact == s.vchTotal),
		"the radio's own transmission (symbols doubled at 4800/s) received whole", "header %u voice %u end %u exact %u/%u", s.header, s.voice, s.end,
		s.vchExact, s.vchTotal);

	ch.noise = 300.0f;
	s = nRun(&ch, 40, true, NULL);
	simNote("doubled, noise 300: voice %u/40, header %u, end %u, voice channels exact %u/%u, BER %.4f", s.voice, s.header, s.end, s.vchExact, s.vchTotal,
		(double) s.vchBitErrs / (double)(s.vchTotal * 72u));
	CHECK((s.voice == 40u) && (s.header == 1u) && (s.end == 1u), "doubled at SNR 15 dB: every frame found, header and end decoded",
		"voice %u header %u end %u", s.voice, s.header, s.end);
}

int main(void)
{
	simBegin("nxdn");
	simSeed(48);
	testVectors();
	testDecode();
	testAirClean();
	testAirNoise();
	testAirFaults();
	testDoubled();
	return simEnd();
}
