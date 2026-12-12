// TA8BMO simulation: P25 trunking, listening. A made-up system on the air: a control channel (TSDUs: identifiers,
// network status, grants and updates) and one voice channel, both C4FM at the FM copy's 8 kHz, through the radio's own
// soft modem, framer, follower and p25Trunk.c. The receiver hears the channel it is tuned to, and loses two halves of
// the FM copy at each retune as on the radio.
#include <stdlib.h>
#include <string.h>
#include "sim_common.h"
#include "sim_c4fm.h"
#include "main.h"
#include "functions/rfAirSoftmodem.h"
#include "functions/rfAirFramer.h"
#include "functions/rfAirSyms.h"
#include "functions/rfP25.h"
#include "functions/p25Trunk.h"

#define HZ_CC     433500000u
#define HZ_V      434000000u
#define HZ_BASE   433000000u
#define CH_V      (0x1000u | 80u)      // base + 80 x 12.5 kHz = 434.0
#define CH_TDMA   (0x2000u | 4u)
#define AIR_MS    24000u
#define NAC       0x2A1u

typedef struct { uint32_t t0, t1; uint16_t tg; bool encGrant; bool encAir; bool updOnly; bool tdma; } call_t;
static const call_t calls[] =
{
	{  3000,  6000, 100, false, false, false, false },   // 0: clear
	{  8000, 10000, 100, true,  true,  false, false },   // 1: encrypted, its grant says so
	{ 12000, 14000, 100, false, true,  true,  false },   // 2: encrypted, only the call itself says so (updates)
	{ 16000, 18000, 200, false, false, false, false },   // 3: another talk group, clear
	{ 20000, 21000, 100, false, false, false, true  },   // 4: TDMA
};
#define NCALLS (sizeof(calls) / sizeof(calls[0]))

static uint32_t seed = 1;
static uint32_t rnd(void) { seed = (seed * 1664525u) + 1013904223u; return seed >> 8; }
static uint32_t msOf(const simSyms_t *s) { return (uint32_t)(((uint64_t) s->n * 1000u) / 4800u); }
static void randomSyms(simSyms_t *s, uint32_t n) { while (n-- > 0u) { simSymsPut(s, (uint8_t)(rnd() & 3u)); } }

static void makeControl(simSyms_t *s)
{
	uint8_t unit[P25_UNIT_BYTES_MAX];
	uint32_t turn = 0;

	while (msOf(s) < AIR_MS)
	{
		uint32_t ms = msOf(s);
		uint8_t b[3][P25_TSBK_BYTES];
		uint8_t n = 0;
		p25_tsbk_t m;

		for (uint32_t i = 0; i < NCALLS; i++)
		{
			const call_t *c = &calls[i];

			if ((ms < c->t0) || (ms >= c->t1))
			{
				continue;
			}
			memset(&m, 0, sizeof(m));
			m.kind = P25_TSBK_GRANT;
			m.u.grant.ch = (c->tdma ? CH_TDMA : CH_V);
			m.u.grant.tg = c->tg;
			if ((c->updOnly == false) && (ms < (c->t0 + 400u)))
			{
				m.opcode = P25_OP_GRP_V_GRANT;
				m.u.grant.svc = (c->encGrant ? P25_SVC_PROTECTED : 0);
				m.u.grant.src = 2860000u + i;
			}
			else
			{
				m.opcode = P25_OP_GRP_V_UPDT;
			}
			p25_tsbk_make(&m, b[n++]);
		}
		while (n < 3u)
		{
			memset(&m, 0, sizeof(m));
			switch (turn++ % 4u)
			{
				case 0:
				case 1:
					m.kind = P25_TSBK_IDEN;
					m.u.iden.form = ((turn & 1u) ? P25_OP_IDEN_UP_VU : P25_OP_IDEN_UP_TDMA);
					m.u.iden.id = ((turn & 1u) ? 1u : 2u);
					m.u.iden.type = 3;
					m.u.iden.bw_khz8 = 100;
					m.u.iden.spacing = 100;             // x 125 Hz
					m.u.iden.base = HZ_BASE / 5u;
					break;
				case 2:
					m.kind = P25_TSBK_NET;
					m.u.net.wacn = 0x12345;
					m.u.net.sysid = 0x123;
					m.u.net.ch = 0x1000u | 40u;
					break;
				default:
					m.kind = P25_TSBK_RFSS;
					m.u.site.sysid = 0x123;
					m.u.site.rfss = 1;
					m.u.site.site = 1;
					m.u.site.ch = 0x1000u | 40u;
					break;
			}
			p25_tsbk_make(&m, b[n++]);
		}
		b[2][0] |= P25_TSBK_LB;
		p25_tsbk_seal(b[2]);
		p25_unit_begin(unit, p25_blocks_syms(3), NAC, P25_DUID_TSDU, P25_SS_IDLE);
		for (uint8_t k = 0; k < 3u; k++)
		{
			p25_block_put(unit, k, b[k]);
		}
		simSymsCopy(s, unit, 0, p25_blocks_syms(3));
	}
}

