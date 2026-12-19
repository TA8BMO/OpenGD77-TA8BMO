// TA8BMO simulation: D-STAR receive with the radio's own soft modem, rfDstar.c and the 2400 bit/s voice decoder.
// The transmitter here (header, frames, GMSK) is the test's own, written from the standard.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "sim_common.h"
#include "functions/rfAirSoftmodem.h"
#include "functions/rfAirSyms.h"
#include "functions/rfDstar.h"
#include "functions/rfMbe2400.h"
#include "functions/rfMbeEst.h"
#include "functions/rfImbe.h"

#define FRAMES 200
static uint8_t bits[200000];
static uint32_t nb;
static void putBit(int b) { bits[nb++] = (uint8_t)(b & 1); }
static void putBytes(const uint8_t *p, int n) { for (int i = 0; i < 8 * n; i++) putBit(p[i >> 3] >> (i & 7)); }

static void headerMake(uint8_t h[41], const char *ur, const char *my, const char *suf)
{
	memset(h, 0, 41);
	memcpy(h + 3, "DIRECT  DIRECT  ", 16);
	memset(h + 19, ' ', 20);
	memcpy(h + 19, ur, strlen(ur)); memcpy(h + 27, my, strlen(my)); memcpy(h + 35, suf, strlen(suf));
	uint16_t c = dstar_crc(h, 39);
	h[39] = (uint8_t) c; h[40] = (uint8_t)(c >> 8);
}

static void headerPut(const uint8_t h[41])
{
	uint8_t air[660];
	int d1 = 0, d2 = 0, s[7] = { 1, 1, 1, 1, 1, 1, 1 };

	for (int t = 0; t < 330; t++)
	{
		int d = (t < 328) ? ((h[t >> 3] >> (t & 7)) & 1) : 0;
		air[dstar_header_air_index((uint16_t)(2 * t))] = (uint8_t)(d ^ d1 ^ d2);
		air[dstar_header_air_index((uint16_t)(2 * t + 1))] = (uint8_t)(d ^ d2);
		d2 = d1; d1 = d;
	}
	for (int i = 0; i < 660; i++)
	{
		int b = s[6] ^ s[3];
		for (int k = 6; k > 0; k--) s[k] = s[k - 1];
		s[0] = b;
		putBit(air[i] ^ b);
	}
}

static uint8_t voice[FRAMES][9];
static int16_t pcmIn[FRAMES * 160];

static void voiceMake(void)
{
	static mbe2400_state_t s; static mbe_est_state_t est; static mbe_params_t p; static int32_t buf[MBE_BUF_WORDS];
	mbe2400_enc_mem_t m = { &s, &est, &p, buf };
	uint32_t n = 0;
	char path[512];

	snprintf(path, sizeof(path), "%s/c2_hts1a.raw", getenv("SIM_TESTDATA") ? getenv("SIM_TESTDATA") : "testdata");
	static int16_t w[80000];
	FILE *fp = fopen(path, "rb");
	if (fp) { n = (uint32_t) fread(w, 2, 80000, fp); fclose(fp); }
	for (int i = 0; i < FRAMES * 160; i++)
	{
		double t = i / 8000.0, f = 120 + 30 * sin(2 * 3.14159 * t), v = 0;     // a voice-like buzz when there is no file
		for (int k = 1; k < 25; k++) v += sin(2 * 3.14159265 * k * f * t) / k;
		pcmIn[i] = n ? w[(uint32_t) i % n] : (int16_t)(4000 * v * (0.6 + 0.4 * sin(2 * 3.14159 * 3 * t)));
	}
	mbe2400_enc_init(&m);
	for (int f = 0; f < FRAMES; f++) mbe2400_enc_frame(&m, &pcmIn[f * 160], voice[f]);
}

