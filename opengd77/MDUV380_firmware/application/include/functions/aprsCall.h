/*
 * Copyright (C) 2026 TA8BMO
 *
 * The callsign of the APRS packets (TA8BMO, v2.1), from the name of the radio.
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
#ifndef _OPENGD77_APRSCALL_H_
#define _OPENGD77_APRSCALL_H_

#include <stdbool.h>
#include <string.h>

// Cuts the radio's name to the callsign a packet can carry: its first letters and figures, six at most, in capitals
// ("TA1A Ali" is TA1A). Returns how many.
static inline int aprsCallCut(char *name)
{
	int n = 0;

	while ((n < 6) && (((name[n] >= 'A') && (name[n] <= 'Z')) || ((name[n] >= 'a') && (name[n] <= 'z')) || ((name[n] >= '0') && (name[n] <= '9'))))
	{
		if (name[n] >= 'a')
		{
			name[n] = (char) (name[n] - 32);
		}
		n++;
	}
	name[n] = 0;
	return n;
}

// Letters and a figure, as every callsign has: "MD-UV390" is none, and N0CALL stands for none. An SSID behind it does not count.
static inline bool aprsCallIsOne(const char *call)
{
	int n = (int) strcspn(call, "-");
	int figures = 0;

	for (int i = 0; i < n; i++)
	{
		figures += ((call[i] >= '0') && (call[i] <= '9'));
	}
	return ((n >= 3) && (figures > 0) && (figures < n) && ((n != 6) || (strncmp(call, "N0CALL", 6) != 0)));
}

#endif
