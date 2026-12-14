/*
 * The new look of the menus and of the older screens (TA8BMO).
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
 */
#include "user_interface/uiModern.h"
#include "user_interface/menuSystem.h"
#include "functions/settings.h"
#include "functions/codeplug.h"
#include <string.h>

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

// The same colour on a light screen: lightness turned over, hue kept. White gets
// black, pale cyan a deep cyan, a near black panel a near white one.
UM_CODE static uint32_t umOnLight(uint32_t c)
{
	int r = (int) ((c >> 16) & 0xFFU);
	int g = (int) ((c >> 8) & 0xFFU);
	int b = (int) (c & 0xFFU);
	int hi = ((r > g) ? ((r > b) ? r : b) : ((g > b) ? g : b));
	int lo = ((r < g) ? ((r < b) ? r : b) : ((g < b) ? g : b));
	int add = (255 - (hi + lo));

	return (((uint32_t) (r + add) << 16) | ((uint32_t) (g + add) << 8) | (uint32_t) (b + add));
}

UM_CODE void umColour(uint32_t c)
{
	uint16_t v = uiUtilityScreenColour(c, umOnLight(c));

	displaySetForegroundAndBackgroundColours(v, v);
}

UM_CODE uint32_t umMix(uint32_t a, uint32_t b, int k)
{
	uint32_t r = 0;

	for (int s = 0; s < 24; s += 8)
	{
		r |= ((((((a >> s) & 0xFFU) * (uint32_t) k) + (((b >> s) & 0xFFU) * (uint32_t) (16 - k))) / 16U) << s);
	}

	return r;
}

UM_CODE static void umBlock(int x, int y, int w, int h) // in the colour already set, kept on the screen
{
	if (x < 0)
	{
		w += x;
		x = 0;
	}
	if (y < 0)
	{
		h += y;
		y = 0;
	}
	w = (((x + w) > DISPLAY_SIZE_X) ? (DISPLAY_SIZE_X - x) : w);
	h = (((y + h) > DISPLAY_SIZE_Y) ? (DISPLAY_SIZE_Y - y) : h);

	if ((w > 0) && (h > 0))
	{
		displayFillRect(x, y, w, h, false);
	}
}

UM_CODE void umFill(int x, int y, int w, int h, uint32_t c)
{
	umColour(c);
	umBlock(x, y, w, h);
}

UM_CODE void umRound(int x, int y, int w, int h, uint32_t c)
{
	umColour(c);
	umBlock((x + 2), y, (w - 4), h);
	umBlock(x, (y + 2), w, (h - 4));
	umBlock((x + 1), (y + 1), (w - 2), (h - 2));
}

UM_CODE void umBox(int x, int y, int w, int h, uint32_t frame, uint32_t inside)
{
	umRound(x, y, w, h, frame);
	umRound((x + 1), (y + 1), (w - 2), (h - 2), inside);
}

UM_CODE void umDot(int x, int y, int r, uint32_t c)
{
	umColour(c);
	displayFillCircle(x, y, r, false);
}

UM_CODE void umRing(int x, int y, int r, uint32_t c)
{
	umColour(c);
	displayDrawCircle(x, y, r, false);
}

UM_CODE void umLine(int x0, int y0, int x1, int y1, uint32_t c)
{
	umColour(c);
	displayDrawLine(x0, y0, x1, y1, false);
}

UM_CODE int umTextWidth(const char *s, ucFont_t font)
{
	return ((int) strlen(s) * (((font == FONT_SIZE_1) || (font == FONT_SIZE_1_BOLD)) ? 6 : ((font == FONT_SIZE_4) ? 16 : 8)));
}

UM_CODE void umText(int x, int y, const char *s, ucFont_t font, uint32_t c)
{
	umColour(c);
	displayPrintCore(((x < 0) ? 0 : x), y, s, font, TEXT_ALIGN_LEFT, false);
}

UM_CODE void umCentre(int cx, int y, const char *s, ucFont_t font, uint32_t c)
{
	umText((cx - (umTextWidth(s, font) / 2)), y, s, font, c);
}

UM_CODE void umRight(int x, int y, const char *s, ucFont_t font, uint32_t c)
{
	umText((x - umTextWidth(s, font)), y, s, font, c);
}

UM_CODE void umTextFit(int x, int y, int width, const char *s, uint32_t c)
{
	if (umTextWidth(s, FONT_SIZE_3) <= width)
	{
		umText(x, y, s, FONT_SIZE_3, c);
	}
	else
	{
		char cut[32];
		int n = (width / 6);

		n = ((n >= (int) sizeof(cut)) ? ((int) sizeof(cut) - 1) : ((n < 0) ? 0 : n));
		strncpy(cut, s, (size_t) n);
		cut[n] = 0;
		umText(x, (y + 4), cut, FONT_SIZE_1_BOLD, c);
	}
}

UM_CODE void umCentreFit(int cx, int y, int width, const char *s, uint32_t c)
{
	int w = umTextWidth(s, FONT_SIZE_3);

	w = ((w > width) ? umTextWidth(s, FONT_SIZE_1_BOLD) : w);
	w = ((w > width) ? width : w);
	umTextFit((cx - (w / 2)), y, width, s, c);
}

UM_CODE static char umUpperChar(unsigned char c)
{
	const bool turkish = languageIsTurkish(); // constants in a one-language build

	if (languageIsRussian())
	{
		return (char) ((((c >= 'a') && (c <= 'z')) || (c >= 0xE0U)) ? (c - 0x20U) : c);
	}

	if (c == 0x93U) // dotless i
	{
		return 'I';
	}
	if ((c == 0x96U) || (c == 0x98U)) // s cedilla, g breve: the capital comes just before
	{
		return (char) (c - 1U);
	}
	if (c == 'i')
	{
		return (turkish ? (char) 0x94 : 'I');
	}

	return (char) ((((c >= 'a') && (c <= 'z')) || ((c >= 0xE0U) && (c <= 0xFEU) && (c != 0xF7U))) ? (c - 0x20U) : c);
}

UM_CODE void umUpper(char *dst, size_t len, const char *src)
{
	size_t i = 0;

	while ((src[i] != 0) && ((i + 1) < len))
	{
		dst[i] = umUpperChar((unsigned char) src[i]);
		i++;
	}
	dst[i] = 0;
}

UM_CODE void umClear(void)
{
	umFill(0, 0, DISPLAY_SIZE_X, DISPLAY_SIZE_Y, UM_BG);
}

static int umTitleEnd = 0; // where the title drawn last ends

