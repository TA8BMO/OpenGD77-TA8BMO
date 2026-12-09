// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Taken from RadioFoundry (https://github.com/RadioFoundry/RadioFoundry, drivers/modem/hrc_common/hrc6000_air.c),
// MIT licence: LICENSE.RadioFoundry next to this file. The receive side only (modem-hrc6000.md 10.2): fit, record
// layout, unpack, sync level, rx_setup, rx_record, isr_sys, poll. Adapted to OpenGD77 by TA8BMO: OpenGD77's SPI
// functions in place of hrc_t, one static instance in CCM, records handed out straight from their queue (no event
// queue), a cycle counter clock. The logic and the constants are RadioFoundry's.
#include <stddef.h>
#include <string.h>
#include "functions/rfHrc6000AirRx.h"
#include "interfaces/hr-c6000_spi.h"
#include "interfaces/interrupts.h"
#include "hardware/HR-C6000.h"
#include "main.h"

// Page 4 registers
#define R_MODE		0x10
#define R_L2_CTL	0x40
#define R_SLOT_CTL	0x41
#define R_RX_TYPE	0x51
#define R_SYNC_TYPE	0x5F
#define R_INT_FLAGS	0x82
#define R_INT_CLEAR	0x83
#define PAGE_SYS	0x04
#define PAGE_AUX	0x01
#define PAGE_DATA	0x02
#define AUX_PATTERN	0x47
#define RX_RECORD	0x030u

#define MODE_PHY_RX	0x02	// physical layer, continuous receive
#define L2_PHY_RX	0x40	// RX enabled, the chip's own record clock
#define CTL_NONE	0x00
#define CTL_SOFT	0x40	// soft records
#define CTL_REARM	0x60	// ... with SyncFail: drop the record timing and search again
#define SYNC_CMP_ALL	0xF0	// every comparator enabled
#define INT_PHY		0x01	// 0x82 bit 0: a physical layer record is ready
#define CLASS_SYNC	2	// 0x51 bits 1-0 on a record with a sync detection

#define SYMS		144	// one record: 30 ms at 4800 symbols/s
#define RAW_BYTES	288	// two bytes per symbol
#define RXQ		4	// records ISR -> task (a power of two: free-running indexes)
#define SYNC_AT		66	// where a detected sync sits in a record in air order

#define SLOT_US		30000u
#define HALF_SYM_US	104u	// half a symbol at 4800 symbols/s: t_us is a symbol's center
#define RX_DELAY_US	0u	// on air to the record clock: not measured
#define SYS_AFTER_TICK_US 2420u	// a record's interrupt after the timeslot interrupt that ends it
#define TICK_FRESH_US	10000u	// a timeslot interrupt this recent is the record's own
#define GAP_US		45000u	// records 30 ms apart: one later than this lost one
#define REARM_HOLD_US	40000u
#define REARM_FIRST	1u	// spare records past the sync spacing before a re-arm
#define SYNC_CHIP_AT	22u	// a detected sync in the record as the chip stores it
#define TRIM_MIN	2	// symbols: a smaller step of the record clock is within the interrupt's own jitter
#define TRIM_MAX	48
#define FILL_MAX	192	// symbols: a re-arm's hole (about 124 with a sync every 6 records) or a record lost

#define RX_DEV_MIN	1700u	// the correlator: syncs at 1800 Hz C4FM, 1944 and 2700 Hz; never at 1350 or 1050
#define RX_DEV_MAX	2900u
#define RX_SPACING_MAX	1728u	// sync spacing checked on air (12 records)
#define SOFT_PER_KHZ	11u	// soft counts per kHz of deviation
#define DC_MAX16	(8 * 16)

// TA8BMO: the correlator receive engine is not used: P25 and YSF receive through the soft modem
// (rfAirSoftmodem.c), and nothing calls rfAirRxOpen(). Off, it takes no RAM (its instance was 1432 bytes of CCM);
// the interrupt handler still reads and clears the chip's interrupt flags. 1 builds it again as it was
#ifndef RF_AIR_RX_ENGINE
#define RF_AIR_RX_ENGINE 0
#endif