// Harmonics up to 2 kHz, noise of the same strength above it: what the frames say at the edge. A real AMBE chip codes a
// voiced band and an unvoiced one next to it at the same level (measured: its frames of five speakers, within 2 dB);
// unvoiced ones 9 to 11 dB over it went out as loud hoarse bursts (GitHub issue #14)
static void unvoicedLevel(double f0)
{
	static mbe2400_state_t s, r, d; static mbe_est_state_t est; static mbe_params_t p, q, dp;
	static int32_t buf[MBE_BUF_WORDS], dbuf[MBE_BUF_WORDS]; static mbe_state_t ms; static mbe_frame_t fa, fb;
	mbe2400_enc_mem_t m = { &s, &est, &p, buf };
	mbe2400_mem_t dm = { &d, &dp, { &ms, &fa, &fb, dbuf } };
	double step = 0, ph[300], eIn[2] = { 0, 0 }, eOut[2] = { 0, 0 };
	static double hist[2][2][4];
	int n = 0;

	memset(hist, 0, sizeof(hist));
	for (int i = 0; i < 300; i++) ph[i] = 6.2831853 * (simRand() & 0xFFFF) / 65536.0;
	mbe2400_enc_init(&m); mbe2400_dec_init(&dm); mbe2400_state_reset(&r);
	for (int f = 0; f < 100; f++)
	{
		int16_t pcm[160], out[160]; uint8_t fr[9], er; uint16_t b[MBE2400_FIELDS];

		for (int i = 0; i < 160; i++)
		{
			double t = (f * 160 + i) / 8000.0, v = 0;
			for (double h = f0; h < 1990; h += f0) v += cos(6.2831853 * h * t + h * h * 1e-5);
			int k = 0;
			for (double h = 2010; h < 3700; h += 7) v += sqrt(7 / f0) * cos(6.2831853 * h * t + ph[k++]);
			pcm[i] = (int16_t)(900 * v);
		}
		mbe2400_enc_frame(&m, pcm, fr);
		mbe2400_frame_unpack(fr, b);
		mbe2400_dec_frame(&dm, fr, &er, out);
		if ((mbe2400_unpack(&r, b, &q) != MBE2400_FRAME_OK) || (f < 5)) continue;
		for (int i = 0; i < 160; i++)            // the energy under and over 2 kHz, in and out
		{
			for (int w = 0; w < 2; w++)
			{
				double x = (w ? out : pcm)[i];
				for (int hp = 0; hp < 2; hp++)   // Butterworth, 2nd order, 2 kHz at 8 kHz
				{
					double *z = hist[w][hp], y = 0.292893 * (x + (hp ? -2 : 2) * z[0] + z[1]) - 0.171573 * z[3];
					z[1] = z[0]; z[0] = x; z[3] = z[2]; z[2] = y;
					(w ? eOut : eIn)[hp] += y * y;
				}
			}
		}
		if ((b[1] & 12) != 12 || (b[1] & 2)) continue;   // both bands under the edge voiced, the one over it not
		int e = (int)(2000 / f0); double lo = 0, hi = 0, w = 0;
		for (int l = 1; l <= q.L; l++)
		{
			if (l > e - 1 - 400 / f0 && l <= e) { lo += q.a[l - 1]; w++; }
		}
		lo /= w; w = 0;
		for (int l = e + 2; l <= q.L && l < e + 2 + 500 / f0; l++) { hi += q.a[l - 1]; w++; }
		step += (hi / w - lo) / 2048 * 6.0206; n++;
	}
	step /= (n ? n : 1);
	simCheck(n > 60 && fabs(step) < 3.5, __FILE__, __LINE__, "unvoiced level in the frames", "%.0f Hz voice: %+.1f dB against the voiced one (%d frames)", f0, step, n);
	double back = 10 * log10(eOut[1] / eOut[0] * eIn[0] / eIn[1]);
	simCheck(fabs(back) < 3.5, __FILE__, __LINE__, "unvoiced level heard", "%.0f Hz voice: %+.1f dB against what went in", f0, back);
}

