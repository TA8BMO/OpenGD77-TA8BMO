/*
 * Codec2 3200 bit/s, encoder and decoder (rfCodec2.h).
 *
 * Taken from codec2 1.2.0 (https://github.com/drowe67/codec2): codec2.c, sine.c, nlp.c, quantise.c, lpc.c, lsp.c,
 * interp.c, phase.c, postfilter.c, pack.c, kiss_fft.c, kiss_fftr.c. Their notices:
 *
 *   codec2.c       Copyright (C) 2010 David Rowe
 * Modifications Copyright (C) 2026 TA8BMO (see LICENSE-TA8BMO.txt)
 *   sine.c         Copyright (C) 1990-2010 David Rowe
 *   nlp.c          Copyright (C) 2009 David Rowe
 *   quantise.c     David Rowe
 *   lpc.c          Copyright (C) 2009-2012 David Rowe
 *   lsp.c          Copyright (C) 2009 David Rowe
 *   interp.c       Copyright (C) 2009 David Rowe
 *   phase.c        Copyright (C) 2009 David Rowe
 *   postfilter.c   Copyright (C) 2009 David Rowe
 *   pack.c         Copyright (C) 2010 Perens LLC <bruce@perens.com>
 *
 *   All rights reserved.
 *
 *   This program is free software; you can redistribute it and/or modify it under the terms of the GNU Lesser General
 *   Public License version 2.1, as published by the Free Software Foundation. This program is distributed in the hope
 *   that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 *   FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.
 *
 *   You should have received a copy of the GNU Lesser General Public License along with this program; if not, see
 *   <http://www.gnu.org/licenses/>. (LICENSE.codec2 next to this file.)
 *
 *   kiss_fft.c     Copyright (c) 2003-2010, Mark Borgerding
 *   kiss_fftr.c    Copyright (c) 2003-2004, Mark Borgerding
 *
 *   All rights reserved.
 *
 *   Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
 *   following conditions are met:
 *     * Redistributions of source code must retain the above copyright notice, this list of conditions and the
 *       following disclaimer.
 *     * Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the
 *       following disclaimer in the documentation and/or other materials provided with the distribution.
 *     * Neither the author nor the names of any contributors may be used to endorse or promote products derived from
 *       this software without specific prior written permission.
 *
 *   THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
 *   INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 *   DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 *   SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 *   SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 *   WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE
 *   USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 * Some routines and codebook data (December 2026) are adapted from Codec2-mod by Wojciech Kaczmarski SP5WWP and the
 * M17 Project (https://github.com/M17-Project/Codec2-mod), a reworked extraction of the same codec2 3200 bit/s mode,
 * distributed under the same GNU Lesser General Public License version 2.1.
 *
 * Changes from the original (10 Dec 2026, TA8BMO, for the MD-UV380 All Mode firmware):
 *   - Only CODEC2_MODE_3200 at 8 kHz; every other mode, rate and option is gone, and so is the codec2.h interface:
 *     c2_enc_init / c2_encode / c2_dec_init / c2_decode (rfCodec2.h) take the place of codec2_create /
 *     codec2_encode_3200 / codec2_decode_3200.
 *   - No malloc: the encoder's and the decoder's kept state are the caller's structs; the large arrays the original
 *     keeps on the stack (the FFT buffers, aks_to_M2's and lpc_post_filter's) are in a scratch block the caller lends
 *     each call (c2_scratch_t below), some of them sharing its memory where one is dead before the next is used.
 *   - The tables the original computes in codec2_create (FFT twiddles, the analysis windows w and W, the synthesis
 *     window Pn, the pitch estimator's window) are constants in flash (rfCodec2Tab.c, dumped from the original's own
 *     set-up), with the pitch estimator's FIR and the 3200 LSP codebooks (codebookd.c).
 *   - kiss_fft: only what the 512-point complex and real FFTs need (radix 4 and 2), one twiddle table (the 256-point
 *     and the inverse twiddles are the 512-point forward ones, every second one and conjugated: the original's are
 *     exactly these). kiss_fftr's combine step runs in place in the output, so no tmpbuf.
 *   - In analyse_one_frame the pitch estimator runs before dft_speech (it does not use Sw), so their FFTs can share
 *     memory. The results are the same.
 *   - MAX_AMP is 80 (at 8 kHz no model has more harmonics: L <= p_max / 2). codec2_rand's seed is the decoder's.
 *   - Arithmetic in float: the original's double constants are float ones (C2K), so that the Cortex-M4's FPU does all
 *     of it. Built with C2_HOST_EXACT the constants are the original's doubles again, and the PC test
 *     (sim/host/test_codec2.c) checks the bits and samples against the original library.
 *   - The decoder's slow math (16 Dec 2026; not in the C2_HOST_EXACT build): the radio's Cortex-M4 runs at 72 MHz and
 *     the decoder as it was took half of it. The post filter's 256 sqrtf + powf per 10 ms are one quick power each
 *     (c2_pow02), and each harmonic's phase is kept as a unit vector in H instead of an angle, so its atan2f, cosf and
 *     sinf are gone (C2_PHASOR); a voiced frame's excitation turns by a complex product, an unvoiced one's random
 *     phase comes from the FFT's twiddle table. The two forward FFTs that only gave the power spectrum of the eleven
 *     LPC coefficients are a cosine sum of their autocorrelation (lpc_power), and the filter's phase is worked out at
 *     the harmonics alone. The butterflies of size one skip their multiplications by one, and this file is built
 *     for speed (-O2).
 *   - On the radio the code and the tables are in the flash after the DMR vocoder (C2_HI_CODE, C2_HI_CONST).
 */
#include <string.h>
#include <math.h>

#include "functions/rfCodec2.h"

#if defined(__arm__)
#pragma GCC optimize ("O2")
#endif

#ifdef C2_HOST_EXACT
#define C2K(x)          x
#else
#define C2K(x)          x##f
#endif

#define PI              C2K(3.141592654)
#define TWO_PI          C2K(6.283185307)
#define FFT_ENC         512
#define FFT_DEC         512
#define MAX_AMP         80
#define LPC_ORD         C2_LPC_ORD
#define N_SAMP          C2_N_SAMP
#define M_PITCH         C2_M_PITCH
#define NW              279            // the analysis window's width
#define P_MIN           20             // pitch period limits, samples (2.5 and 20 ms)
#define P_MAX           160
#define WO_MIN          0.0392699093f  // c2const.Wo_min and Wo_max as the original stores them (float)
#define WO_MAX          0.314159274f
#define WO_BITS         7
#define E_BITS          5
#define E_MIN_DB        C2K(-10.0)
#define E_MAX_DB        C2K(40.0)
#define V_THRESH        C2K(6.0)
#define LPCPF_BETA      0.2f           // the decoder's beta and gamma are floats in the original's struct
#define LPCPF_GAMMA     0.5f
#define LSP_DELTA1      C2K(0.01)
#define LSPD_K          32             // entries in each of the ten LSP difference codebooks (5 bits)
#define LSPD_BITS       5
#define POW10F(x)       expf(2.302585092994046f * (x))
#define CODEC2_RAND_MAX 32767

#if !defined(C2_HOST_EXACT)
#define C2_PHASOR       // the phases as unit vectors, the quick power: see the changes above
#endif

// nlp.c
#define PE_FFT_SIZE     512
#define DEC             5
#define SAMPLE_RATE     8000
#define COEFF           C2K(0.95)
#define CNLP            C2K(0.3)
#define NLP_NTAP        C2_NLP_NTAP

// postfilter.c
#define BG_THRESH       C2K(40.0)
#define BG_BETA         C2K(0.1)
#define BG_MARGIN       C2K(6.0)

// rfCodec2Tab.c
extern const float c2TabTw512[2 * FFT_ENC];
extern const float c2TabSuper[FFT_ENC / 2];
extern const float c2TabW[M_PITCH];
extern const float c2TabWW[FFT_ENC];
extern const float c2TabPn[2 * N_SAMP];
extern const float c2TabNlpW[M_PITCH / DEC];
extern const float c2TabNlpFir[NLP_NTAP];


typedef struct
{
	float real;
	float imag;
} COMP;

typedef struct
{
	float Wo;
	int L;
	float A[MAX_AMP + 1];
	float phi[MAX_AMP + 1];
	int voiced;
} MODEL;

