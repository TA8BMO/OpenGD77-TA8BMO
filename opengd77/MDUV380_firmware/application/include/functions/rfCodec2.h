/*
 * Codec2 3200 bit/s, encoder and decoder: M17's voice codec (the M17 mode in p25RxTest.c).
 *
 * Taken from codec2 1.2.0 (https://github.com/drowe67/codec2), GNU LGPL 2.1: LICENSE.codec2 next to rfCodec2.c.
 * Copyright (C) 1990-2012 David Rowe; pack.c Copyright (C) 2010 Perens LLC; kiss_fft Copyright (c) 2003-2010
 * Mark Borgerding (BSD). The changes made are listed in rfCodec2.c.
 *
 * This library is free software; you can redistribute it and/or modify it under the terms of the GNU Lesser General
 * Public License version 2.1, as published by the Free Software Foundation. This library is distributed in the hope
 * that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 * FOR A PARTICULAR PURPOSE. See the GNU Lesser General Public License for more details.
 *
 * No malloc and no large stack arrays: the encoder's or the decoder's kept state is the caller's (c2_enc_t,
 * c2_dec_t), and each call works in a scratch block of C2_SCRATCH_BYTES the caller lends it (its content does not
 * need to survive between calls, so the two directions and other short work can share one).
 */
#ifndef RF_CODEC2_H
#define RF_CODEC2_H

#include <stdint.h>

#define C2_FRAME_SAMPLES	160	// 20 ms at 8 kHz
#define C2_FRAME_BYTES		8	// 64 bits
#define C2_N_SAMP		80	// the model's frame: 10 ms
#define C2_M_PITCH		320	// the pitch analysis window
#define C2_NLP_NTAP		48
#define C2_LPC_ORD		10

typedef struct
{
	float Sn[C2_M_PITCH];		// the input speech, the newest C2_N_SAMP last
	float sq[C2_M_PITCH];		// the pitch estimator's squared, filtered speech
	float memFir[C2_NLP_NTAP];
	float memX;
	float memY;
	float prevF0;
} c2_enc_t;

typedef struct
{
	float Sn_[2 * C2_N_SAMP];	// the synthesis overlap
	float prevWo;
	int prevVoiced;
	float prevLsps[C2_LPC_ORD];
	float prevE;
	float exPhase;
	float bgEst;
	uint32_t rnd;			// codec2_rand()'s seed (a global in the original)
} c2_dec_t;

#define C2_SCRATCH_BYTES	8856u

// On the radio Codec2's code and tables go to the flash after the DMR vocoder (.hiconst, STM32F405VGTX_FLASH.ld): the
// flash below it is full. Anywhere else (the PC tests) they go where they always would
#if defined(__arm__)
#define C2_HI_CODE		__attribute__((section(".hiconst.codec2")))
#define C2_HI_CONST		__attribute__((section(".hiconst")))
#else
#define C2_HI_CODE
#define C2_HI_CONST
#endif

void c2_enc_init(c2_enc_t *s);
void c2_encode(c2_enc_t *s, uint8_t bits[C2_FRAME_BYTES], const int16_t pcm[C2_FRAME_SAMPLES], void *scratch);

void c2_dec_init(c2_dec_t *s);
void c2_decode(c2_dec_t *s, int16_t pcm[C2_FRAME_SAMPLES], const uint8_t bits[C2_FRAME_BYTES], void *scratch);

#endif
