// TA8BMO simulation: the firmware's main.h for a PC build. Only what the modules under test use from it.
#ifndef SIM_MAIN_H
#define SIM_MAIN_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// Interrupt masking: the PC build has no interrupts; the tests call the "interrupt" side themselves. The mask is
// kept so a test can check that the code under test restores it.
extern uint32_t sim_primask;
static inline uint32_t __get_PRIMASK(void) { return sim_primask; }
static inline void __set_PRIMASK(uint32_t v) { sim_primask = v; }
static inline void __disable_irq(void) { sim_primask = 1u; }
static inline void __enable_irq(void) { sim_primask = 0u; }

#endif