typedef union
{
	struct
	{
		COMP in[FFT_ENC];             // an FFT's input; then speech_to_uq_lsps' windowed speech
		COMP out[FFT_ENC];            // the pitch estimator's spectrum, then the speech's (Sw)
		MODEL model;
	} e;
	struct
	{
		COMP Aw[FFT_ENC / 2 + 1];
		union
		{
			float Pw[FFT_ENC / 2];
			COMP H[MAX_AMP + 1];  // sample_phase's, once Pw is done with
		} p;
		float buf[FFT_ENC];           // aks_to_M2's a, lpc_post_filter's x then Rw, synthesise's sw_
		COMP Ww[FFT_ENC / 2 + 1];     // lpc_post_filter's, then synthesise's Sw_
		MODEL model;
	} d;
} c2_scratch_t;

_Static_assert(sizeof(c2_scratch_t) <= C2_SCRATCH_BYTES, "C2_SCRATCH_BYTES is too small");
_Static_assert((P_MAX / 2) <= MAX_AMP, "MAX_AMP must hold every harmonic");

// ---------------------------------------------------------------------------
// kiss_fft / kiss_fftr
// ---------------------------------------------------------------------------
typedef struct
{
	uint16_t stride;      // 512 / nfft: steps through the 512-point twiddle table
	uint8_t inverse;
	const uint16_t *factors;
} c2_fft_t;

static const uint16_t fac512[] = { 4, 128, 4, 32, 4, 8, 4, 2, 2, 1 };
static const uint16_t fac256[] = { 4, 64, 4, 16, 4, 4, 4, 1 };
static const c2_fft_t fft512 = { 1u, 0u, fac512 };
static const c2_fft_t fft256f = { 2u, 0u, fac256 };
static const c2_fft_t fft256i = { 2u, 1u, fac256 };

#define C_MUL(m, a, b)  do { (m).real = (a).real * (b).real - (a).imag * (b).imag; \
				(m).imag = (a).real * (b).imag + (a).imag * (b).real; } while (0)
#define C_ADD(r, a, b)  do { (r).real = (a).real + (b).real; (r).imag = (a).imag + (b).imag; } while (0)
#define C_SUB(r, a, b)  do { (r).real = (a).real - (b).real; (r).imag = (a).imag - (b).imag; } while (0)
#define C_ADDTO(r, a)   do { (r).real += (a).real; (r).imag += (a).imag; } while (0)
#define HALF_OF(x)      ((x) * C2K(0.5))

C2_HI_CODE static inline COMP twid(const c2_fft_t *f, uint32_t k)
{
	uint32_t i = 2u * k * f->stride;
	COMP t;

	t.real = c2TabTw512[i];
	t.imag = (f->inverse ? -c2TabTw512[i + 1u] : c2TabTw512[i + 1u]);
	return t;
}

C2_HI_CODE static void kf_bfly2(COMP *Fout, uint32_t fstride, const c2_fft_t *f, uint32_t m)
{
	COMP *Fout2 = Fout + m;
	uint32_t tw = 0;

	do
	{
		COMP t;
		COMP w = twid(f, tw);

		C_MUL(t, *Fout2, w);
		tw += fstride;
		C_SUB(*Fout2, *Fout, t);
		C_ADDTO(*Fout, t);
		++Fout2;
		++Fout;
	} while (--m);
}

C2_HI_CODE static void kf_bfly4(COMP *Fout, uint32_t fstride, const c2_fft_t *f, uint32_t m)
{
	uint32_t k = m;
	uint32_t t1 = 0;
	uint32_t t2 = 0;
	uint32_t t3 = 0;
	const uint32_t m2 = 2u * m;
	const uint32_t m3 = 3u * m;
	COMP s[6];
	COMP w;

	do
	{
		w = twid(f, t1);
		C_MUL(s[0], Fout[m], w);
		w = twid(f, t2);
		C_MUL(s[1], Fout[m2], w);
		w = twid(f, t3);
		C_MUL(s[2], Fout[m3], w);
		C_SUB(s[5], *Fout, s[1]);
		C_ADDTO(*Fout, s[1]);
		C_ADD(s[3], s[0], s[2]);
		C_SUB(s[4], s[0], s[2]);
		C_SUB(Fout[m2], *Fout, s[3]);
		t1 += fstride;
		t2 += 2u * fstride;
		t3 += 3u * fstride;
		C_ADDTO(*Fout, s[3]);
		if (f->inverse)
		{
			Fout[m].real = s[5].real - s[4].imag;
			Fout[m].imag = s[5].imag + s[4].real;
			Fout[m3].real = s[5].real + s[4].imag;
			Fout[m3].imag = s[5].imag - s[4].real;
		}
		else
		{
			Fout[m].real = s[5].real + s[4].imag;
			Fout[m].imag = s[5].imag - s[4].real;
			Fout[m3].real = s[5].real - s[4].imag;
			Fout[m3].imag = s[5].imag + s[4].real;
		}
		++Fout;
	} while (--k);
}

// kf_bfly4 with m = 1: every twiddle is one
C2_HI_CODE static void kf_bfly4_1(COMP *Fout, uint8_t inverse)
{
	COMP a, b, c, d;

	C_SUB(b, Fout[0], Fout[2]);
	C_ADD(a, Fout[0], Fout[2]);
	C_ADD(c, Fout[1], Fout[3]);
	C_SUB(d, Fout[1], Fout[3]);
	C_ADD(Fout[0], a, c);
	C_SUB(Fout[2], a, c);
	if (inverse)
	{
		Fout[1].real = b.real - d.imag;
		Fout[1].imag = b.imag + d.real;
		Fout[3].real = b.real + d.imag;
		Fout[3].imag = b.imag - d.real;
	}
	else
	{
		Fout[1].real = b.real + d.imag;
		Fout[1].imag = b.imag - d.real;
		Fout[3].real = b.real - d.imag;
		Fout[3].imag = b.imag + d.real;
	}
}

C2_HI_CODE static void kf_work(COMP *Fout, const COMP *in, uint32_t fstride, const uint16_t *factors, const c2_fft_t *f)
{
	COMP *Fout_beg = Fout;
	const uint32_t p = *factors++;
	const uint32_t m = *factors++;
	const COMP *Fout_end = Fout + (p * m);

	if (m == 1u)
	{
		do
		{
			*Fout = *in;
			in += fstride;
		} while (++Fout != Fout_end);
	}
	else
	{
		do
		{
			kf_work(Fout, in, fstride * p, factors, f);
			in += fstride;
		} while ((Fout += m) != Fout_end);
	}
	Fout = Fout_beg;
	if ((p == 4u) && (m == 1u))
	{
		kf_bfly4_1(Fout, f->inverse);
	}
	else if (p == 4u)
	{
		kf_bfly4(Fout, fstride, f, m);
	}
	else
	{
		kf_bfly2(Fout, fstride, f, m);
	}
}

// Out of place: in and out must not overlap
C2_HI_CODE static void c2_fft(const c2_fft_t *f, const COMP *in, COMP *out)
{
	kf_work(out, in, 1u, f->factors, f);
}

// kiss_fftr, 512 real points to 257 bins; the combine step in place in freq (freq must not overlap time)
C2_HI_CODE static void c2_fftr(const float *time, COMP *freq)
{
	const int ncfft = FFT_ENC / 2;
	COMP fpnk, fpk, f1k, f2k, tw, sw, tdc;

	c2_fft(&fft256f, (const COMP *)(const void *)time, freq);
	tdc.real = freq[0].real;
	tdc.imag = freq[0].imag;
	freq[0].real = tdc.real + tdc.imag;
	freq[ncfft].real = tdc.real - tdc.imag;
	freq[ncfft].imag = freq[0].imag = 0;
	for (int k = 1; k <= (ncfft / 2); ++k)
	{
		fpk = freq[k];
		fpnk.real = freq[ncfft - k].real;
		fpnk.imag = -freq[ncfft - k].imag;
		C_ADD(f1k, fpk, fpnk);
		C_SUB(f2k, fpk, fpnk);
		sw.real = c2TabSuper[2 * (k - 1)];
		sw.imag = c2TabSuper[2 * (k - 1) + 1];
		C_MUL(tw, f2k, sw);
		freq[k].real = HALF_OF(f1k.real + tw.real);
		freq[k].imag = HALF_OF(f1k.imag + tw.imag);
		freq[ncfft - k].real = HALF_OF(f1k.real - tw.real);
		freq[ncfft - k].imag = HALF_OF(tw.imag - f1k.imag);
	}
}