static void makeVoice(simSyms_t *s)
{
	uint8_t unit[P25_UNIT_BYTES_MAX];

	for (uint32_t i = 0; i < NCALLS; i++)
	{
		const call_t *c = &calls[i];
		uint8_t hdr[P25_HDR_BYTES] = { 0 };
		uint8_t raw[P25_LC_BYTES];
		p25_lc_t lc = { .lcf = P25_LCF_GROUP, .tgid = c->tg, .src = 2860000u + i };
		uint8_t alg = (c->encAir ? 0x84 : P25_ALGID_CLEAR);

		if (c->tdma)
		{
			continue;
		}
		while (msOf(s) < (c->t0 + 100u))
		{
			randomSyms(s, 24);
		}
		hdr[10] = alg;
		hdr[13] = (uint8_t)(c->tg >> 8);
		hdr[14] = (uint8_t) c->tg;
		p25_unit_begin(unit, P25_HDU_SYMS, NAC, P25_DUID_HDU, P25_SS_UNKNOWN);
		p25_hdu_put(unit, hdr);
		simSymsCopy(s, unit, 0, P25_HDU_SYMS);
		p25_lc_build(&lc, raw);
		for (uint32_t k = 0; msOf(s) < c->t1; k++)
		{
			p25_unit_begin(unit, P25_LDU_SYMS, NAC, ((k & 1u) ? P25_DUID_LDU2 : P25_DUID_LDU1), P25_SS_UNKNOWN);
			for (uint8_t v = 0; v < P25_VOICE_FRAMES; v++)
			{
				uint8_t im[P25_IMBE_BYTES];

				for (uint8_t q = 0; q < P25_IMBE_BYTES; q++)
				{
					im[q] = (uint8_t) rnd();
				}
				p25_ldu_voice_put(unit, v, im);
			}
			if (k & 1u)
			{
				uint8_t es[P25_ES_BYTES] = { 0 };

				es[9] = alg;
				p25_ldu_es_put(unit, es);
			}
			else
			{
				p25_ldu_lc_put(unit, raw);
			}
			simSymsCopy(s, unit, 0, P25_LDU_SYMS);
		}
		p25_unit_begin(unit, P25_TDULC_SYMS, NAC, P25_DUID_TDULC, P25_SS_UNKNOWN);
		p25_tdulc_put(unit, raw);
		simSymsCopy(s, unit, 0, P25_TDULC_SYMS);
	}
	while (msOf(s) < AIR_MS)
	{
		randomSyms(s, 24);
	}
}

static struct
{
	air_softmodem_t sm;
	air_framer_t fr;
	p25_rx_t rx;
	p25Trunk_t trk;
	uint8_t hard[P25_UNIT_BYTES_MAX];
	int8_t soft[P25_UNIT_SYMS_MAX];
	uint32_t now, hz;
	uint32_t played[NCALLS], voiceTunes[NCALLS], tunes, strayVoice, wrongVoice;
	uint32_t firstVoiceMs, backMs;
	bool encNote;
} r;

static int callAt(uint32_t ms)
{
	for (uint32_t i = 0; i < NCALLS; i++)
	{
		if ((ms >= calls[i].t0) && (ms < (calls[i].t1 + 500u)))
		{
			return (int) i;
		}
	}
	return -1;
}

static void rUnit(const p25_rx_unit_t *u, void *ctx)
{
	(void) ctx;
	if (p25TrunkUnit(&r.trk, u, r.now))
	{
		int i = callAt(r.now);

		if (i < 0)
		{
			r.strayVoice++;
			return;
		}
		if (r.played[i]++ == 0u)
		{
			r.firstVoiceMs = ((i == 0) ? (r.now - calls[0].t0) : r.firstVoiceMs);
		}
		r.wrongVoice += ((r.trk.call.have_lc && (r.trk.call.lc.tgid != calls[i].tg)) ? 1u : 0u);
	}
}
static void rLost(void *ctx) { (void) ctx; }
static void rChunk(const air_chunk_t *c, void *ctx) { (void) ctx; air_framer_rx(&r.fr, c); }

static void rOpen(void)
{
	p25_rx_init(&r.rx, P25_NAC_ANY, rUnit, rLost, NULL);
	r.rx.trunk = true;
	air_framer_init(&r.fr, &p25_air_mode, &r.rx, r.hard, r.soft, P25_UNIT_SYMS_MAX);
}