static void callPut(const uint8_t h[41], const char *text, int nf, bool end)
{
	static const uint8_t SC[3] = { 0x70, 0x4F, 0x93 }, SY[3] = { 0x55, 0x2D, 0x16 }, HS[3] = { 0xAA, 0x6E, 0x0A };
	uint8_t sd[13 * 6];

	for (int i = 0; i < 4; i++) { sd[i * 6] = (uint8_t)(0x40 + i); memcpy(&sd[i * 6 + 1], text + 5 * i, 5); }
	for (int i = 0; i < 9; i++)
	{
		int n = (i < 8) ? 5 : 1;
		memset(&sd[24 + i * 6], 0x66, 6);
		sd[24 + i * 6] = (uint8_t)(0x50 + n); memcpy(&sd[24 + i * 6 + 1], h + 5 * i, (size_t) n);
	}
	for (int i = 0; i < 64; i++) putBit((i & 1) == 0);
	putBytes(HS, 3);
	headerPut(h);
	int k = 0;
	for (int f = 0; f < nf; f++)
	{
		putBytes(voice[f % FRAMES], 9);
		if (f % 21 == 0) { putBytes(SY, 3); continue; }
		uint8_t d[3];
		for (int i = 0; i < 3; i++) d[i] = (uint8_t)(sd[(k * 3 + i) % (int) sizeof(sd)] ^ SC[i]);
		k++;
		putBytes(d, 3);
	}
	if (end) { static const uint8_t E[6] = { 0x55, 0x55, 0x55, 0x55, 0xC8, 0x7A }; putBytes(E, 6); }
}

// The radio's own transmitter: its symbol bytes back to bits (01: 1, 11: 0, anything else an error)
static int txBad;
static void symsPut(const uint8_t *p, unsigned n)
{
	for (unsigned i = 0; i < 4 * n; i++)
	{
		int s = (p[i >> 2] >> (6 - 2 * (i & 3))) & 3;
		if ((s & 1) == 0) txBad++;
		putBit(s == 1);
	}
}
static void txCallPut(dstar_tx_t *t, int nf)
{
	uint8_t o[DSTAR_TX_START_BYTES];
	dstar_tx_start(t, o); symsPut(o, DSTAR_TX_START_BYTES);
	for (int f = 0; f < nf; f++) { dstar_tx_frame(t, voice[f % FRAMES], o); symsPut(o, DSTAR_TX_FRAME_BYTES); }
	dstar_tx_end(o); symsPut(o, DSTAR_TX_END_BYTES);
}
static double bt = 0.5;                  // the Gaussian filter: an Icom radio's, 0.35 an MMDVM repeater's or hotspot's
static int rrcPulse;                     // the chip's pulse (root raised cosine, 0.2) in place of the Gaussian one
static double rrc(double x)
{
	const double a = 0.2, P = 3.14159265358979;
	if (fabs(x) < 1e-6) return 1 - a + 4 * a / P;
	if (fabs(fabs(x) - 1 / (4 * a)) < 1e-6) return a / sqrt(2) * ((1 + 2 / P) * sin(P / 4 / a) + (1 - 2 / P) * cos(P / 4 / a));
	return (sin(P * x * (1 - a)) + 4 * a * x * cos(P * x * (1 + a))) / (P * x * (1 - 16 * a * a * x * x));
}

// GMSK, BT 0.5: the frequency pulse is a bit long square through a Gaussian filter. 8 kHz samples
static double Q(double x) { return 0.5 * erfc(x / sqrt(2)); }
typedef struct { double level, noise, dc, ppm, lpHz, noiseLead, idleNoise; } ch_t;
static int16_t *modulate(const ch_t *c, uint32_t from, uint32_t *nOut)
{
	double T = 1.0 / 4800 * (1 + c->ppm * 1e-6), a = 2 * 3.14159265358979 * bt / 0.832554611, lp = 0, lp2 = 0;
	uint32_t lead = (uint32_t)(c->noiseLead * 8000), n = lead + (uint32_t)((nb - from) * T * 8000) + 4000;
	int16_t *o = malloc(n * 2);
	int OS = 4;
	double k = 1 - exp(-2 * 3.14159 * c->lpHz / (8000.0 * OS));

	for (uint32_t i = 0; i < n; i++)
	{
		double y = 0;
		for (int j = 0; j < OS; j++)
		{
			double t = ((double) i - lead + (double) j / OS) / 8000.0 / T;
			int m0 = (int) floor(t);
			double v = 0;
			bool on = (t >= 0) && (t < (double)(nb - from));
			for (int m = m0 - (rrcPulse ? 8 : 2); on && m <= m0 + (rrcPulse ? 8 : 2); m++)
				if (m >= 0 && (uint32_t) m < nb - from)
					v += (bits[from + m] ? 1 : -1) * (rrcPulse ? rrc(t - m - 0.5) : (Q(a * (t - m - 1)) - Q(a * (t - m))));
			y = on ? c->level * v + c->dc + c->noise * simRandn() * (c->lpHz > 0 ? 2 : 1) : c->idleNoise * simRandn() * 1.0;
			if (c->lpHz > 0) { lp += k * (y - lp); lp2 += k * (lp - lp2); y = lp2; }
		}
		o[i] = (int16_t)(y > 32767 ? 32767 : y < -32767 ? -32767 : y);
	}
	*nOut = n;
	return o;
}