// kiss_fftri, 257 bins to 512 real points; freq is used as kiss's tmpbuf (it is destroyed) and must not overlap time
C2_HI_CODE static void c2_fftri(COMP *freq, float *time)
{
	const int ncfft = FFT_ENC / 2;
	float f0 = freq[0].real;
	float fn = freq[ncfft].real;

	freq[0].real = f0 + fn;
	freq[0].imag = f0 - fn;
	for (int k = 1; k <= (ncfft / 2); ++k)
	{
		COMP fk, fnkc, fek, fok, tmp, sw;

		fk = freq[k];
		fnkc.real = freq[ncfft - k].real;
		fnkc.imag = -freq[ncfft - k].imag;
		C_ADD(fek, fk, fnkc);
		C_SUB(tmp, fk, fnkc);
		sw.real = c2TabSuper[2 * (k - 1)];
		sw.imag = -c2TabSuper[2 * (k - 1) + 1];
		C_MUL(fok, tmp, sw);
		C_ADD(freq[k], fek, fok);
		C_SUB(freq[ncfft - k], fek, fok);
		freq[ncfft - k].imag *= -1;
	}
	c2_fft(&fft256i, freq, (COMP *)(void *)time);
}

// ---------------------------------------------------------------------------
// pack.c (Gray coded fields)
// ---------------------------------------------------------------------------
// M17-Project/Codec2-mod 7c334283794fa6304dc014f12df70afc8393143a (LGPL-2.1, LICENSE.codec2).
// Embedded port: retain the shared FFT scratch, ROM windows and phase recurrence.
static const uint16_t delta_lsp_cb[10][32] C2_HI_CONST =
{
	{
		25,
		50,
		75,
		100,
		125,
		150,
		175,
		200,
		225,
		250,
		275,
		300,
		325,
		350,
		375,
		400,
		425,
		450,
		475,
		500,
		525,
		550,
		575,
		600,
		625,
		650,
		675,
		700,
		725,
		750,
		775,
		800
	},

	{
		25,
		50,
		75,
		100,
		125,
		150,
		175,
		200,
		225,
		250,
		275,
		300,
		325,
		350,
		375,
		400,
		425,
		450,
		475,
		500,
		525,
		550,
		575,
		600,
		625,
		650,
		675,
		700,
		725,
		750,
		775,
		800
	},

	{
		25,
		50,
		75,
		100,
		125,
		150,
		175,
		200,
		225,
		250,
		275,
		300,
		325,
		350,
		375,
		400,
		425,
		450,
		475,
		500,
		525,
		550,
		575,
		600,
		625,
		650,
		675,
		700,
		725,
		750,
		775,
		800
	},

	{
		25,
		50,
		75,
		100,
		125,
		150,
		175,
		200,
		250,
		300,
		350,
		400,
		450,
		500,
		550,
		600,
		650,
		700,
		750,
		800,
		850,
		900,
		950,
		1000,
		1050,
		1100,
		1150,
		1200,
		1250,
		1300,
		1350,
		1400
	},

	{
		25,
		50,
		75,
		100,
		125,
		150,
		175,
		200,
		250,
		300,
		350,
		400,
		450,
		500,
		550,
		600,
		650,
		700,
		750,
		800,
		850,
		900,
		950,
		1000,
		1050,
		1100,
		1150,
		1200,
		1250,
		1300,
		1350,
		1400
	},

	{
		25,
		50,
		75,
		100,
		125,
		150,
		175,
		200,
		250,
		300,
		350,
		400,
		450,
		500,
		550,
		600,
		650,
		700,
		750,
		800,
		850,
		900,
		950,
		1000,
		1050,
		1100,
		1150,
		1200,
		1250,
		1300,
		1350,
		1400
	},

	{
		25,
		50,
		75,
		100,
		125,
		150,
		175,
		200,
		225,
		250,
		275,
		300,
		325,
		350,
		375,
		400,
		425,
		450,
		475,
		500,
		525,
		550,
		575,
		600,
		625,
		650,
		675,
		700,
		725,
		750,
		775,
		800
	},

	{
		25,
		50,
		75,
		100,
		125,
		150,
		175,
		200,
		225,
		250,
		275,
		300,
		325,
		350,
		375,
		400,
		425,
		450,
		475,
		500,
		525,
		550,
		575,
		600,
		625,
		650,
		675,
		700,
		725,
		750,
		775,
		800
	},

	{
		25,
		50,
		75,
		100,
		125,
		150,
		175,
		200,
		225,
		250,
		275,
		300,
		325,
		350,
		375,
		400,
		425,
		450,
		475,
		500,
		525,
		550,
		575,
		600,
		625,
		650,
		675,
		700,
		725,
		750,
		775,
		800
	},

	{
		25,
		50,
		75,
		100,
		125,
		150,
		175,
		200,
		225,
		250,
		275,
		300,
		325,
		350,
		375,
		400,
		425,
		450,
		475,
		500,
		525,
		550,
		575,
		600,
		625,
		650,
		675,
		700,
		725,
		750,
		775,
		800
	}
};
static inline unsigned int binary_to_gray(unsigned int x)
{
	return x ^ (x >> 1);
}

static inline unsigned int gray_to_binary(unsigned int g)
{
	g ^= g >> 16;
	g ^= g >> 8;
	g ^= g >> 4;
	g ^= g >> 2;
	g ^= g >> 1;
	return g;
}

C2_HI_CODE static void pack(
	uint8_t *bitArray,		/* The output bit array. */
	unsigned int *bitIndex, /* Index into the string in BITS, not bytes. */
	unsigned int field,		/* The bit field to be packed. */
	unsigned int fieldWidth /* Width of the field in BITS, not bytes. */
)
{
	/* Convert to Gray code if multi-bit */
	if (fieldWidth > 1)
		field = binary_to_gray(field);

	do
	{
		unsigned int bI = *bitIndex;
		unsigned int bitsLeft = 8 - (bI & 0x7);
		unsigned int sliceWidth = bitsLeft < fieldWidth ? bitsLeft : fieldWidth;
		unsigned int wordIndex = bI >> 3;

		bitArray[wordIndex] |=
			(uint8_t)((field >> (fieldWidth - sliceWidth)) << (bitsLeft - sliceWidth));

		*bitIndex = bI + sliceWidth;
		fieldWidth -= sliceWidth;

	} while (fieldWidth != 0);
}

C2_HI_CODE static int unpack(
	const uint8_t *bitArray, /* The input bit string. */
	unsigned int *bitIndex,	 /* Index into the string in BITS, not bytes. */
	unsigned int fieldWidth	 /* Width of the field in BITS, not bytes. */
)
{
	static const uint8_t mask8[9] = {
		0x00, 0x01, 0x03, 0x07, 0x0F,
		0x1F, 0x3F, 0x7F, 0xFF};

	unsigned int field = 0;
	unsigned int origWidth = fieldWidth;

	do
	{
		unsigned int bI = *bitIndex;
		unsigned int bitsLeft = 8 - (bI & 0x7);
		unsigned int sliceWidth = bitsLeft < fieldWidth ? bitsLeft : fieldWidth;

		field |= (((bitArray[bI >> 3] >> (bitsLeft - sliceWidth)) &
				   mask8[sliceWidth])
				  << (fieldWidth - sliceWidth));

		*bitIndex = bI + sliceWidth;
		fieldWidth -= sliceWidth;
	} while (fieldWidth != 0);

	return (origWidth > 1) ? gray_to_binary(field) : field;
}

C2_HI_CODE static int encode_Wo(float Wo, uint8_t bits)
{
	int Wo_levels = 1 << bits;

	float norm = (Wo - WO_MIN) / (WO_MAX - WO_MIN);
	int index = (int)(Wo_levels * norm + 0.5f);

	if (index < 0)
		index = 0;
	else if (index > Wo_levels - 1)
		index = Wo_levels - 1;

	return index;
}

C2_HI_CODE static float decode_Wo(int index, int bits)
{
	int Wo_levels = 1 << bits;
	float step = (WO_MAX - WO_MIN) / Wo_levels;

	// note: the return value should be
	// `WO_MIN + step * (index + 0.5f)`
	// to achieve symmetry with the encoder,
	// but for some reason, it lowers ViSQOL MOS slightly
	return WO_MIN + step * index;
}

C2_HI_CODE static int encode_energy(float e, int bits)
{
	const int e_levels = 1 << bits;
	const float e_min = E_MIN_DB;
	const float e_max = E_MAX_DB;

	float e_db = 10.0f * log10f(fmaxf(e, 1e-12f)); // avoid log(0)
	float norm = (e_db - e_min) / (e_max - e_min);

	int index = (int)(e_levels * norm + 0.5f);

	if (index < 0)
		index = 0;
	else if (index > e_levels - 1)
		index = e_levels - 1;

	return index;
}

