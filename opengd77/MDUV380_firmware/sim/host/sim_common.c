// TA8BMO simulation: the PC test bench's shared pieces (sim_common.h), and the firmware globals the modules under test
// expect to find (the stubs in stubs/ declare them).
#include <math.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include "sim_common.h"

// ---------------------------------------------------------------------------------------------------------------------
// The firmware's globals (stubs/)
// ---------------------------------------------------------------------------------------------------------------------
uint32_t sim_primask = 0;
static uint32_t simMillis = 0;
uint32_t ticksGetMillis(void) { return simMillis; }
void simSetMillis(uint32_t ms) { simMillis = ms; }

uint16_t i2s_Rx_Buffer[2][2][160];
uint16_t i2s_Tx_Buffer[2][2][160];

typedef struct { int displayQSOState; } sim_ui_data_t;   // as stubs/user_interface/uiGlobals.h
sim_ui_data_t uiDataGlobal;

const int16_t MELODY_ACK_BEEP[] = { 0, 0 };
const int16_t MELODY_ERROR_BEEP[] = { 0, 0 };
int sim_beeps = 0;
void soundSetMelody(const int16_t *melody) { (void) melody; sim_beeps++; }

char sim_radio_name[17] = "TA8BMO";
void codeplugGetRadioName(char *buf) { strcpy(buf, sim_radio_name); }

// ---------------------------------------------------------------------------------------------------------------------
// Checks and the report
// ---------------------------------------------------------------------------------------------------------------------
static const char *simSuite = "?";
static int simFails = 0;
static int simPasses = 0;

void simBegin(const char *suite)
{
	simSuite = suite;
	simFails = 0;
	simPasses = 0;
	setvbuf(stdout, NULL, _IONBF, 0);
}

int simEnd(void)
{
	printf("[SUMMARY] %s: %d passed, %d failed\n", simSuite, simPasses, simFails);
	return simFails;
}

void simCheck(bool ok, const char *file, int line, const char *what, const char *fmt, ...)
{
	char detail[256] = "";
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(detail, sizeof(detail), fmt, ap);
	va_end(ap);

	if (ok)
	{
		simPasses++;
		printf("[PASS] %s: %s%s%s\n", simSuite, what, (detail[0] ? " - " : ""), detail);
	}
	else
	{
		const char *base = strrchr(file, '/');
		const char *base2 = strrchr(file, '\\');

		if ((base2 != NULL) && ((base == NULL) || (base2 > base)))
		{
			base = base2;
		}
		simFails++;
		printf("[FAIL] %s: %s (%s:%d)%s%s\n", simSuite, what, (base ? base + 1 : file), line, (detail[0] ? " - " : ""), detail);
	}
}

void simNote(const char *fmt, ...)
{
	char text[256];
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(text, sizeof(text), fmt, ap);
	va_end(ap);
	printf("[INFO] %s: %s\n", simSuite, text);
}

// ---------------------------------------------------------------------------------------------------------------------
// Repeatable random numbers (xorshift32)
// ---------------------------------------------------------------------------------------------------------------------
static uint32_t simRng = 2463534242u;

void simSeed(uint32_t seed) { simRng = (seed != 0u) ? seed : 2463534242u; }

uint32_t simRand(void)
{
	simRng ^= simRng << 13;
	simRng ^= simRng >> 17;
	simRng ^= simRng << 5;
	return simRng;
}

float simRandUniform(void) { return (float)(simRand() >> 8) / 16777216.0f; }

float simRandn(void)
{
	float u1 = simRandUniform(), u2 = simRandUniform();

	if (u1 < 1e-7f)
	{
		u1 = 1e-7f;
	}
	return sqrtf(-2.0f * logf(u1)) * cosf(6.2831853f * u2);
}

// ---------------------------------------------------------------------------------------------------------------------
// WAV
// ---------------------------------------------------------------------------------------------------------------------
static uint32_t rd32(const uint8_t *p) { return (uint32_t) p[0] | ((uint32_t) p[1] << 8) | ((uint32_t) p[2] << 16) | ((uint32_t) p[3] << 24); }
static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }

int16_t *simWavRead(const char *path, uint32_t *n, uint32_t *rate)
{
	FILE *f = fopen(path, "rb");
	uint8_t *buf;
	long len;
	uint32_t pos = 12, fmtCh = 0, fmtBits = 0, dataLen = 0;
	const uint8_t *data = NULL;
	int16_t *out;

	*n = 0;
	if (f == NULL)
	{
		return NULL;
	}
	fseek(f, 0, SEEK_END);
	len = ftell(f);
	fseek(f, 0, SEEK_SET);
	buf = malloc((size_t) len);
	if ((buf == NULL) || (fread(buf, 1, (size_t) len, f) != (size_t) len) || (len < 44) || memcmp(buf, "RIFF", 4) || memcmp(buf + 8, "WAVE", 4))
	{
		fclose(f);
		free(buf);
		return NULL;
	}
	fclose(f);
	while ((pos + 8) <= (uint32_t) len)
	{
		uint32_t sz = rd32(buf + pos + 4);

		if (memcmp(buf + pos, "fmt ", 4) == 0)
		{
			fmtCh = rd16(buf + pos + 10);
			*rate = rd32(buf + pos + 12);
			fmtBits = rd16(buf + pos + 22);
		}
		else if (memcmp(buf + pos, "data", 4) == 0)
		{
			data = buf + pos + 8;
			dataLen = sz;
			if ((pos + 8 + dataLen) > (uint32_t) len)
			{
				dataLen = (uint32_t) len - pos - 8;
			}
			break;
		}
		pos += 8 + sz + (sz & 1u);
	}
	if ((data == NULL) || (fmtCh == 0) || ((fmtBits != 8) && (fmtBits != 16)))
	{
		free(buf);
		return NULL;
	}
	{
		uint32_t frame = fmtCh * (fmtBits / 8);

		*n = dataLen / frame;
		out = malloc(sizeof(int16_t) * (*n + 1));
		for (uint32_t i = 0; i < *n; i++)
		{
			const uint8_t *p = data + (i * frame);

			out[i] = (fmtBits == 16) ? (int16_t) rd16(p) : (int16_t)((p[0] - 128) << 8);
		}
	}
	free(buf);
	return out;
}

static void wr32(FILE *f, uint32_t v) { uint8_t b[4] = { (uint8_t) v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24) }; fwrite(b, 1, 4, f); }
static void wr16(FILE *f, uint16_t v) { uint8_t b[2] = { (uint8_t) v, (uint8_t)(v >> 8) }; fwrite(b, 1, 2, f); }

bool simWavWrite(const char *path, const int16_t *s, uint32_t n, uint32_t rate)
{
	FILE *f = fopen(path, "wb");

	if (f == NULL)
	{
		return false;
	}
	fwrite("RIFF", 1, 4, f);
	wr32(f, 36 + (n * 2));
	fwrite("WAVEfmt ", 1, 8, f);
	wr32(f, 16);
	wr16(f, 1);
	wr16(f, 1);
	wr32(f, rate);
	wr32(f, rate * 2);
	wr16(f, 2);
	wr16(f, 16);
	fwrite("data", 1, 4, f);
	wr32(f, n * 2);
	for (uint32_t i = 0; i < n; i++)
	{
		wr16(f, (uint16_t) s[i]);
	}
	fclose(f);
	return true;
}

const char *simOutPath(const char *name)
{
	static char path[1024];
	const char *dir = getenv("SIM_OUT");

	snprintf(path, sizeof(path), "%s/%s", ((dir != NULL) && dir[0]) ? dir : ".", name);
	return path;
}