static const air_profile_t prof = {
	.sym_rate = 4800, .levels = 2, .shape = AIR_SHAPE_GAUSS, .shape_param = 50, .dev_outer_hz = 1200,
	.timing = AIR_TIMING_CONTINUOUS, .sync_any_syms = 2016, .idle = 0x77, .nsyncs = 2,
	.sync = { { .id = DSTAR_SYNC_ID_DATA, .nsyms = 24, .max_errs = 3, .frame_at = 0, .syms = DSTAR_SYNC_SYMS_DATA },
		{ .id = DSTAR_SYNC_ID_HEADER, .nsyms = 24, .max_errs = 2, .frame_at = 0, .syms = DSTAR_SYNC_SYMS_HEADER } } };

static air_softmodem_t sm;
static dstar_rx_t rx;
static int8_t hs[660];
static int nHdr, nFrm, nEnd, nLost, vBad, mSync, left;
static bool reset;
static char my[DSTAR_CALL_CHARS], ur[DSTAR_CALL_CHARS], txt[21];
static uint8_t got[2000][9];
static void chunk(const air_chunk_t *c, void *ctx)
{
	(void) ctx;
	if (c->sync_at >= 0) mSync++;
	for (uint16_t i = 0; i < c->nsyms; i++)
	{
		if (c->sync_at >= 0 && i == c->sync_at) left = 24;
		dstar_event_t e = dstar_rx_bit(&rx, c->soft[i], left == 1);
		if (left) left--;
		if (e == DSTAR_EV_HEADER) nHdr++;
		if (e == DSTAR_EV_FRAME)
		{
			if (nFrm < 2000) memcpy(got[nFrm], rx.frame, 9);
			nFrm++; vBad += rx.voiceErrs;
			if (rx.hdrOk) { dstar_header_my(rx.hdr, my); dstar_header_ur(rx.hdr, ur); }
			strcpy(txt, rx.text);
		}
		if (e == DSTAR_EV_END) nEnd++;
		if (e == DSTAR_EV_LOST) nLost++;
		if (e == DSTAR_EV_END || e == DSTAR_EV_LOST) reset = true;
	}
}
static void run(const ch_t *c, uint32_t from)
{
	uint32_t n; int16_t *s = modulate(c, from, &n);
	nHdr = nFrm = nEnd = nLost = vBad = mSync = left = 0; my[0] = ur[0] = txt[0] = 0;
	dstar_rx_init(&rx, hs);
	air_softmodem_rx_open(&sm, &prof, 8000, 0, chunk, NULL);
	for (uint32_t i = 0; i + 256 <= n; i += 256)
	{
		air_softmodem_rx(&sm, s + i, 256, i * 125);
		if (reset) { air_softmodem_rx_reset(&sm); reset = false; }
	}
	free(s);
}