C2_HI_CODE static float decode_energy(int index, int bits)
{
	const int e_levels = 1 << bits;
	const float step = (E_MAX_DB - E_MIN_DB) / e_levels;

	// note: just like decode_Wo() above
	// (index + 0.5f) would assure symmetry with the encoder
	// but for some reason it breaks MOS
	float e_db = E_MIN_DB + step * index;
	return POW10F(e_db / C2K(10.0));
}

C2_HI_CODE static void encode_lspds_scalar(int *indexes, const float *lsp)
{
	static const float k = 4000.0f / PI;
	int last_q_hz = 0;

	for (int i = 0; i < LPC_ORD; i++)
	{
		const uint16_t *cb = delta_lsp_cb[i];
		float lsp_hz = k * lsp[i];
		float target = (i == 0) ? lsp_hz : (lsp_hz - (float)last_q_hz);

		// given the Poisson-like probability density function of the LSF indices
		// and strictly monotonic codebooks,
		// it seems reasonable to use binary search
		// indices for LSF 7, 8, and 9 (counting from 1)
		// have high peaks at cb[31], so we can detect that early
		// modes for LSF indices: {8, 4, 6, 11, 10, 8, 15, 13, 14, 11}
		// (measured using 500 random files from LibriSpeech)
		int best_j;

		/* early saturation detection */
		if (target <= (float)cb[0])
		{
			best_j = 0;
		}
		else if (target >= (float)cb[31])
		{
			best_j = 31;
		}
		else
		{
			/* find first j such that cb[j] > target */
			int lo = 0, hi = 31;
			while (lo + 1 < hi)
			{
				int mid = (lo + hi) >> 1;
				if ((float)cb[mid] <= target)
					lo = mid;
				else
					hi = mid;
			}

			float e_lo = fabsf((float)cb[lo] - target);
			float e_hi = fabsf((float)cb[hi] - target);

			/* lower index wins ties */
			best_j = (e_lo <= e_hi) ? lo : hi;
		}

		indexes[i] = best_j;

		if (i == 0)
			last_q_hz = cb[best_j];
		else
			last_q_hz += cb[best_j];
	}
}

C2_HI_CODE static void decode_lspds_scalar(float *lsp_, const int *indexes)
{
	int lsp_hz = 0;
	

	for (int i = 0; i < LPC_ORD; i++)
	{
		lsp_hz += delta_lsp_cb[i][indexes[i]];
		lsp_[i] = (PI / C2K(4000.0)) * (float)lsp_hz;
	}
}

C2_HI_CODE void c2_enc_init(c2_enc_t *s)
{
	memset(s, 0, sizeof(*s));
	for (int i = 0; i < M_PITCH; i++)
	{
		s->Sn[i] = 1.0f;
	}
	s->prevF0 = 50.0f;   // 1 / P_MAX_S
}

C2_HI_CODE static float post_process_sub_multiples(const COMP Fw[], int pmin, int pmax, float gmax, int gmax_bin, float *prev_f0)
{
	int min_bin, cmax_bin;
	int mult;
	float thresh, best_f0;
	int b, bmin, bmax, lmax_bin;
	float lmax;
	int prev_f0_bin;

	(void) pmin;
	mult = 2;
	min_bin = PE_FFT_SIZE * DEC / pmax;
	cmax_bin = gmax_bin;
	prev_f0_bin = *prev_f0 * (PE_FFT_SIZE * DEC) / SAMPLE_RATE;
	while (gmax_bin / mult >= min_bin)
	{
		b = gmax_bin / mult;
		bmin = C2K(0.8) * b;
		bmax = C2K(1.2) * b;
		if (bmin < min_bin)
		{
			bmin = min_bin;
		}
		if ((prev_f0_bin > bmin) && (prev_f0_bin < bmax))
		{
			thresh = CNLP * C2K(0.5) * gmax;
		}
		else
		{
			thresh = CNLP * gmax;
		}
		lmax = 0;
		lmax_bin = bmin;
		for (b = bmin; b <= bmax; b++)
		{
			if (Fw[b].real > lmax)
			{
				lmax = Fw[b].real;
				lmax_bin = b;
			}
		}
		if (lmax > thresh)
		{
			if ((lmax > Fw[lmax_bin - 1].real) && (lmax > Fw[lmax_bin + 1].real))
			{
				cmax_bin = lmax_bin;
			}
		}
		mult++;
	}
	best_f0 = (float)cmax_bin * SAMPLE_RATE / (PE_FFT_SIZE * DEC);
	return best_f0;
}

// nlp(), Fs 8000: the pitch period in samples. in / Fw: two 512-point scratch buffers
C2_HI_CODE static void nlp(c2_enc_t *s, COMP *in, COMP *Fw, float *pitch)
{
	const int m = M_PITCH;
	const int n = N_SAMP;
	float notch;
	float gmax;
	int gmax_bin;
	int i, j;
	float best_f0;

	for (i = m - n; i < m; i++)
	{
		s->sq[i] = s->Sn[i] * s->Sn[i];
	}
	for (i = m - n; i < m; i++)
	{
		notch = s->sq[i] - s->memX;
		notch += COEFF * s->memY;
		s->memX = s->sq[i];
		s->memY = notch;
		s->sq[i] = notch + C2K(1.0);
	}
	for (i = m - n; i < m; i++)
	{
		for (j = 0; j < NLP_NTAP - 1; j++)
		{
			s->memFir[j] = s->memFir[j + 1];
		}
		s->memFir[NLP_NTAP - 1] = s->sq[i];
		s->sq[i] = 0.0f;
		for (j = 0; j < NLP_NTAP; j++)
		{
			s->sq[i] += s->memFir[j] * c2TabNlpFir[j];
		}
	}
	for (i = 0; i < PE_FFT_SIZE; i++)
	{
		in[i].real = 0.0f;
		in[i].imag = 0.0f;
	}
	for (i = 0; i < m / DEC; i++)
	{
		in[i].real = s->sq[i * DEC] * c2TabNlpW[i];
	}
	c2_fft(&fft512, in, Fw);
	for (i = 0; i < PE_FFT_SIZE; i++)
	{
		Fw[i].real = Fw[i].real * Fw[i].real + Fw[i].imag * Fw[i].imag;
	}

	gmax = 0.0f;
	gmax_bin = PE_FFT_SIZE * DEC / P_MAX;
	for (i = PE_FFT_SIZE * DEC / P_MAX; i <= PE_FFT_SIZE * DEC / P_MIN; i++)
	{
		if (Fw[i].real > gmax)
		{
			gmax = Fw[i].real;
			gmax_bin = i;
		}
	}
	best_f0 = post_process_sub_multiples(Fw, P_MIN, P_MAX, gmax, gmax_bin, &s->prevF0);
	for (i = 0; i < m - n; i++)
	{
		s->sq[i] = s->sq[i + n];
	}
	*pitch = (float)SAMPLE_RATE / best_f0;
	s->prevF0 = best_f0;
}

C2_HI_CODE static void dft_speech(const c2_enc_t *s, COMP *in, COMP *Sw)
{
	int i;

	for (i = 0; i < FFT_ENC; i++)
	{
		in[i].real = 0.0f;
		in[i].imag = 0.0f;
	}
	for (i = 0; i < NW / 2; i++)
	{
		in[i].real = s->Sn[i + M_PITCH / 2] * c2TabW[i + M_PITCH / 2];
	}
	for (i = 0; i < NW / 2; i++)
	{
		in[FFT_ENC - NW / 2 + i].real = s->Sn[i + M_PITCH / 2 - NW / 2] * c2TabW[i + M_PITCH / 2 - NW / 2];
	}
	c2_fft(&fft512, in, Sw);
}

C2_HI_CODE static void hs_pitch_refinement(MODEL *model, const COMP Sw[], float pmin, float pmax, float pstep)
{
	int m;
	int b;
	float E;
	float Wo;
	float Wom;
	float Em;
	float r, one_on_r;
	float p;

	model->L = PI / model->Wo;
	Wom = model->Wo;
	Em = 0.0f;
	r = TWO_PI / FFT_ENC;
	one_on_r = C2K(1.0) / r;
	for (p = pmin; p <= pmax; p += pstep)
	{
		E = 0.0f;
		Wo = TWO_PI / p;
		float bFloat = Wo * one_on_r;
		float currentBFloat = bFloat;

		for (m = 1; m <= model->L; m++)
		{
			b = (int)(currentBFloat + C2K(0.5));
			E += Sw[b].real * Sw[b].real + Sw[b].imag * Sw[b].imag;
			currentBFloat += bFloat;
		}
		if (E > Em)
		{
			Em = E;
			Wom = Wo;
		}
	}
	model->Wo = Wom;
}

