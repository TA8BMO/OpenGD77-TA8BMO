/*
 * Copyright (C) 2026 TA8BMO
 * License: LICENSE-TA8BMO.txt (SPDX-License-Identifier: LicenseRef-TA8BMO-1.0). Every firmware with this code, or a part of it,
 * shows "Based on TA8BMO All Mode - github.com/TA8BMO/OpenGD77-TA8BMO" on its Credits screen
 *
 * TA8BMO: the queue of NMEA lines between the GPS UART (DMA / IRQ, producer) and gpsTick() (main loop, consumer).
 *
 * Use of this source code or binary releases for commercial purposes is strictly forbidden (see license.txt).
 *
 * It replaces the original ring of three buffers with one shared line counter, which had three faults:
 *  - a line longer than GPS_LINE_LENGTH - 1 characters wrote its terminator one byte past the buffer and was then
 *    copied with one byte too many into gpsTick()'s stack buffer; it also went on as a truncated line plus a
 *    fragment, both parsed as if they were real sentences;
 *  - the shared counter was incremented in the interrupt and decremented in the main loop (a read-modify-write
 *    race), and it had no upper bound: once more lines came in than buffers exist, the producer overwrote lines not
 *    yet read and the read index stayed out of step with the write index for good, so every later sentence was read
 *    from the wrong (half written) buffer and the GPS showed no fix until the radio was restarted.
 * Here each side owns its own index and counter (one writer each, single-byte reads are atomic on the MCU), an
 * overlong line is dropped whole, and a line that finds the queue full is dropped whole instead of overwriting one.
 *
 * Header only (static inline), so the host tests can use it without the rest of the GPS code.
 */
#ifndef _OPENGD77_GPS_LINE_QUEUE_H_
#define _OPENGD77_GPS_LINE_QUEUE_H_

#include <stdint.h>
#include <stdbool.h>

#if ! defined(GPS_LINE_LENGTH)
#error "GPS_LINE_LENGTH must be defined (interfaces/gps.h)"
#endif

#define GPS_RX_BUFFERS_MAX      3U // the queue holds up to GPS_RX_BUFFERS_MAX - 1 complete lines, one buffer is being filled

typedef struct
{
	uint8_t data[GPS_LINE_LENGTH]; // at most GPS_LINE_LENGTH - 1 characters and the NUL
	uint8_t length;
} gpsLineBuffer_t;

typedef struct
{
	gpsLineBuffer_t buffers[GPS_RX_BUFFERS_MAX];
	uint8_t writeIndex;   // producer only: the buffer being filled
	uint8_t charPosition; // producer only
	uint8_t linesWritten; // producer only: complete lines queued (wraps)
	bool    overlong;     // producer only: the line being received is too long, it is dropped at its end
	uint8_t readIndex;    // consumer only: the oldest complete line
	uint8_t linesRead;    // consumer only: lines taken (wraps)
	uint8_t linesDropped; // producer only: queue full or overlong, for diagnostics (wraps)
} gpsLineQueue_t;

static inline void gpsLineQueueReset(volatile gpsLineQueue_t *q)
{
	volatile uint8_t *p = (volatile uint8_t *)q;

	for (uint32_t i = 0; i < sizeof(gpsLineQueue_t); i++)
	{
		p[i] = 0U;
	}
}

// Producer (interrupt context): one received character.
static inline void gpsLineQueuePutChar(volatile gpsLineQueue_t *q, uint8_t c)
{
	if (c != '\r')
	{
		if (c >= '!') // drops '\n' (and spaces, which NMEA does not use), as the original code did
		{
			if (q->charPosition < (GPS_LINE_LENGTH - 1U))
			{
				q->buffers[q->writeIndex].data[q->charPosition++] = c;
			}
			else
			{
				q->overlong = true;
			}
		}
		return;
	}

	// End of line
	if ((q->charPosition > 0U) && (q->overlong == false))
	{
		if ((uint8_t)(q->linesWritten - q->linesRead) < (GPS_RX_BUFFERS_MAX - 1U))
		{
			volatile gpsLineBuffer_t *b = &q->buffers[q->writeIndex];

			b->data[q->charPosition] = 0U;
			b->length = q->charPosition;
			q->writeIndex = (uint8_t)((q->writeIndex + 1U) % GPS_RX_BUFFERS_MAX);
			q->linesWritten++; // published last: the consumer only reads a buffer once it is counted
		}
		else
		{
			q->linesDropped++; // queue full: this line is lost whole, no queued line is touched
		}
	}
	else if (q->overlong)
	{
		q->linesDropped++;
	}

	q->charPosition = 0U;
	q->overlong = false;
}

// Consumer (main loop): copies the oldest complete line to out (GPS_LINE_LENGTH bytes) with its NUL.
// Returns false when no line is waiting.
static inline bool gpsLineQueueGet(volatile gpsLineQueue_t *q, char *out, uint8_t *length)
{
	if (q->linesWritten == q->linesRead)
	{
		return false;
	}

	volatile gpsLineBuffer_t *b = &q->buffers[q->readIndex];
	uint8_t len = b->length;

	if (len > (GPS_LINE_LENGTH - 1U))
	{
		len = (GPS_LINE_LENGTH - 1U);
	}

	for (uint8_t i = 0U; i < len; i++)
	{
		out[i] = (char)b->data[i];
	}
	out[len] = 0;
	*length = len;

	q->readIndex = (uint8_t)((q->readIndex + 1U) % GPS_RX_BUFFERS_MAX);
	q->linesRead++; // frees the buffer for the producer
	return true;
}

#endif // _OPENGD77_GPS_LINE_QUEUE_H_