#if RF_AIR_RX_ENGINE
typedef struct {
	uint32_t t_us;
	int16_t sync_at;
	uint8_t flags;
	uint8_t nsyms;		// fewer than a record's when it repeated the end of the one before
	uint8_t fill;		// symbols lost before it, their number known: delivered as erasures
	uint8_t hard[SYMS / 4];
	int8_t soft[SYMS];
} rec_t;

typedef struct {
	// The SPI transfers (the extended address form, 3 header bytes, half a record each)
	uint8_t spi_tx[3 + RAW_BYTES / 2];
	uint8_t spi_rx[3 + RAW_BYTES / 2];
	uint8_t raw[RAW_BYTES];
	rec_t rec[RXQ];

	const air_profile_t *p;
	volatile bool open;
	uint8_t sync_id;	// the pattern in the correlator
	uint8_t rearm_k;	// records without a sync detection that re-arm it
	uint8_t sync_per;	// records between two syncs on air (FREE_RUN past it)
	uint8_t unsynced;	// records in a row without a sync detection
	uint8_t since_sync;	// records since the last one with
	volatile bool rearm_hold;	// 0x41 = 0x60 written at t_rearm, 0x40 due
	volatile uint32_t t_rearm;
	bool gap;		// the next chunk follows lost symbols
	bool rec_any;
	uint32_t t_rec;		// the last record's interrupt
	volatile bool tick_any;
	volatile uint32_t t_tick;	// the last timeslot interrupt
	int16_t dc16;		// receive offset, soft counts x 16
	int16_t outer16;	// soft counts x 16 of an outer symbol: from the profile's deviation, then the syncs received
	int16_t outer_nom16;	// ... from the profile's deviation alone
	bool next_any;
	uint32_t t_next;	// when the symbol after the last record's is due
	volatile uint8_t rec_head, rec_tail;
	rf_air_rx_stats_t st;
} rf_air_rx_t;

// CCM: the RAM is full. Not cleared at start-up (.ccmnoload): rfAirRxOpen does it
__attribute__((section(".ccmnoload"))) static rf_air_rx_t ax;
// The flag the interrupt handlers ask: in .bss, false from power on
static volatile bool axOpen = false;

static const uint8_t ERASED_HARD[SYMS / 4];
static const int8_t ERASED_SOFT[SYMS];
#endif

// --- The clock: the core's cycle counter, extended to free-running microseconds ---
static uint32_t usAcc, cycLast, cycRem;

#if RF_AIR_RX_ENGINE
static void clockStart(void)
{
	CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
	DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
	cycLast = DWT->CYCCNT;
	cycRem = 0;
}
#endif

uint32_t rfAirNowUs(void)
{
	uint32_t primask = __get_PRIMASK();
	uint32_t mhz = SystemCoreClock / 1000000u;

	__disable_irq();
	uint32_t cyc = DWT->CYCCNT;
	cycRem += cyc - cycLast;
	cycLast = cyc;
	usAcc += cycRem / mhz;
	cycRem %= mhz;
	uint32_t r = usAcc;
	__set_PRIMASK(primask);
	return r;
}

#if RF_AIR_RX_ENGINE
// --- Pure: fit, record layout ---

static bool outer_only(const air_sync_t *s)
{
	for (uint8_t i = 0; i < s->nsyms; i++) {
		uint8_t d = (uint8_t)((s->syms[i / 4] >> (6 - 2 * (i % 4))) & 3u);
		if ((d & 1u) == 0) {
			return false;	// an inner symbol: the correlator's match falls off with each (10.2)
		}
	}
	return true;
}

// The pattern for the correlator: the first 24-symbol one on air all through a transmission, -1 none
static int rx_sync(const air_profile_t *p)
{
	for (uint8_t i = 0; i < p->nsyncs && i < AIR_SYNCS_MAX; i++) {
		const air_sync_t *s = &p->sync[i];
		if (s->nsyms == AIR_SYNC_SYMS_MAX && (s->flags & AIR_SYNC_START_ONLY) == 0 && outer_only(s)) {
			return i;
		}
	}
	return -1;
}