C2_HI_CODE static void two_stage_pitch_refinement(MODEL *model, const COMP Sw[])
{
	float pmin, pmax, pstep;

	pmax = TWO_PI / model->Wo + 5;
	pmin = TWO_PI / model->Wo - 5;
	pstep = C2K(1.0);
	hs_pitch_refinement(model, Sw, pmin, pmax, pstep);
	pmax = TWO_PI / model->Wo + 1;
	pmin = TWO_PI / model->Wo - 1;
	pstep = C2K(0.25);
	hs_pitch_refinement(model, Sw, pmin, pmax, pstep);
	if (model->Wo < TWO_PI / P_MAX)
	{
		model->Wo = TWO_PI / P_MAX;
	}
	if (model->Wo > TWO_PI / P_MIN)
	{
		model->Wo = TWO_PI / P_MIN;
	}
	model->L = floorf(PI / model->Wo);
	if (model->Wo * model->L >= C2K(0.95) * PI)
	{
		model->L--;
	}
}

C2_HI_CODE static void estimate_amplitudes(MODEL *model, const COMP Sw[])
{
	int i, m;
	int am, bm;
	float den;
	float r = TWO_PI / FFT_ENC;
	float one_on_r = C2K(1.0) / r;

	for (m = 1; m <= model->L; m++)
	{
		den = 0.0f;
		am = (int)((m - C2K(0.5)) * model->Wo * one_on_r + C2K(0.5));
		bm = (int)((m + C2K(0.5)) * model->Wo * one_on_r + C2K(0.5));
		for (i = am; i < bm; i++)
		{
			den += Sw[i].real * Sw[i].real + Sw[i].imag * Sw[i].imag;
		}
		model->A[m] = sqrtf(den);
	}
}

C2_HI_CODE static void est_voicing_mbe(MODEL *model, const COMP Sw[])
{
	const float *W = c2TabWW;
	int l, al, bl, m;
	COMP Am;
	int offset;
	float den;
	float error;
	float Wo;
	float sig;
	float elow, ehigh, eratio;
	float sixty;
	COMP Ew;
	int l_1000hz = model->L * C2K(1000.0) / (SAMPLE_RATE / 2);

	sig = C2K(1E-4);
	for (l = 1; l <= l_1000hz; l++)
	{
		sig += model->A[l] * model->A[l];
	}
	Wo = model->Wo;
	error = C2K(1E-4);
	for (l = 1; l <= l_1000hz; l++)
	{
		Am.real = 0.0f;
		Am.imag = 0.0f;
		den = 0.0f;
		al = ceilf((l - C2K(0.5)) * Wo * FFT_ENC / TWO_PI);
		bl = ceilf((l + C2K(0.5)) * Wo * FFT_ENC / TWO_PI);
		offset = FFT_ENC / 2 - l * Wo * FFT_ENC / TWO_PI + C2K(0.5);
		for (m = al; m < bl; m++)
		{
			Am.real += Sw[m].real * W[offset + m];
			Am.imag += Sw[m].imag * W[offset + m];
			den += W[offset + m] * W[offset + m];
		}
		Am.real = Am.real / den;
		Am.imag = Am.imag / den;
		for (m = al; m < bl; m++)
		{
			Ew.real = Sw[m].real - Am.real * W[offset + m];
			Ew.imag = Sw[m].imag - Am.imag * W[offset + m];
			error += Ew.real * Ew.real;
			error += Ew.imag * Ew.imag;
		}
	}
	float snr = C2K(10.0) * log10f(sig / error);

	model->voiced = ((snr > V_THRESH) ? 1 : 0);

	int l_2000hz = model->L * C2K(2000.0) / (SAMPLE_RATE / 2);
	int l_4000hz = model->L * C2K(4000.0) / (SAMPLE_RATE / 2);

	elow = ehigh = C2K(1E-4);
	for (l = 1; l <= l_2000hz; l++)
	{
		elow += model->A[l] * model->A[l];
	}
	for (l = l_2000hz; l <= l_4000hz; l++)
	{
		ehigh += model->A[l] * model->A[l];
	}
	eratio = C2K(10.0) * log10f(elow / ehigh);
	if (model->voiced == 0)
	{
		if (eratio > C2K(10.0))
		{
			model->voiced = 1;
		}
	}
	if (model->voiced == 1)
	{
		if (eratio < C2K(-10.0))
		{
			model->voiced = 0;
		}
		sixty = C2K(60.0) * TWO_PI / SAMPLE_RATE;
		if ((eratio < C2K(-4.0)) && (model->Wo <= sixty))
		{
			model->voiced = 0;
		}
	}
}

C2_HI_CODE static void analyse_one_frame(c2_enc_t *s, c2_scratch_t *sc, MODEL *model, const int16_t speech[])
{
	COMP *Sw = sc->e.out;
	float pitch;
	int i;

	for (i = 0; i < M_PITCH - N_SAMP; i++)
	{
		s->Sn[i] = s->Sn[i + N_SAMP];
	}
	for (i = 0; i < N_SAMP; i++)
	{
		s->Sn[i + M_PITCH - N_SAMP] = speech[i];
	}
	nlp(s, sc->e.in, sc->e.out, &pitch);   // before dft_speech: their FFTs share the buffers
	dft_speech(s, sc->e.in, Sw);
	model->Wo = TWO_PI / pitch;
	model->L = PI / model->Wo;
	two_stage_pitch_refinement(model, Sw);
	estimate_amplitudes(model, Sw);
	est_voicing_mbe(model, Sw);
}

C2_HI_CODE static void autocorrelate(const float Sn[], float Rn[], int Nsam, int order)
{
	int i, j;

	for (j = 0; j < order + 1; j++)
	{
		Rn[j] = 0.0f;
		for (i = 0; i < Nsam - j; i++)
		{
			Rn[j] += Sn[i] * Sn[i + j];
		}
	}
}

C2_HI_CODE static void levinson_durbin(const float R[], float lpcs[], int order)
{
	float a[LPC_ORD + 1][LPC_ORD + 1];
	float sum, e, k;
	int i, j;

	e = R[0];
	for (i = 1; i <= order; i++)
	{
		sum = 0.0f;
		for (j = 1; j <= i - 1; j++)
		{
			sum += a[i - 1][j] * R[i - j];
		}
		k = C2K(-1.0) * (R[i] + sum) / e;
		if (fabsf(k) > C2K(1.0))
		{
			k = 0.0f;
		}
		a[i][i] = k;
		for (j = 1; j <= i - 1; j++)
		{
			a[i][j] = a[i - 1][j] + k * a[i - 1][i - j];
		}
		e *= (1 - k * k);
	}
	for (i = 1; i <= order; i++)
	{
		lpcs[i] = a[order][i];
	}
	lpcs[0] = 1.0f;
}

C2_HI_CODE static float cheb_poly_eva(const float *coef, float x, int order)
{
	int i;
	float *t, *u, *v, sum;
	float T[(LPC_ORD / 2) + 1];

	t = T;
	*t++ = 1.0f;
	u = t--;
	*u++ = x;
	v = u--;
	for (i = 2; i <= order / 2; i++)
	{
		*v++ = (2 * x) * (*u++) - *t++;
	}
	sum = 0.0f;
	t = T;
	for (i = 0; i <= order / 2; i++)
	{
		sum += coef[(order / 2) - i] * *t++;
	}
	return sum;
}

C2_HI_CODE static int lpc_to_lsp(const float *a, int order, float *freq, int nb, float delta)
{
	float psuml, psumr, psumm, temp_xr, xl, xr, xm = 0;
	float temp_psumr;
	int i, j, m, flag, k;
	float *px;
	float *qx;
	float *p;
	float *q;
	float *pt;
	int roots = 0;
	float Q[LPC_ORD + 1];
	float P[LPC_ORD + 1];

	flag = 1;
	m = order / 2;
	px = P;
	qx = Q;
	p = px;
	q = qx;
	*px++ = 1.0f;
	*qx++ = 1.0f;
	for (i = 1; i <= m; i++)
	{
		*px++ = a[i] + a[order + 1 - i] - *p++;
		*qx++ = a[i] - a[order + 1 - i] + *q++;
	}
	px = P;
	qx = Q;
	for (i = 0; i < m; i++)
	{
		*px = 2 * *px;
		*qx = 2 * *qx;
		px++;
		qx++;
	}
	px = P;
	qx = Q;
	xr = 0;
	xl = 1.0f;
	for (j = 0; j < order; j++)
	{
		if (j % 2)
		{
			pt = qx;
		}
		else
		{
			pt = px;
		}
		psuml = cheb_poly_eva(pt, xl, order);
		flag = 1;
		while (flag && (xr >= C2K(-1.0)))
		{
			xr = xl - delta;
			psumr = cheb_poly_eva(pt, xr, order);
			temp_psumr = psumr;
			temp_xr = xr;
			if (((psumr * psuml) < C2K(0.0)) || (psumr == C2K(0.0)))
			{
				roots++;
				psumm = psuml;
				for (k = 0; k <= nb; k++)
				{
					xm = (xl + xr) / 2;
					psumm = cheb_poly_eva(pt, xm, order);
					if (psumm * psuml > C2K(0.))
					{
						psuml = psumm;
						xl = xm;
					}
					else
					{
						psumr = psumm;
						xr = xm;
					}
				}
				freq[j] = (xm);
				xl = xm;
				flag = 0;
			}
			else
			{
				psuml = temp_psumr;
				xl = temp_xr;
			}
		}
	}
	for (i = 0; i < order; i++)
	{
		freq[i] = acosf(freq[i]);
	}
	return roots;
}