// A strong formant can make the pitch tracker follow a multiple of f0.
// Include a genuine high voice so correcting an octave cannot simply
// halve every high pitch. Use a new call for each onset.
static void txPitch(double hz, int strong)
{
	static mbe2400_state_t st;
	static mbe_est_state_t est;
	static mbe_params_t p;
	static int32_t buf[MBE_BUF_WORDS];
	mbe2400_enc_mem_t enc = { &st, &est, &p, buf };
	int good = 0;
	for (int trial = 0; trial < 8; trial++)
	{
		mbe2400_enc_init(&enc);
		for (int f = 0; f < 8; f++)
		{
			int16_t samples[160];
			uint8_t fr[9];
			uint16_t b[9];
			for (int j = 0; j < 160; j++)
			{
				double x = 0;
				for (int h = 1; h * hz < 3600; h++)
				{
					double phase = 6.283185307 * h * hz * (160 * f + j) / 8000 + trial * h * h * 0.31;
					x += (h == strong ? 5.0 : 1.0) * cos(phase) / sqrt(h);
				}
				samples[j] = (int16_t)(1500 * x);
			}
			mbe2400_enc_frame(&enc, samples, fr);
			mbe2400_frame_unpack(fr, b);
			double pitch = mbe2400_w0(b[0]) * (8000.0 / 4294967296.0);
			if (f && b[1] && fabs(pitch - hz) < 0.06 * hz) good++;
		}
	}
	simCheck(good >= 54, __FILE__, __LINE__, "TX pitch", "%.0f Hz harmonic %d: %d/56 voiced frames on pitch", hz, strong, good);
}

// Check what a receiver reconstructs, with separate predictor memory.
// Full-scale voiced and noise frames must leave space for synthesis.
static void txHeadroom(void)
{
	mbe2400_state_t tx, rx;
	mbe_params_t p, q;
	uint16_t b[9];
	double peaks[2] = {0};
	mbe2400_state_reset(&tx);
	mbe2400_state_reset(&rx);
	for (int f = 0; f < 100; f++)
	{
		int v = (f / 10) % 2;
		memset(&p, 0, sizeof p);
		p.L = mbe2400_pitch_harmonics(90);
		for (int k = 0; k < p.L; k++)
		{
			p.v[k] = v;
			p.a[k] = (int16_t)((v || k >= 25 ? 10 : 5) * 2048);
		}
		mbe2400_pack(&tx, 90, &p, b);
		mbe2400_unpack(&rx, b, &q);
		double energy = 0;
		for (int k = 0; k < q.L; k++) energy += exp2(q.a[k] / 1024.0);
		peaks[v] = fmax(peaks[v], sqrt(energy));
	}
	simCheck(peaks[1] > 900 && peaks[1] < 1450 && peaks[0] > 200 && peaks[0] < 450,
			__FILE__, __LINE__, "TX model headroom", "voiced %.1f, high-band noise %.1f", peaks[1], peaks[0]);
}