static bool rx_fit(const air_profile_t *p)
{
	return p != NULL && p->timing == AIR_TIMING_CONTINUOUS && (p->levels == 2 || p->levels == 4)
	       && p->sym_rate == 4800 && rx_sync(p) >= 0 && p->sync_every_syms > 0
	       && p->sync_every_syms <= RX_SPACING_MAX && p->dev_outer_hz >= RX_DEV_MIN && p->dev_outer_hz <= RX_DEV_MAX;
}

// A record in chip order to air order: (first symbol, count) runs. With a sync detection the 24-symbol pattern lands
// at SYNC_AT
static const uint8_t LAYOUT_SYNC[][2] = { { 0, 12 }, { 46, 49 }, { 12, 5 }, { 22, 24 }, { 17, 5 }, { 95, 49 } };
static const uint8_t LAYOUT_PLAIN[][2] = { { 0, 12 }, { 36, 54 }, { 12, 24 }, { 90, 54 } };

static int8_t clamp8(int32_t v)
{
	return (int8_t)(v > 127 ? 127 : v < -127 ? -127 : v);
}

static uint8_t slice(int8_t s, uint8_t levels)
{
	if (levels == 2) {
		return s >= 0 ? 1u : 3u;
	}
	int32_t t = (AIR_SOFT_OUTER * 2) / 3;	// halfway between the inner and outer levels
	return s >= t ? 1u : s >= 0 ? 0u : s >= -t ? 2u : 3u;
}

static int16_t unpack(const uint8_t *raw, bool synced, uint8_t skip, int16_t dc16, int16_t outer16,
		      uint8_t levels, uint8_t *hard, int8_t *soft)
{
	const uint8_t (*seg)[2] = synced ? LAYOUT_SYNC : LAYOUT_PLAIN;
	uint8_t nseg = synced ? (uint8_t)(sizeof(LAYOUT_SYNC) / sizeof(LAYOUT_SYNC[0]))
			      : (uint8_t)(sizeof(LAYOUT_PLAIN) / sizeof(LAYOUT_PLAIN[0]));
	int32_t sum = 0;
	uint16_t j = 0;

	if (outer16 < 16) {
		outer16 = 16;
	}
	memset(hard, 0, SYMS / 4);
	for (uint8_t k = 0; k < nseg; k++) {
		for (uint8_t i = seg[k][0]; i < seg[k][0] + seg[k][1]; i++) {
			// The level is the first byte's 6-bit two's complement value; the second byte only repeats the slice
			int32_t lv = raw[2 * i] & 0x3Fu;
			lv -= (lv & 0x20) != 0 ? 64 : 0;
			sum += lv;
			if (j >= skip) {
				uint16_t o = (uint16_t)(j - skip);
				int8_t s = clamp8((lv * 16 - dc16) * AIR_SOFT_OUTER / outer16);
				soft[o] = s;
				hard[o / 4] |= (uint8_t)(slice(s, levels) << (6 - 2 * (o % 4)));
			}
			j++;
		}
	}
	return (int16_t)(sum * 16 / SYMS);
}

static int16_t sync_outer16(const uint8_t *raw, const uint8_t *syms)
{
	int32_t pos = 0, neg = 0;
	int32_t npos = 0;

	for (uint8_t i = 0; i < AIR_SYNC_SYMS_MAX; i++) {
		int32_t lv = raw[2 * (SYNC_CHIP_AT + i)] & 0x3Fu;
		lv -= (lv & 0x20) != 0 ? 64 : 0;
		if (((syms[i / 4] >> (6 - 2 * (i % 4))) & 3u) == 1u) {
			pos += lv;
			npos++;
		} else {
			neg += lv;
		}
	}
	if (npos == 0 || npos == AIR_SYNC_SYMS_MAX) {
		return 0;
	}
	return (int16_t)((pos * 16 / npos - neg * 16 / (AIR_SYNC_SYMS_MAX - npos)) / 2);
}

