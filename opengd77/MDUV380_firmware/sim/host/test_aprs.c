// TA8BMO simulation: the APRS decoder (application/source/functions/aprsDecode.c, built as it is) fed through its own
// entry point, aprsDecodeAudioBlock(), the way the I2S interrupt feeds it on the radio: 16 kHz buffers of which every
// other sample is used. The packets are real AX.25 frames made here - flags, bit stuffing, NRZI, CRC - sent as Bell 202
// AFSK with the radio's de-emphasis tilt and noise. Also: how it shares the mode arena (stage 3) with the recorder and
// P25 / YSF, and the decoder's own built-in benchmark.
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "sim_common.h"
#include "main.h"
#include "functions/aprsDecode.h"
#include "functions/modeArena.h"
#include "interfaces/i2s.h"
#include "functions/ticks.h"
#include "functions/sound.h"

static bool corruptFcs, wrongPid;

int aprsDecodeGetBenchScore(int tilt, int level);
int aprsDecodeGetBenchTotal(void);
int aprsDecodeGetBenchLevels(void);
void aprsDecodeRunBenchmark(void);
void aprsDecodeClear(void);

// ---------------------------------------------------------------------------------------------------------------------
// The transmitter: AX.25 UI frame -> HDLC bits -> NRZI -> AFSK at 8 kHz
// ---------------------------------------------------------------------------------------------------------------------
#define FS 8000.0f

static float txPhase = 0.0f;
static bool txNrzi = false;
static float txMarkAmp = 8000.0f, txSpaceAmp = 8000.0f * 0.55f, txNoise = 0.0f;
static double txBitAcc = 0.0;
static int16_t *txBuf;
static uint32_t txLen, txCap;

static void txSample(float s)
{
	if (txLen == txCap)
	{
		txCap = txCap ? (txCap * 2) : 65536;
		txBuf = realloc(txBuf, txCap * sizeof(int16_t));
	}
	s += txNoise * simRandn();
	if (s > 32767.0f) s = 32767.0f;
	if (s < -32768.0f) s = -32768.0f;
	txBuf[txLen++] = (int16_t) lrintf(s);
}

static void txBit(bool one)
{
	if (!one)
	{
		txNrzi = !txNrzi;
	}
	float f = txNrzi ? 2200.0f : 1200.0f;
	float a = txNrzi ? txSpaceAmp : txMarkAmp;

	txBitAcc += FS / 1200.0;
	while (txBitAcc >= 1.0)
	{
		txSample(a * sinf(txPhase));
		txPhase += 2.0f * (float) M_PI * f / FS;
		if (txPhase > 2.0f * (float) M_PI)
		{
			txPhase -= 2.0f * (float) M_PI;
		}
		txBitAcc -= 1.0;
	}
}

static void txByte(uint8_t b, bool stuff, int *ones)
{
	for (int i = 0; i < 8; i++)
	{
		bool bit = (b >> i) & 1u;

		txBit(bit);
		if (stuff)
		{
			if (bit)
			{
				if (++(*ones) == 5)
				{
					txBit(false);
					*ones = 0;
				}
			}
			else
			{
				*ones = 0;
			}
		}
	}
}

static void ax25Addr(uint8_t *p, const char *call, bool last)
{
	char base[7] = "      ";
	int ssid = 0;
	const char *dash = strchr(call, '-');
	size_t n = dash ? (size_t)(dash - call) : strlen(call);

	memcpy(base, call, (n > 6) ? 6 : n);
	if (dash)
	{
		ssid = atoi(dash + 1);
	}
	for (int i = 0; i < 6; i++)
	{
		p[i] = (uint8_t)(base[i] << 1);
	}
	p[6] = (uint8_t)(0x60 | (ssid << 1) | (last ? 1 : 0));
}

static uint16_t crcX25(const uint8_t *d, int n)
{
	uint16_t crc = 0xFFFF;

	for (int i = 0; i < n; i++)
	{
		crc ^= d[i];
		for (int k = 0; k < 8; k++)
		{
			crc = (crc & 1u) ? (uint16_t)((crc >> 1) ^ 0x8408u) : (uint16_t)(crc >> 1);
		}
	}
	return (uint16_t) ~crc;
}

