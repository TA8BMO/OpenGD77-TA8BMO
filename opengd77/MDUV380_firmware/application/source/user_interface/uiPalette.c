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
#include "user_interface/uiPalette.h"
#include "functions/codeplug.h"
#include <string.h>

_Static_assert(sizeof(uiPalette_t) == 80, "uiPalette_t: the Web CPS (colours.js) writes it so");

static uiPalette_t palette;

void uiPaletteLoad(void)
{
	if ((codeplugGetOpenGD77CustomDataExact(CODEPLUG_CUSTOM_DATA_TYPE_PALETTE, (uint8_t *) &palette, (int) sizeof(palette)) == false) ||
			(palette.version != 1U) || (palette.families != UI_PALETTE_FAMILIES))
	{
		memset(&palette, 0, sizeof(palette));
	}
}

bool uiPaletteOn(bool dark)
{
	return ((palette.set[dark ? 0 : 1] & ((1U << UI_PALETTE_FAMILIES) - 1U)) != 0U);
}

// Of a colour as it is on a dark screen; -1: none, it stays as it is (the deep red, green and amber fields)
static int familyOf(int r, int g, int b, int hi, int lo)
{
	int d = (hi - lo), hue;

	if (hi < 0x18)
	{
		return UI_PALETTE_GROUND;
	}
	if (hi < 0x60)
	{
		return (((d > 0x20) && (b != hi)) ? -1 : ((hi < 0x2C) ? UI_PALETTE_PANEL : UI_PALETTE_BAND));
	}
	if (d < 0x34)
	{
		return ((hi < 0xC0) ? UI_PALETTE_FAINT : UI_PALETTE_TEXT);
	}

	hue = ((hi == r) ? ((60 * (g - b)) / d) : ((hi == g) ? (120 + ((60 * (b - r)) / d)) : (240 + ((60 * (r - g)) / d))));
	if (hue < 0)
	{
		hue += 360;
	}
	return ((hue < 14) ? UI_PALETTE_RED : (hue < 33) ? UI_PALETTE_ORANGE : (hue < 66) ? UI_PALETTE_YELLOW : (hue < 170) ? UI_PALETTE_GREEN :
			(hue < 236) ? UI_PALETTE_BLUE : (hue < 300) ? UI_PALETTE_VIOLET : (hue < 345) ? UI_PALETTE_PINK : UI_PALETTE_RED);
}

uint32_t uiPaletteColour(uint32_t onDark, uint32_t otherwise, bool dark)
{
	// How bright each family's own colour is; the colour chosen stands for that one
	static const uint8_t BRIGHT[UI_PALETTE_FAMILIES] = { 0, 0x24, 0x3F, 0xFF, 0xBD, 0xFF, 0xFF, 0xFF, 0xFF, 0xD1, 0xFF, 0xFF };
	int r = (int) ((onDark >> 16) & 0xFFU), g = (int) ((onDark >> 8) & 0xFFU), b = (int) (onDark & 0xFFU);
	int hi = ((r > g) ? ((r > b) ? r : b) : ((g > b) ? g : b)), lo = ((r < g) ? ((r < b) ? r : b) : ((g < b) ? g : b));
	int family = familyOf(r, g, b, hi, lo);
	uint32_t c = 0;

	if ((family < 0) || (((palette.set[dark ? 0 : 1] >> family) & 1U) == 0U))
	{
		return otherwise;
	}
	for (int i = 0; i < 3; i++)
	{
		int v = palette.rgb[dark ? 0 : 1][family][i];

		if ((family != UI_PALETTE_GROUND) && ((hi < BRIGHT[family]) || (family < UI_PALETTE_TEXT))) // the bright ones get no brighter
		{
			v = (dark ? v : (255 - v)); // on a light screen fainter is paler
			v = ((v * hi) / BRIGHT[family]);
			v = ((v > 255) ? 255 : v);
			v = (dark ? v : (255 - v));
		}
		c = ((c << 8) | (uint32_t) v);
	}
	return c;
}