UM_CODE void umTitle(const char *title)
{
	umFill(0, 0, DISPLAY_SIZE_X, 13, UM_BAND);
	umText(4, 3, title, FONT_SIZE_2, UM_CYAN);
	umTitleEnd = (4 + umTextWidth(title, FONT_SIZE_2));
}

UM_CODE static void umTitleRight(const char *s)
{
	if ((umTitleEnd + 4 + umTextWidth(s, FONT_SIZE_1)) <= 156)
	{
		umRight(156, 3, s, FONT_SIZE_1, UM_GREY);
	}
}

UM_CODE void umHead(const char *title, const char *right)
{
	char caps[SCREEN_LINE_BUFFER_SIZE];

	umClear();
	umUpper(caps, sizeof(caps), title);
	umTitle(caps);
	if (right != NULL)
	{
		umTitleRight(right);
	}
}

// A title band in a colour of its own: red for a warning, green for good news.
UM_CODE void umHeadColour(const char *title, uint32_t c)
{
	char caps[SCREEN_LINE_BUFFER_SIZE];

	umClear();
	umUpper(caps, sizeof(caps), title);
	umFill(0, 0, DISPLAY_SIZE_X, 13, umMix(c, UM_BG, 5));
	umText(4, 3, caps, FONT_SIZE_2, c);
}

UM_CODE void umFoot(const char *green, const char *red)
{
	umFill(0, 115, DISPLAY_SIZE_X, 13, UM_PANEL);
	if (green != NULL)
	{
		umDot(7, 121, 3, UM_GREEN);
		umText(14, 118, green, FONT_SIZE_1, UM_SOFT);
	}
	if (red != NULL)
	{
		int w = umTextWidth(red, FONT_SIZE_1);

		umDot((156 - w - 7), 121, 3, UM_RED);
		umText((156 - w), 118, red, FONT_SIZE_1, UM_SOFT);
	}
}

UM_CODE void umPageDots(int page, int pages)
{
	for (int i = 0; i < pages; i++)
	{
		umDot(((DISPLAY_SIZE_X / 2) - ((pages - 1) * 5) + (i * 10)), 122, ((i == page) ? 3 : 1), ((i == page) ? UM_CYAN : 0x5A6880U));
	}
}

UM_CODE void umPadlock(int cx, int y, uint32_t c, bool open)
{
	int x = (cx + (open ? 14 : 0));

	umDot(x, (y + 13), 12, c);
	umDot(x, (y + 13), 7, UM_BG);
	umFill((x - 12), (y + 14), 25, 14, UM_BG);
	umFill((x - 12), (y + 13), 5, 10, c);
	umFill((x + 8), (y + 13), 5, (open ? 9 : 10), c);
	umRound((cx - 17), (y + 22), 35, 25, c);
	umDot(cx, (y + 32), 4, UM_BG);
	umFill((cx - 1), (y + 34), 3, 7, UM_BG);
}

// The small ones of the password screens; s = half the width, inside = the
// colour behind it.
UM_CODE void umSmallLock(int cx, int y, int s, uint32_t c, uint32_t inside, bool open)
{
	bool big = (s > 8);
	int t = (big ? 3 : 2);
	int r = (s - (s / 4));
	int body = (y + r + (big ? 4 : 2));
	int up = (open ? (big ? 5 : 3) : 0);
	int top = (y + r - up);

	umDot(cx, top, r, c);
	umDot(cx, top, (r - t), inside);
	umFill((cx - r), (top + 1), ((2 * r) + 1), (body - top), inside);
	umFill((cx - r), top, t, (body - top), c);
	umFill((cx + r - t + 1), top, t, (body - top - up), c);
	umRound((cx - s), body, ((2 * s) + 1), (s + (s / 2) + 1), c);
	if (big)
	{
		umDot(cx, (body + (s / 2) + 1), 2, inside);
		umFill((cx - 1), (body + (s / 2) + 1), 3, ((s / 2) + 1), inside);
	}
	else
	{
		umFill((cx - 1), (body + 3), 3, 5, inside);
	}
}

UM_CODE void umEnd(void)
{
	displayThemeResetToDefault();
	displayRender();
}

