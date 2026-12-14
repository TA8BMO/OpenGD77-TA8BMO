// TA8BMO simulation: the GPS NMEA line queue (application/include/interfaces/gpsLineQueue.h, used as it is by gps.c).
// The UART interrupt puts characters in, gpsTick() takes whole lines out. The scenarios are the faults of the original
// queue: an overlong noise line, a main loop that falls behind (more lines than buffers), and the interrupt arriving
// between any two steps of the main loop's take.
#include <string.h>
#include "sim_common.h"

#define GPS_LINE_LENGTH 81U // as interfaces/gps.h
#include "interfaces/gpsLineQueue.h"

static volatile gpsLineQueue_t q;

static void putLine(const char *s)
{
	while (*s)
	{
		gpsLineQueuePutChar(&q, (uint8_t)*s++);
	}
	gpsLineQueuePutChar(&q, '\r');
	gpsLineQueuePutChar(&q, '\n');
}

static bool getLine(char *out, uint8_t *len)
{
	return gpsLineQueueGet(&q, out, len);
}

static void scenarioNormal(void)
{
	char line[GPS_LINE_LENGTH + 8];
	uint8_t len = 0;

	gpsLineQueueReset(&q);
	CHECK(!getLine(line, &len), "empty queue: nothing to take", "%u", len);

	putLine("$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*6A");
	CHECK(getLine(line, &len), "one sentence in, one out", "%u", len);
	CHECK(strcmp(line, "$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*6A") == 0, "the sentence comes out intact", "%s", line);
	CHECK(len == strlen(line), "its length is right", "%u", len);
	CHECK(!getLine(line, &len), "and the queue is empty again", "%u", len);

	putLine("$GPGGA,1");
	putLine("$GPGSA,2");
	CHECK(getLine(line, &len) && strcmp(line, "$GPGGA,1") == 0, "two in: the first comes out first", "%s", line);
	CHECK(getLine(line, &len) && strcmp(line, "$GPGSA,2") == 0, "then the second", "%s", line);
	CHECK(!getLine(line, &len), "then nothing", "%u", len);

	gpsLineQueuePutChar(&q, '\r');
	gpsLineQueuePutChar(&q, '\n');
	CHECK(!getLine(line, &len), "an empty line is not queued", "%u", len);
}

static void scenarioOverlong(void)
{
	char line[GPS_LINE_LENGTH + 8];
	char noise[200];
	uint8_t len = 0;

	gpsLineQueueReset(&q);

	// Exactly the longest line that fits (80 characters): kept whole
	memset(noise, 'A', 80);
	noise[0] = '$';
	noise[80] = 0;
	putLine(noise);
	CHECK(getLine(line, &len) && (len == 80) && (strcmp(line, noise) == 0), "an 80-character line (the NMEA maximum) is kept whole", "len=%u", len);

	// Longer noise: dropped whole, nothing written past the buffers
	memset(noise, 'N', 150);
	noise[0] = '$';
	noise[150] = 0;
	uint8_t guardBefore = q.buffers[2].data[0];
	putLine(noise);
	CHECK(!getLine(line, &len), "a 150-character noise line is dropped whole (no truncated sentence, no fragment)", "len=%u", len);
	CHECK(q.buffers[2].data[0] == guardBefore, "the next buffer is not written into", "%u", q.buffers[2].data[0]);
	CHECK(q.linesDropped == 1, "the dropped line is counted", "%u", q.linesDropped);

	putLine("$GPRMC,OK");
	CHECK(getLine(line, &len) && strcmp(line, "$GPRMC,OK") == 0, "the next sentence after the noise comes out intact", "%s", line);

	// 81 characters: one too many
	memset(noise, 'B', 81);
	noise[0] = '$';
	noise[81] = 0;
	putLine(noise);
	CHECK(!getLine(line, &len), "an 81-character line (one too long) is dropped, not cut", "len=%u", len);
}

