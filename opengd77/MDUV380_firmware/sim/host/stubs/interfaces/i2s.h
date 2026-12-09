// TA8BMO simulation stub: the I2S receive buffer the audio tap reads (16 kHz, every other sample used)
#ifndef SIM_I2S_H
#define SIM_I2S_H
#include <stdint.h>
#define NUM_I2S_BUFFERS 2
#define WAV_BUFFER_SIZE 160
extern uint16_t i2s_Rx_Buffer[NUM_I2S_BUFFERS][2][WAV_BUFFER_SIZE];
extern uint16_t i2s_Tx_Buffer[NUM_I2S_BUFFERS][2][WAV_BUFFER_SIZE];
#endif