// ---------------------------------------------------------------------------
// Icons, 15x15, the leftmost pixel in bit 14
// ---------------------------------------------------------------------------
UM_CONST static const uint16_t umIcons[UM_NUM_ICONS][15] =
{
	{ 0x0000, 0x1FFC, 0x1004, 0x1FFC, 0x0000, 0x1FFC, 0x1004, 0x1004, 0x1FFC, 0x0000, 0x1FFC, 0x1FFC, 0x1FFC, 0x1FFC, 0x0000 },
	{ 0x0000, 0x01C0, 0x03E0, 0x03E0, 0x03E0, 0x03E0, 0x01C0, 0x0000, 0x07F0, 0x0FF8, 0x1FFC, 0x1FFC, 0x1FFC, 0x1FFC, 0x0000 },
	{ 0x0000, 0x0888, 0x0888, 0x0888, 0x1C88, 0x1C9C, 0x1C9C, 0x089C, 0x09C8, 0x09C8, 0x09C8, 0x0888, 0x0888, 0x0888, 0x0000 },
	{ 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000 },
	{ 0x0000, 0x0490, 0x0490, 0x1FFC, 0x1004, 0x17C4, 0x77C7, 0x17C4, 0x17C4, 0x7007, 0x1014, 0x1FFC, 0x0490, 0x0490, 0x0000 },
	{ 0x01C0, 0x01C0, 0x1BEC, 0x1FFC, 0x0F78, 0x1C1C, 0x780F, 0x7007, 0x780F, 0x1C1C, 0x0F78, 0x1FFC, 0x1BEC, 0x01C0, 0x01C0 },
	{ 0x0000, 0x07F0, 0x0C18, 0x188C, 0x1084, 0x1084, 0x1084, 0x10F4, 0x1004, 0x1004, 0x180C, 0x0C18, 0x07F0, 0x0000, 0x0000 },
	{ 0x0400, 0x0400, 0x0400, 0x0400, 0x07F0, 0x0410, 0x05D0, 0x05D0, 0x0410, 0x07F0, 0x06B0, 0x07F0, 0x06B0, 0x07F0, 0x0000 },
	{ 0x0000, 0x0080, 0x01C0, 0x79CF, 0x4BE9, 0x7BEF, 0x4FF9, 0x7BEF, 0x4BE9, 0x7BEF, 0x4BE9, 0x79CF, 0x0080, 0x0080, 0x01C0 },
	{ 0x0000, 0x07F0, 0x0FF8, 0x1E3C, 0x1C1C, 0x1C1C, 0x1E3C, 0x0FF8, 0x0FF8, 0x07F0, 0x07F0, 0x01F0, 0x01C0, 0x0080, 0x0000 },
	{ 0x0000, 0x0FF0, 0x0818, 0x081C, 0x0804, 0x0BE4, 0x0804, 0x0BF4, 0x0804, 0x0BF4, 0x0804, 0x0BC4, 0x0804, 0x0FFC, 0x0000 },
	{ 0x0000, 0x0000, 0x1E3C, 0x1144, 0x1084, 0x16B4, 0x1084, 0x16B4, 0x1084, 0x16B4, 0x1084, 0x1EBC, 0x01C0, 0x0000, 0x0000 },
	{ 0x0000, 0x0000, 0x01C0, 0x01C0, 0x01C0, 0x01C0, 0x1FFC, 0x1FFC, 0x1FFC, 0x01C0, 0x01C0, 0x01C0, 0x01C0, 0x0000, 0x0000 },
	{ 0x0000, 0x0000, 0x0000, 0x1E3C, 0x1224, 0x1224, 0x1224, 0x1224, 0x1224, 0x1224, 0x1224, 0x73E7, 0x0000, 0x0000, 0x0000 },
	{ 0x0000, 0x1FFC, 0x1004, 0x17C4, 0x17C4, 0x1004, 0x17F4, 0x17F4, 0x1004, 0x1FFC, 0x01C0, 0x01C0, 0x07F0, 0x0000, 0x0000 },
	{ 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000 },
	{ 0x0000, 0x07F0, 0x0888, 0x1144, 0x1FFC, 0x1224, 0x1224, 0x1224, 0x1FFC, 0x1144, 0x0888, 0x07F0, 0x0000, 0x0000, 0x0000 },
	{ 0x0080, 0x07F0, 0x0888, 0x1084, 0x11C4, 0x1224, 0x1414, 0x7C9F, 0x1414, 0x1224, 0x11C4, 0x1084, 0x0888, 0x07F0, 0x0000 },
	{ 0x0080, 0x01C0, 0x03E0, 0x07F0, 0x0FF8, 0x0FF8, 0x1FFC, 0x1FFC, 0x17FC, 0x13FC, 0x19FC, 0x0CF8, 0x07F0, 0x0000, 0x0000 },
	{ 0x0000, 0x0000, 0x1C1E, 0x1412, 0x1452, 0x149E, 0x1C92, 0x1512, 0x1512, 0x141E, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000 },
};

UM_CODE void umIcon(int id, int x, int y, int zoom, uint32_t c)
{
	umColour(c);

	if (id == UM_ICON_RSSI)
	{
		for (int i = 0; i < 4; i++)
		{
			int h = (3 + (i * 3));

			umBlock((x + ((2 + (i * 3)) * zoom)), (y + ((13 - h) * zoom)), (2 * zoom), (h * zoom));
		}
		return;
	}

	if (id == UM_ICON_SOUND)
	{
		umBlock((x + zoom), (y + (5 * zoom)), (3 * zoom), (5 * zoom));
		for (int i = 0; i < 4; i++)
		{
			umBlock((x + ((4 + i) * zoom)), (y + ((4 - i) * zoom)), zoom, ((7 + (2 * i)) * zoom));
		}
		for (int k = 0; k < 2; k++)
		{
			int a = (10 + (k * 3));
			int h = (2 + k);

			umBlock((x + (a * zoom)), (y + ((7 - h) * zoom)), zoom, (((2 * h) + 1) * zoom));
			umBlock((x + ((a - 1) * zoom)), (y + ((6 - h) * zoom)), zoom, zoom);
			umBlock((x + ((a - 1) * zoom)), (y + ((8 + h) * zoom)), zoom, zoom);
		}
		return;
	}

	for (int row = 0; row < 15; row++)
	{
		uint32_t bits = umIcons[id][row];

		for (int col = 0; col < 15; )
		{
			int run = 0;

			while (((col + run) < 15) && ((bits & (1U << (14 - (col + run)))) != 0))
			{
				run++;
			}
			if (run > 0)
			{
				umBlock((x + (col * zoom)), (y + (row * zoom)), (run * zoom), zoom);
			}
			col += (run + 1);
		}
	}
}

// ---------------------------------------------------------------------------
// The menus of entries: main, contacts, options
// ---------------------------------------------------------------------------
typedef struct
{
	int16_t  parent;   // the menu it is listed in
	int16_t  menu;     // the one it opens
	uint32_t colour;
	uint8_t  icon;
	char     text[23]; // what is in there
#if ! defined(LANGUAGE_BUILD_SINGLE)
	char     textEN[23];
#endif
} umEntry_t;

#if defined(LANGUAGE_BUILD_SINGLE) && (LANGUAGE_BUILD_ONLY == 1)
#define UM_E(tr, en) tr
#define UM_ENTRY_TEXT(e) ((e)->text)
#elif defined(LANGUAGE_BUILD_SINGLE)
#define UM_E(tr, en) en // the other languages read the English one, as in the five-language build
#define UM_ENTRY_TEXT(e) ((e)->text)
#else
#define UM_E(tr, en) tr, en
#define UM_ENTRY_TEXT(e) (languageIsTurkish() ? (e)->text : (e)->textEN)
#endif