#endif

// --- The chip ---

static void w(uint8_t reg, uint8_t val)
{
	SPI0WritePageRegByte(PAGE_SYS, reg, val);
}

#if RF_AIR_RX_ENGINE
// Half a record (144 bytes) of page 2 from addr with the extended (11 bit) address form: the plain one stops at 0xFF
// and a record runs to 0x14F. Interrupt context
static void read_ram(uint16_t addr, uint8_t *dst)
{
	extern volatile bool SPI0inUse;
	UBaseType_t saved = taskENTER_CRITICAL_FROM_ISR();

	SPI0inUse = true;
	memset(ax.spi_tx, 0, sizeof(ax.spi_tx));
	ax.spi_tx[0] = 0x80u | 0x40u | PAGE_DATA;	// read, extended address, page 2
	ax.spi_tx[1] = (uint8_t)(addr & 0xFFu);
	ax.spi_tx[2] = (uint8_t)((addr >> 8) & 7u);
	SPI0Read(ax.spi_tx, ax.spi_rx, (uint8_t)sizeof(ax.spi_tx));
	memcpy(dst, &ax.spi_rx[3], RAW_BYTES / 2);
	SPI0inUse = false;
	taskEXIT_CRITICAL_FROM_ISR(saved);
}

static void rx_setup(void)
{
	w(R_SLOT_CTL, CTL_NONE);
	w(R_MODE, MODE_PHY_RX);
	SPI0WritePageRegByteArray(PAGE_AUX, AUX_PATTERN, ax.p->sync[ax.sync_id].syms, AIR_SYNC_SYMS_MAX / 4);
	w(R_SYNC_TYPE, SYNC_CMP_ALL);
	w(R_L2_CTL, L2_PHY_RX);
	w(R_SLOT_CTL, CTL_SOFT);
	w(R_INT_CLEAR, 0xFF);
	ax.unsynced = 0;
	ax.since_sync = (uint8_t)(ax.sync_per + 1u);
	ax.rearm_hold = false;
	ax.rec_any = false;
	ax.next_any = false;
	ax.gap = true;
}

#endif

void rfAirRxIsrTimeslot(void)
{
#if RF_AIR_RX_ENGINE
	ax.t_tick = rfAirNowUs();
	ax.tick_any = true;
#endif
}

