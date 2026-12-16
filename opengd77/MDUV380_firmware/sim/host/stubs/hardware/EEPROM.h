// TA8BMO simulation: the real one wants FreeRTOS; a test that links digModes.c brings these two
#ifndef _OPENGD77_EEPROM_H_
#define _OPENGD77_EEPROM_H_

#include <stdbool.h>
#include <stdint.h>

bool EEPROM_Read(int address, uint8_t *buf, int size);
bool EEPROM_Write(int address, uint8_t *buf, int size);

#endif