UM_CONST static const umEntry_t umEntries[] =
{
	{ MENU_MAIN_MENU,     MENU_GROUP_CHANNEL,     0x4FB8FF, UM_ICON_ZONE,        UM_E("Zon, kanal, kurulum", "Zones, channels")        },
	{ MENU_MAIN_MENU,     MENU_CONTACTS_MENU,     0x3BD16F, UM_ICON_PERSON,      UM_E("DMR, DTMF ve 5 Ton", "DMR, DTMF, 5-Tone")   },
	{ MENU_MAIN_MENU,     MENU_GROUP_LOGS,        0xC9A7FF, UM_ICON_CLOCK,       UM_E("Duyulan, APRS, Mors", "Heard, APRS, Morse")  },
	{ MENU_MAIN_MENU,     MENU_GROUP_TOOLS,       0x7BE04A, UM_ICON_RSSI,        UM_E("Sinyal, 5T, Mors, tilki", "Signal, 5T, Morse") },
	{ MENU_MAIN_MENU,     MENU_GROUP_APRS,        0x5FE0C0, UM_ICON_LOG,         UM_E("\224stasyon ve ayarlar", "Stations, settings")  },
#if defined(HAS_GPS)
	{ MENU_MAIN_MENU,     MENU_GROUP_GPS,         0xFF6A5A, UM_ICON_PIN,         UM_E("Konum, saat, tarih", "Position, clock")     },
#endif
	{ MENU_MAIN_MENU,     MENU_SATELLITE,         0xFF7FB0, UM_ICON_SAT,         UM_E("Ge\347i\226 saatleri", "Pass times")              },
	{ MENU_MAIN_MENU,     MENU_SOUND,             0x7BE04A, UM_ICON_SOUND,       UM_E("Bip, mikrofon, VOX", "Beeps, mic, VOX")     },
	{ MENU_MAIN_MENU,     MENU_GROUP_DISPLAY,     0x4FB8FF, UM_ICON_SCREEN,      UM_E("Parlakl\223k, dil, tema", "Brightness, language") },
	{ MENU_MAIN_MENU,     MENU_GROUP_RADIO,       0xFF9F40, UM_ICON_RADIO,       UM_E("A/B, g\374\347, tarama", "A/B, power, scan")      },
	{ MENU_MAIN_MENU,     MENU_GROUP_SYSTEM,      0x9AA6BD, UM_ICON_CHIP,        UM_E("Bilgi, s\374r\374m, ayarlar", "Info, version, all") },
	{ MENU_MAIN_MENU,     UI_USER_MANUAL,         0xFFE08A, UM_ICON_BOOK,        UM_E("Nas\223l kullan\223l\223r", "How to use it")         },
	{ MENU_GROUP_CHANNEL, MENU_ZONE_LIST,         0x4FB8FF, UM_ICON_ZONE,        UM_E("Kanal gruplar\223", "Channel groups")          },
	{ MENU_GROUP_CHANNEL, MENU_CHANNEL_DETAILS,   0xFFC857, UM_ICON_CHANNEL,     UM_E("Ton, g\374\347, ad", "Tone, power, name")         },
	{ MENU_GROUP_CHANNEL, UI_CHANNEL_ZONE,        0x3BD16F, UM_ICON_PLUS,        UM_E("Ekle, d\374zenle, sil", "Add, edit, delete")   },
	{ MENU_GROUP_LOGS,    MENU_LAST_HEARD,        0xC9A7FF, UM_ICON_CLOCK,       UM_E("Kimler konu\226tu", "Who was talking")         },
	{ MENU_GROUP_LOGS,    UI_APRS_LOG,            0x5FE0C0, UM_ICON_LOG,         UM_E("APRS, \347a\230r\223, Mors", "APRS, calls, Morse")   },
	{ MENU_GROUP_TOOLS,   MENU_RSSI_SCREEN,       0x7BE04A, UM_ICON_RSSI,        UM_E("Sinyal g\374c\374", "Signal strength")            },
	{ MENU_GROUP_TOOLS,   UI_SELECTIVE_CALL_5TONE, 0xFFC857, UM_ICON_SOUND,      UM_E("Yaln\223zca FM", "FM only")                     },
	{ MENU_GROUP_TOOLS,   UI_DMR_FINDER,          0xC9A7FF, UM_ICON_WAVE,        UM_E("Yaln\223zca DMR", "DMR only")                   },
	{ MENU_GROUP_TOOLS,   UI_MORSE,               0x4FD8FF, UM_ICON_CHANNEL,     UM_E("Yaln\223zca FM", "FM only")                     },
	{ MENU_GROUP_TOOLS,   UI_FOX_HUNT,            0xFF6A5A, UM_ICON_PIN,         UM_E("Yaln\223zca FM", "FM only")                     },
	{ MENU_GROUP_APRS,    UI_APRS_LOG,            0x5FE0C0, UM_ICON_LOG,         UM_E("\224stasyonlar, mesaj", "Stations, messages")   },
	{ MENU_GROUP_APRS,    MENU_APRS,              0x5FE0C0, UM_ICON_PIN,         UM_E("Konum g\366nderme", "Sending positions")       },
#if defined(HAS_GPS)
	{ MENU_GROUP_GPS,     MENU_GPS,               0xFF6A5A, UM_ICON_PIN,         UM_E("Konum ve pusula", "Position, compass")      },
#endif
	{ MENU_GROUP_GPS,     MENU_RADIO_INFOS,       0x4FD8FF, UM_ICON_CLOCK,       UM_E("Saat, tarih, pil", "Clock, date, battery")  },
	{ MENU_GROUP_DISPLAY, MENU_DISPLAY,           0x4FB8FF, UM_ICON_SCREEN,      UM_E("Parlakl\223k, saat", "Brightness, clock")      },
	{ MENU_GROUP_DISPLAY, MENU_LANGUAGE,          0xFFC857, UM_ICON_LANGUAGE,    UM_E("", "")                                     }, // the language in use is shown
#if defined(HAS_COLOURS)
	{ MENU_GROUP_DISPLAY, MENU_THEME,             0xFF7FB0, UM_ICON_PALETTE,     UM_E("Renkleri de\230i\226tir", "Change the colours")   },
#endif
	{ MENU_GROUP_RADIO,   UI_AB_OPTIONS,          0x3BD16F, UM_ICON_AB,          UM_E("\224ki kanal\223 dinle", "Two channels")          },
	{ MENU_GROUP_RADIO,   MENU_RADIO,             0x4FD8FF, UM_ICON_RADIO,       UM_E("G\374\347, susturma, tarama", "Power, squelch, scan") },
	{ MENU_GROUP_RADIO,   MENU_GENERAL,           0xFF9F40, UM_ICON_GEAR,        UM_E("Tu\226lar, pil, GPS", "Keys, battery, GPS")    },
	{ MENU_GROUP_RADIO,   MENU_DIGITAL_MODES,     0xC9A7FF, UM_ICON_WAVE,        UM_E("P25 YSF NXDN M17", "P25 YSF NXDN M17")      },
	{ MENU_GROUP_SYSTEM,  MENU_RADIO_INFOS,       0x4FD8FF, UM_ICON_RADIO,       UM_E("Pil, s\223cakl\223k, saat", "Battery, heat, time") },
	{ MENU_GROUP_SYSTEM,  MENU_FIRMWARE_INFO,     0x9AA6BD, UM_ICON_CHIP,        UM_E("S\374r\374m ve tarih", "Version and date")        },
	{ MENU_GROUP_SYSTEM,  MENU_OPTIONS,           0xFF9F40, UM_ICON_GEAR,        UM_E("T\374m ayar sayfalar\223", "Every settings page")  },
	{ MENU_GROUP_SYSTEM,  MENU_CALIBRATION,       0xFF6A5A, UM_ICON_CALIBRATION, UM_E("Dikkatli kullan", "Use with care")          },
	{ MENU_CONTACTS_MENU, MENU_CONTACT_LIST,      0x3BD16F, UM_ICON_PERSON,      UM_E("DMR ki\226ileri", "DMR contacts")              },
	{ MENU_CONTACTS_MENU, MENU_DTMF_CONTACT_LIST, 0x4FB8FF, UM_ICON_CHANNEL,     UM_E("Tu\226 sesiyle arama", "Calls by DTMF")        },
	{ MENU_CONTACTS_MENU, MENU_CONTACT_NEW,       0xFFC857, UM_ICON_PLUS,        UM_E("Yeni DMR ki\226isi", "New DMR contact")        },
	{ MENU_CONTACTS_MENU, UI_CHANNEL_ZONE,        0xC9A7FF, UM_ICON_SOUND,       UM_E("Se\347meli \347a\230r\223", "Selective call")           },
	{ MENU_OPTIONS,       MENU_GENERAL,           0xFF9F40, UM_ICON_GEAR,        UM_E("Tu\226lar, pil, GPS", "Keys, battery, GPS")    },
	{ MENU_OPTIONS,       MENU_RADIO,             0x4FD8FF, UM_ICON_RADIO,       UM_E("G\374\347, susturma", "Power, squelch")           },
	{ MENU_OPTIONS,       MENU_DIGITAL_MODES,     0xC9A7FF, UM_ICON_WAVE,        UM_E("P25 YSF NXDN M17", "P25 YSF NXDN M17")      },
	{ MENU_OPTIONS,       MENU_DISPLAY,           0x4FB8FF, UM_ICON_SCREEN,      UM_E("Parlakl\223k, saat", "Brightness, clock")      },
	{ MENU_OPTIONS,       MENU_SOUND,             0x7BE04A, UM_ICON_SOUND,       UM_E("Bip, mikrofon, VOX", "Beeps, mic, VOX")     },
	{ MENU_OPTIONS,       MENU_LANGUAGE,          0xFFC857, UM_ICON_LANGUAGE,    UM_E("", "")                                     }, // the language in use is shown
	{ MENU_OPTIONS,       MENU_CALIBRATION,       0xFF6A5A, UM_ICON_CALIBRATION, UM_E("Dikkatli kullan", "Use with care")          },
#if defined(HAS_COLOURS)
	{ MENU_OPTIONS,       MENU_THEME,             0xFF7FB0, UM_ICON_PALETTE,     UM_E("Renkleri de\230i\226tir", "Change the colours")   },
#endif
	{ MENU_OPTIONS,       MENU_APRS,              0x5FE0C0, UM_ICON_PIN,         UM_E("Konum g\366nderme", "Sending positions")       },
	{ MENU_OPTIONS,       UI_AB_OPTIONS,          0x3BD16F, UM_ICON_AB,          UM_E("\224ki kanal\223 dinle", "Two channels")          },
};

