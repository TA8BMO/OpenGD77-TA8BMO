// TA8BMO simulation: M17 end to end with the radio's own rfM17.c (and rfCodec2.c) on both sides.
//   vectors   the transmission rfM17.c builds against the one tools/allmode/gen_test_frames.py made independently
//             (allModeTestFrames.c: preamble, LSF, 25 stream frames of Codec2 silence, EOT), byte for byte; the CRC's
//             and the base 40 code's published test values
//   decode    every field back out of the frames, the codes' corrections (symbol errors put in), what random symbols
//             (noise, payload) look like to the checks that take a sync
//   air       calls through the channel into the soft modem and the framer with the M17 mode table the radio uses
//             (p25RxTest.c's): clean, noise, the channel's faults, late entry (the LSF from the LICH), the radio's own
//             transmitter (the DMR modulator), speech (Codec2 over the air, a WAV to listen to)
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "sim_common.h"
#include "sim_c4fm.h"
#include "main.h"
#include "functions/rfAirSoftmodem.h"
#include "functions/rfAirFramer.h"
#include "functions/rfAirSyms.h"
#include "functions/rfM17.h"
#include "functions/rfCodec2.h"

#define MAX_FRAMES  256
#define CALLSIGN    "TA8BMO"
#define OUTER_M17   (6000.0f * 2400.0f / 2700.0f)   // the YSF tests' level at 2700 Hz, scaled to M17's 2400 Hz

extern const uint8_t allModeTestM17Stream[1344];

static const uint8_t SILENCE[C2_FRAME_BYTES] = { 0x01, 0x00, 0x09, 0x43, 0x9C, 0xE4, 0x21, 0x08 };
static uint8_t work[M17_WORK_BYTES] __attribute__((aligned(4)));

static void lsfFor(uint8_t lsf[M17_LSF_BYTES], const char *dst, const char *src, uint8_t can)
{
	uint8_t d[M17_ADDR_BYTES], s[M17_ADDR_BYTES];

	m17_call_encode(dst, d);
	m17_call_encode(src, s);
	m17_lsf_make(lsf, d, s, can);
}

static void softOf(const uint8_t *fr, int8_t soft[M17_FRAME_SYMS])
{
	m17_soft_from_hard(fr, soft, M17_FRAME_SYMS);
}

// ---------------------------------------------------------------------------------------------------------------------
static void testVectors(void)
{
	uint8_t got[1344], lsf[M17_LSF_BYTES], payload[M17_PAYLOAD_BYTES];

	lsfFor(lsf, "@ALL", CALLSIGN, 0);
	memcpy(payload, SILENCE, 8);
	memcpy(payload + 8, SILENCE, 8);
	m17_preamble(got);
	m17_lsf_frame(got + 48, lsf);
	for (uint16_t fn = 0; fn < 25u; fn++)
	{
		m17_stream_frame(got + 96 + (48 * fn), lsf, (uint16_t)(fn | ((fn == 24u) ? M17_FN_EOS : 0u)), payload);
	}
	m17_eot(got + 96 + (48 * 25));

	int first = -1;

	for (int i = 0; i < 1344; i++)
	{
		if (got[i] != allModeTestM17Stream[i])
		{
			first = i;
			break;
		}
	}
	CHECK(first < 0, "the transmission = gen_test_frames.py's (preamble, LSF, 25 stream frames, EOT)", "first different byte %d", first);

	uint8_t all[256];

	for (int i = 0; i < 256; i++)
	{
		all[i] = (uint8_t) i;
	}
	CHECK((m17_crc((const uint8_t *) "", 0) == 0xFFFFu) && (m17_crc((const uint8_t *) "A", 1) == 0x206Eu)
		&& (m17_crc((const uint8_t *) "123456789", 9) == 0x772Bu) && (m17_crc(all, 256) == 0x1C31u),
		"CRC16 test values (empty, \"A\", \"123456789\", 0x00..0xFF)", "%04X %04X %04X %04X", m17_crc((const uint8_t *) "", 0),
		m17_crc((const uint8_t *) "A", 1), m17_crc((const uint8_t *) "123456789", 9), m17_crc(all, 256));

	uint8_t a[M17_ADDR_BYTES];
	static const uint8_t AB1CD[M17_ADDR_BYTES] = { 0x00, 0x00, 0x00, 0x9F, 0xDD, 0x51 };
	bool encoded = m17_call_encode("AB1CD", a);

	CHECK(encoded && (memcmp(a, AB1CD, 6) == 0), "base 40: \"AB1CD\" = 0x00009FDD51", "%02X%02X%02X%02X%02X%02X", a[0], a[1], a[2], a[3], a[4],
		a[5]);
}

