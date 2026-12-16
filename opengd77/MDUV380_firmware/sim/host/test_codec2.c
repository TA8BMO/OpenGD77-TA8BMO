// TA8BMO simulation: the radio's Codec2 3200 (rfCodec2.c) against the original codec2 1.2.0 library.
//   exact     rfCodec2.c built with C2_HOST_EXACT (the original's double constants): the bits of codec2's own test
//             recording (hts1a, 3 s) must be the original encoder's bit for bit, and the original's bits decoded must
//             be the original decoder's samples exactly. The scratch is filled with garbage before every call: a
//             buffer read before it is written shows up as a difference
//   float     rfCodec2.c as the radio builds it (float constants): how many frames still come out the same, and how
//             far its decoded samples are from the original's (SNR)
//   silence   digital silence's frame (M17 sends a fixed one when the microphone has nothing)
//   robust    random frames decoded (what noise past the FEC gives): no sample stuck, the decoder carries on
// The reference files (sim/testdata) were made with the original library: c2enc 3200 / c2dec 3200.
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "sim_common.h"
#include "functions/rfCodec2.h"

// The exact build: rfCodec2.c once more, with the original's constants and its functions renamed
#define C2_HOST_EXACT
#define c2_enc_init c2x_enc_init
#define c2_encode   c2x_encode
#define c2_dec_init c2x_dec_init
#define c2_decode   c2x_decode
#include "../../application/source/functions/rfCodec2.c"
#undef c2_enc_init
#undef c2_encode
#undef c2_dec_init
#undef c2_decode

static uint8_t scratch[C2_SCRATCH_BYTES] __attribute__((aligned(8)));

static void *dirty(void)
{
	for (uint32_t i = 0; i < sizeof(scratch); i++)
	{
		scratch[i] = (uint8_t)(0xA5u ^ (i * 37u));
	}
	return scratch;
}

static void *readFile(const char *name, uint32_t *len)
{
	const char *dir = getenv("SIM_TESTDATA");
	char path[512];

	snprintf(path, sizeof(path), "%s/%s", (dir && dir[0]) ? dir : "testdata", name);
	FILE *f = fopen(path, "rb");

	if (f == NULL)
	{
		*len = 0;
		return NULL;
	}
	fseek(f, 0, SEEK_END);
	long n = ftell(f);

	fseek(f, 0, SEEK_SET);
	void *p = malloc((size_t)n);

	*len = (uint32_t)fread(p, 1, (size_t)n, f);
	fclose(f);
	return p;
}

static double snrDb(const int16_t *ref, const int16_t *x, uint32_t n)
{
	double s = 1e-9, e = 1e-9;

	for (uint32_t i = 0; i < n; i++)
	{
		double d = (double)ref[i] - (double)x[i];

		s += (double)ref[i] * ref[i];
		e += d * d;
	}
	return 10.0 * log10(s / e);
}

