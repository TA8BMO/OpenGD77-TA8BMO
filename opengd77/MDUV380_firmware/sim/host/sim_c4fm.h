// TA8BMO simulation: a C4FM transmitter and the radio's FM receive copy, for P25 and System Fusion tests. Symbols in
// (packed dibits, as rfAirSyms.h: 01 = +3, 00 = +1, 10 = -1, 11 = -3), 8 kHz discriminator samples out - what the
// HR-C6000's FM copy hands the soft modem on the radio. The channel's faults are settable: noise, a DC offset (a
// receiver off frequency), the transmitter's symbol clock off by some ppm, the polarity.
#ifndef SIM_C4FM_H
#define SIM_C4FM_H

#include <stdbool.h>
#include <stdint.h>

typedef struct
{
	float symRate;      // 4800
	float outer;        // counts of the outer symbol (+3) at the receiver (the gain is unknown to the soft modem)
	float noise;        // white noise on the samples, deviation in counts
	float dc;           // offset in counts
	float clockPpm;     // the transmitter's symbol clock against the receiver's
	float rolloff;      // the raised cosine's, 0.2
	bool invert;
	bool plainRc;       // the raised cosine alone at the discriminator, not C4FM's shaping (see sim_c4fm.c)
	bool rootRc;        // a root raised cosine at the discriminator (M17's transmit filter, the receiver's not in it)
} simC4fm_t;

void simC4fmDefaults(simC4fm_t *c);
// nsyms symbols from packed dibits; *nOut samples, malloc'd
int16_t *simC4fmModulate(const simC4fm_t *c, const uint8_t *packed, uint32_t nsyms, uint32_t *nOut);

// A growing packed symbol buffer
typedef struct
{
	uint8_t *p;
	uint32_t n;      // symbols
	uint32_t cap;    // bytes
} simSyms_t;
void simSymsPut(simSyms_t *s, uint8_t dibit);
void simSymsCopy(simSyms_t *s, const uint8_t *packed, uint32_t first, uint32_t n);
void simSymsIdle(simSyms_t *s, uint32_t n, uint8_t idleByte);   // n symbols of a four-dibit idle pattern
void simSymsFree(simSyms_t *s);

#endif
