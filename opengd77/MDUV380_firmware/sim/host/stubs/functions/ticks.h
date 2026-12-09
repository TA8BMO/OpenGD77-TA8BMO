// TA8BMO simulation stub: the firmware's millisecond clock, driven by the test (sim_env.c)
#ifndef SIM_TICKS_H
#define SIM_TICKS_H
#include <stdint.h>
extern uint32_t ticksGetMillis(void);
extern void simSetMillis(uint32_t ms);
#endif