static void run(uint8_t mode, uint16_t tg, const int16_t *cc, const int16_t *v, uint32_t n)
{
	uint32_t hz;
	uint8_t skip = 0;

	memset(&r, 0, sizeof(r));
	rOpen();
	air_softmodem_rx_open(&r.sm, &p25_air_mode.profile, 8000, 0, rChunk, NULL);
	p25TrunkBegin(&r.trk, mode, HZ_CC, tg, 0);
	for (uint32_t k = 0; (k + 256u) <= n; k += 256u)
	{
		uint16_t etg;

		r.now = (k + 256u) / 8u;
		if (skip > 0u)
		{
			if (--skip == 0u)
			{
				air_softmodem_rx_reset(&r.sm);
				rOpen();
				p25TrunkTuned(&r.trk, r.now);
			}
			continue;
		}
		if ((r.hz == HZ_CC) || (r.hz == HZ_V))
		{
			air_softmodem_rx(&r.sm, ((r.hz == HZ_CC) ? cc : v) + k, 256, k * 125u);
		}
		p25TrunkTick(&r.trk, r.now);
		r.encNote |= p25TrunkEncNote(&r.trk, r.now, &etg);
		if (p25TrunkTuneWanted(&r.trk, &hz))
		{
			int i = callAt(r.now);

			r.tunes++;
			if ((hz == HZ_V) && (i >= 0))
			{
				r.voiceTunes[i]++;
			}
			if ((hz == HZ_CC) && (r.hz == HZ_V) && (i == 0))
			{
				r.backMs = r.now - calls[0].t1;
			}
			r.hz = hz;
			skip = 2;
		}
	}
	simNote("mode %u: voice units played %u %u %u %u %u, voice tunes %u %u %u %u %u, all tunes %u, first voice after %u ms, back after %u ms", mode,
			r.played[0], r.played[1], r.played[2], r.played[3], r.played[4], r.voiceTunes[0], r.voiceTunes[1], r.voiceTunes[2], r.voiceTunes[3],
			r.voiceTunes[4], r.tunes, r.firstVoiceMs, r.backMs);
}

int main(void)
{
	simC4fm_t ch;
	simSyms_t a = { 0 }, b = { 0 };
	uint32_t na = 0, nb = 0;

	simBegin("P25 trunk, listening");
	simC4fmDefaults(&ch);
	ch.noise = 300.0f;
	makeControl(&a);
	makeVoice(&b);
	int16_t *cc = simC4fmModulate(&ch, a.p, a.n, &na);
	int16_t *v = simC4fmModulate(&ch, b.p, b.n, &nb);
	uint32_t n = ((na < nb) ? na : nb);

	run(P25_TRUNK_TG, 100, cc, v, n);
	const p25_follow_view_t *w = &r.trk.fo.view;
	CHECK((w->wacn == 0x12345u) && (w->sysid == 0x123u), "the control channel is found and read", "wacn %X sys %X", (unsigned) w->wacn, w->sysid);
	CHECK((r.voiceTunes[0] == 1u) && (r.played[0] >= 12u), "a clear call of the talk group is followed and played", "%u units", r.played[0]);
	CHECK(r.backMs < 400u, "back on the control channel at its end", "%u ms", r.backMs);
	CHECK((r.voiceTunes[1] == 0u) && (r.played[1] == 0u), "an encrypted grant is not followed", "%u", r.voiceTunes[1]);
	CHECK((r.voiceTunes[2] >= 1u) && (r.played[2] == 0u), "a call that turns out encrypted gives no voice", "tunes %u played %u", r.voiceTunes[2], r.played[2]);
	CHECK(r.encNote, "the skipped encrypted call is reported", "%u", r.encNote);
	CHECK((r.voiceTunes[3] == 0u) && (r.played[3] == 0u), "another talk group is not followed", "%u", r.voiceTunes[3]);
	CHECK((r.voiceTunes[4] == 0u) && (w->tdma > 0u), "a TDMA grant is not followed", "refused %u", w->tdma);
	CHECK((r.strayVoice == 0u) && (r.wrongVoice == 0u), "no voice outside the calls", "%u %u", r.strayVoice, r.wrongVoice);
	CHECK((w->reg == P25_REG_OFF) && (w->reg_tx == 0u) && (w->aff_tx == 0u) && (w->req_tx == 0u) && (w->state == P25_FOLLOW_CONTROL),
			"nothing is sent, and it ends on the control channel", "state %u", w->state);

	run(P25_TRUNK_ALL, 0, cc, v, n);
	CHECK((r.played[0] >= 12u) && (r.played[3] >= 6u), "every talk group: both clear calls are played", "%u %u", r.played[0], r.played[3]);
	CHECK((r.played[1] == 0u) && (r.played[2] == 0u) && (r.strayVoice == 0u), "... and no encrypted one", "%u %u", r.played[1], r.played[2]);

	run(P25_TRUNK_TG, 0, cc, v, n);
	CHECK((r.voiceTunes[0] + r.voiceTunes[2] + r.voiceTunes[3]) == 0u, "no talk group chosen: nothing is followed", "%u", r.voiceTunes[0]);

	free(cc);
	free(v);
	return simEnd();
}