C2_HI_CODE static float speech_to_uq_lsps(float lsp[], float ak[], const float Sn[], float *Wn, int m_pitch, int order)
{
	int i, roots;
	float R[LPC_ORD + 1];
	float e, E;

	e = 0.0f;
	for (i = 0; i < m_pitch; i++)
	{
		Wn[i] = Sn[i] * c2TabW[i];
		e += Wn[i] * Wn[i];
	}
	if (e == C2K(0.0))
	{
		for (i = 0; i < order; i++)
		{
			lsp[i] = (PI / order) * (float)i;
		}
		return 0.0f;
	}
	autocorrelate(Wn, R, m_pitch, order);
	levinson_durbin(R, ak, order);
	E = 0.0f;
	for (i = 0; i <= order; i++)
	{
		E += ak[i] * R[i];
	}
	for (i = 0; i <= order; i++)
	{
		ak[i] *= powf(C2K(0.994), (float)i);
	}
	roots = lpc_to_lsp(ak, order, lsp, 5, LSP_DELTA1);
	if (roots != order)
	{
		for (i = 0; i < order; i++)
		{
			lsp[i] = (PI / order) * (float)i;
		}
	}
	return E;
}


C2_HI_CODE void c2_encode(c2_enc_t *s, uint8_t bits[C2_FRAME_BYTES], const int16_t pcm[C2_FRAME_SAMPLES], void *scratch)
{
	c2_scratch_t *sc = (c2_scratch_t *)scratch;
	MODEL *model = &sc->e.model;
	float ak[LPC_ORD + 1];
	float lsps[LPC_ORD];
	float e;
	int lspd_indexes[LPC_ORD];
	unsigned int nbit = 0;

	memset(bits, 0, C2_FRAME_BYTES);
	analyse_one_frame(s, sc, model, pcm);
	pack(bits, &nbit, model->voiced, 1);
	analyse_one_frame(s, sc, model, &pcm[N_SAMP]);
	pack(bits, &nbit, model->voiced, 1);
	pack(bits, &nbit, encode_Wo(model->Wo, WO_BITS), WO_BITS);
	e = speech_to_uq_lsps(lsps, ak, s->Sn, (float *)(void *)sc->e.in, M_PITCH, LPC_ORD);
	pack(bits, &nbit, encode_energy(e, E_BITS), E_BITS);
	encode_lspds_scalar(lspd_indexes, lsps);
	for (int i = 0; i < LPC_ORD; i++)
	{
		pack(bits, &nbit, lspd_indexes[i], LSPD_BITS);
	}
}

// ---------------------------------------------------------------------------
// The decoder: codec2.c, quantise.c, lsp.c, interp.c, phase.c, postfilter.c, sine.c
// ---------------------------------------------------------------------------
C2_HI_CODE void c2_dec_init(c2_dec_t *s)
{
	memset(s, 0, sizeof(*s));
	s->prevWo = TWO_PI / P_MAX;
	s->prevVoiced = 0;
	for (int i = 0; i < LPC_ORD; i++)
	{
		s->prevLsps[i] = i * PI / (LPC_ORD + 1);
	}
	s->prevE = 1;
	s->rnd = 1u;
}

C2_HI_CODE static int codec2_rand(c2_dec_t *s)
{
	s->rnd = s->rnd * 1103515245u + 12345u;
	return (int)((unsigned)(s->rnd / 65536u) % 32768u);
}


C2_HI_CODE static void lsp_to_lpc(const float *lsp, float *ak, int order)
{
	int i, j;
	float xout1, xout2, xin1, xin2;
	float *pw, *n1, *n2, *n3, *n4 = 0;
	float freq[LPC_ORD];
	float Wp[(LPC_ORD * 4) + 2];

	for (i = 0; i < order; i++)
	{
		freq[i] = cosf(lsp[i]);
	}
	pw = Wp;
	for (i = 0; i <= 4 * (order / 2) + 1; i++)
	{
		*pw++ = 0.0f;
	}
	pw = Wp;
	xin1 = 1.0f;
	xin2 = 1.0f;
	for (j = 0; j <= order; j++)
	{
		for (i = 0; i < (order / 2); i++)
		{
			n1 = pw + (i * 4);
			n2 = n1 + 1;
			n3 = n2 + 1;
			n4 = n3 + 1;
			xout1 = xin1 - 2 * (freq[2 * i]) * *n1 + *n2;
			xout2 = xin2 - 2 * (freq[2 * i + 1]) * *n3 + *n4;
			*n2 = *n1;
			*n4 = *n3;
			*n1 = xin1;
			*n3 = xin2;
			xin1 = xout1;
			xin2 = xout2;
		}
		xout1 = xin1 + *(n4 + 1);
		xout2 = xin2 - *(n4 + 2);
		ak[j] = (xout1 + xout2) * C2K(0.5);
		*(n4 + 1) = xin1;
		*(n4 + 2) = xin2;
		xin1 = 0.0f;
		xin2 = 0.0f;
	}
}

#if defined(C2_PHASOR)
// x to the power 0.2 (x >= 0), to about 0.01 %: log2 and 2^x from the float's own exponent and a short series
C2_HI_CODE static inline float c2_pow02(float x)
{
	union { float f; uint32_t u; } v;
	float m, z, z2, y, fr;
	int32_t ip;

	v.f = x;
	if ((v.u - 0x00800000u) >= 0x7F000000u)
	{
		return 0.0f;               // zero, a denormal, or no number at all
	}
	ip = (int32_t)(v.u >> 23) - 127;
	v.u = (v.u & 0x007FFFFFu) | 0x3F800000u;
	m = v.f;
	if (m > 1.41421356f)
	{
		m *= 0.5f;
		ip++;
	}
	z = (m - 1.0f) / (m + 1.0f);
	z2 = z * z;
	y = 0.2f * ((float)ip + z * (2.88539008f + z2 * (0.96179669f + z2 * 0.57707802f)));
	ip = (int32_t)y;
	if (y < (float)ip)
	{
		ip--;
	}
	fr = y - (float)ip;
	v.u = (uint32_t)(ip + 127) << 23;
	return v.f * (1.0f + fr * (0.69314718f + fr * (0.24022651f + fr * (0.05550411f + fr * (0.00961813f + fr * 0.00133336f)))));
}
#endif

#if defined(C2_PHASOR)
// |A(w)|^2 of the LPC_ORD + 1 coefficients a at the 512-point FFT's bins 0 to 255: r0 + 2 sum rk cos(k w), r being a's
// autocorrelation. The even and the odd k are summed apart (Clenshaw's recurrence in 2w): bin 256 - i has the same even
// sum and the odd one negated. Never below zero, whatever the rounding does
C2_HI_CODE static void lpc_power(const float a[LPC_ORD + 1], float P[FFT_ENC / 2])
{
	float r[LPC_ORD + 1];

	_Static_assert(LPC_ORD == 10, "the sums below are written out for ten coefficients");
	for (int k = 0; k <= LPC_ORD; k++)
	{
		r[k] = 0.0f;
		for (int i = 0; i <= (LPC_ORD - k); i++)
		{
			r[k] += a[i] * a[i + k];
		}
		if (k != 0)
		{
			r[k] *= 2.0f;
		}
	}
	for (int i = 0; i <= (FFT_ENC / 4); i++)
	{
		const float c1 = c2TabTw512[2 * i];
		const float c2 = c2TabTw512[4 * i];
		const float t = 2.0f * c2;
		float b1, b2, e, o, v;

		b1 = r[10];
		b2 = r[8] + t * b1;
		b1 = r[6] + t * b2 - b1;
		b2 = r[4] + t * b1 - b2;
		b1 = r[2] + t * b2 - b1;
		e = r[0] + c2 * b1 - b2;
		b1 = r[9];
		b2 = r[7] + t * b1;
		b1 = r[5] + t * b2 - b1;
		b2 = r[3] + t * b1 - b2;
		b1 = r[1] + t * b2 - b1;
		o = c1 * (b1 - b2);
		v = e + o;
		P[i] = ((v > 0.0f) ? v : 0.0f);
		if (i != 0)
		{
			v = e - o;
			P[(FFT_ENC / 2) - i] = ((v > 0.0f) ? v : 0.0f);
		}
	}
}
#endif