static void testFields(void)
{
	static const char *calls[] = { "TA8BMO", "M17-M17 A", "ECHO", "UNLINK", "INFO", "A/B-1.2", "@ALL", "ZZZZZZZZZ" };
	uint8_t a[M17_ADDR_BYTES], b[M17_ADDR_BYTES];
	char back[M17_CALL_CHARS + 2];
	unsigned ok = 0;

	for (unsigned i = 0; i < sizeof(calls) / sizeof(calls[0]); i++)
	{
		if (m17_call_encode(calls[i], a))
		{
			m17_call_decode(a, back);
			ok += (strcmp(back, calls[i]) == 0);
		}
	}
	CHECK(ok == sizeof(calls) / sizeof(calls[0]), "callsigns round trip (9 characters, @ALL, - / .)", "%u of %u", ok,
		(unsigned)(sizeof(calls) / sizeof(calls[0])));
	CHECK(m17_call_encode("ta8bmo  ", a) && m17_call_encode("TA8BMO", b) && (memcmp(a, b, 6) == 0), "lower case and trailing spaces taken", "%s", "");
	CHECK(!m17_call_encode("", a) && !m17_call_encode("ABCDEFGHIJ", a) && !m17_call_encode("TA8BMO!", a) && !m17_call_encode(NULL, a),
		"refused: empty, 10 characters, a character outside the set", "%s", "");

	memset(a, 0, 6);
	a[0] = 0xEE;
	a[1] = 0x6B;
	a[2] = 0x28;
	a[5] = 0x01;      // 40^9 + 1: '#' and "A"
	m17_call_decode(a, back);
	CHECK(strcmp(back, "#A") == 0, "the extended range decodes with '#'", "\"%s\"", back);

	uint8_t lsf[M17_LSF_BYTES];

	lsfFor(lsf, "ECHO", CALLSIGN, 5);
	CHECK(m17_lsf_ok(lsf) && (m17_lsf_type(lsf) == 0x0285u) && (m17_lsf_can(lsf) == 5u), "LSF: TYPE stream + voice + CAN 5 = 0x0285, CRC",
		"type %04X", m17_lsf_type(lsf));
	lsf[3] ^= 0x10;
	CHECK(!m17_lsf_ok(lsf), "LSF: a bit off breaks the CRC", "%s", "");
}

// One symbol a level off, at a random place behind the sync: outer to inner (+3 read +1, the second bit wrong) or inner
// to outer or across zero (the second or the first bit wrong), half as sure as a clean symbol
static void symErr(int8_t soft[M17_FRAME_SYMS])
{
	int p = M17_SYNC_SYMS + (int)(simRand() % (M17_FRAME_SYMS - M17_SYNC_SYMS));
	int v = soft[p];

	if ((v == 96) || (v == -96))
	{
		soft[p] = (int8_t)(v / 2);              // +48: +1, the second bit's value 16 the wrong way
	}
	else if (simRand() & 1u)
	{
		soft[p] = (int8_t)(v * 5 / 2);          // +80: +3, the second bit -16
	}
	else
	{
		soft[p] = (int8_t)(-v / 2);             // -16: across zero, the first bit -16
	}
}

