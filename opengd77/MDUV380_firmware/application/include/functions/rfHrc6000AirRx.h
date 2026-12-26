// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Taken from RadioFoundry (https://github.com/RadioFoundry/RadioFoundry, drivers/modem/hrc_common/hrc6000_air.c),
// MIT licence: LICENSE.RadioFoundry next to this file. The receive side only (correlator records, modem-hrc6000.md
// 10.2), adapted to OpenGD77's HR-C6000 SPI functions and a single instance by TA8BMO.
//
// The HR_C6000's physical layer mode as a receiver of symbol chunks (rfHalAir.h): the chip runs on its own 30 ms
// record clock, 4:0x10 = 0x02, 0x40 = 0x40, 0x41 = 0x40. Its correlator (aux 1:0x47-0x4C) holds the profile's first
// 24-symbol sync. Each record is 144 symbols of 6-bit soft values at page 2 0x30, announced by the system interrupt
// (0x82 bit 0); 0x51 bits 1-0 = 2 when the correlator fired in it, which also changes the order the chip stores the
// record in. Nothing comes before the first sync, and after a timing step the chip never finds the sync again by
// itself: K records in a row without one re-arm it (0x41 = 0x60, then 0x40 after 40 ms).
#ifndef RF_HRC6000_AIR_RX_H
#define RF_HRC6000_AIR_RX_H

#include <stdint.h>
#include <stdbool.h>
#include "functions/rfHalAir.h"

typedef struct {
	uint32_t records;	// records read
	uint32_t synced;	// ... with a sync detection
	uint32_t rearms;	// the correlator re-armed (K records without a sync)
	uint32_t gaps;		// chunks flagged AIR_CHUNK_GAP
	uint32_t trims;		// records that repeated symbols of the one before: those were dropped
	uint32_t fills;		// holes of a known size delivered as erasures
	uint32_t rx_overflow;	// records dropped: the task was behind
	uint32_t chunks;	// chunks handed out
} rf_air_rx_stats_t;

typedef void (*rf_air_rx_cb_t)(const air_chunk_t *c, void *ctx);

// Free-running microseconds (wraps), from the core's cycle counter. Call it at least every 20 s
uint32_t rfAirNowUs(void);

// The chip into physical layer receive for profile p (task level, the HR-C6000 interrupts off, the DMR engine
// stopped). False: the chip can't receive the profile through its correlator
bool rfAirRxOpen(const air_profile_t *p);
// Receive off (0x41 = 0x00); the caller puts the chip back in its DMR set-up
void rfAirRxClose(void);
bool rfAirRxIsOpen(void);

// From the HR-C6000 interrupt handlers while open
void rfAirRxIsrSys(void);
void rfAirRxIsrTimeslot(void);

// The task: the re-arm's second write (it disables the HR-C6000 interrupts around it), then each record queued as a
// chunk (and any erasures before it) to cb
void rfAirRxPoll(rf_air_rx_cb_t cb, void *ctx);

const rf_air_rx_stats_t *rfAirRxStats(void);
int16_t rfAirRxOuter16(void);	// soft counts x 16 of an outer symbol, as the syncs last gave it
int16_t rfAirRxDc16(void);	// receive offset, soft counts x 16

#endif