// lpc_post_filter, pf on, bass boost on: x and then Rw in sc->d.buf, Ww in sc->d.Ww
C2_HI_CODE static void lpc_post_filter(c2_scratch_t *sc, float Pw[], const float ak[], int order, float beta, float gamma, float E)
{
	float e_before, e_after, gain;
#if defined(C2_PHASOR)
	float x[LPC_ORD + 1];
	float *Wp = sc->d.buf;

	_Static_assert(LPCPF_BETA == 0.2f, "c2_pow02 is the power 0.2");
	(void) beta;
#else
	float *x = sc->d.buf;
	COMP *Ww = sc->d.Ww;
	float *Rw = sc->d.buf;
	float Pfw;
#endif
	float coeff;
	int i;

#if !defined(C2_PHASOR)
	for (i = 0; i < FFT_ENC; i++)
	{
		x[i] = 0.0f;
	}
#endif
	x[0] = ak[0];
	coeff = gamma;
	for (i = 1; i <= order; i++)
	{
		x[i] = ak[i] * coeff;
		coeff *= gamma;
	}
#if defined(C2_PHASOR)
	lpc_power(x, Wp);
#else
	c2_fftr(x, Ww);
	for (i = 0; i < FFT_ENC / 2; i++)
	{
		Ww[i].real = Ww[i].real * Ww[i].real + Ww[i].imag * Ww[i].imag;
	}
	for (i = 0; i < FFT_ENC / 2; i++)
	{
		Rw[i] = sqrtf(Ww[i].real * Pw[i]);
	}
#endif
	e_before = C2K(1E-4);
	for (i = 0; i < FFT_ENC / 2; i++)
	{
		e_before += Pw[i];
	}
	e_after = C2K(1E-4);
	for (i = 0; i < FFT_ENC / 2; i++)
	{
#if defined(C2_PHASOR)
		Pw[i] *= c2_pow02(Wp[i] * Pw[i]);   // (sqrt(x)^beta)^2 = x^beta, and beta is 0.2
#else
		Pfw = powf(Rw[i], beta);
		Pw[i] *= Pfw * Pfw;
#endif
		e_after += Pw[i];
	}
	gain = e_before / e_after;
	gain *= E;
	for (i = 0; i < FFT_ENC / 2; i++)
	{
		Pw[i] *= gain;
	}
	for (i = 0; i < FFT_ENC / 8; i++)
	{
		Pw[i] *= C2K(1.4) * C2K(1.4);
	}
}

// aks_to_M2 with pf and bass boost on (the decoder's settings); Aw is left for sample_phase
C2_HI_CODE static void aks_to_M2(c2_scratch_t *sc, const float ak[], int order, MODEL *model, float E)
{
#if !defined(C2_PHASOR)
	float *a = sc->d.buf;
	COMP *Aw = sc->d.Aw;
#endif
	float *Pw = sc->d.p.Pw;
	int i, m;
	int am, bm;
	float r;
	float Em;

	r = TWO_PI / (FFT_ENC);
#if defined(C2_PHASOR)
	lpc_power(ak, Pw);
	for (i = 0; i < FFT_ENC / 2; i++)
	{
		Pw[i] = 1.0f / (Pw[i] + 1E-6f);
	}
#else
	for (i = 0; i < FFT_ENC; i++)
	{
		a[i] = 0.0f;
	}
	for (i = 0; i <= order; i++)
	{
		a[i] = ak[i];
	}
	c2_fftr(a, Aw);
	for (i = 0; i < FFT_ENC / 2; i++)
	{
		Pw[i] = C2K(1.0) / (Aw[i].real * Aw[i].real + Aw[i].imag * Aw[i].imag + C2K(1E-6));
	}
#endif
	lpc_post_filter(sc, Pw, ak, order, LPCPF_BETA, LPCPF_GAMMA, E);
	for (m = 1; m <= model->L; m++)
	{
		am = (int)((m - C2K(0.5)) * model->Wo / r + C2K(0.5));
		bm = (int)((m + C2K(0.5)) * model->Wo / r + C2K(0.5));
		if (bm > FFT_ENC / 2)
		{
			bm = FFT_ENC / 2;
		}
		Em = 0.0f;
		for (i = am; i < bm; i++)
		{
			Em += Pw[i];
		}
		model->A[m] = sqrtf(Em);
	}
}

C2_HI_CODE static void apply_lpc_correction(MODEL *model)
{
	if (model->Wo < (PI * C2K(150.0) / 4000))
	{
		model->A[1] *= C2K(0.032);
	}
}

#if defined(C2_PHASOR)
// The same without the spectrum: the conjugate of A at each harmonic's bin, by Horner's rule
C2_HI_CODE static void sample_phase(const MODEL *model, COMP H[], const float ak[LPC_ORD + 1])
{
	const float r = TWO_PI / (FFT_ENC);

	for (int m = 1; m <= model->L; m++)
	{
		int b = (int)(m * model->Wo / r + 0.5f);
		const float wr = c2TabTw512[2 * b];
		const float wi = -c2TabTw512[2 * b + 1];
		float hr = ak[LPC_ORD];
		float hi = 0.0f;

		for (int i = LPC_ORD - 1; i >= 0; i--)
		{
			float t = hr * wr - hi * wi + ak[i];

			hi = hr * wi + hi * wr;
			hr = t;
		}
		H[m].real = hr;
		H[m].imag = hi;
	}
}
#else
C2_HI_CODE static void sample_phase(const MODEL *model, COMP H[], const COMP A[])
{
	int m, b;
	float r;

	r = TWO_PI / (FFT_ENC);
	for (m = 1; m <= model->L; m++)
	{
		b = (int)(m * model->Wo / r + C2K(0.5));
		H[m].real = A[b].real;
		H[m].imag = -A[b].imag;
	}
}
#endif

#if defined(C2_PHASOR)
// A random phase as a unit vector: codec2_rand's 15 bits are a whole turn, the twiddle table has 512 steps of one
C2_HI_CODE static inline COMP rand_phasor(c2_dec_t *s)
{
	uint32_t i = 2u * (((uint32_t)codec2_rand(s) >> 6) & 511u);
	COMP t;

	t.real = c2TabTw512[i];
	t.imag = -c2TabTw512[i + 1u];
	return t;
}

// H: in, the LPC filter at each harmonic; out, each harmonic's phase as a unit vector
C2_HI_CODE static void phase_synth_zero_order(c2_dec_t *s, int n_samp, const MODEL *model, float *ex_phase, COMP H[])
{
	COMP Ex = { 1.0f, 0.0f };
	COMP step, t;
	float g;

	ex_phase[0] += (model->Wo) * n_samp;
	ex_phase[0] -= TWO_PI * floorf(ex_phase[0] / TWO_PI + C2K(0.5));
	step.real = cosf(ex_phase[0]);
	step.imag = sinf(ex_phase[0]);
	for (int m = 1; m <= model->L; m++)
	{
		if (model->voiced)
		{
			C_MUL(t, Ex, step);          // e^(j m phase): at most 80 steps, the rounding does not add up
			Ex = t;
		}
		else
		{
			Ex = rand_phasor(s);
		}
		C_MUL(t, H[m], Ex);
		g = t.real * t.real + t.imag * t.imag;
		if (g > 1E-24f)
		{
			g = 1.0f / sqrtf(g);
			H[m].real = t.real * g;
			H[m].imag = t.imag * g;
		}
		else
		{
			H[m].real = 1.0f;
			H[m].imag = 0.0f;
		}
	}
}
#else
C2_HI_CODE static void phase_synth_zero_order(c2_dec_t *s, int n_samp, MODEL *model, float *ex_phase, const COMP H[])
{
	int m;
	COMP Ex;
	COMP A_;

	ex_phase[0] += (model->Wo) * n_samp;
	ex_phase[0] -= TWO_PI * floorf(ex_phase[0] / TWO_PI + C2K(0.5));
	for (m = 1; m <= model->L; m++)
	{
		if (model->voiced)
		{
			Ex.real = cosf(ex_phase[0] * m);
			Ex.imag = sinf(ex_phase[0] * m);
		}
		else
		{
			float phi = TWO_PI * (float)codec2_rand(s) / CODEC2_RAND_MAX;

			Ex.real = cosf(phi);
			Ex.imag = sinf(phi);
		}
		A_.real = H[m].real * Ex.real - H[m].imag * Ex.imag;
		A_.imag = H[m].imag * Ex.real + H[m].real * Ex.imag;
		model->phi[m] = atan2f(A_.imag, A_.real + C2K(1E-12));
	}
}
#endif