static void testDecode(void)
{
	uint8_t lsf[M17_LSF_BYTES], back[M17_LSF_BYTES], fr[M17_FRAME_BYTES], payload[M17_PAYLOAD_BYTES], got[M17_PAYLOAD_BYTES];
	uint8_t lich[M17_LICH_BYTES];
	int8_t soft[M17_FRAME_SYMS];
	uint16_t errs, fn;
	m17_lich_acc_t acc;

	lsfFor(lsf, "M17-M17 C", CALLSIGN, 3);
	m17_lsf_frame(fr, lsf);
	softOf(fr, soft);
	bool lsfOk = m17_lsf_decode(soft, back, &errs, work);

	CHECK(lsfOk && (memcmp(back, lsf, sizeof(lsf)) == 0) && (errs == 0u), "LSF frame decodes clean", "errs %u", errs);
	CHECK(m17_frame_ok(M17_SYNC_ID_LSF, soft, work), "the LSF frame passes the sync check", "%s", "");

	m17_lich_acc_reset(&acc);
	unsigned good = 0, accAt = 0;

	for (uint16_t n = 0; n < 12u; n++)
	{
		for (int i = 0; i < M17_PAYLOAD_BYTES; i++)
		{
			payload[i] = (uint8_t) simRand();
		}
		m17_stream_frame(fr, lsf, (uint16_t)(n | ((n == 11u) ? M17_FN_EOS : 0u)), payload);
		softOf(fr, soft);
		uint8_t bad = m17_stream_decode(soft, &fn, got, lich, &errs, work);

		good += ((bad == 0u) && (errs == 0u) && (memcmp(got, payload, sizeof(got)) == 0) && ((fn & M17_FN_MASK) == n)
			&& (((fn & M17_FN_EOS) != 0u) == (n == 11u)) && ((lich[5] >> 5) == (n % 6u)) && (memcmp(lich, &lsf[5 * (n % 6u)], 5) == 0)
			&& m17_frame_ok(M17_SYNC_ID_STR, soft, work));
		if ((accAt == 0u) && m17_lich_acc_put(&acc, lich))
		{
			accAt = n + 1u;
		}
	}
	CHECK(good == 12u, "stream frames decode clean (frame number, EOS, payload, LICH, sync check)", "%u of 12", good);
	CHECK((accAt == 6u) && (memcmp(acc.lsf, lsf, sizeof(lsf)) == 0), "the LSF from six LICHs", "after %u frames", accAt);

	m17_eot(fr);
	softOf(fr, soft);
	CHECK((m17_eot_errs(soft) == 0u) && m17_frame_ok(M17_SYNC_ID_EOT, soft, work), "the end marker passes", "errs %u", m17_eot_errs(soft));
	m17_preamble(fr);
	softOf(fr, soft);
	CHECK(!m17_frame_ok(M17_SYNC_ID_EOT, soft, work), "the preamble is not an end marker", "errs %u", m17_eot_errs(soft));

	// Symbol errors: a symbol a level off (one bit wrong), at random places, read as a receiver reads one - just past
	// the edge, not as sure as a clean symbol (errors at full strength tie the right and a wrong path now and then)
	static const uint8_t nErr[] = { 4, 8, 12, 16, 20 };

	for (unsigned e = 0; e < sizeof(nErr); e++)
	{
		unsigned exact = 0, lsfExact = 0, lichOk = 0;

		for (int trial = 0; trial < 200; trial++)
		{
			for (int i = 0; i < M17_PAYLOAD_BYTES; i++)
			{
				payload[i] = (uint8_t) simRand();
			}
			m17_stream_frame(fr, lsf, 7u, payload);
			softOf(fr, soft);
			for (unsigned k = 0; k < nErr[e]; k++)
			{
				symErr(soft);
			}
			uint8_t bad = m17_stream_decode(soft, &fn, got, lich, &errs, work);

			exact += ((memcmp(got, payload, sizeof(got)) == 0) && (fn == 7u));
			lichOk += (bad == 0u);

			m17_lsf_frame(fr, lsf);
			softOf(fr, soft);
			for (unsigned k = 0; k < nErr[e]; k++)
			{
				symErr(soft);
			}
			lsfExact += (m17_lsf_decode(soft, back, &errs, work) && (memcmp(back, lsf, sizeof(lsf)) == 0));
		}
		simNote("%2u symbol errors of 184: stream payload exact %3u/200, LICH good %3u/200, LSF exact %3u/200", nErr[e], exact, lichOk, lsfExact);
		if (nErr[e] == 8u)
		{
			CHECK((exact >= 195u) && (lsfExact >= 195u), "8 symbol errors: corrected", "payload %u, LSF %u of 200", exact, lsfExact);
		}
	}

	// Random symbols (noise, or a sync pattern turning up in a payload): the checks must not take them
	unsigned strOk = 0, lsfPass = 0, eotPass = 0;
	uint16_t minErrs = 0xFFFFu, maxErrs = 0;

	for (int trial = 0; trial < 5000; trial++)
	{
		for (int i = 0; i < M17_FRAME_SYMS; i++)
		{
			static const int8_t lv[4] = { 32, 96, -32, -96 };

			soft[i] = (int8_t)(lv[simRand() & 3u] + (int)(simRandn() * 12.0f));
		}
		m17_stream_decode(soft, &fn, got, lich, &errs, work);
		minErrs = (errs < minErrs) ? errs : minErrs;
		maxErrs = (errs > maxErrs) ? errs : maxErrs;
		strOk += m17_frame_ok(M17_SYNC_ID_STR, soft, work);
		lsfPass += m17_frame_ok(M17_SYNC_ID_LSF, soft, work);
		eotPass += m17_frame_ok(M17_SYNC_ID_EOT, soft, work);
	}
	simNote("random symbols: a stream frame's code errors %u..%u of 272 (sync check takes <= %u)", minErrs, maxErrs, M17_ERRS_SYNC);
	CHECK((strOk == 0u) && (lsfPass == 0u) && (eotPass == 0u), "random frames: none taken as a stream frame, LSF or end marker",
		"stream %u, LSF %u, end %u of 5000", strOk, lsfPass, eotPass);
}