int main(void)
{
	uint8_t h[41], h2[41];
	ch_t c = { 8000, 0, 0, 0, 0, 0.5, 9000 };

	simBegin("dstar");
	simSeed(1);
	voiceMake();
	headerMake(h, "CQCQCQ", "TA8BMO", "ID51"); headerMake(h2, "DCS001CL", "TA1AAA", "");

	// The vocoder: the network's silence frame decodes to near silence; speech keeps its level
	{
		static mbe2400_state_t s; static mbe_params_t p; static mbe_state_t ms; static mbe_frame_t a, b; static int32_t buf[MBE_BUF_WORDS];
		mbe2400_mem_t m = { &s, &p, { &ms, &a, &b, buf } };
		static int16_t out[FRAMES * 160]; double e0 = 0, e1 = 0, es = 0; uint8_t errs, sumE = 0;
		mbe2400_dec_init(&m);
		for (int f = 0; f < FRAMES; f++) { mbe2400_dec_frame(&m, voice[f], &errs, &out[f * 160]); sumE |= errs; }
		for (int i = 0; i < FRAMES * 160; i++) { e0 += (double) pcmIn[i] * pcmIn[i]; e1 += (double) out[i] * out[i]; }
		simWavWrite(simOutPath("dstar_in.wav"), pcmIn, FRAMES * 160, 8000); simWavWrite(simOutPath("dstar_out.wav"), out, FRAMES * 160, 8000);
		mbe2400_dec_init(&m);
		for (int f = 0; f < 20; f++) { int16_t o[160]; mbe2400_dec_frame(&m, mbe2400_silence, &errs, o); for (int i = 0; i < 160; i++) es += (double) o[i] * o[i]; }
		simCheck(sumE == 0 && errs == 0, __FILE__, __LINE__, "vocoder frames without errors", "");
		simCheck(fabs(10 * log10(e1 / e0)) < 3, __FILE__, __LINE__, "speech level kept", "%.1f dB", 10 * log10(e1 / e0));
		simCheck(sqrt(es / 3200) < 60, __FILE__, __LINE__, "silence frame is quiet", "rms %.1f", sqrt(es / 3200));
	}

	static const struct { const char *n; double level, noise, dc, ppm, lp; int minF, maxErr; } T[] = {
		{ "clean", 8000, 0, 0, 0, 0, 200, 0 }, { "clean, narrow audio", 8000, 0, 0, 0, 2600, 200, 40 },
		{ "weak level", 2500, 0, 0, 0, 0, 200, 0 }, { "strong level", 16000, 0, 0, 0, 0, 200, 0 },
		{ "noise 14 dB", 8000, 1600, 0, 0, 0, 200, 20 }, { "noise 10 dB", 8000, 2500, 0, 0, 0, 199, 300 },
		{ "off +400 Hz", 8000, 800, 2667, 0, 0, 200, 20 }, { "off -400 Hz", 8000, 800, -2667, 0, 0, 200, 20 },
		{ "clock +20 ppm", 8000, 800, 0, 20, 0, 200, 20 }, { "clock -20 ppm", 8000, 800, 0, -20, 0, 200, 20 } };
	for (unsigned i = 0; i < sizeof(T) / sizeof(T[0]); i++)
	{
		nb = 0; callPut(h, "Merhaba D-STAR 73   ", FRAMES, true);
		c.level = T[i].level; c.noise = T[i].noise; c.dc = T[i].dc; c.ppm = T[i].ppm; c.lpHz = T[i].lp;
		run(&c, 0);
		simCheck(nHdr == 1 && nFrm >= T[i].minF && nFrm <= 200 && nEnd == 1 && nLost == 0 && vBad <= T[i].maxErr && !strcmp(my, "TA8BMO/ID51") && !strcmp(ur, "CQCQCQ") &&
				!strcmp(txt, "Merhaba D-STAR 73"), __FILE__, __LINE__, T[i].n, "hdr %d frames %d voice errs %d end %d lost %d my '%s' ur '%s' text '%s'", nHdr, nFrm, vBad, nEnd, nLost, my, ur, txt);
	}
	// An MMDVM repeater (BT 0.35) through the receiver's narrow audio, 16 s calls at many sample phases and offsets
	// (GitHub issue #16: not one of its syncs was taken, the timing was the call's first guess)
	{
		const int N = 800;
		int hdrs = 0, frames = 0, ends = 0, lost = 0, syncs = 0; long bad = 0;

		bt = 0.35;
		for (int r = 0; r < 10; r++)
		{
			c = (ch_t) { 8000, 1200, (r % 5 - 2) * 400, (r % 3 - 1) * 15, 3500, 0.5 + r * 0.0137, (r & 1) ? 9000 : 0 };
			nb = 0; callPut(h, "Merhaba D-STAR 73   ", N, true); run(&c, 0);
			hdrs += nHdr; frames += nFrm; ends += nEnd; lost += nLost; syncs += mSync;
			for (int f = 0; nFrm == N && f < N; f++) for (int k = 0; k < 9; k++) bad += __builtin_popcount(got[f][k] ^ voice[f % FRAMES][k]);
		}
		bt = 0.5;
		simCheck(hdrs >= 9 && frames >= 10 * N - 10 && ends == 10 && lost == 0 && syncs >= 380 && bad < 72L * N * 10 / 500, __FILE__, __LINE__, "repeater's pulse",
				"hdr %d of 10, frames %d of %d, syncs %d, end %d lost %d, bit errors %.3f%%", hdrs, frames, 10 * N, syncs, ends, lost, 100.0 * bad / (72.0 * N * 10));
	}
	c = (ch_t) { 8000, 1200, 500, 5, 0, 0.5, 9000 };
	// Late entry: the first 1.3 s not heard
	nb = 0; callPut(h, "Merhaba D-STAR 73   ", FRAMES, true); run(&c, 64 + 24 + 660 + 96 * 45 + 37);
	simCheck(nHdr == 0 && nFrm > 125 && nEnd == 1 && !strcmp(my, "TA8BMO/ID51"), __FILE__, __LINE__, "late entry", "frames %d of 154, my '%s' text '%s' end %d", nFrm, my, txt, nEnd);
	// Two calls a short pause apart, the second one's bits not on the first one's grid
	nb = 0; callPut(h, "Merhaba D-STAR 73   ", 60, true); for (int i = 0; i < 480; i++) putBit((int)(simRand() >> 9)); callPut(h2, "ikinci              ", 60, true); run(&c, 0);
	simCheck(nHdr == 2 && nFrm == 120 && nEnd == 2 && !strcmp(my, "TA1AAA") && !strcmp(ur, "DCS001CL"), __FILE__, __LINE__, "two calls", "hdr %d frames %d end %d my '%s' ur '%s'", nHdr, nFrm, nEnd, my, ur);
	// The carrier gone without the end pattern
	nb = 0; callPut(h, "Merhaba D-STAR 73   ", 60, false); run(&c, 0);
	simCheck(nHdr == 1 && nFrm >= 60 && nFrm < 78 && nLost == 1, __FILE__, __LINE__, "no end", "frames %d lost %d", nFrm, nLost);
	// FM noise alone, ten minutes
	nb = 0; c.noiseLead = 600; run(&c, 0);
	simCheck(nFrm == 0 && nHdr == 0, __FILE__, __LINE__, "ten minutes of noise", "frames %d hdr %d modem syncs %d, headers tried %u", nFrm, nHdr, mSync, (unsigned) rx.headersBad);
	// The radio's transmitter, with the chip's pulse: the same bits as the test's own header, and back through the receiver
	{
		static dstar_tx_t tx;
		c = (ch_t) { 8000, 800, 1667, 5, 0, 0.5, 9000 };
		rrcPulse = 1;
		dstar_tx_init(&tx, "       E", "TA8BMO B", "TA8BMO G", "TA8BMO", "UV38", "OpenGD77 All Mode");
		simCheck(tx.hdr[0] == 0x40 && !memcmp(&tx.hdr[3], "TA8BMO GTA8BMO B       ETA8BMO  UV38", 36), __FILE__, __LINE__, "header fields", "");
		nb = 0; txBad = 0; txCallPut(&tx, FRAMES);
		uint32_t own = nb; static uint8_t ref[1000]; memcpy(ref, &bits[88], 660);
		nb = 100000; headerPut(tx.hdr);
		simCheck(txBad == 0 && own == 64 + 24 + 660 + 96 * FRAMES + 48 && !memcmp(ref, &bits[100000], 660), __FILE__, __LINE__, "the same header bits", "");
		nb = own; run(&c, 0);
		int same = 1; for (int f = 0; f < FRAMES; f++) same &= !memcmp(got[f], voice[f], 9);
		simCheck(nHdr == 1 && nFrm == FRAMES && nEnd == 1 && nLost == 0 && vBad == 0 && same && !memcmp(rx.hdr, tx.hdr, 41) && !strcmp(txt, "OpenGD77 All Mode"), __FILE__, __LINE__,
				"own transmitter heard", "hdr %d frames %d errs %d end %d same %d text '%s'", nHdr, nFrm, vBad, nEnd, same, txt);
		run(&c, 88 + 660 + 96 * 20 + 37);
		simCheck(nHdr == 0 && nEnd == 1 && !strcmp(my, "TA8BMO/UV38"), __FILE__, __LINE__, "own transmitter, late entry", "frames %d my '%s'", nFrm, my);
	}
	unvoicedLevel(100); unvoicedLevel(150); unvoicedLevel(220);
	txPitch(170, 2); txPitch(100, 4); txPitch(340, 1);
	txHeadroom();
	return simEnd();
}
