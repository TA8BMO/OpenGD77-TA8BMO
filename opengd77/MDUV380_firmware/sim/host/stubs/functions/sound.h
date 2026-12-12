// TA8BMO simulation stub: beeps are counted, not played (sim_env.c)
#ifndef SIM_SOUND_H
#define SIM_SOUND_H
#include <stdint.h>
extern const int16_t MELODY_ACK_BEEP[];
extern const int16_t MELODY_ERROR_BEEP[];
void soundSetMelody(const int16_t *melody);
extern int sim_beeps;
static const int16_t MELODY_PRIVATE_CALL[1] __attribute__((unused)) = { 0 };
#endif