UM_CODE static const umEntry_t *umFindEntry(int parent, int menu)
{
	for (size_t i = 0; i < (sizeof(umEntries) / sizeof(umEntries[0])); i++)
	{
		if ((umEntries[i].menu == menu) && ((parent == MENU_ANY) || (umEntries[i].parent == parent)))
		{
			return &umEntries[i];
		}
	}

	return NULL;
}

UM_CODE uint32_t umMenuColour(int menu)
{
	const umEntry_t *e = umFindEntry(MENU_ANY, menu);

	return ((e != NULL) ? e->colour : UM_CYAN);
}

typedef struct
{
	const char *name;
	const char *text;
	uint32_t    colour;
	int         icon;
} umItem_t;

UM_CODE static const char *umEntryLabel(const menuItemNewData_t *item)
{
	return ((const char *) currentLanguage->LANGUAGE_NAME + (item->stringOffset * LANGUAGE_TEXTS_LENGTH));
}

UM_CODE static umItem_t umGetItem(const menuItemsList_t *list, int n)
{
	const menuItemNewData_t *item = &list->items[n];
	const umEntry_t *e = umFindEntry(menuSystemGetCurrentMenuNumber(), item->menuNum);
	umItem_t r;

	r.name = umEntryLabel(item);
	r.text = ((e != NULL) ? UM_ENTRY_TEXT(e) : "");
	r.colour = ((e != NULL) ? e->colour : UM_CYAN);
	r.icon = ((e != NULL) ? e->icon : UM_ICON_GEAR);
	if (item->menuNum == MENU_LANGUAGE)
	{
		r.text = (const char *) currentLanguage->LANGUAGE_NAME;
	}

	return r;
}

// The settings pages, with a card for the selected setting.
UM_CODE bool umSettingsMenu(int menu)
{
	switch (menu)
	{
		case MENU_GENERAL:
		case MENU_RADIO:
		case MENU_DISPLAY:
		case MENU_SOUND:
		case MENU_DIGITAL_MODES:
		case MENU_APRS:
		case MENU_CHANNEL_DETAILS:
		case UI_AB_OPTIONS:
			return uiUtilityNewScreen();

		default:
			return false;
	}
}

// The settings pages are titled like their entry in the Options menu: shorter
// than the language table's title, so the counter fits beside it.
UM_CODE const char *umMenuTitle(int menu, const char *title)
{
	static char caps[SCREEN_LINE_BUFFER_SIZE];

	if (umSettingsMenu(menu) && (menuDataGlobal.menuOptionsSetQuickkey == 0))
	{
		if (menu != MENU_CHANNEL_DETAILS)
		{
			for (int i = 0; i < menuDataOptions.numItems; i++)
			{
				if (menuDataOptions.items[i].menuNum == menu)
				{
					title = umEntryLabel(&menuDataOptions.items[i]);
				}
			}
		}
		umUpper(caps, sizeof(caps), title);
		return caps;
	}

	return title;
}

// "3/18" at the right end of the title, where there is room for it.
UM_CODE void umListCounter(int item, int count)
{
	char buf[24];

	snprintf(buf, sizeof(buf), "%d/%d", (item + 1), count);
	umTitleRight(buf);
	umTitleEnd = DISPLAY_SIZE_X; // once for each title: a list without one gets no counter
}

UM_CODE static int umSqrt(int v)
{
	int r = 0;

	while (((r + 1) * (r + 1)) <= v)
	{
		r++;
	}

	return r;
}