#if RF_AIR_RX_ENGINE
static void rx_record(uint32_t t)
{
	uint8_t r51 = 0;

	(void)SPI0ReadPageRegByte(PAGE_SYS, R_RX_TYPE, &r51);
	bool synced = (r51 & 3u) == CLASS_SYNC;
	read_ram(RX_RECORD, &ax.raw[0]);
	read_ram(RX_RECORD + RAW_BYTES / 2, &ax.raw[RAW_BYTES / 2]);
	ax.st.records++;
	// The record is the 144 symbols before the boundary its interrupt follows
	uint32_t base = ax.tick_any && (uint32_t)(t - ax.t_tick) < TICK_FRESH_US ? ax.t_tick : t - SYS_AFTER_TICK_US;
	uint32_t t0 = base - SLOT_US + HALF_SYM_US - RX_DELAY_US;
	if (ax.rec_any && (uint32_t)(t - ax.t_rec) > GAP_US) {
		ax.gap = true;
	}
	ax.rec_any = true;
	ax.t_rec = t;
	// The chip moves its record clock by whole symbols at a sync (10.2), and a record is always the 144 symbols
	// before its boundary: one that starts before the last one ended repeats that one's end, a later one lost some
	uint8_t skip = 0, fill = 0;
	if (ax.next_any) {
		int32_t over = (int32_t)(ax.t_next - t0);
		int32_t n = over > 100000 ? 1000 : over < -100000 ? -1000
			    : (over * 3 + (over >= 0 ? 312 : -312)) / 625;	// in symbols of 208.33 us

		if (n <= -TRIM_MIN && n >= -FILL_MAX) {
			// Lost, but how many is known (the clock step at a sync, a re-arm's hole, one record missed):
			// erasures in their place keep a framer's count, so it loses those symbols and not its frame
			fill = (uint8_t)-n;
			ax.gap = false;
			ax.st.fills++;
		} else if (ax.gap) {
			// already a hole of unknown size
		} else if (n >= TRIM_MIN && n <= TRIM_MAX) {
			skip = (uint8_t)n;
			ax.st.trims++;
		} else if (n >= TRIM_MIN || n <= -TRIM_MIN) {
			ax.gap = true;
		}
	}
	ax.next_any = true;
	ax.t_next = t0 + SLOT_US;
	if (synced) {
		// The level scale from the sync's own symbols: the counts per kHz are the board's receiver's, and
		// the sender's deviation is not exact either. At once on a new signal, slowly while in step
		int16_t o = sync_outer16(ax.raw, ax.p->sync[ax.sync_id].syms);

		if (o >= ax.outer_nom16 / 2 && o <= ax.outer_nom16 * 2) {
			ax.outer16 = (int16_t)(ax.since_sync > ax.sync_per ? o : ax.outer16 + (o - ax.outer16) / 4);
		}
		ax.st.synced++;
		ax.unsynced = 0;
		ax.since_sync = 0;
	} else {
		ax.unsynced++;
		if (ax.since_sync < 255u) {
			ax.since_sync++;
		}
	}
	bool in_step = ax.since_sync <= ax.sync_per;
	if ((uint8_t)(ax.rec_head - ax.rec_tail) >= RXQ) {
		ax.st.rx_overflow++;
		ax.gap = true;
	} else {
		uint8_t i = (uint8_t)(ax.rec_head % RXQ);
		rec_t *r = &ax.rec[i];
		int16_t mean = unpack(ax.raw, synced, skip, ax.dc16, ax.outer16, ax.p->levels, r->hard, r->soft);
		r->t_us = t0 + (uint32_t)skip * 625u / 3u;
		r->nsyms = (uint8_t)(SYMS - skip);
		r->fill = fill;
		r->sync_at = synced ? (int16_t)(SYNC_AT - skip) : -1;
		r->flags = (uint8_t)((ax.gap ? AIR_CHUNK_GAP : 0) | (in_step ? 0 : AIR_CHUNK_FREE_RUN));
		ax.st.gaps += ax.gap;
		ax.gap = false;
		__atomic_thread_fence(__ATOMIC_RELEASE);
		ax.rec_head++;
		if (in_step) {
			// The receive offset (a carrier off frequency) from the records of a signal, slowly
			int32_t dc = ax.dc16 + (mean - ax.dc16) / 16;
			ax.dc16 = (int16_t)(dc > DC_MAX16 ? DC_MAX16 : dc < -DC_MAX16 ? -DC_MAX16 : dc);
		}
	}
	// After a timing step the chip never finds the sync again by itself
	if (!synced && ax.unsynced >= ax.rearm_k) {
		w(R_SLOT_CTL, CTL_REARM);
		ax.rearm_hold = true;
		ax.t_rearm = t;
		ax.unsynced = 0;
		ax.since_sync = (uint8_t)(ax.sync_per + 1u);
		ax.gap = true;
		ax.st.rearms++;
	}
}

#endif

void rfAirRxIsrSys(void)
{
#if RF_AIR_RX_ENGINE
	uint32_t t = rfAirNowUs();
#endif
	uint8_t flags = 0;

	(void)SPI0ReadPageRegByte(PAGE_SYS, R_INT_FLAGS, &flags);
	if (flags != 0) {
		w(R_INT_CLEAR, flags);	// else the line stays low and no later record interrupts
	}
#if RF_AIR_RX_ENGINE
	if (!axOpen || ax.rearm_hold || (flags & INT_PHY) == 0) {
		return;
	}
	rx_record(t);
#endif
}

// --- Task side ---

#if RF_AIR_RX_ENGINE

