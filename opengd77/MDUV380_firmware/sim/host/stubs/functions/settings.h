// Host stub: the settings digModes.c reads (the real one pulls in the radio's drivers)
#ifndef _SIM_SETTINGS_H_
#define _SIM_SETTINGS_H_
#include <stdint.h>
typedef struct
{
	uint32_t bitfieldOptions;
	uint16_t aprsBeaconingSettingsPart2;
} settingsStruct_t;
extern settingsStruct_t nonVolatileSettings;
#endif