#define UM_DIAL_Y 71
#define UM_DIAL_R 94

// The rim of the dial, d pixels above or below the middle.
UM_CODE static int umDialX(int d)
{
	return (umSqrt((UM_DIAL_R * UM_DIAL_R) - (d * d)) - 75);
}

// "Dial": the entries on the rim of a big dial that turns with the up/down keys,
// the selected one on a card in the middle.
UM_CODE static void umDial(const menuItemsList_t *list, int k)
{
	int n = list->numItems;

	for (int y = 14; y < DISPLAY_SIZE_Y; y++)
	{
		int x = umDialX(y - UM_DIAL_Y);

		umFill(0, y, (x - 2), 1, 0x14243EU);
		umFill((x - 2), y, 3, 1, 0x4A78B0U);
	}

	for (int i = -11; i <= 11; i++)
	{
		bool small = ((i & 1) != 0);

		umFill((umDialX(i * 5) - (small ? 7 : 10)), (UM_DIAL_Y + (i * 5)), (small ? 3 : 6), 1, 0x7FA6D6U);
	}

	for (int j = -2; j <= 2; j++)
	{
		bool far = ((j == -2) || (j == 2));
		int dy = (far ? (j * 23) : (j * 27));
		int x = umDialX(dy);
		umItem_t q;

		// A short list does not show the same entry twice.
		if ((j == 0) || ((n < 5) && (j == -2)) || ((n < 4) && far) || ((n < 3) && (j < 0)) || (n < 2))
		{
			continue;
		}

		q = umGetItem(list, ((k + j + (2 * n)) % n));
		umDot(x, (UM_DIAL_Y + dy), (far ? 4 : 6), UM_BG);
		umDot(x, (UM_DIAL_Y + dy), (far ? 3 : 5), umMix(q.colour, UM_BG, (far ? 9 : 13)));
		if (far)
		{
			umText((x + 10), (UM_DIAL_Y + dy - 4), q.name, FONT_SIZE_1, 0x6F7B92U);
		}
		else
		{
			umTextFit((x + 11), (UM_DIAL_Y + dy - 8), (DISPLAY_SIZE_X - (x + 11)), q.name, 0xB4C0D4U);
		}
	}

	{
		umItem_t q = umGetItem(list, k);

		umBox(19, 54, 140, 34, q.colour, umMix(q.colour, UM_BG, 3));
		umDot(19, UM_DIAL_Y, 17, UM_BG);
		umDot(19, UM_DIAL_Y, 16, q.colour);
		umIcon(q.icon, 12, 64, 1, UM_INK);
		umTextFit(38, 57, 120, q.name, UM_WHITE);
		umText(38, 75, q.text, FONT_SIZE_1, umMix(q.colour, UM_WHITE, 10));
	}
}

// "Frequency scale": the entries as stations on a tuning scale, the selected one
// big under the red pointer.
UM_CODE static void umScale(const menuItemsList_t *list, int k)
{
	int n = list->numItems;
	umItem_t q = umGetItem(list, k);
	char b[12];

	for (int s = -1; s < 2; s += 2)
	{
		umItem_t o;
		int x = (80 + (s * 52));

		if ((n < 2) || ((n < 3) && (s < 0)))
		{
			continue;
		}
		o = umGetItem(list, ((k + s + n) % n));
		umRound((x - 13), 26, 27, 27, umMix(o.colour, UM_BG, 3));
		umIcon(o.icon, (x - 7), 32, 1, umMix(o.colour, UM_BG, 11));
	}

	umRound(58, 17, 44, 44, umMix(q.colour, UM_BG, 5));
	umRound(60, 19, 40, 40, q.colour);
	umIcon(q.icon, 65, 24, 2, UM_INK);
	umCentreFit(80, 63, 156, q.name, UM_WHITE);
	umCentre(80, 81, q.text, FONT_SIZE_1, umMix(q.colour, UM_WHITE, 10));

	umFill(0, 94, DISPLAY_SIZE_X, 34, UM_PANEL);
	umFill(0, 94, DISPLAY_SIZE_X, 1, 0x35557FU);
	for (int x = 8; x < DISPLAY_SIZE_X; x += 8)
	{
		umFill(x, 96, 1, 5, 0x35557FU);
	}

	for (int j = -2; j <= 2; j++)
	{
		int x = (80 + (j * 40));
		int a = ((k + j + (2 * n)) % n);

		umFill(((x > 159) ? 159 : x), 96, 1, 10, 0x7C90B0U);
		if ((j == 0) || ((n < 5) && (j == -2)) || ((n < 4) && (j == 2)) || ((n < 3) && (j == -1)) || (n < 2))
		{
			continue;
		}
		snprintf(b, sizeof(b), "%d", (a + 1));
		umDot(((x < 3) ? 3 : ((x > 156) ? 156 : x)), 111, 3, umMix(umGetItem(list, a).colour, UM_BG, 13));
		umCentre(((x < 4) ? 8 : ((x > 156) ? 152 : (x + 1))), 118, b, FONT_SIZE_1, UM_DIM);
	}

	for (int i = 0; i < 5; i++)
	{
		umFill((80 - 4 + i), (95 + i), (9 - (2 * i)), 1, 0xFF5A3DU);
	}
	umFill(79, 96, 3, 20, 0xFF5A3DU);
	snprintf(b, sizeof(b), "%d", (k + 1));
	umCentre(81, 118, b, FONT_SIZE_1_BOLD, UM_WHITE);
}

UM_CODE void umMenuList(const char *title, const menuItemsList_t *list, int selected)
{
	if (list->numItems < 1)
	{
		return;
	}

	selected = (((selected < 0) || (selected >= list->numItems)) ? 0 : selected);
	umHead(title, NULL);
	if (umKeypadOn(list))
	{
		umKeypad(list, selected);
		displayThemeResetToDefault();
		return;
	}
	umListCounter(selected, list->numItems);
	if (settingsIsOptionBitSet(BIT_MENU_LOOK_SCALE))
	{
		umScale(list, selected);
	}
	else
	{
		umDial(list, selected);
	}
	displayThemeResetToDefault();
}

// ---------------------------------------------------------------------------
// A row of a settings page. The selected one is a card, 38 pixels high, with the
// value on a control of its own kind: a slider for a percentage, a switch for
// on/off, arrows for anything else. The others are plain rows of 18.
// ---------------------------------------------------------------------------
UM_CODE static int umPercent(const char *value) // -1: not a percentage
{
	int v = 0;
	int i = 0;

	while ((value[i] >= '0') && (value[i] <= '9') && (i < 3))
	{
		v = ((v * 10) + (value[i++] - '0'));
	}

	return (((i > 0) && (value[i] == '%') && (value[i + 1] == 0)) ? ((v > 100) ? 100 : v) : -1);
}