bool rfAirRxOpen(const air_profile_t *p)
{
	if (axOpen || !rx_fit(p)) {
		return false;
	}
	memset(&ax, 0, sizeof(ax));
	clockStart();
	ax.p = p;
	int s = rx_sync(p);
	ax.sync_id = (uint8_t)(s < 0 ? 0 : s);
	uint32_t per = (p->sync_every_syms + SYMS - 1u) / SYMS;
	ax.sync_per = (uint8_t)(per < 1u ? 1u : per > 200u ? 200u : per);
	ax.rearm_k = (uint8_t)(ax.sync_per + REARM_FIRST);
	ax.outer_nom16 = (int16_t)((uint32_t)p->dev_outer_hz * SOFT_PER_KHZ * 16u / 1000u);
	ax.outer16 = ax.outer_nom16;
	ax.dc16 = 0;
	rx_setup();
	ax.open = true;
	axOpen = true;
	return true;
}

void rfAirRxClose(void)
{
	if (axOpen) {
		w(R_SLOT_CTL, CTL_NONE);
		axOpen = false;
		ax.open = false;
		ax.rec_tail = ax.rec_head;
	}
}

bool rfAirRxIsOpen(void)
{
	return axOpen;
}

void rfAirRxPoll(rf_air_rx_cb_t cb, void *ctx)
{
	if (!axOpen) {
		return;
	}
	if (ax.rearm_hold && (uint32_t)(rfAirNowUs() - ax.t_rearm) >= REARM_HOLD_US) {
		interruptsDisableC6000Interrupts();
		while (HRC6000IRQHandlerIsRunning());
		w(R_SLOT_CTL, CTL_SOFT);
		ax.rearm_hold = false;
		interruptsEnableC6000Interrupts();
	}
	while (ax.rec_tail != ax.rec_head) {
		__atomic_thread_fence(__ATOMIC_ACQUIRE);
		const rec_t *r = &ax.rec[ax.rec_tail % RXQ];
		// The symbols lost before the record, as erasures (soft 0)
		for (uint16_t left = r->fill; left > 0;) {
			uint16_t n = left > SYMS ? SYMS : left;
			air_chunk_t f = { .t_us = r->t_us - (uint32_t)left * 625u / 3u, .nsyms = n, .sync_at = -1,
					  .sync_id = ax.p->sync[ax.sync_id].id,
					  .flags = (uint8_t)(r->flags & AIR_CHUNK_FREE_RUN), .rssi_dbm = 0,
					  .hard = ERASED_HARD, .soft = ERASED_SOFT };
			cb(&f, ctx);
			left = (uint16_t)(left - n);
		}
		air_chunk_t c = { .t_us = r->t_us, .nsyms = r->nsyms, .sync_at = r->sync_at,
				  .sync_id = ax.p->sync[ax.sync_id].id, .flags = r->flags, .rssi_dbm = 0,
				  .hard = r->hard, .soft = r->soft };
		ax.st.chunks++;
		cb(&c, ctx);
		__atomic_thread_fence(__ATOMIC_RELEASE);
		ax.rec_tail++;	// the record's slot is free once the callback is through
	}
}

const rf_air_rx_stats_t *rfAirRxStats(void)
{
	return &ax.st;
}

int16_t rfAirRxOuter16(void)
{
	return ax.outer16;
}

int16_t rfAirRxDc16(void)
{
	return ax.dc16;
}
#else // RF_AIR_RX_ENGINE

bool rfAirRxOpen(const air_profile_t *p)
{
	(void)p;
	return false;
}

void rfAirRxClose(void)
{
}

bool rfAirRxIsOpen(void)
{
	return false;
}

void rfAirRxPoll(rf_air_rx_cb_t cb, void *ctx)
{
	(void)cb;
	(void)ctx;
}

const rf_air_rx_stats_t *rfAirRxStats(void)
{
	static const rf_air_rx_stats_t none;

	return &none;
}

int16_t rfAirRxOuter16(void)
{
	return 0;
}

int16_t rfAirRxDc16(void)
{
	return 0;
}
#endif // RF_AIR_RX_ENGINE
