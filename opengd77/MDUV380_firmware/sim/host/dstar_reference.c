// Optional D-STAR TX check with DSD's bit map and mbelib 1.3.
// See dstar_reference.py. This executable is never linked into the radio.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "functions/rfMbe2400.h"
#include "functions/rfMbeEst.h"
#include "functions/rfDstar.h"
#include "mbelib.h"
#define _MAIN
#include "dstar_const.h"

static struct { float hpZ[2][2], agcGain; unsigned outPeak; } ptx;
static mbe2400_enc_mem_t ptxMem24;
static uint8_t voice[9];
static void dtxVoice(const uint8_t *data) { memcpy(voice, data, sizeof voice); }
#include "dstar_level.inc"

static mbe2400_state_t state;
static mbe_est_state_t est;
static mbe_params_t params;
static int32_t scratch[MBE_BUF_WORDS];
static mbe_parms cur, prev, enhanced;

int main(int argc, char **argv)
{
	if (argc != 4) return 2;
	FILE *input = fopen(argv[1], "rb"), *output = fopen(argv[2], "wb");
	if (!input || !output) return 2;
	double scale = atof(argv[3]), energy = 0;
	int frames = 0, errors = 0, clippedFrames = 0, clips = 0;
	int16_t samples[160], audio[160];
	ptxMem24 = (mbe2400_enc_mem_t) { &state, &est, &params, scratch };
	dstar_tx_t tx;
	dstar_tx_init(&tx, "CQCQCQ", "DIRECT", "DIRECT", "TA8BMO", "TEST", "D-STAR TX");
	mbe2400_enc_init(&ptxMem24);
	mbe_initMbeParms(&cur, &prev, &enhanced);
	ptx.agcGain = 1;
	while (fread(samples, sizeof(*samples), 160, input) == 160)
	{
		uint8_t air[DSTAR_TX_FRAME_BYTES];
		char bits[4][24] = {0}, data[49], msg[80];
		int err1 = 0, err2 = 0, clipped = 0;
		for (int i = 0; i < 160; i++)
			samples[i] = (int16_t)fmax(-32767, fmin(32767, samples[i] * scale));
		dtxVoiceFromPcm(samples);
		dstar_tx_frame(&tx, voice, air);
		for (int i = 0; i < 72; i++)
		{
			int symbol = (air[i / 4] >> (6 - 2 * (i % 4))) & 3;
			// HR-C6000 uses the two outer symbols. Use the receiver's
			// independent DSD map, including its second Golay parity bit.
			if (symbol != 1 && symbol != 3) return 3;
			bits[dW[i]][dX[i]] = (symbol == 1);
		}
		mbe_processAmbe3600x2400Frame(audio, &err1, &err2, msg, bits, data, &cur, &prev, &enhanced, 3);
		errors += err2;
		for (int i = 0; i < 160; i++)
		{
			energy += (double)audio[i] * audio[i];
			if (abs(audio[i]) >= 32760) clipped++;
		}
		clips += clipped;
		clippedFrames += (clipped > 0);
		frames++;
		if (fwrite(audio, sizeof(*audio), 160, output) != 160) return 2;
	}
	if (ferror(input) || fclose(output) || !frames) return 2;
	double rms = sqrt(energy / (160.0 * frames));
	printf("%s x%.2f: frames=%d errors=%d clipped_samples=%d clipped_frames=%d RMS=%.1f\n",
			argv[1], scale, frames, errors, clips, clippedFrames, rms);
	return errors || clips || rms < 100;
}