// One packet on air, with some silence (noise only) before and after
static void txPacket(const char *src, const char *dst, const char *path, const char *info)
{
	uint8_t f[400];
	int n = 0, ones = 0;
	bool hasPath = (path != NULL) && path[0];

	ax25Addr(f + n, dst, false);
	n += 7;
	ax25Addr(f + n, src, !hasPath);
	n += 7;
	if (hasPath)
	{
		ax25Addr(f + n, path, true);
		n += 7;
	}
	f[n++] = 0x03;
	f[n++] = wrongPid ? 0xCC : 0xF0;
	memcpy(f + n, info, strlen(info));
	n += (int) strlen(info);
	uint16_t fcs = crcX25(f, n) ^ (corruptFcs ? 1 : 0);

	f[n++] = (uint8_t)(fcs & 0xFF);
	f[n++] = (uint8_t)(fcs >> 8);

	for (int i = 0; i < 800; i++)
	{
		txSample(0.0f);
	}
	for (int i = 0; i < 40; i++)
	{
		txByte(0x7E, false, &ones);
	}
	ones = 0;
	for (int i = 0; i < n; i++)
	{
		txByte(f[i], true, &ones);
	}
	for (int i = 0; i < 4; i++)
	{
		txByte(0x7E, false, &ones);
	}
	for (int i = 0; i < 1600; i++)
	{
		txSample(0.0f);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// The receiver side: the samples through aprsDecodeAudioBlock() 160 at a time (one 20 ms I2S half pair), the main
// loop's tick after each
// ---------------------------------------------------------------------------------------------------------------------
static uint32_t rxMs = 0;

static void rxFeed(const int16_t *s, uint32_t n)
{
	for (uint32_t k = 0; (k + 160) <= n; k += 160)
	{
		for (int h = 0; h < 2; h++)
		{
			for (int i = 0; i < 80; i++)
			{
				i2s_Rx_Buffer[0][h][2 * i] = (uint16_t) s[k + (h * 80) + i];
				i2s_Rx_Buffer[0][h][2 * i + 1] = 0;
			}
		}
		aprsDecodeAudioBlock(0);
		rxMs += 20;
		simSetMillis(rxMs);
		aprsDecodeTick(true);
	}
}

static void txReset(void)
{
	txLen = 0;
}

static int findFrom(const char *call)
{
	for (int i = 0; i < aprsDecodeGetCount(); i++)
	{
		if (strcmp(aprsDecodeGetFrom(i), call) == 0)
		{
			return i;
		}
	}
	return -1;
}

// ---------------------------------------------------------------------------------------------------------------------
static void testClean(void)
{
	int before = sim_beeps;
	txReset();
	txNoise = 0.0f;
	txPacket("TA1TST-9", "APRS", "WIDE1-1", "!4100.00N/02900.00E-TA8BMO sim test");
	rxFeed(txBuf, txLen);
	int i = findFrom("TA1TST-9");
	CHECK(sim_beeps == before + 1, "one beep per accepted packet", "%d", sim_beeps - before);
	before = sim_beeps;
	for (int n = 0; n < 2; n++)
	{
		txReset();
		corruptFcs = (n == 0);
		wrongPid = (n == 1);
		txPacket("TA0BAD", "APRS", "", "!4100.00N/02900.00E-invalid");
		rxFeed(txBuf, txLen);
		corruptFcs = wrongPid = false;
		CHECK(sim_beeps == before && findFrom("TA0BAD") < 0, "bad FCS or non-APRS PID stays silent", "%d", n);
	}

	CHECK(i >= 0, "a clean packet is decoded", "count=%d", aprsDecodeGetCount());
	if (i >= 0)
	{
		CHECK(strstr(aprsDecodeGetInfo(i), "sim test") != NULL, "its text is right", "'%s'", aprsDecodeGetInfo(i));
	}
}

static void testMessage(void)
{
	txReset();
	txPacket("TA2MSG", "APRS", "WIDE2-1", ":TA8BMO   :Merhaba radyo{42");
	rxFeed(txBuf, txLen);
	int i = findFrom("TA2MSG");

	CHECK(i >= 0, "a message to this radio is decoded", "count=%d", aprsDecodeGetCount());
	if (i >= 0)
	{
		CHECK(aprsDecodeIsMessageForMe(i), "it is recognised as for me (TA8BMO)", "%d", aprsDecodeIsMessageForMe(i));
		CHECK(strcmp(aprsDecodeGetMessageText(i), "Merhaba radyo") == 0, "message text", "'%s'", aprsDecodeGetMessageText(i));
		CHECK(strcmp(aprsDecodeGetMessageId(i), "42") == 0, "message id (for the ack)", "'%s'", aprsDecodeGetMessageId(i));
	}
}

// Packets at falling signal-to-noise: how many get through (the radio's real receive is not modelled - this is the
// decoder alone against white noise on the audio)
static void testNoise(void)
{
	static const float noise[] = { 500.0f, 1500.0f, 2500.0f, 3500.0f, 4500.0f };

	for (unsigned l = 0; l < sizeof(noise) / sizeof(noise[0]); l++)
	{
		int got = 0;

		for (int p = 0; p < 20; p++)
		{
			char call[12];

			snprintf(call, sizeof(call), "TB%u%c%c", l, 'A' + (p / 26), 'A' + (p % 26));
			txReset();
			txNoise = noise[l];
			txPacket(call, "APRS", "", "!4100.00N/02900.00E-noise");
			rxFeed(txBuf, txLen);
			if (findFrom(call) >= 0)
			{
				got++;
			}
		}
		float snr = 20.0f * log10f((8000.0f * 0.78f / sqrtf(2.0f)) / noise[l]);

		simNote("noise %4.0f (SNR %4.1f dB): %d / 20 packets", noise[l], snr, got);
		if (l == 0)
		{
			CHECK(got == 20, "strong signal: every packet", "%d/20", got);
		}
		if (l == 1)
		{
			CHECK(got >= 18, "SNR ~8 dB: at least 18 of 20", "%d/20", got);
		}
	}
	txNoise = 0.0f;
}

// Stage 3: the decoder's states are in the mode arena
static void testArena(void)
{
	bool got;

	// The recorder has the arena: nothing is decoded, and nothing of the recorder's is touched
	modeArenaRelease(modeArenaOwner());
	CHECK(modeArenaAcquire(MODE_ARENA_RECORDER), "recorder takes the arena", "%s", modeArenaOwnerName());
	memset(modeArenaMem, 0x5A, MODE_ARENA_SIZE);
	txReset();
	txPacket("TC1REC", "APRS", "", "!4100.00N/02900.00E-during recording");
	rxFeed(txBuf, txLen);
	got = (findFrom("TC1REC") >= 0);
	CHECK(!got, "while recording: APRS does not decode", "%d", got);
	{
		int changed = 0;

		for (uint32_t i = 0; i < MODE_ARENA_SIZE; i++)
		{
			changed += (modeArenaMem[i] != 0x5A);
		}
		CHECK(changed == 0, "while recording: APRS wrote nothing into the recorder's buffers", "%d bytes changed", changed);
	}
	modeArenaRelease(MODE_ARENA_RECORDER);

	// Back from the recorder: the decoders start again from the recorder's leftovers and still decode
	txReset();
	txPacket("TC2AFT", "APRS", "", "!4100.00N/02900.00E-after recording");
	rxFeed(txBuf, txLen);
	CHECK(findFrom("TC2AFT") >= 0, "after recording: APRS decodes again (garbage in the arena cleared)", "%s", modeArenaOwnerName());

	// P25 takes the arena half way through a packet; the half-packet must not come out, the next one must
	txReset();
	txPacket("TC3CUT", "APRS", "", "!4100.00N/02900.00E-cut in half by P25");
	rxFeed(txBuf, txLen / 2);
	CHECK(modeArenaAcquire(MODE_ARENA_DIGITAL), "P25 takes the arena mid-packet", "%s", modeArenaOwnerName());
	memset(modeArenaMem, 0xA7, MODE_ARENA_SIZE);
	rxFeed(txBuf + (txLen / 2), txLen - (txLen / 2));
	modeArenaRelease(MODE_ARENA_DIGITAL);
	txReset();
	txPacket("TC4NXT", "APRS", "", "!4100.00N/02900.00E-next one");
	rxFeed(txBuf, txLen);
	CHECK(findFrom("TC3CUT") < 0, "the half packet cut by P25 is not decoded (no garbage)", "%d", findFrom("TC3CUT"));
	CHECK(findFrom("TC4NXT") >= 0, "the next packet after P25 is decoded", "%d", findFrom("TC4NXT"));
}

static void testBenchmark(void)
{
	aprsDecodeRunBenchmark();
	int levels = aprsDecodeGetBenchLevels();
	char line[128] = "";
	int sum = 0;

	for (int l = 0; l < levels; l++)
	{
		char part[16];
		int s = aprsDecodeGetBenchScore(0, l);

		snprintf(part, sizeof(part), " %d", s);
		strcat(line, part);
		sum += s;
	}
	simNote("built-in benchmark (the radio's own test, same numbers as on the radio):%s  total %d", line, aprsDecodeGetBenchTotal());
	CHECK(sum > 0, "the built-in benchmark runs and decodes", "total %d", aprsDecodeGetBenchTotal());
}

int main(void)
{
	simBegin("aprs");
	simSeed(7);
	testClean();
	testMessage();
	testNoise();
	testArena();
	testBenchmark();
	txReset();
	txNoise = 1500.0f;
	txPacket("TA1TST-9", "APRS", "WIDE1-1", "!4100.00N/02900.00E-TA8BMO sim test");
	simWavWrite(simOutPath("aprs_sample.wav"), txBuf, txLen, 8000);
	return simEnd();
}