int main(void)
{
	simBegin("codec2");

	uint32_t pcmLen, bitLen, decLen;
	int16_t *pcm = readFile("c2_hts1a.raw", &pcmLen);
	uint8_t *refBits = readFile("c2_hts1a_3200.bit", &bitLen);
	int16_t *refDec = readFile("c2_hts1a_3200_dec.raw", &decLen);

	CHECK((pcm != NULL) && (refBits != NULL) && (refDec != NULL), "reference files (sim/testdata/c2_hts1a*)", "%s", "missing");
	if ((pcm == NULL) || (refBits == NULL) || (refDec == NULL))
	{
		return simEnd();
	}
	uint32_t frames = pcmLen / (2u * C2_FRAME_SAMPLES);

	CHECK((bitLen == frames * C2_FRAME_BYTES) && (decLen == pcmLen), "reference files' lengths", "%u frames, %u bit bytes, %u samples",
			frames, bitLen, decLen / 2u);

	// exact
	c2_enc_t enc;
	c2_dec_t dec;
	uint8_t bits[C2_FRAME_BYTES];
	int16_t out[C2_FRAME_SAMPLES];
	uint32_t same = 0, firstBad = 0xFFFFFFFFu;

	c2x_enc_init(&enc);
	for (uint32_t f = 0; f < frames; f++)
	{
		c2x_encode(&enc, bits, &pcm[f * C2_FRAME_SAMPLES], dirty());
		if (memcmp(bits, &refBits[f * C2_FRAME_BYTES], C2_FRAME_BYTES) == 0)
		{
			same++;
		}
		else if (firstBad == 0xFFFFFFFFu)
		{
			firstBad = f;
		}
	}
	CHECK(same == frames, "exact: encoder bits = the original's", "%u of %u frames (first different: %d)", same, frames, (int)firstBad);

	uint32_t sameSamples = 0;

	c2x_dec_init(&dec);
	firstBad = 0xFFFFFFFFu;
	for (uint32_t f = 0; f < frames; f++)
	{
		c2x_decode(&dec, out, &refBits[f * C2_FRAME_BYTES], dirty());
		for (uint32_t i = 0; i < C2_FRAME_SAMPLES; i++)
		{
			if (out[i] == refDec[f * C2_FRAME_SAMPLES + i])
			{
				sameSamples++;
			}
			else if (firstBad == 0xFFFFFFFFu)
			{
				firstBad = f;
			}
		}
	}
	CHECK(sameSamples == frames * C2_FRAME_SAMPLES, "exact: decoder samples = the original's", "%u of %u (first frame different: %d)",
			sameSamples, frames * C2_FRAME_SAMPLES, (int)firstBad);

	// float, as the radio builds it
	int16_t *dec2 = malloc(pcmLen);
	uint32_t sameF = 0;
	uint32_t bitDiff = 0;

	c2_enc_init(&enc);
	for (uint32_t f = 0; f < frames; f++)
	{
		c2_encode(&enc, bits, &pcm[f * C2_FRAME_SAMPLES], dirty());
		if (memcmp(bits, &refBits[f * C2_FRAME_BYTES], C2_FRAME_BYTES) == 0)
		{
			sameF++;
		}
		for (int k = 0; k < C2_FRAME_BYTES; k++)
		{
			bitDiff += (uint32_t)__builtin_popcount(bits[k] ^ refBits[f * C2_FRAME_BYTES + k]);
		}
	}
	simNote("float encoder: %u of %u frames the original's bit for bit, %u bits of %u differ", sameF, frames, bitDiff, frames * 64u);
	CHECK(sameF >= (frames * 9u) / 10u, "float: encoder bits nearly the original's", "%u of %u frames", sameF, frames);

	c2_dec_init(&dec);
	for (uint32_t f = 0; f < frames; f++)
	{
		c2_decode(&dec, &dec2[f * C2_FRAME_SAMPLES], &refBits[f * C2_FRAME_BYTES], dirty());
	}
	double snr = snrDb(refDec, dec2, frames * C2_FRAME_SAMPLES);
	double meanDb = 0.0, maxDb = 0.0;
	uint32_t loud = 0;

	// The phases (and so the waveform) drift apart a little with float rounding - a harmonic whose bin index rounds
	// the other way, the excitation phase's wrap - which the ear does not hear; each frame's level must stay the same
	for (uint32_t f = 0; f < frames; f++)
	{
		double a = 1.0, b = 1.0;

		for (uint32_t i = 0; i < C2_FRAME_SAMPLES; i++)
		{
			a += (double)refDec[f * C2_FRAME_SAMPLES + i] * refDec[f * C2_FRAME_SAMPLES + i];
			b += (double)dec2[f * C2_FRAME_SAMPLES + i] * dec2[f * C2_FRAME_SAMPLES + i];
		}
		if (a > (C2_FRAME_SAMPLES * 300.0 * 300.0))
		{
			double d = fabs(10.0 * log10(a / b));

			meanDb += d;
			maxDb = (d > maxDb) ? d : maxDb;
			loud++;
		}
	}
	meanDb /= (loud ? loud : 1u);
	simNote("float decoder: waveform SNR against the original's %.1f dB; frame level difference mean %.2f dB, max %.2f dB (%u frames)",
			snr, meanDb, maxDb, loud);
	// A single frame may be a few dB off: an unvoiced frame is noise with random phases, and the original decoder started
	// from another random seed already differs from itself by up to 4.7 dB in one frame here (mean 0.17 to 0.29 dB)
	CHECK((meanDb < 0.5) && (maxDb < 5.0), "float: decoder's frame levels = the original's", "mean %.2f dB, max %.2f dB", meanDb, maxDb);

	// The encoded speech decoded again, both float: the codec's own round trip, against the original's
	c2_enc_init(&enc);
	c2_dec_init(&dec);
	for (uint32_t f = 0; f < frames; f++)
	{
		c2_encode(&enc, bits, &pcm[f * C2_FRAME_SAMPLES], dirty());
		c2_decode(&dec, &dec2[f * C2_FRAME_SAMPLES], bits, dirty());
	}
	snr = snrDb(refDec, dec2, frames * C2_FRAME_SAMPLES);
	simNote("float encode + decode: SNR against the original's round trip %.1f dB", snr);
	CHECK(snr > 10.0, "float: round trip close to the original's", "%.1f dB", snr);

	// silence
	int16_t zero[C2_FRAME_SAMPLES];

	memset(zero, 0, sizeof(zero));
	c2_enc_init(&enc);
	for (int f = 0; f < 10; f++)
	{
		c2_encode(&enc, bits, zero, dirty());
	}
	simNote("digital silence encodes as %02X %02X %02X %02X %02X %02X %02X %02X", bits[0], bits[1], bits[2], bits[3], bits[4], bits[5],
			bits[6], bits[7]);

	static const uint8_t m17Silence[C2_FRAME_BYTES] = { 0x01, 0x00, 0x09, 0x43, 0x9C, 0xE4, 0x21, 0x08 };
	int32_t peak = 0;

	c2_dec_init(&dec);
	for (int f = 0; f < 25; f++)
	{
		c2_decode(&dec, out, m17Silence, dirty());
		for (int i = 0; i < C2_FRAME_SAMPLES; i++)
		{
			peak = (abs(out[i]) > peak) ? abs(out[i]) : peak;
		}
	}
	CHECK(peak < 200, "M17's silence frame decodes quiet", "peak %d", (int)peak);

	// robust
	uint32_t stuck = 0;
	int16_t last = 0;

	simSeed(17);
	c2_dec_init(&dec);
	for (int f = 0; f < 2000; f++)
	{
		for (int k = 0; k < C2_FRAME_BYTES; k++)
		{
			bits[k] = (uint8_t)simRand();
		}
		c2_decode(&dec, out, bits, dirty());
		stuck += (out[C2_FRAME_SAMPLES - 1] == last) ? 1u : 0u;
		last = out[C2_FRAME_SAMPLES - 1];
	}
	CHECK(stuck < 200, "random frames: the decoder runs on", "%u of 2000 frames ended on the same sample", stuck);

	free(dec2);
	free(pcm);
	free(refBits);
	free(refDec);
	return simEnd();
}