C2_HI_CODE static void postfilter(c2_dec_t *s, MODEL *model, float *bg_est, COMP H[])
{
	int m;
	float e, thresh;

	(void) H;
	e = C2K(1E-12);
	for (m = 1; m <= model->L; m++)
	{
		e += model->A[m] * model->A[m];
	}
	e = C2K(10.0) * log10f(e / model->L);
	if ((e < BG_THRESH) && !model->voiced)
	{
		*bg_est = *bg_est * (C2K(1.0) - BG_BETA) + e * BG_BETA;
	}
	thresh = POW10F((*bg_est + BG_MARGIN) / C2K(20.0));
	if (model->voiced)
	{
		for (m = 1; m <= model->L; m++)
		{
			if (model->A[m] < thresh)
			{
#if defined(C2_PHASOR)
				H[m] = rand_phasor(s);
#else
				model->phi[m] = (TWO_PI / CODEC2_RAND_MAX) * (float)codec2_rand(s);
#endif
			}
		}
	}
}

// synthesise with shift on: Sw_ in sc->d.Ww, sw_ in sc->d.buf
C2_HI_CODE static void synthesise(c2_scratch_t *sc, int n_samp, float Sn_[], const MODEL *model, const float Pn[], const COMP H[])
{
	int i, l, j, b;
	COMP *Sw_ = sc->d.Ww;
	float *sw_ = sc->d.buf;

	(void) H;
	for (i = 0; i < n_samp - 1; i++)
	{
		Sn_[i] = Sn_[i + n_samp];
	}
	Sn_[n_samp - 1] = 0.0f;
	for (i = 0; i < FFT_DEC / 2 + 1; i++)
	{
		Sw_[i].real = 0.0f;
		Sw_[i].imag = 0.0f;
	}
	for (l = 1; l <= model->L; l++)
	{
		b = (int)(l * model->Wo * FFT_DEC / TWO_PI + C2K(0.5));
		if (b > ((FFT_DEC / 2) - 1))
		{
			b = (FFT_DEC / 2) - 1;
		}
#if defined(C2_PHASOR)
		Sw_[b].real = model->A[l] * H[l].real;
		Sw_[b].imag = model->A[l] * H[l].imag;
#else
		Sw_[b].real = model->A[l] * cosf(model->phi[l]);
		Sw_[b].imag = model->A[l] * sinf(model->phi[l]);
#endif
	}
	c2_fftri(Sw_, sw_);
	for (i = 0; i < n_samp - 1; i++)
	{
		Sn_[i] += sw_[FFT_DEC - n_samp + 1 + i] * Pn[i];
	}
	for (i = n_samp - 1, j = 0; i < 2 * n_samp; i++, j++)
	{
		Sn_[i] = sw_[j] * Pn[i];
	}
}

// M17-Project/Codec2-mod 7c334283794fa6304dc014f12df70afc8393143a (LGPL-2.1, LICENSE.codec2).
// Embedded port: retain the shared FFT scratch, ROM windows and phase recurrence.
C2_HI_CODE static void ear_protection(float *in_out, int n)
{
	float max_abs = 0.0f;

	/* find maximum sample in frame */
	for (int i = 0; i < n; i++)
	{
		float tmp = fabsf(in_out[i]);
		if (tmp > max_abs)
			max_abs = tmp;
	}

	if (max_abs <= 30000.0f)
		return; // nothing to do here

	/* determine how far above set point */
	float over = max_abs / 30000.0f;

	/* If we are x dB over set point we reduce level by 2x dB, this
	   attenuates major excursions in amplitude (likely to be caused
	   by bit errors) more than smaller ones */
	if (over > 1.0f)
	{
		float gain = 1.0f / (over * over);
		for (int i = 0; i < n; i++)
			in_out[i] *= gain;
	}
}


C2_HI_CODE static void synthesise_one_frame(c2_dec_t *s, c2_scratch_t *sc, int16_t speech[], MODEL *model, const float ak[])
{
	COMP *H = sc->d.p.H;   // Pw is done with: aks_to_M2 has run

#if defined(C2_PHASOR)
	sample_phase(model, H, ak);
#else
	(void) ak;
	sample_phase(model, H, sc->d.Aw);
#endif
	phase_synth_zero_order(s, N_SAMP, model, &s->exPhase, H);
	postfilter(s, model, &s->bgEst, H);
	synthesise(sc, N_SAMP, s->Sn_, model, c2TabPn, H);
	ear_protection(s->Sn_, N_SAMP);
	for (int i = 0; i < N_SAMP; i++)
	{
		if (s->Sn_[i] > C2K(32767.0))
		{
			speech[i] = 32767;
		}
		else if (s->Sn_[i] < C2K(-32767.0))
		{
			speech[i] = -32767;
		}
		else
		{
			speech[i] = (int16_t)s->Sn_[i];
		}
	}
}

C2_HI_CODE void c2_decode(c2_dec_t *s, int16_t pcm[C2_FRAME_SAMPLES], const uint8_t bits[C2_FRAME_BYTES], void *scratch)
{
	c2_scratch_t *sc = (c2_scratch_t *)scratch;
	MODEL *model = &sc->d.model;
	int lspd_indexes[LPC_ORD];
	float lsps[2][LPC_ORD];
	float e[2];
	float ak[LPC_ORD + 1];
	unsigned int nbit = 0;
	int voiced[2];
	float Wo1;
	int L1;

	voiced[0] = unpack(bits, &nbit, 1);
	voiced[1] = unpack(bits, &nbit, 1);
	Wo1 = decode_Wo(unpack(bits, &nbit, WO_BITS), WO_BITS);
	L1 = PI / Wo1;
	e[1] = decode_energy(unpack(bits, &nbit, E_BITS), E_BITS);
	for (int i = 0; i < LPC_ORD; i++)
	{
		lspd_indexes[i] = unpack(bits, &nbit, LSPD_BITS);
	}
	decode_lspds_scalar(&lsps[1][0], lspd_indexes);
	e[0] = sqrtf(s->prevE * e[1]);                   // interp_energy
	for (int i = 0; i < LPC_ORD; i++)                // interpolate_lsp_ver2, weight 0.5
	{
		lsps[0][i] = C2K(0.5) * s->prevLsps[i] + 0.5f * lsps[1][i];
	}

	for (int f = 0; f < 2; f++)
	{
		for (int j = 1; j <= MAX_AMP; j++)
		{
			model->A[j] = 0.0f;
		}
		model->voiced = voiced[f];
		if (f == 0)
		{
			// interp_Wo2, weight 0.5, between the last frame's second model and this one's
			const float weight = 0.5f;

			if (model->voiced && !s->prevVoiced && !voiced[1])
			{
				model->voiced = 0;
			}
			if (model->voiced)
			{
				if (s->prevVoiced && voiced[1])
				{
					model->Wo = (C2K(1.0) - weight) * s->prevWo + weight * Wo1;
				}
				if (!s->prevVoiced && voiced[1])
				{
					model->Wo = Wo1;
				}
				if (s->prevVoiced && !voiced[1])
				{
					model->Wo = s->prevWo;
				}
			}
			else
			{
				model->Wo = WO_MIN;
			}
			model->L = PI / model->Wo;
		}
		else
		{
			model->Wo = Wo1;
			model->L = L1;
		}
		if (model->L > MAX_AMP)
		{
			model->L = MAX_AMP;
		}
		lsp_to_lpc(&lsps[f][0], ak, LPC_ORD);
		aks_to_M2(sc, ak, LPC_ORD, model, e[f]);
		apply_lpc_correction(model);
		synthesise_one_frame(s, sc, &pcm[N_SAMP * f], model, ak);
	}
	s->prevWo = Wo1;
	s->prevVoiced = voiced[1];
	s->prevE = e[1];
	for (int i = 0; i < LPC_ORD; i++)
	{
		s->prevLsps[i] = lsps[1][i];
	}
}
