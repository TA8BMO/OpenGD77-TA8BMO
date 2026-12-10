// TA8BMO simulation: C4FM transmitter and receive channel (sim_c4fm.h)
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "sim_c4fm.h"
#include "sim_common.h"
#include "functions/rfAirSyms.h"

#define FS        8000.0
#define SPAN_SYMS 8

void simC4fmDefaults(simC4fm_t *c)
{
	memset(c, 0, sizeof(*c));
	c->symRate = 4800.0f;
	c->outer = 6000.0f;
	c->rolloff = 0.2f;
}

// The transmit pulse, t in symbols. C4FM (TIA-102.BAAA): a raised cosine times x / sin(x) - the receiver's integrate and
// dump over one symbol (what the soft modem's C4FM filter is) undoes the x / sin(x), and the whole channel is the raised
// cosine. Plain: the raised cosine at the discriminator already (a receiver with no such filter would want that).
// Made once as a table by integrating the spectrum.
#define PULSE_RES  64
#define PULSE_LEN  (2 * SPAN_SYMS * PULSE_RES + 1)
static double pulseTab[PULSE_LEN];
static double pulseRolloff = -1.0;
static bool pulseC4fm;
static bool pulseRoot;

static void pulseMake(double a, bool c4fm, bool root)
{
	const int nf = 4000;
	double fmax = (1.0 + a) / 2.0, peak = 0.0;

	for (int k = 0; k < PULSE_LEN; k++)
	{
		double t = ((double)(k - (SPAN_SYMS * PULSE_RES))) / PULSE_RES, v = 0.0;

		for (int i = 0; i < nf; i++)
		{
			double f = (i + 0.5) * fmax / nf, h;

			if (f <= (1.0 - a) / 2.0)
			{
				h = 1.0;
			}
			else
			{
				h = 0.5 * (1.0 + cos((M_PI / a) * (f - ((1.0 - a) / 2.0))));
			}
			if (root)
			{
				h = sqrt(h);
			}
			else if (c4fm)
			{
				h *= (M_PI * f) / sin(M_PI * f);
			}
			v += h * cos(2.0 * M_PI * f * t);
		}
		pulseTab[k] = v;
		if (fabs(v) > peak)
		{
			peak = fabs(v);
		}
	}
	for (int k = 0; k < PULSE_LEN; k++)
	{
		pulseTab[k] /= peak;
	}
	pulseRolloff = a;
	pulseC4fm = c4fm;
	pulseRoot = root;
}

static double pulse(double t)
{
	double x = (t * PULSE_RES) + (SPAN_SYMS * PULSE_RES);
	int i = (int) floor(x);

	if ((i < 0) || (i >= (PULSE_LEN - 1)))
	{
		return 0.0;
	}
	return pulseTab[i] + ((x - i) * (pulseTab[i + 1] - pulseTab[i]));
}

static uint8_t symAt(const uint8_t *packed, uint32_t m)
{
	return air_sym_get(packed + (m >> 2), (uint16_t)(m & 3u));
}

int16_t *simC4fmModulate(const simC4fm_t *c, const uint8_t *packed, uint32_t nsyms, uint32_t *nOut)
{
	double T = 1.0 / ((double) c->symRate * (1.0 + ((double) c->clockPpm * 1e-6)));
	uint32_t n = (uint32_t)(((double)(nsyms + SPAN_SYMS) * T) * FS);
	int16_t *out = malloc(sizeof(int16_t) * (n + 1));
	double scale = (double) c->outer / 3.0 * (c->invert ? -1.0 : 1.0);

	if ((pulseRolloff != (double) c->rolloff) || (pulseC4fm != !c->plainRc) || (pulseRoot != c->rootRc))
	{
		pulseMake(c->rolloff, !c->plainRc, c->rootRc);
	}

	for (uint32_t k = 0; k < n; k++)
	{
		double ts = ((double) k / FS) / T;   // in symbols
		int32_t n0 = (int32_t) floor(ts);
		double v = 0.0;

		for (int32_t m = n0 - SPAN_SYMS; m <= (n0 + SPAN_SYMS); m++)
		{
			if ((m >= 0) && ((uint32_t) m < nsyms))
			{
				v += air_sym_level(symAt(packed, (uint32_t) m)) * pulse(ts - (double) m);
			}
		}
		v = (v * scale) + c->dc + ((double) c->noise * simRandn());
		if (v > 32767.0) v = 32767.0;
		if (v < -32768.0) v = -32768.0;
		out[k] = (int16_t) lrint(v);
	}
	*nOut = n;
	return out;
}

void simSymsPut(simSyms_t *s, uint8_t dibit)
{
	if (((s->n >> 2) + 1) >= s->cap)
	{
		uint32_t old = s->cap;

		s->cap = s->cap ? (s->cap * 2) : 4096;
		s->p = realloc(s->p, s->cap);
		memset(s->p + old, 0, s->cap - old);
	}
	air_sym_put(s->p + (s->n >> 2), (uint16_t)(s->n & 3u), dibit);
	s->n++;
}

void simSymsCopy(simSyms_t *s, const uint8_t *packed, uint32_t first, uint32_t n)
{
	for (uint32_t i = 0; i < n; i++)
	{
		simSymsPut(s, symAt(packed, first + i));
	}
}

void simSymsIdle(simSyms_t *s, uint32_t n, uint8_t idleByte)
{
	for (uint32_t i = 0; i < n; i++)
	{
		simSymsPut(s, (uint8_t)((idleByte >> (6 - (2 * (i & 3u)))) & 3u));
	}
}

void simSymsFree(simSyms_t *s)
{
	free(s->p);
	memset(s, 0, sizeof(*s));
}