UM_CODE void umSettingRow(int y, bool focused, const char *label, const char *value)
{
	uint32_t c = umMenuColour(menuSystemGetCurrentMenuNumber());
	int percent = umPercent(value);

	if (focused == false)
	{
		const int room = 141;

		if ((umTextWidth(label, FONT_SIZE_3) + umTextWidth(value, FONT_SIZE_3)) <= room)
		{
			umText(8, y, label, FONT_SIZE_3, UM_SOFT);
			umRight(153, y, value, FONT_SIZE_3, 0xC08A3AU);
		}
		else
		{
			umTextFit(8, y, (room - umTextWidth(value, FONT_SIZE_1_BOLD)), label, UM_SOFT);
			umRight(153, (y + 4), value, FONT_SIZE_1_BOLD, 0xC08A3AU);
		}
		umFill(6, (y + 16), 148, 1, UM_LINE);
		return;
	}

	umBox(3, y, 154, 38, c, umMix(c, UM_BG, 3));
	umFill(3, (y + 3), 3, 32, c);

	if (value[0] == 0) // something to open or to press, without a value
	{
		umTextFit(10, (y + 11), 142, label, UM_WHITE);
	}
	else if (percent >= 0)
	{
		umTextFit(10, (y + 3), (139 - umTextWidth(value, FONT_SIZE_3)), label, UM_WHITE);
		umRight(153, (y + 3), value, FONT_SIZE_3, UM_AMBER);
		umRound(10, (y + 24), 142, 8, 0x24302AU);
		if (percent >= 3)
		{
			umRound(10, (y + 24), ((142 * percent) / 100), 8, c);
		}
		umDot((12 + ((138 * percent) / 100)), (y + 28), 5, UM_WHITE);
	}
	else if ((strcmp(value, currentLanguage->on) == 0) || (strcmp(value, currentLanguage->off) == 0))
	{
		bool on = (strcmp(value, currentLanguage->on) == 0);

		umTextFit(10, (y + 3), 142, label, UM_WHITE);
		umText(10, (y + 23), value, FONT_SIZE_1, (on ? UM_GREEN : UM_GREY));
		umRound(116, (y + 20), 34, 14, (on ? UM_GREEN : 0x3A455AU));
		umDot((on ? 143 : 123), (y + 27), 5, UM_WHITE);
	}
	else
	{
		umTextFit(10, (y + 3), 142, label, UM_WHITE);
		umCentreFit(80, (y + 19), 126, value, UM_AMBER);
		for (int a = 0; a < 6; a++)
		{
			umFill((9 + a), (y + 27 - a), 1, ((2 * a) + 1), c);
			umFill((150 - a), (y + 27 - a), 1, ((2 * a) + 1), c);
		}
	}
}

// ---------------------------------------------------------------------------
// Messages
// ---------------------------------------------------------------------------
UM_CODE static void umSign(uint32_t c, const char *sign)
{
	umClear();
	umBox(4, 6, 152, 104, c, umMix(c, UM_BG, 2));
	umDot(80, 32, 17, c);
	umCentre(81, 24, sign, FONT_SIZE_3, UM_INK);
}

UM_CODE void umMessage(uint32_t c, const char *sign, const char *text)
{
	char line[24];
	int lines = 1;
	int y;

	for (const char *p = text; *p != 0; p++)
	{
		lines += ((*p == '\n') ? 1 : 0);
	}
	lines = ((lines > 3) ? 3 : lines);
	y = ((lines == 1) ? 67 : ((lines == 2) ? 57 : 52));

	umSign(c, sign);
	for (int row = 0; row < lines; row++)
	{
		int n = 0;

		while ((*text != 0) && (*text != '\n'))
		{
			if (n < ((int) sizeof(line) - 1))
			{
				line[n++] = *text;
			}
			text++;
		}
		line[n] = 0;
		text += ((*text == '\n') ? 1 : 0);
		umCentreFit(80, y, 146, line, (((row > 0) && (row == (lines - 1))) ? umMix(c, UM_WHITE, 10) : UM_WHITE));
		y += ((lines == 2) ? 21 : 18);
	}
}

UM_CODE void umWarning(uint32_t c, const char *sign, const char *title, const char *line)
{
	umSign(c, sign);
	umCentreFit(80, 57, 146, title, UM_WHITE);
	umCentreFit(80, 78, 146, line, umMix(c, UM_WHITE, 10));
}

// ---------------------------------------------------------------------------
// The password
// ---------------------------------------------------------------------------
UM_CODE void umPinBoxes(int y, const char *digits, int length, int places, int shown, bool cursor, uint32_t c)
{
	int step = ((places > 6) ? (148 / places) : 23);
	int x = (81 - ((places * step) / 2));
	int mid = ((step - 3) / 2);
	char s[2] = { 0, 0 };

	for (int i = 0; i < places; i++)
	{
		bool full = (i < length);
		bool here = (cursor && (i == length));

		umBox(x, y, (step - 3), 24, ((full || here) ? c : 0x2A374CU), (full ? umMix(c, UM_BG, 2) : 0x0A0F17U));
		if (here)
		{
			umFill((x + mid - 5), (y + 18), 10, 2, c);
		}
		else if (full && ((shown == UM_PIN_SHOW_ALL) || (shown == i)))
		{
			s[0] = digits[i];
			umText((x + mid - 4), (y + 4), s, FONT_SIZE_3, UM_WHITE);
		}
		else if (full)
		{
			umDot((x + mid), (y + 12), 4, c);
		}
		x += step;
	}
}

UM_CODE void umBattery(int x, int y)
{
	char buf[16];
	int percent = getBatteryPercentage();

	percent = ((percent < 0) ? 0 : ((percent > 100) ? 100 : percent));
	snprintf(buf, sizeof(buf), "%d%%", percent);
	umRight((x - 3), (y + 1), buf, FONT_SIZE_1, UM_GREY);
	umBox(x, y, 16, 9, UM_GREY, UM_BG);
	umFill((x + 16), (y + 2), 2, 5, UM_GREY);
	umFill((x + 2), (y + 2), ((12 * percent) / 100), 5, ((percent < 20) ? UM_RED : UM_GREEN));
}