// The main loop falls behind: many lines arrive before it takes any. The original queue overwrote unread lines and
// its read index stayed out of step for good; here extra lines are dropped and every later line comes out right.
static void scenarioBehind(void)
{
	char line[GPS_LINE_LENGTH + 8];
	char expect[32];
	uint8_t len = 0;
	int bad = 0;

	gpsLineQueueReset(&q);
	for (int i = 0; i < 300; i++) // more than 255 too: the counters wrap
	{
		snprintf(expect, sizeof(expect), "$GPXXX,%d", i);
		putLine(expect);
	}
	CHECK(getLine(line, &len) && strcmp(line, "$GPXXX,0") == 0, "300 lines while the main loop was busy: the oldest kept line comes out", "%s", line);
	CHECK(getLine(line, &len) && strcmp(line, "$GPXXX,1") == 0, "then the next kept one", "%s", line);
	CHECK(!getLine(line, &len), "the rest were dropped, nothing half written comes out", "%s", line);

	// And afterwards the queue is in step: 1000 lines, each taken right after it arrives
	for (int i = 0; i < 1000; i++)
	{
		snprintf(expect, sizeof(expect), "$GPRMC,%d", i);
		putLine(expect);
		if (!getLine(line, &len) || (strcmp(line, expect) != 0))
		{
			bad++;
		}
	}
	CHECK(bad == 0, "after falling behind, the next 1000 sentences all come out right (no lasting desync)", "bad=%d", bad);

	// Bursts of two (what the queue holds) taken later: all kept, in order
	bad = 0;
	for (int i = 0; i < 500; i++)
	{
		char a[32], b[32];
		snprintf(a, sizeof(a), "$GPGGA,%d", i);
		snprintf(b, sizeof(b), "$GPGSA,%d", i);
		putLine(a);
		putLine(b);
		if (!getLine(line, &len) || strcmp(line, a) != 0) bad++;
		if (!getLine(line, &len) || strcmp(line, b) != 0) bad++;
		if (getLine(line, &len)) bad++;
	}
	CHECK(bad == 0, "500 bursts of two sentences: all kept, in order", "bad=%d", bad);
}

// The interrupt can arrive between any two steps of the main loop: characters are put in at random points while
// lines are taken. Every line taken must be one that was sent, whole, and lines must come out in sending order.
static void scenarioInterleaved(void)
{
	char line[GPS_LINE_LENGTH + 8];
	char sent[64];
	uint8_t len = 0;
	int bad = 0, taken = 0, lastSeq = -1;
	int seq = 0;
	size_t pos = 0;

	gpsLineQueueReset(&q);
	simSeed(4711);
	snprintf(sent, sizeof(sent), "$GPRMC,%d,A,4807.038,N", seq);

	for (int step = 0; step < 400000; step++)
	{
		if ((simRand() % 3) != 0) // the UART: one character
		{
			if (sent[pos])
			{
				gpsLineQueuePutChar(&q, (uint8_t)sent[pos++]);
			}
			else
			{
				gpsLineQueuePutChar(&q, '\r');
				gpsLineQueuePutChar(&q, '\n');
				seq++;
				pos = 0;
				snprintf(sent, sizeof(sent), "$GPRMC,%d,A,4807.038,N", seq);
			}
		}
		else if (getLine(line, &len)) // the main loop
		{
			int n = -1;
			char tail[32] = { 0 };
			taken++;
			if ((sscanf(line, "$GPRMC,%d,%31s", &n, tail) != 2) || (strcmp(tail, "A,4807.038,N") != 0) || (n <= lastSeq))
			{
				bad++;
			}
			lastSeq = n;
		}
	}
	CHECK(bad == 0, "400000 random steps of interrupt and main loop: every line whole and in order", "bad=%d taken=%d sent=%d", bad, taken, seq);
	CHECK(taken > 1000, "and lines do get through", "taken=%d", taken);
}

int main(void)
{
	simBegin("gps");
	scenarioNormal();
	scenarioOverlong();
	scenarioBehind();
	scenarioInterleaved();
	return simEnd();
}
