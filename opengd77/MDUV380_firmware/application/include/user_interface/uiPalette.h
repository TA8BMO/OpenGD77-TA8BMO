/*
 * Copyright (C) 2026 TA8BMO
 *
 * The user's own colours for the screens, from the Web CPS (TA8BMO, v2.1).
 *
 * Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions
 * are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer
 *    in the documentation and/or other materials provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used to endorse or promote products derived
 *    from this software without specific prior written permission.
 *
 * 4. Use of this source code or binary releases for commercial purposes is strictly forbidden. This includes, without limitation,
 *    incorporation in a commercial product or incorporation into a product or project which allows commercial use.
 *
 * 5. The conditions of LICENSE-TA8BMO.txt also apply (SPDX-License-Identifier: LicenseRef-TA8BMO-1.0). Among them: every firmware with
 *    this code, or a part of it, shows "Based on TA8BMO All Mode - github.com/TA8BMO/OpenGD77-TA8BMO" on its Credits screen, and
 *    the source code of changed versions is published under the same license.
 *
 */
#ifndef _OPENGD77_UIPALETTE_H_
#define _OPENGD77_UIPALETTE_H_

#include <stdint.h>
#include <stdbool.h>

// The user's own colours, from the Web CPS. The screens have over two hundred of them, so they go by family: every shade of
// a family follows the one colour chosen for it, as much darker or paler as it was. One set for dark screens, one for light
// ones. A family without a colour, and a radio without the block, look as they always did.
enum
{
	UI_PALETTE_GROUND = 0, UI_PALETTE_PANEL, UI_PALETTE_BAND, UI_PALETTE_TEXT, UI_PALETTE_FAINT, UI_PALETTE_BLUE,
	UI_PALETTE_YELLOW, UI_PALETTE_ORANGE, UI_PALETTE_RED, UI_PALETTE_GREEN, UI_PALETTE_VIOLET, UI_PALETTE_PINK,
	UI_PALETTE_FAMILIES
};

// The block in the codeplug's custom data (CODEPLUG_CUSTOM_DATA_TYPE_PALETTE), as the Web CPS writes it
typedef struct __attribute__((packed))
{
	uint8_t  version;                              // 1
	uint8_t  families;                             // UI_PALETTE_FAMILIES
	uint16_t set[2];                               // a bit for every family that has a colour; [0]: dark screens, [1]: light ones
	uint8_t  rgb[2][UI_PALETTE_FAMILIES][3];
	uint8_t  spare[2];
} uiPalette_t;

#define UI_COLOUR_FINAL 0x01000000U                // with a colour: it is shown as it is, on any screen

void uiPaletteLoad(void);
bool uiPaletteOn(bool dark);                       // there is a colour of the user's for such a screen
// The colour to show for one that is onDark on a dark screen; otherwise, if its family has none
uint32_t uiPaletteColour(uint32_t onDark, uint32_t otherwise, bool dark);

#endif