UM_CODE static void umPinAsBoxes(const umPin_t *pin, uint32_t c, const char *name, const char *wait)
{
	bool typing = (pin->state == UM_PIN_TYPING);
	char buf[32];

	if (typing)
	{
		umHead(UM_T("Parola", "Password"), NULL);
	}
	else
	{
		umHeadColour(UM_T("Parola", "Password"), c);
	}
	umBattery(139, 2);
	umSmallLock(80, 19, 10, c, UM_BG, (pin->state == UM_PIN_OK));

	if (pin->state == UM_PIN_WAIT)
	{
		umCentre(80, 54, UM_T("\307ok deneme", "Too many tries"), FONT_SIZE_3, UM_WHITE);
		umCentre(80, 70, wait, FONT_SIZE_4, UM_RED);
		umCentre(80, 106, UM_T("Sonra yeniden dene", "Then try again"), FONT_SIZE_1, UM_GREY);
		umCentre(80, 118, name, FONT_SIZE_1, UM_DIM);
		return;
	}

	umCentre(80, 50, ((pin->state == UM_PIN_OK) ? UM_T("Do\230ru", "Correct") : (typing ? UM_T("Parolay\223 gir", "Enter password") : UM_T("Parola yanl\223\226", "Wrong password"))),
			FONT_SIZE_3, (typing ? UM_WHITE : umMix(c, UM_WHITE, 6)));
	umPinBoxes(70, pin->digits, pin->length, pin->places, ((typing && pin->showLast) ? (pin->length - 1) : UM_PIN_SHOW_NONE), typing, c);

	if (pin->state == UM_PIN_WRONG)
	{
		snprintf(buf, sizeof(buf), UM_T("%d deneme kald\223", "%d tries left"), pin->triesLeft);
		umCentre(80, 102, buf, FONT_SIZE_1, UM_AMBER);
	}
	else if (pin->state == UM_PIN_OK)
	{
		umCentre(80, 102, UM_T("A\347\223l\223yor", "Starting"), FONT_SIZE_1, UM_GREEN);
	}
}

UM_CODE static void umPinAsLockScreen(const umPin_t *pin, uint32_t c, const char *name, const char *wait)
{
	const uint32_t inside = umMix(c, UM_BG, 2);
	const int step = ((pin->places > 6) ? (112 / pin->places) : 19);
	bool typing = (pin->state == UM_PIN_TYPING);
	char buf[40];

	umClear();
	umFill(0, 0, DISPLAY_SIZE_X, 2, c);
	umBattery(139, 5);

	if (uiDataGlobal.dateTimeSecs > 1000000000) // the clock has been set
	{
		time_t_custom t = (uiDataGlobal.dateTimeSecs + ((nonVolatileSettings.timezone & 0x80) ? (((nonVolatileSettings.timezone & 0x7F) - 64) * (15 * 60)) : 0));
		struct tm tm;

		gmtime_r_Custom(&t, &tm);
		snprintf(buf, sizeof(buf), "%02d.%02d.%04d", tm.tm_mday, (tm.tm_mon + 1), (tm.tm_year + 1900));
		umText(4, 6, buf, FONT_SIZE_1, UM_GREY);
		snprintf(buf, sizeof(buf), "%02d:%02d", tm.tm_hour, tm.tm_min);
		umCentre(80, 17, buf, FONT_SIZE_4, UM_WHITE);
		umCentre(80, 50, name, FONT_SIZE_3, UM_AMBER);
	}
	else
	{
		umCentre(80, 28, name, FONT_SIZE_4, UM_AMBER);
	}

	umBox(6, 71, 148, 26, c, inside);
	umFill(34, 72, 1, 24, c);
	umSmallLock(20, 75, 7, c, inside, (pin->state == UM_PIN_OK));

	if (pin->state == UM_PIN_WAIT)
	{
		snprintf(buf, sizeof(buf), UM_T("Bekle %s", "Wait %s"), wait);
		umCentre(94, 76, buf, FONT_SIZE_3, UM_WHITE);
	}
	else
	{
		for (int i = 0; i < pin->places; i++)
		{
			int x = (94 - (((pin->places - 1) * step) / 2) + (i * step));

			if (typing && pin->showLast && (i == (pin->length - 1)))
			{
				buf[0] = pin->digits[i];
				buf[1] = 0;
				umText((x - 4), 76, buf, FONT_SIZE_3, UM_WHITE);
			}
			else if (i < pin->length)
			{
				umDot(x, 84, 5, c);
			}
			else
			{
				bool here = (typing && (i == pin->length));

				umDot(x, 84, 3, (here ? c : 0x2F4257U));
				if (here)
				{
					umDot(x, 84, 1, inside);
				}
			}
		}
	}

	if (pin->state == UM_PIN_WRONG)
	{
		snprintf(buf, sizeof(buf), UM_T("Yanl\223\226. %d deneme kald\223", "Wrong. %d tries left"), pin->triesLeft);
		umCentre(80, 103, buf, FONT_SIZE_1, UM_AMBER);
	}
	else if (pin->state == UM_PIN_WAIT)
	{
		umCentre(80, 103, UM_T("\307ok yanl\223\226 deneme", "Too many wrong tries"), FONT_SIZE_1, UM_AMBER);
	}
	else if (pin->state == UM_PIN_OK)
	{
		umCentre(80, 103, UM_T("A\347\223l\223yor", "Starting"), FONT_SIZE_1, UM_GREEN);
	}
	else
	{
		umCentre(80, 103, UM_T("Parolay\223 gir", "Enter password"), FONT_SIZE_1, UM_GREY);
	}
}

UM_CODE void umPinScreen(const umPin_t *pin)
{
	uint32_t c = ((pin->state == UM_PIN_OK) ? UM_GREEN : ((pin->state == UM_PIN_TYPING) ? UM_CYAN : UM_RED));
	char name[SCREEN_LINE_BUFFER_SIZE];
	char wait[24];

	memset(name, 0, sizeof(name));
	codeplugGetRadioName(name);
	snprintf(wait, sizeof(wait), "%d:%02d", (pin->waitSecs / 60), (pin->waitSecs % 60));

	if (settingsIsOptionBitSet(BIT_PIN_LOOK_BOXES))
	{
		umPinAsBoxes(pin, c, name, wait);
	}
	else
	{
		umPinAsLockScreen(pin, c, name, wait);
	}

	if ((pin->state == UM_PIN_TYPING) || (pin->state == UM_PIN_WRONG))
	{
		umFoot(UM_T("A\347", "Open"), UM_T("Sil", "Delete"));
	}
}