// ---------------------------------------------------------------------------------------------------------------------
// The receiver: the mode table is p25RxTest.c's m17_air_mode (static there): keep the two the same
// ---------------------------------------------------------------------------------------------------------------------
static uint16_t mHead(const air_frame_t *f, void *ctx);
static void mRxFrame(const air_frame_t *f, void *ctx);
static void mRxLost(void *ctx);

static const air_mode_t m17_air_mode = {
	.name = "M17",
	.profile = {
		.sym_rate = 4800,
		.levels = 4,
		.shape = AIR_SHAPE_RRC,
		.shape_param = 50,
		.dev_outer_hz = 2400,
		.timing = AIR_TIMING_CONTINUOUS,
		.bw = 0,
		.sync_every_syms = 0,
		.sync_any_syms = M17_FRAME_SYMS,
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
	.head = mHead,
	.rx_frame = mRxFrame,
	.rx_lost = mRxLost,
};

typedef struct
{
	uint16_t fn;
	uint16_t errs;
	uint8_t payload[M17_PAYLOAD_BYTES];
} mFrame_t;

static struct
{
	air_softmodem_t sm;
	air_framer_t fr;
	uint8_t hard[M17_FRAME_BYTES];
	int8_t soft[M17_FRAME_SYMS];
	uint32_t heads, headNo, lost, lsfs, eots, eos, lichLsf, skipped;
	bool ended, lsfOk;
	uint8_t lsf[M17_LSF_BYTES];
	m17_lich_acc_t acc;
	uint32_t n;
	mFrame_t f[MAX_FRAMES];
	int32_t lsfAtFrame;   // the stream frame count when the LSF was known (-1: never)
} mr;

static const int8_t *frameSoft(const air_frame_t *f, int8_t *tmp)
{
	if (f->soft != NULL)
	{
		return f->soft;
	}
	m17_soft_from_hard(f->hard, tmp, M17_FRAME_SYMS);
	return tmp;
}

// As the radio's: a sync is taken when the frame behind it is one (m17_frame_ok); once the lock is confirmed every
// frame is (a frame hit by noise must not lose the call)
static uint16_t mHead(const air_frame_t *f, void *ctx)
{
	int8_t tmp[M17_FRAME_SYMS];

	(void) ctx;
	mr.heads++;
	if (mr.fr.confirmed || ((f->nsyms >= M17_FRAME_SYMS) && m17_frame_ok(f->sync_id, frameSoft(f, tmp), work)))
	{
		return M17_FRAME_SYMS;
	}
	mr.headNo++;
	return 0;
}

static void mRxFrame(const air_frame_t *f, void *ctx)
{
	int8_t tmp[M17_FRAME_SYMS];
	uint8_t id = f->sync_id;

	(void) ctx;
	if ((f->offset != 0u) || (f->nsyms < M17_FRAME_SYMS))
	{
		return;
	}
	const int8_t *soft = frameSoft(f, tmp);

	if ((f->flags & AIR_FRAME_NO_SYNC) != 0u)
	{
		if (mr.ended)
		{
			return;
		}
		id = M17_SYNC_ID_STR;      // a stream frame whose sync was hit
	}
	switch (id)
	{
		case M17_SYNC_ID_LSF:
		{
			uint8_t lsf[M17_LSF_BYTES];

			if (m17_lsf_decode(soft, lsf, NULL, work))
			{
				memcpy(mr.lsf, lsf, sizeof(lsf));
				mr.lsfOk = true;
				mr.ended = false;
				mr.lsfs++;
				m17_lich_acc_reset(&mr.acc);
				if (mr.lsfAtFrame < 0)
				{
					mr.lsfAtFrame = (int32_t) mr.n;
				}
			}
			break;
		}
		case M17_SYNC_ID_STR:
		{
			uint8_t lich[M17_LICH_BYTES];
			mFrame_t *y = &mr.f[mr.n];
			uint16_t fn, errs;
			uint8_t payload[M17_PAYLOAD_BYTES];
			uint8_t bad = m17_stream_decode(soft, &fn, payload, lich, &errs, work);

			if (errs > M17_ERRS_BAD)
			{
				mr.skipped++;
				break;
			}
			mr.ended = false;
			if ((bad == 0u) && (mr.lsfOk == false) && m17_lich_acc_put(&mr.acc, lich))
			{
				memcpy(mr.lsf, mr.acc.lsf, sizeof(mr.lsf));
				mr.lsfOk = true;
				mr.lichLsf++;
				if (mr.lsfAtFrame < 0)
				{
					mr.lsfAtFrame = (int32_t) mr.n + 1;
				}
			}
			if (mr.n < MAX_FRAMES)
			{
				y->fn = fn;
				y->errs = errs;
				memcpy(y->payload, payload, sizeof(payload));
				mr.n++;
			}
			if ((fn & M17_FN_EOS) != 0u)
			{
				mr.eos++;
				mr.ended = true;
			}
			break;
		}
		case M17_SYNC_ID_EOT:
			mr.eots++;
			mr.ended = true;
			mr.lsfOk = false;
			break;
		default:
			break;
	}
}

static void mRxLost(void *ctx)
{
	(void) ctx;
	mr.lost++;
	mr.ended = true;
	mr.lsfOk = false;
}

static void mRxChunk(const air_chunk_t *c, void *ctx)
{
	(void) ctx;
	air_framer_rx(&mr.fr, c);
}

// ---------------------------------------------------------------------------------------------------------------------
// The transmitter, as p25RxTest.c's: preamble, LSF, stream frames, EOT; random symbols before and after it
// ---------------------------------------------------------------------------------------------------------------------
static uint8_t txPay[MAX_FRAMES][M17_PAYLOAD_BYTES];

static void putFrame(simSyms_t *air, const uint8_t *fr)
{
	simSymsCopy(air, fr, 0, M17_FRAME_SYMS);
}

static void randomSyms(simSyms_t *air, uint32_t n)
{
	for (uint32_t i = 0; i < n; i++)
	{
		simSymsPut(air, (uint8_t)(simRand() & 3u));
	}
}

// nFrames stream frames; the first `from` are left out (a receiver tuned in late: no preamble, no LSF either)
static void makeCall(simSyms_t *air, const uint8_t *lsf, uint32_t nFrames, uint32_t from, const uint8_t (*pay)[M17_PAYLOAD_BYTES])
{
	uint8_t fr[M17_FRAME_BYTES];

	randomSyms(air, 960);
	if (from == 0u)
	{
		m17_preamble(fr);
		putFrame(air, fr);
		m17_lsf_frame(fr, lsf);
		putFrame(air, fr);
	}
	for (uint32_t n = 0; n < nFrames; n++)
	{
		if (pay == NULL)
		{
			for (int i = 0; i < M17_PAYLOAD_BYTES; i++)
			{
				txPay[n][i] = (uint8_t) simRand();
			}
		}
		else
		{
			memcpy(txPay[n], pay[n], M17_PAYLOAD_BYTES);
		}
		m17_stream_frame(fr, lsf, (uint16_t)(n | ((n == (nFrames - 1u)) ? M17_FN_EOS : 0u)), txPay[n]);
		if (n >= from)
		{
			putFrame(air, fr);
		}
	}
	m17_eot(fr);
	putFrame(air, fr);
	randomSyms(air, 960);
}

typedef struct
{
	uint32_t frames, exact, bitErrs;
} mScore_t;

static mScore_t mRun(const simC4fm_t *ch, uint32_t nFrames, uint32_t from, const uint8_t (*pay)[M17_PAYLOAD_BYTES], const char *wav)
{
	simSyms_t air = { 0 };
	uint32_t n = 0;
	uint8_t lsf[M17_LSF_BYTES];
	mScore_t s;

	lsfFor(lsf, "@ALL", CALLSIGN, 0);
	makeCall(&air, lsf, nFrames, from, pay);
	int16_t *pcm = simC4fmModulate(ch, air.p, air.n, &n);

	memset(&mr, 0, sizeof(mr));
	mr.lsfAtFrame = -1;
	mr.ended = true;
	air_framer_init(&mr.fr, &m17_air_mode, NULL, mr.hard, mr.soft, M17_FRAME_SYMS);
	air_softmodem_rx_open(&mr.sm, &m17_air_mode.profile, 8000, 0, mRxChunk, NULL);
	for (uint32_t k = 0; k < n; k += 256)
	{
		uint32_t m = ((n - k) < 256) ? (n - k) : 256;

		air_softmodem_rx(&mr.sm, pcm + k, (uint16_t) m, k * 125u);
	}
	if (wav != NULL)
	{
		simWavWrite(simOutPath(wav), pcm, n, 8000);
	}
	free(pcm);
	simSymsFree(&air);

	memset(&s, 0, sizeof(s));
	for (uint32_t i = 0; i < mr.n; i++)
	{
		uint16_t fn = (uint16_t)(mr.f[i].fn & M17_FN_MASK);

		if ((fn < from) || (fn >= nFrames))
		{
			continue;
		}
		s.frames++;
		s.exact += (memcmp(mr.f[i].payload, txPay[fn], M17_PAYLOAD_BYTES) == 0);
		for (int b = 0; b < M17_PAYLOAD_BYTES; b++)
		{
			s.bitErrs += (uint32_t) __builtin_popcount((unsigned)(mr.f[i].payload[b] ^ txPay[fn][b]));
		}
	}
	return s;
}

static void chanM17(simC4fm_t *ch)
{
	simC4fmDefaults(ch);
	ch->symRate = 4800.0f;
	ch->outer = OUTER_M17;
	ch->rolloff = 0.5f;
	ch->rootRc = true;      // what an MMDVM hotspot sends: M17's root raised cosine, alpha 0.5
}

static void testAirClean(void)
{
	simC4fm_t ch;

	chanM17(&ch);
	mScore_t s = mRun(&ch, 50, 0, NULL, "m17_air_clean.wav");
	char src[M17_CALL_CHARS + 2], dst[M17_CALL_CHARS + 2];

	m17_call_decode(&mr.lsf[6], src);
	m17_call_decode(&mr.lsf[0], dst);
	simNote("clean: stream frames %u/50 (exact %u), LSF %u (%s -> %s), EOS %u, end marker %u, head checks %u (refused %u), lost %u",
		s.frames, s.exact, mr.lsfs, src, dst, mr.eos, mr.eots, mr.heads, mr.headNo, mr.lost);
	CHECK(mr.lsfs == 1u, "the LSF is received", "%u", mr.lsfs);
	CHECK((s.frames == 50u) && (s.exact == 50u), "every stream frame received, payload exact", "%u, exact %u", s.frames, s.exact);
	CHECK((mr.eos == 1u) && (mr.eots == 1u), "the last frame (EOS) and the end marker are seen", "EOS %u, end %u", mr.eos, mr.eots);
	CHECK(mr.n == 50u, "nothing from the random symbols around the call", "%u stream frames taken", mr.n);
}

static void testAirNoise(void)
{
	static const float noise[] = { 150.0f, 300.0f, 450.0f, 600.0f, 750.0f };

	for (unsigned i = 0; i < sizeof(noise) / sizeof(noise[0]); i++)
	{
		simC4fm_t ch;

		chanM17(&ch);
		ch.noise = noise[i];
		mScore_t s = mRun(&ch, 50, 0, NULL, NULL);
		float snr = 20.0f * log10f((ch.outer * 0.745f) / ch.noise);

		simNote("noise %3.0f (SNR %4.1f dB): stream frames %2u/50, exact %2u, payload BER %.4f, LSF %u, end %u, lost %u, skipped %u",
			ch.noise, snr, s.frames, s.exact, (double) s.bitErrs / (double)(50u * 128u), mr.lsfs, mr.eots, mr.lost, mr.skipped);
		if (i == 0)
		{
			CHECK((s.frames == 50u) && (s.exact == 50u) && (mr.lsfs == 1u), "SNR 20 dB: every frame exact, the LSF", "frames %u exact %u LSF %u",
				s.frames, s.exact, mr.lsfs);
		}
		if (i == 1)
		{
			CHECK((s.frames >= 49u) && (s.exact >= 47u) && (mr.lsfs + mr.lichLsf >= 1u), "SNR 14 dB: the frames found, nearly all exact",
				"frames %u exact %u", s.frames, s.exact);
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

		chanM17(&ch);
		ch.dc = cases[i].dc;
		ch.clockPpm = cases[i].ppm;
		mScore_t s = mRun(&ch, 50, 0, NULL, NULL);

		CHECK((s.frames == 50u) && (s.exact >= 49u) && (mr.lsfs == 1u), cases[i].what, "frames %u, exact %u, LSF %u", s.frames, s.exact, mr.lsfs);
	}
}

static void testLateEntry(void)
{
	simC4fm_t ch;

	chanM17(&ch);
	mScore_t s = mRun(&ch, 50, 9, NULL, NULL);
	char src[M17_CALL_CHARS + 2];

	m17_call_decode(&mr.lsf[6], src);
	simNote("late entry (from frame 9): frames %u/41, exact %u, the LSF from the LICH after %d frames (%s)", s.frames, s.exact, mr.lsfAtFrame, src);
	CHECK((s.frames == 41u) && (mr.lichLsf == 1u) && (mr.lsfAtFrame <= 7) && (strcmp(src, CALLSIGN) == 0),
		"late entry: the caller from the LICH within seven frames", "frames %u, LICH LSF %u after %d, \"%s\"", s.frames, mr.lichLsf, mr.lsfAtFrame, src);
}

// The radio's transmitter: the HR-C6000's DMR modulator at 4800 symbols/s (its filter, not M17's). A second radio of
// ours receives it
static void testOwnTx(void)
{
	simC4fm_t ch;

	simC4fmDefaults(&ch);
	ch.symRate = 4800.0f;
	ch.outer = OUTER_M17;
	ch.plainRc = true;
	mScore_t s = mRun(&ch, 50, 0, NULL, "m17_air_owntx.wav");

	CHECK((s.frames == 50u) && (s.exact == 50u) && (mr.lsfs == 1u) && (mr.eots == 1u), "the radio's own transmission (DMR modulator) received whole",
		"frames %u exact %u LSF %u end %u", s.frames, s.exact, mr.lsfs, mr.eots);
	ch.noise = 300.0f;
	s = mRun(&ch, 50, 0, NULL, NULL);
	simNote("own transmitter, noise 300: frames %u/50, exact %u, BER %.4f, LSF %u", s.frames, s.exact, (double) s.bitErrs / (double)(50u * 128u),
		mr.lsfs);
}

// Speech: codec2's test recording encoded as the radio's PTT does, over the air with some noise, decoded as the radio's
// speaker gets it
static void testSpeech(void)
{
	const char *dir = getenv("SIM_TESTDATA");
	char path[512];

	snprintf(path, sizeof(path), "%s/c2_hts1a.raw", (dir && dir[0]) ? dir : "testdata");
	FILE *f = fopen(path, "rb");

	if (f == NULL)
	{
		CHECK(false, "speech: sim/testdata/c2_hts1a.raw", "%s", "missing");
		return;
	}
	static int16_t pcm[24000];
	size_t ns = fread(pcm, 2, 24000, f);

	fclose(f);
	uint32_t nFrames = (uint32_t)(ns / (2u * C2_FRAME_SAMPLES));
	static uint8_t pay[MAX_FRAMES][M17_PAYLOAD_BYTES];
	static uint8_t scratch[C2_SCRATCH_BYTES] __attribute__((aligned(8)));
	c2_enc_t enc;
	c2_dec_t dec;

	c2_enc_init(&enc);
	for (uint32_t n = 0; n < nFrames; n++)
	{
		c2_encode(&enc, pay[n], &pcm[(2u * n) * C2_FRAME_SAMPLES], scratch);
		c2_encode(&enc, pay[n] + 8, &pcm[((2u * n) + 1u) * C2_FRAME_SAMPLES], scratch);
	}

	simC4fm_t ch;

	chanM17(&ch);
	ch.noise = 300.0f;
	mScore_t s = mRun(&ch, nFrames, 0, (const uint8_t (*)[M17_PAYLOAD_BYTES]) pay, NULL);

	static int16_t out[MAX_FRAMES * 2 * C2_FRAME_SAMPLES];
	uint32_t no = 0;

	c2_dec_init(&dec);
	for (uint32_t i = 0; i < mr.n; i++)
	{
		c2_decode(&dec, &out[no], mr.f[i].payload, scratch);
		c2_decode(&dec, &out[no + C2_FRAME_SAMPLES], mr.f[i].payload + 8, scratch);
		no += 2u * C2_FRAME_SAMPLES;
	}
	simWavWrite(simOutPath("m17_speech.wav"), out, no, 8000);
	simNote("speech (hts1a, %u stream frames, noise 300): received %u, exact %u; sim/out/m17_speech.wav", nFrames, s.frames, s.exact);
	CHECK((s.frames == nFrames) && (s.exact >= nFrames - 2u), "speech over the air: Codec2 frames arrive", "%u of %u, exact %u", s.frames, nFrames,
		s.exact);
}

int main(void)
{
	simBegin("m17");
	simSeed(17);
	testVectors();
	testFields();
	testDecode();
	testAirClean();
	testAirNoise();
	testAirFaults();
	testLateEntry();
	testOwnTx();
	testSpeech();
	return simEnd();
}
