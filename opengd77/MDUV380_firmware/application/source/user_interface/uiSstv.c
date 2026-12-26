/*
 * Copyright (C) 2026 TA8BMO
 *
 * SSTV pictures (TA8BMO, v2.1): main menu > Tools > SSTV. The receiver is in functions/sstv.c.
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
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include "user_interface/uiSstv.h"
#include "user_interface/uiDaily.h"
#include "user_interface/uiGlobals.h"
#include "user_interface/uiUtilities.h"
#include "user_interface/menuSystem.h"
#include "user_interface/uiLocalisation.h"
#include "functions/aprs.h"
#include "functions/codeplug.h"
#include "functions/modeArena.h"
#include "functions/settings.h"
#include "functions/sound.h"
#include "functions/sstv.h"
#include "functions/sstvGallery.h"
#include "functions/sstvSend.h"
#include "functions/aprsAuto.h"
#include "functions/link.h"
#include "io/buttons.h"
#include "functions/netReminder.h"
#include "functions/ticks.h"
#include "functions/trx.h"
#include "hardware/EEPROM.h"
#include "hardware/HX8353E.h"

// The picture is drawn into the screen's own buffer as its rows arrive, under one line of text, and each row goes into the
// gallery (functions/sstvGallery.c) as well. That goes on whatever is on the screen.

#define SSTV_ADDRESS     0x61A0        // after digKeep_t (digModes.c); the next one in use is the Morse log at 0x6400
#define SSTV_MAGIC       0x31545353u   // "SST1"
#define SSTV_TOP         8             // the line of text
#define SSTV_ROWS        (DISPLAY_SIZE_Y - SSTV_TOP)
#define SSTV_DIGITS      7u            // 145.8000
#define SSTV_KNOB_STEP   250u          // 2.5 kHz: a satellite's Doppler
#define SSTV_NOTICE_MS   4000u
// The satellite's own Doppler, when its orbit is in the codeplug (the list the satellite screen has). The receiver is moved
// seldom while a picture comes in, as each move costs a little of it: at 1.25 kHz off, and then beyond where the satellite is by
// now, since it only ever falls. Between pictures it is put right to 500 Hz.
#define FOLLOW_EVERY_MS  1000u
#define FOLLOW_PICTURE   125
#define FOLLOW_AHEAD     100
#define FOLLOW_IDLE      50
#define FOLLOW_LOWEST    (-3)          // degrees: below that nothing is heard, and the frequency is left as it is
#define FOLLOW_OLD_DAYS  14            // the space station is moved now and then: an orbit that old may be off by a minute
#define GALLERY_H        SCR_SEL(52, 49)   // the small pictures, two by two
#define GALLERY_W        SCR_SEL(68, 65)
#define GALLERY_STEP     SCR_SEL(56, 52)

typedef struct
{
	uint32_t magic;
	uint32_t freq;                     // 10 Hz units
	uint32_t check;                    // ~freq
} sstvRecord_t;

// Satellites that send pictures now and then, as AMSAT ("Image Satellites") and the sstv-sats list both had them in December
// 2026: the space station's pictures of that year were all on 437.550, the ones before on 145.800. Then the two calling
// frequencies of the IARU Region 1 band plan.
typedef struct
{
	uint32_t freq;
	const char *name;                  // up to 12
	int8_t mode;                       // what it usually sends (sstv.c), or -1
} sstvPlace_t;

static const sstvPlace_t PLACES[] =
{
	{ 43755000u, "ISS", 6 },
	{ 14580000u, "ISS 2m", 2 },
	{ 43762500u, "UmKA-1", 6 },
	{ 43782500u, "Vizard-meteo", 6 },
	{ 43612500u, "UTMN-2", 6 },
	{ 43529000u, "Monitor-3", 6 },
	{ 14588000u, "SONATE-2", 8 },
	{ 43695000u, "QMR-KWT-2", 6 },
	{ 43735000u, "Cholbon", 6 },
	{ 43517500u, "JAMX01", 6 },
	{ 43705000u, "Galapagos", 6 },
	{ 14450000u, "SSTV 2m", -1 },
	{ 43340000u, "SSTV 70cm", -1 },
};

#define NUM_PLACES       ((int) (sizeof(PLACES) / sizeof(PLACES[0])))
#define NUM_OWN          4
#define LIST_CHANNEL     0             // the channel (or VFO) the screen was opened from: a repeater, with its shift and tone
#define LIST_PLACES      1
#define LIST_OWN         (LIST_PLACES + NUM_PLACES)
#define LIST_NUM         (LIST_OWN + NUM_OWN)
#define LIST_ROWS        SCR_SEL(8, 7)
#define NEAR_ENOUGH      1250u         // 12.5 kHz: a satellite's Doppler on 70 cm is up to 10

// The user's own frequencies, with what is needed to send on each.
#define OWN_ADDRESS      0x61F0        // after the net reminders; the next one in use is the Morse log at 0x6400
#define OWN_MAGIC        0x31465353u   // "SSF1"

typedef struct
{
	uint32_t magic;
	struct
	{
		uint32_t freq;                 // 10 Hz units, 0: empty
		uint32_t txFreq;               // 0: the same
		uint16_t txTone;               // as in a channel, 0xFFFF: none
		uint16_t spare;
	} own[NUM_OWN];
	uint32_t check;                    // the sum of all before it, turned over
} sstvOwn_t;

_Static_assert(sizeof(sstvOwn_t) == 56u, "sstvOwn_t is in the EEPROM");

// How and where a picture is sent. Never on what the satellites send on, not with the programming cable in (unless it is the
// Link's), nor as a hotspot; at 1 W unless it is set to more, as a transmission is up to two minutes without a pause.
#define SEND_ADDRESS     0x6228        // after sstvOwn_t; the next one in use is the Morse log at 0x6400
#define SEND_MAGIC       0x32585353u   // "SSX2" (SSX1 had four levels, all too loud)
#define SEND_POWERS      9u            // 50 mW up, as automatic APRS has them
#define SEND_POWER_1W    5u
#define SEND_LEVELS      8u            // of the sound: 3dB each
#define SEND_LEVEL_FIRST 4u
#define SEND_LEAD_MS     500u          // of carrier before the sound
#define SEND_LEAD_RPT_MS 1000u         // the same through a repeater

typedef struct
{
	uint32_t magic;
	uint32_t freq;                     // the one typed in, 10 Hz units
	uint16_t tone;                     // and its tone
	uint8_t place;                     // sendPlace_t
	uint8_t mode;
	uint8_t power;                     // 0: the radio's own setting, then the levels
	uint8_t level;                     // 1-8
	uint16_t check;                    // the sum of all before it, turned over
} sstvSend_t;

_Static_assert(sizeof(sstvSend_t) == 16u, "sstvSend_t is in the EEPROM");

typedef enum { TO_CHANNEL = 0, TO_2M, TO_70CM, TO_OWN, TO_TYPED = (TO_OWN + NUM_OWN), TO_NUM } sendPlace_t;
enum { ITEM_PLACE = 0, ITEM_FREQ, ITEM_TONE, ITEM_MODE, ITEM_POWER, ITEM_LEVEL, ITEM_NUM };

_Static_assert((SSTV_ROWS + SSTV_TOP) == DISPLAY_SIZE_Y, "the picture and the line are the whole screen");

static sstvRecord_t rec;
static uint32_t savedFreq;
static char typed[SSTV_DIGITS + 1u];
static int chosen = SSTV_AUTO;
static bool listening;                 // the arena is ours
static bool pictureShown;              // else the page that says what it is waiting for
static uint32_t drawnAt;
static uint32_t picturesSeen;
static enum { VIEW_LIVE, VIEW_LIST, VIEW_GALLERY, VIEW_ONE, VIEW_SEND } view;
static sstvOwn_t own;
static int listAt;
static int selected;                   // in the gallery
static int shownPage;                  // of it, -1: to be drawn
static bool asking;                    // whether to delete it
static struct
{
	bool on;
	int8_t satellite;                  // its number in the codeplug's list, -1: not there, -2: no place or time
	int32_t shift;                     // added to rec.freq, 10 Hz units
	int elevation;
	int days;                          // how old the orbit is
	uint32_t at;
} follow;
static const char *notice;             // or NULL
static uint32_t noticeAt;
static sstvSend_t set;
static bool setChanged, ownChanged;
static int item;                       // of the page
static bool sending;
static bool askBusy;                   // somebody is on the frequency: send all the same?
static uint32_t sendDrawnAt;
static uint32_t keyAt;                 // in the gallery: what the picture is comes first, then what the keys do

static void sstvText(int16_t x, int16_t y, const char *text, ucFont_t font, ucTextAlign_t align, uint32_t onDark, uint32_t onLight)
{
	uint16_t fg, bg;

	displayThemeResetToDefault();
	displayGetForegroundAndBackgroundColours(&fg, &bg);
	displaySetForegroundAndBackgroundColours(uiUtilityScreenColour(onDark, onLight), bg);
	displayPrintCore(x, y, text, font, align, false);
	displayThemeResetToDefault();
}

static void sstvNotice(const char *text)
{
	notice = text;
	noticeAt = ticksGetMillis();
}

static void fillBox(int x, int y, int w, int h, uint32_t colour);

static void sstvFreqText(char *buf, size_t len)
{
	if (typed[0] != 0)
	{
		snprintf(buf, len, "%.3s%s%s_", typed, ((strlen(typed) > 3u) ? "." : ""), ((strlen(typed) > 3u) ? &typed[3] : ""));
	}
	else
	{
		uint32_t f = (rec.freq + (uint32_t) follow.shift);

		snprintf(buf, len, "%u.%04u", (unsigned) (f / 100000u), (unsigned) ((f % 100000u) / 10u));
	}
}

static uint32_t ownCheck(void)
{
	uint32_t sum = 0;

	for (size_t i = 0; i < offsetof(sstvOwn_t, check); i++)
	{
		sum += ((const uint8_t *) &own)[i];
	}
	return ~sum;
}

static void ownLoad(void)
{
	if ((EEPROM_Read(OWN_ADDRESS, (uint8_t *) &own, sizeof(own)) == false) || (own.magic != OWN_MAGIC) || (own.check != ownCheck()))
	{
		memset(&own, 0, sizeof(own));
		own.magic = OWN_MAGIC;
		for (int i = 0; i < NUM_OWN; i++)
		{
			own.own[i].txTone = 0xFFFFu;
			own.own[i].spare = 0xFFFFu;
		}
	}
}

static uint32_t listFreq(int n)
{
	return ((n == LIST_CHANNEL) ? currentChannelData->rxFreq : ((n < LIST_OWN) ? PLACES[n - LIST_PLACES].freq : own.own[n - LIST_OWN].freq));
}

static void listName(int n, char *buf, size_t len)
{
	if (n == LIST_CHANNEL)
	{
		char raw[16];                  // the conversion changes what it is given
		char name[17];

		memcpy(raw, currentChannelData->name, sizeof(raw));
		codeplugUtilConvertBufToString(raw, name, 16);
		snprintf(buf, len, "%.12s", ((name[0] != 0) ? name : LANG7("Kanal", "Channel", "Canal", "\312\340\355\340\353", "Kanal", "Canal", "Canal", "Kana\210", "Canale")));
	}
	else if (n < LIST_OWN)
	{
		snprintf(buf, len, "%s", PLACES[n - LIST_PLACES].name);
	}
	else
	{
		snprintf(buf, len, "%s %d", LANG7("Benim", "Mine", "M\355a", "\314\356\377", "Eigene", "Perso", "Minha", "Moja", "Mia"), ((n - LIST_OWN) + 1));
	}
}

// Whose frequency this is, or the nearest within a Doppler shift; -1: nobody's
static int listFind(void)
{
	uint32_t best = (NEAR_ENOUGH + 1u);
	int found = -1;

	for (int n = LIST_PLACES; n <= LIST_NUM; n++)
	{
		int i = ((n == LIST_NUM) ? LIST_CHANNEL : n);   // the channel last: a name says more
		uint32_t f = listFreq(i);
		uint32_t away = ((f > rec.freq) ? (f - rec.freq) : (rec.freq - f));

		if ((f != 0u) && (away < best) && ((away == 0u) || ((i >= LIST_PLACES) && (i < LIST_OWN))))
		{
			best = away;
			found = i;
		}
	}
	return found;
}

// The satellite this is the frequency of, NULL: none
static const char *followName(void)
{
	int n = listFind();

	return (((n >= LIST_PLACES) && (n < LIST_OWN) && (PLACES[n - LIST_PLACES].mode >= 0)) ? PLACES[n - LIST_PLACES].name : NULL);
}

// A new frequency: whose is it, and is there an orbit. Exactly on a satellite's it is followed by itself
static void followStart(void)
{
	const char *name = followName();
	int n = listFind();

	follow.shift = 0;
	follow.at = (ticksGetMillis() - FOLLOW_EVERY_MS);
	follow.satellite = (int8_t) ((name != NULL) ? menuSatelliteFind(name) : -1);
	follow.on = ((follow.satellite >= 0) && (listFreq(n) == rec.freq));
}

static void followTick(void)
{
	int32_t ideal, off;

	if ((follow.on == false) || ((ticksGetMillis() - follow.at) < FOLLOW_EVERY_MS))
	{
		return;
	}
	follow.at = ticksGetMillis();
	menuSatelliteShift(follow.satellite, rec.freq, &ideal, &follow.elevation, &follow.days);
	if (follow.elevation < FOLLOW_LOWEST)
	{
		ideal = 0;
	}
	off = abs((int) (ideal - follow.shift));
	if (off > ((sstvMode() >= 0) ? FOLLOW_PICTURE : FOLLOW_IDLE))
	{
		follow.shift = (((sstvMode() >= 0) && (ideal < follow.shift)) ? (ideal - FOLLOW_AHEAD) : ideal);
		aprsToolShift(rec.freq + (uint32_t) follow.shift);
	}
}

static void shiftText(int32_t shift, char *buf, size_t len)
{
	unsigned away = (unsigned) abs((int) shift);

	snprintf(buf, len, "%c%u.%uk", ((shift < 0) ? '-' : '+'), (away / 100u), ((away % 100u) / 10u));
}

static void followText(char *buf, size_t len)
{
	if (follow.satellite == -2)
	{
		snprintf(buf, len, "%s", LANG7("Doppler: konum/saat yok", "Doppler: no place or time", "Doppler: sin lugar/hora", "\304\356\357\353\345\360: \355\345\362 \354\345\361\362\340/\342\360\345\354.", "Doppler: Ort/Zeit fehlt", "Doppler : lieu/heure ?", "Doppler: sem local/hora", "Doppler: brak miejsca/czas", "Doppler: luogo/ora no"));
	}
	else if (follow.satellite < 0)
	{
		snprintf(buf, len, "%s", LANG7("Doppler: y\366r\374nge yok", "Doppler: no orbit data", "Doppler: sin \363rbita", "\304\356\357\353\345\360: \355\345\362 \356\360\341\350\362\373", "Doppler: keine Bahndaten", "Doppler : pas d'orbite", "Doppler: sem \363rbita", "Doppler: brak orbity", "Doppler: manca orbita"));
	}
	else if (follow.on == false)
	{
		snprintf(buf, len, "%s", LANG7("Doppler: elle", "Doppler: by hand", "Doppler: a mano", "\304\356\357\353\345\360: \342\360\363\367\355\363\376", "Doppler: von Hand", "Doppler : \340 la main", "Doppler: manual", "Doppler: r\206cznie", "Doppler: manuale"));
	}
	else if (follow.days > FOLLOW_OLD_DAYS)
	{
		snprintf(buf, len, LANG7("Y\366r\374nge eski: %d g\374n", "Orbit data %d days old", "\323rbita de hace %d d\355as", "\316\360\341\350\362\345 %d \344\355\345\351", "Bahndaten %d Tage alt", "Orbite de %d jours", "\323rbita de %d dias", "Orbita sprzed %d dni", "Orbita di %d giorni fa"), follow.days);
	}
	else if (follow.elevation < FOLLOW_LOWEST)
	{
		snprintf(buf, len, LANG7("Ufkun alt\223nda (%d\260)", "Below the horizon (%d\260)", "Bajo el horizonte (%d\260)", "\317\356\344 \343\356\360\350\347\356\355\362\356\354 (%d\260)", "Unter Horizont (%d\260)", "Sous l'horizon (%d\260)", "Abaixo do horiz. (%d\260)", "Pod horyzontem (%d\260)", "Sotto l'orizzonte (%d\260)"), follow.elevation);
	}
	else
	{
		char by[10];

		shiftText(follow.shift, by, sizeof(by));
		snprintf(buf, len, LANG7("Doppler %s  y\374k. %d\260", "Doppler %s  elev. %d\260", "Doppler %s  elev. %d\260", "\304\356\357\353\345\360 %s  \342\373\361. %d\260", "Doppler %s  H\366he %d\260", "Doppler %s  \351l\351v. %d\260", "Doppler %s  elev. %d\260", "Doppler %s  elew. %d\260", "Doppler %s  elev. %d\260"), by, follow.elevation);
	}
}

// Over the picture: mode, frequency and how much of it is in
static void sstvLine(void)
{
	char freq[12];
	char buf[27];
	char state[8];
	static char name[12];

	if (sstvMode() >= 0)
	{
		snprintf(name, sizeof(name), "%s", sstvModeName(sstvMode()));
		snprintf(state, sizeof(state), "%d%%%s", sstvPercent(), (sstvInStep() ? "" : "?"));
	}
	else
	{
		snprintf(state, sizeof(state), "%s", (sstvFinished() ? LANG7("Tamam", "Done", "Listo", "\303\356\362\356\342\356", "Fertig", "Fini", "Pronto", "Gotowe", "Fatto") :
				LANG7("Kesildi", "Lost", "Perdido", "\316\341\360\373\342", "Weg", "Perdu", "Perdida", "Zanik", "Persa")));
	}
	sstvFreqText(freq, sizeof(freq));
	displayClearRows(0, 1, false);
	if (notice != NULL)
	{
		sstvText(0, 0, notice, FONT_SIZE_1, TEXT_ALIGN_CENTER, 0xFFD84AU, 0x7A4A00U);
		displayRenderRows(0, 1);
		return;
	}
	snprintf(buf, sizeof(buf), "%s %s", name, freq);
	sstvText(1, 0, buf, FONT_SIZE_1, TEXT_ALIGN_LEFT, 0x7FE3FFU, 0x0B4A70U);
	sstvText((int16_t) (DISPLAY_SIZE_X - 1 - ((int) strlen(state) * 6)), 0, state, FONT_SIZE_1, TEXT_ALIGN_LEFT, 0xFFD84AU, 0x7A4A00U);
	displayRenderRows(0, 1);
}

static void sstvPage(void)
{
	char freq[12];
	char buf[27];

	displayClearBuf();
	menuDisplayTitle("SSTV");
	{
		int n = listFind();
		uint32_t f = ((n >= 0) ? listFreq(n) : rec.freq);

		if (typed[0] != 0)
		{
			snprintf(buf, sizeof(buf), "MHz");
		}
		else if (n < 0)
		{
			snprintf(buf, sizeof(buf), "%s", LANG7("Elle girilen", "Typed in", "A mano", "\302\360\363\367\355\363\376", "Von Hand", "Saisie", "Manual", "R\206cznie", "Manuale"));
		}
		else
		{
			int32_t by = ((int32_t) ((rec.freq + (uint32_t) follow.shift) - f));

			listName(n, buf, sizeof(buf));
			if (by != 0)
			{
				size_t at = strlen(buf);

				buf[at++] = ' ';
				shiftText(by, &buf[at], (sizeof(buf) - at));
			}
		}
		sstvText(0, 15, buf, FONT_SIZE_3, TEXT_ALIGN_CENTER, 0xFF7FB0U, 0x9A1050U);
	}
	sstvFreqText(freq, sizeof(freq));
	sstvText(0, 30, freq, FONT_SIZE_4, TEXT_ALIGN_CENTER, ((typed[0] != 0) ? 0xFFD84AU : 0xFFFFFFU), ((typed[0] != 0) ? 0x7A4A00U : 0x000000U));
	snprintf(buf, sizeof(buf), "%s: %s", LANG7("Mod", "Mode", "Modo", "\320\345\346\350\354", "Modus", "Mode", "Modo", "Tryb", "Modo"), ((chosen == SSTV_AUTO) ? LANG7("Otomatik", "Auto", "Auto", "\300\342\362\356", "Auto", "Auto", "Auto", "Auto", "Auto") : sstvModeName(chosen)));
	sstvText(0, 62, buf, FONT_SIZE_1, TEXT_ALIGN_CENTER, 0x7FE3FFU, 0x0B4A70U);
	snprintf(buf, sizeof(buf), "%s  %d dBm", (listening ? LANG7("Resim bekleniyor", "Waiting", "Esperando", "\316\346\350\344\340\355\350\345", "Warte auf Bild", "En attente", "Aguardando", "Czekam", "In attesa") :
			LANG7("Bir an...", "One moment", "Un momento", "\314\350\355\363\362\363...", "Moment...", "Un instant", "Um momento", "Chwila...", "Un attimo")), trxGetRSSIdBm(RADIO_DEVICE_PRIMARY));
	if (followName() != NULL && listening && (((ticksGetMillis() / 1000u) % 6u) < 3u))
	{
		followText(buf, sizeof(buf));
	}
	sstvText(0, SCR_SEL(73, 71), ((notice != NULL) ? notice : buf), FONT_SIZE_1, TEXT_ALIGN_CENTER, 0xC8D2E6U, 0x203050U);
	fillBox(8, SCR_SEL(84, 81), 144, 1, 0x505868U);
	sstvText(0, SCR_SEL(88, 84), LANG7("#: frekans listesi", "#: frequency list", "#: lista de frecuencias", "#: \361\357\350\361\356\352 \367\340\361\362\356\362", "#: Frequenzliste", "#: liste des fr\351quences", "#: lista de frequ\352ncias", "#: lista cz\206stotliwo\215ci", "#: lista frequenze"), FONT_SIZE_1, TEXT_ALIGN_CENTER, 0xFFD84AU, 0x7A4A00U);
	snprintf(buf, sizeof(buf), "*: %s (%d)", LANG7("galeri", "gallery", "galer\355a", "\343\340\353\345\360\345\377", "Galerie", "galerie", "galeria", "galeria", "galleria"), sstvGalleryReceived());
	sstvText(0, SCR_SEL(98, 93), buf, FONT_SIZE_1, TEXT_ALIGN_CENTER, 0xFFD84AU, 0x7A4A00U);
	sstvText(0, SCR_SEL(108, 102), ((follow.satellite >= 0) && (((ticksGetMillis() / 1000u) % 6u) < 3u)) ? (follow.on ? LANG7("Ye\226il: Doppler'i kapat", "Green: Doppler off", "Verde: sin Doppler", "\307\345\353\270\355\340\377: \341\345\347 \304\356\357\353\345\360\340", "Gr\374n: Doppler aus", "Vert : sans Doppler", "Verde: sem Doppler", "Zielony: bez Dopplera", "Verde: senza Doppler") :
			LANG7("Ye\226il: Doppler'i izle", "Green: follow Doppler", "Verde: seguir Doppler", "\307\345\353\270\355\340\377: \304\356\357\353\345\360 \340\342\362\356", "Gr\374n: Doppler folgen", "Vert : suivre Doppler", "Verde: seguir Doppler", "Zielony: \215led\220 Dopplera", "Verde: segui Doppler")) : LANG7("0-9: yaz  D\374\230me: ince ayar", "0-9: type  Knob: fine", "0-9: freq.  Mando: ajuste", "0-9: \342\342\356\344  \320\363\367\352\340: \362\356\367\355\356", "0-9: Freq.  Knopf: fein", "0-9: fr\351q.  Bouton: fin", "0-9: freq.  Bot\343o: fino", "0-9: wpisz  Pokr\206t\210o: ton", "0-9: freq.  Manopola: fine"), FONT_SIZE_1, TEXT_ALIGN_CENTER, 0x9AA6BDU, 0x404858U);
	sstvText(0, SCR_SEL(118, 111), LANG7("Yukar\223/A\226a\230\223: mod", "Up/Down: mode", "Arriba/Abajo: modo", "\302\342\345\360\365/\302\355\350\347: \360\345\346\350\354", "Auf/Ab: Modus", "Haut/Bas: mode", "Cima/Baixo: modo", "G\363ra/D\363\210: tryb", "Su/Gi\371: modo"), FONT_SIZE_1, TEXT_ALIGN_CENTER, 0x9AA6BDU, 0x404858U);
	displayRender();
	drawnAt = ticksGetMillis();
}

static void galleryDraw(void);
static void listDraw(void);
static void sendDraw(void);

static void sstvDraw(void)
{
	if (view == VIEW_LIST)
	{
		listDraw();
	}
	else if (view == VIEW_SEND)
	{
		sendDraw();
	}
	else if (view != VIEW_LIVE)
	{
		galleryDraw();
	}
	else if (pictureShown)
	{
		sstvLine();
		drawnAt = ticksGetMillis();
	}
	else
	{
		sstvPage();
	}
}

// 6 steps of each colour (the screen's palette has 256 entries for everything on it), dithered over 4 x 4 pixels
static void drawRow(int left, int y, int w, const uint8_t *rgb)
{
	static const uint8_t BAYER[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
	// The panel turns every colour over with this setting (it is on by default): turned over here first, it comes out right
	uint32_t flip = (settingsIsOptionBitSet(BIT_INVERSE_VIDEO) ? 0xFFFFFFU : 0U);
	displayPixel_t *to = &displayGetPrimaryScreenBuffer()[(y * DISPLAY_SIZE_X) + left];

	for (int x = 0; x < w; x++)
	{
		uint32_t colour = 0;

		for (int c = 0; c < 3; c++)
		{
			uint32_t v = ((((uint32_t) rgb[(x * 3) + c] * 5u * 16u) + ((uint32_t) BAYER[y & 3][x & 3] * 255u) + 127u) / (255u * 16u));

			colour = ((colour << 8) | (((v > 5u) ? 5u : v) * 51u));
		}
		to[x] = displayPixelFromNative(displayConvertRGB888ToNative(colour ^ flip));
	}
}

static void fillBox(int x, int y, int w, int h, uint32_t colour)
{
	displayPixel_t p = displayPixelFromNative(displayConvertRGB888ToNative(colour ^ (settingsIsOptionBitSet(BIT_INVERSE_VIDEO) ? 0xFFFFFFU : 0U)));

	for (int i = 0; i < h; i++)
	{
		memset(&displayGetPrimaryScreenBuffer()[((y + i) * DISPLAY_SIZE_X) + x], p, (size_t) w);
	}
}

// "22.12 21:14", or only the time of day
static void galleryTime(uint32_t utc, bool date, char *buf, size_t len)
{
	time_t_custom t = (time_t_custom) (utc + (uiDailyLocalSecs() - (uint32_t) getRtcTime_custom()));
	struct tm at;

	if (utc == 0u)
	{
		snprintf(buf, len, "--:--");
		return;
	}
	gmtime_r_Custom(&t, &at);
	if (date)
	{
		snprintf(buf, len, "%02d.%02d %02d:%02d", at.tm_mday, (at.tm_mon + 1), at.tm_hour, at.tm_min);
	}
	else
	{
		snprintf(buf, len, "%02d:%02d", at.tm_hour, at.tm_min);
	}
}

// What there is to say of the one selected; true when it was a question or a notice
static bool galleryWords(char *buf, size_t len, bool withTime)
{
	const sstvGalleryPicture_t *p = sstvGalleryGet(selected);
	char at[12];

	if (asking)
	{
		snprintf(buf, len, "%s", LANG7("Silinsin mi? Ye\226il: evet", "Delete? Green: yes", "Borrar? Verde: s\355", "\323\344\340\353\350\362\374? \307\345\353\270\355\340\377: \344\340", "L\366schen? Gr\374n: ja", "Effacer ? Vert : oui", "Apagar? Verde: sim", "Usun\204\202? Zielony: tak", "Eliminare? Verde: s\354"));
		return true;
	}
	if (notice != NULL)
	{
		snprintf(buf, len, "%s", notice);
		return true;
	}
	if (p->used == false)
	{
		snprintf(buf, len, "%s", ((selected >= SSTV_GALLERY_RX) ? LANG7("Bo\226: web'den y\374klenir", "Empty: load from the web", "Vac\355o: cargar por web", "\317\363\361\362\356: \347\340\343\360\363\347\352\340 \361 \361\340\351\362\340", "Leer: per Web laden", "Vide : charger par web", "Vazio: carregar pela web", "Puste: wgraj z sieci", "Vuoto: carica dal web") :
				LANG7("Bo\226", "Empty", "Vac\355o", "\317\363\361\362\356", "Leer", "Vide", "Vazio", "Puste", "Vuoto")));
		return false;
	}
	if (selected >= SSTV_GALLERY_RX)
	{
		snprintf(buf, len, "TX%d %.15s", ((selected - SSTV_GALLERY_RX) + 1), p->h.title);
		return false;
	}
	galleryTime(p->h.time, false, at, sizeof(at));
	snprintf(buf, len, "%s %u.%04u%s%s", ((p->h.mode < SSTV_NUM_MODES) ? sstvModeName(p->h.mode) : "?"), (unsigned) (p->h.freq / 100000u),
			(unsigned) ((p->h.freq % 100000u) / 10u), (withTime ? " " : ""), (withTime ? at : ""));
	return false;
}

static void galleryOne(void)
{
	static uint8_t rgb[SSTV_WIDTH * 3];
	char buf[27];
	bool ask;

	if (shownPage < 0)
	{
		displayThemeResetToDefault();
		displayClearBuf();
		for (int y = 0; y < SSTV_ROWS; y++)
		{
			(void) sstvGalleryRow(selected, y, SSTV_WIDTH, SSTV_ROWS, rgb);
			drawRow(0, (SSTV_TOP + y), SSTV_WIDTH, rgb);
		}
		shownPage = 0;
		displayRender();
	}
	displayClearRows(0, 1, false);
	ask = galleryWords(buf, sizeof(buf), true);
	if ((ask == false) && ((((ticksGetMillis() - keyAt) / 1000u) % 6u) >= 3u))
	{
		snprintf(buf, sizeof(buf), "%s", LANG7("Ye\226il: bu resmi g\366nder", "Green: send this picture", "Verde: enviar la imagen", "\307\345\353\270\355\340\377: \357\345\360\345\344\340\362\374", "Gr\374n: Bild senden", "Vert : envoyer l'image", "Verde: enviar a imagem", "Zielony: nadaj obraz", "Verde: invia l'immagine"));
		ask = true;
	}
	sstvText(0, 0, buf, FONT_SIZE_1, TEXT_ALIGN_CENTER, (ask ? 0xFFD84AU : 0x7FE3FFU), (ask ? 0x7A4A00U : 0x0B4A70U));
	displayRenderRows(0, 1);
}

static void galleryPages(void)
{
	static uint8_t rgb[GALLERY_W * 3];
	const sstvGalleryPicture_t *p = sstvGalleryGet(selected);
	int page = (selected / 4);
	char buf[27];
	char at[12];
	bool ask;

	if (page != shownPage)
	{
		displayThemeResetToDefault();
		displayClearBuf();
	}
	for (int i = 0; i < 4; i++)
	{
		int n = ((page * 4) + i);
		int x = (((i & 1) * 80) + ((80 - GALLERY_W) / 2));
		int y = (SSTV_TOP + 2 + ((i / 2) * GALLERY_STEP));
		uint32_t frame = ((n == selected) ? 0xFFD84AU : 0x505868U);

		fillBox((x - 1), (y - 1), (GALLERY_W + 2), 1, frame);
		fillBox((x - 1), (y + GALLERY_H), (GALLERY_W + 2), 1, frame);
		fillBox((x - 1), y, 1, GALLERY_H, frame);
		fillBox((x + GALLERY_W), y, 1, GALLERY_H, frame);
		if (page == shownPage)
		{
			continue;
		}
		if (sstvGalleryGet(n)->used)
		{
			for (int r = 0; r < GALLERY_H; r++)
			{
				(void) sstvGalleryRow(n, r, GALLERY_W, GALLERY_H, rgb);
				drawRow(x, (y + r), GALLERY_W, rgb);
			}
			if (sstvGalleryGet(n)->locked && (n < SSTV_GALLERY_RX))
			{
				fillBox((x + 1), (y + 1), 11, 12, 0x000000U);
				fillBox((x + 4), (y + 2), 5, 4, 0xFFD84AU);
				fillBox((x + 5), (y + 3), 3, 3, 0x000000U);
				fillBox((x + 3), (y + 6), 7, 5, 0xFFD84AU);
			}
		}
		else
		{
			if (n < SSTV_GALLERY_RX)
			{
				snprintf(buf, sizeof(buf), "%d", (n + 1));
			}
			else
			{
				snprintf(buf, sizeof(buf), "TX%d", ((n - SSTV_GALLERY_RX) + 1));
			}
			sstvText((int16_t) (x + ((GALLERY_W - ((int) strlen(buf) * 8)) / 2)), (int16_t) (y + ((GALLERY_H - 16) / 2)), buf, FONT_SIZE_3, TEXT_ALIGN_LEFT, 0x8088A0U, 0x606878U);
		}
	}
	shownPage = page;

	displayClearRows(0, 1, false);
	if (selected < SSTV_GALLERY_RX)
	{
		snprintf(buf, sizeof(buf), "%s %d/%d", LANG7("Galeri", "Gallery", "Galer\355a", "\303\340\353\345\360\345\377", "Galerie", "Galerie", "Galeria", "Galeria", "Galleria"), (selected + 1), SSTV_GALLERY_RX);
	}
	else
	{
		snprintf(buf, sizeof(buf), "TX %d/%d", ((selected - SSTV_GALLERY_RX) + 1), SSTV_GALLERY_TX);
	}
	sstvText(1, 0, buf, FONT_SIZE_1, TEXT_ALIGN_LEFT, 0x7FE3FFU, 0x0B4A70U);
	if (p->used && (selected < SSTV_GALLERY_RX))
	{
		galleryTime(p->h.time, true, at, sizeof(at));
		sstvText((int16_t) (DISPLAY_SIZE_X - 1 - ((int) strlen(at) * 6)), 0, at, FONT_SIZE_1, TEXT_ALIGN_LEFT, 0xC8D2E6U, 0x203050U);
	}
	displayClearRows(((DISPLAY_SIZE_Y / 8) - 1), (DISPLAY_SIZE_Y / 8), false);
	ask = galleryWords(buf, sizeof(buf), false);
	if ((ask == false) && p->used && ((((ticksGetMillis() - keyAt) / 1000u) % 6u) >= 4u))
	{
		snprintf(buf, sizeof(buf), "%s", LANG7("Ye\226il:a\347 #:sil Uzun:kilit", "Green:open #:del Long:lock", "Verde:ver #:borrar", "\307\345\353.:\356\362\352\360\373\362\374 #:\363\344\340\353\350\362\374", "Gr\374n:auf #:l\366sch. Lang:fix", "Vert:voir #:effacer", "Verde:ver #:apagar", "Zielony:poka\222 #:usu\213", "Verde:apri #:elimina"));
	}
	sstvText(0, (DISPLAY_SIZE_Y - 8), buf, FONT_SIZE_1, TEXT_ALIGN_CENTER, (ask ? 0xFFD84AU : 0xC8D2E6U), (ask ? 0x7A4A00U : 0x203050U));
	displayRender();
}

static void galleryDraw(void)
{
	if (view == VIEW_ONE)
	{
		galleryOne();
	}
	else
	{
		galleryPages();
	}
	drawnAt = ticksGetMillis();
}

static void listDraw(void)
{
	int top = (listAt - (LIST_ROWS / 2));
	const char *words = "";
	char buf[27];

	top = ((top < 0) ? 0 : ((top > (LIST_NUM - LIST_ROWS)) ? (LIST_NUM - LIST_ROWS) : top));
	displayThemeResetToDefault();
	displayClearBuf();
	menuDisplayTitle(LANG7("SSTV frekanslar\223", "SSTV frequencies", "Frecuencias SSTV", "\327\340\361\362\356\362\373 SSTV", "SSTV-Frequenzen", "Fr\351quences SSTV", "Frequ\352ncias SSTV", "Cz\206stotl. SSTV", "Frequenze SSTV"));
	for (int r = 0; r < LIST_ROWS; r++)
	{
		int n = (top + r);
		int y = (16 + (r * 12));
		uint32_t f = listFreq(n);
		bool on = (n == listAt);

		if (on)
		{
			fillBox(2, (y - 2), 156, 12, 0x1C3E78U);
		}
		listName(n, buf, sizeof(buf));
		sstvText(6, y, buf, FONT_SIZE_1_BOLD, TEXT_ALIGN_LEFT, (on ? 0xFFFFFFU : 0xFF7FB0U), (on ? 0xFFFFFFU : 0x9A1050U));
		if (f != 0u)
		{
			snprintf(buf, sizeof(buf), "%u.%04u", (unsigned) (f / 100000u), (unsigned) ((f % 100000u) / 10u));
		}
		else
		{
			snprintf(buf, sizeof(buf), "%s", LANG7("Bo\226", "Empty", "Vac\355o", "\317\363\361\362\356", "Leer", "Vide", "Vazio", "Puste", "Vuoto"));
		}
		sstvText((int16_t) (154 - ((int) strlen(buf) * 6)), y, buf, FONT_SIZE_1_BOLD, TEXT_ALIGN_LEFT, (on ? 0xFFD84AU : 0xC8D2E6U), (on ? 0xFFD84AU : 0x203050U));
	}
	buf[0] = 0;
	if (notice != NULL)
	{
		snprintf(buf, sizeof(buf), "%s", notice);
	}
	else if (listAt == LIST_CHANNEL)
	{
		words = LANG7("Kanal\223n al\223\226 frekans\223", "The channel's receive", "Recepci\363n del canal", "\317\360\350\270\354 \375\362\356\343\356 \352\340\355\340\353\340", "Empfang des Kanals", "R\351ception du canal", "Rece\347\343o do canal", "Odbi\363r z kana\210u", "Ricezione del canale");
	}
	else if (listAt >= LIST_OWN)
	{
		words = LANG7("Ye\226il uzun: kaydet", "Green held: save", "Verde largo: guardar", "\307\345\353\270\355\363\376 \344\356\353\343\356: \361\356\365\360\340\355\350\362\374", "Gr\374n lang: speichern", "Vert long : garder", "Verde longo: guardar", "Zielony d\210ugo: zapisz", "Verde lungo: salva");
	}
	else if (PLACES[listAt - LIST_PLACES].mode < 0)
	{
		words = LANG7("Yerdeki \347a\230r\223 frekans\223", "Calling frequency", "Frecuencia de llamada", "\302\373\347\373\342\355\340\377 \367\340\361\362\356\362\340", "Anruffrequenz", "Fr\351quence d'appel", "Frequ\352ncia de chamada", "Cz\206st. wywo\210awcza", "Frequenza di chiamata");
	}
	else
	{
		snprintf(buf, sizeof(buf), "%s, %s", sstvModeName(PLACES[listAt - LIST_PLACES].mode), LANG7("ara s\223ra yay\223nda", "now and then", "a veces", "\350\355\356\343\344\340", "ab und zu", "parfois", "\340s vezes", "czasami", "ogni tanto"));
	}
	sstvText(0, (DISPLAY_SIZE_Y - 9), ((buf[0] != 0) ? buf : words), FONT_SIZE_1, TEXT_ALIGN_CENTER, 0x7FE3FFU, 0x0B4A70U);
	displayRender();
	drawnAt = ticksGetMillis();
}

// Back to what is being received, with the rows of it that have gone into the flash
static void sstvLive(void)
{
	static uint8_t rgb[SSTV_WIDTH * 3];

	view = VIEW_LIVE;
	asking = false;
	pictureShown = (sstvMode() >= 0);
	if (pictureShown)
	{
		displayThemeResetToDefault();
		displayClearBuf();
		for (int y = 0; (y < SSTV_ROWS) && sstvGalleryRowSoFar(y, rgb); y++)
		{
			drawRow(0, (SSTV_TOP + y), SSTV_WIDTH, rgb);
		}
		displayRender();
	}
	sstvDraw();
}

// The one being received has ended, or has been dropped
static void sstvKeep(void)
{
	uint32_t seq = sstvGalleryGet(selected)->h.seq;
	sstvSave_t how = sstvGalleryEnd();

	switch (how)
	{
		case SSTV_SAVE_DONE:
			sstvNotice(LANG7("Galeriye kaydedildi", "Saved to the gallery", "Guardada en la galer\355a", "\321\356\365\360\340\355\345\355\356 \342 \343\340\353\345\360\345\345", "In Galerie gespeichert", "Gard\351e dans la galerie", "Guardada na galeria", "Zapisano w galerii", "Salvata nella galleria"));
			soundSetMelody(MELODY_ACK_BEEP);
			break;

		case SSTV_SAVE_CABLE:
			sstvNotice(LANG7("Kablo tak\223l\223: kay\223t yok", "USB cable in: not saved", "Cable USB: no guardada", "\312\340\341\345\353\374 USB: \355\345 \361\356\365\360\340\355\345\355\356", "USB-Kabel: nicht gesich.", "C\342ble USB : non gard\351e", "Cabo USB: n\343o guardada", "Kabel USB: nie zapisano", "Cavo USB: non salvata"));
			break;

		case SSTV_SAVE_LOCKED:
			sstvNotice(LANG7("Hepsi kilitli: kay\223t yok", "All locked: not saved", "Todas fijas: no guardada", "\302\361\345 \347\340\352\360\373\362\373: \355\345 \361\356\365\360\340\355.", "Alle fest: nicht gesich.", "Toutes fixes: non gard\351e", "Todas fixas: n\343o guard.", "Wszystkie zablokowane", "Tutte fisse: non salvata"));
			break;

		case SSTV_SAVE_FAILED:
			sstvNotice(LANG7("Kaydedilemedi", "Could not be saved", "No se pudo guardar", "\315\345 \363\344\340\353\356\361\374 \361\356\365\360\340\355\350\362\374", "Speichern ging nicht", "Impossible de garder", "N\343o foi guardada", "Nie uda\210o si\206 zapisa\202", "Salvataggio fallito"));
			break;

		default:
			break;
	}
	if ((how == SSTV_SAVE_DONE) && ((view == VIEW_GALLERY) || (view == VIEW_ONE) || (view == VIEW_SEND)))
	{
		// They have moved on by one: stay with the one that was selected
		if (selected < SSTV_GALLERY_RX)
		{
			int n = 0;

			while ((n < SSTV_GALLERY_RX) && ((sstvGalleryGet(n)->used == false) || (sstvGalleryGet(n)->h.seq != seq)))
			{
				n++;
			}
			if ((n == SSTV_GALLERY_RX) || (seq == 0u))
			{
				n = 0;
				asking = false;
				shownPage = -1;
				if (view == VIEW_SEND)
				{
					view = VIEW_GALLERY;   // the one that was to be sent has made room for it
				}
			}
			selected = n;
		}
		shownPage = ((view == VIEW_ONE) ? shownPage : -1);
	}
	if (notice != NULL)
	{
		sstvDraw();
	}
}

static void sstvStarted(void)
{
	uint32_t now = uiDailyLocalSecs();

	picturesSeen = sstvPictures();
	if (sstvGallerySaving())
	{
		sstvKeep();
	}
	sstvGalleryBegin(sstvMode(), rec.freq, (netReminderClockIsSet(now) ? (uint32_t) getRtcTime_custom() : 0u), SSTV_ROWS);
	if (view == VIEW_LIVE)
	{
		notice = NULL;
		pictureShown = true;
		displayThemeResetToDefault();
		displayClearBuf();
		displayRender();
		sstvDraw();
		displayLightTrigger(true);
	}
}

static void sstvRow(int row, const uint8_t *rgb)
{
	if (sstvPictures() != picturesSeen)
	{
		sstvStarted();
	}
	sstvGalleryPut(row, rgb);
	if ((view == VIEW_LIVE) && pictureShown)
	{
		drawRow(0, (SSTV_TOP + row), SSTV_WIDTH, rgb);
		displayRenderRows(((SSTV_TOP + row) / 8), (((SSTV_TOP + row) / 8) + 1));
	}
}

static void sstvTune(uint32_t freq, bool again);
static bool sstvFreqOk(uint32_t freq);
static void sendOpen(void);

static void listKeys(uiEvent_t *ev)
{
	if (KEYCHECK_SHORTUP(ev->keys, KEY_RED) || KEYCHECK_SHORTUP(ev->keys, KEY_HASH))
	{
		notice = NULL;
		sstvLive();
		return;
	}
	if (KEYCHECK_PRESS(ev->keys, KEY_UP) || KEYCHECK_PRESS(ev->keys, KEY_LEFT) || KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_DECREMENT))
	{
		listAt = ((listAt + LIST_NUM - 1) % LIST_NUM);
		notice = NULL;
	}
	else if (KEYCHECK_PRESS(ev->keys, KEY_DOWN) || KEYCHECK_PRESS(ev->keys, KEY_RIGHT) || KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_INCREMENT))
	{
		listAt = ((listAt + 1) % LIST_NUM);
		notice = NULL;
	}
	else if (KEYCHECK_LONGDOWN(ev->keys, KEY_GREEN) && (listAt >= LIST_OWN))
	{
		own.own[listAt - LIST_OWN].freq = rec.freq;
		own.own[listAt - LIST_OWN].txFreq = 0u;
		own.own[listAt - LIST_OWN].txTone = 0xFFFFu;
		own.check = ownCheck();
		sstvNotice(EEPROM_Write(OWN_ADDRESS, (uint8_t *) &own, sizeof(own)) ? LANG7("Kaydedildi", "Saved", "Guardada", "\321\356\365\360\340\355\345\355\356", "Gespeichert", "Gard\351e", "Guardada", "Zapisano", "Salvata") :
				LANG7("Kaydedilemedi", "Could not be saved", "No se pudo guardar", "\315\345 \363\344\340\353\356\361\374 \361\356\365\360\340\355\350\362\374", "Speichern ging nicht", "Impossible de garder", "N\343o foi guardada", "Nie uda\210o si\206 zapisa\202", "Salvataggio fallito"));
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN))
	{
		uint32_t f = listFreq(listAt);

		if ((f != 0u) && sstvFreqOk(f))
		{
			notice = NULL;
			if ((f != rec.freq) || (follow.on == false)) // chosen again: followed again
			{
				sstvTune(f, true);
			}
			sstvLive();
			return;
		}
		soundSetMelody(MELODY_ERROR_BEEP);
	}
	else
	{
		return;
	}
	listDraw();
}

// Keys in the gallery
static void galleryKeys(uiEvent_t *ev)
{
	const sstvGalleryPicture_t *p = sstvGalleryGet(selected);
	int go = selected;

	keyAt = ticksGetMillis();

	if (asking)
	{
		if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN))
		{
			asking = false;
			sstvNotice(sstvGalleryDelete(selected) ? LANG7("Silindi", "Deleted", "Borrada", "\323\344\340\353\345\355\356", "Gel\366scht", "Effac\351e", "Apagada", "Usuni\206to", "Eliminata") :
					LANG7("Silinemedi", "Could not be deleted", "No se pudo borrar", "\315\345 \363\344\340\353\356\361\374 \363\344\340\353\350\362\374", "L\366schen ging nicht", "Impossible d'effacer", "N\343o foi apagada", "Nie uda\210o si\206 usun\204\202", "Non eliminata"));
			view = VIEW_GALLERY;
			shownPage = -1;
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
		{
			asking = false;
		}
		else
		{
			return;
		}
		galleryDraw();
		return;
	}

	if (KEYCHECK_SHORTUP(ev->keys, KEY_RED) || KEYCHECK_SHORTUP(ev->keys, KEY_STAR))
	{
		notice = NULL;
		if (view == VIEW_ONE)
		{
			view = VIEW_GALLERY;
			shownPage = -1;
		}
		else
		{
			sstvLive();
			return;
		}
	}
	else if (KEYCHECK_PRESS(ev->keys, KEY_UP) || KEYCHECK_PRESS(ev->keys, KEY_LEFT) || KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_DECREMENT))
	{
		go = ((selected + SSTV_GALLERY_NUM - 1) % SSTV_GALLERY_NUM);
	}
	else if (KEYCHECK_PRESS(ev->keys, KEY_DOWN) || KEYCHECK_PRESS(ev->keys, KEY_RIGHT) || KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_INCREMENT))
	{
		go = ((selected + 1) % SSTV_GALLERY_NUM);
	}
	else if (KEYCHECK_SHORTUP_NUMBER(ev->keys) && (ev->keys.key >= '1') && (ev->keys.key < ('1' + SSTV_GALLERY_NUM)))
	{
		go = (ev->keys.key - '1');
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN))
	{
		if (p->used == false)
		{
			soundSetMelody(MELODY_ERROR_BEEP);
		}
		else if (view == VIEW_GALLERY)
		{
			view = VIEW_ONE;
			shownPage = -1;
		}
		else
		{
			notice = NULL;
			sendOpen();
			return;
		}
	}
	else if (KEYCHECK_LONGDOWN(ev->keys, KEY_GREEN) || KEYCHECK_SHORTUP(ev->keys, KEY_HASH))
	{
		bool lock = KEYCHECK_LONGDOWN(ev->keys, KEY_GREEN);

		if (p->used == false)
		{
			soundSetMelody(MELODY_ERROR_BEEP);
		}
		else if (selected >= SSTV_GALLERY_RX)
		{
			sstvNotice(LANG7("TX resmi silinmez", "TX pictures always stay", "Las TX no se borran", "\312\340\360\362\350\355\352\350 TX \357\356\361\362\356\377\355\355\373", "TX-Bilder bleiben", "Les images TX restent", "As imagens TX ficam", "Obrazy TX zostaj\204", "Le immagini TX restano"));
			soundSetMelody(MELODY_ERROR_BEEP);
		}
		else if (lock)
		{
			bool was = p->locked;

			if (sstvGalleryTurnLock(selected))
			{
				sstvNotice(was ? LANG7("Kilit a\347\223ld\223", "Unlocked", "Sin fijar", "\307\340\354\356\352 \361\355\377\362", "Nicht mehr fest", "D\351verrouill\351e", "Desbloqueada", "Odblokowano", "Sbloccata") :
						LANG7("Kilitlendi", "Locked", "Fijada", "\307\340\352\360\373\362\356 \355\340 \347\340\354\356\352", "Festgehalten", "Verrouill\351e", "Bloqueada", "Zablokowano", "Bloccata"));
			}
			else
			{
				sstvNotice(LANG7("Olmad\223", "Did not work", "No funcion\363", "\315\345 \357\356\353\363\367\350\353\356\361\374", "Ging nicht", "\311chec", "N\343o funcionou", "Nie uda\210o si\206", "Non riuscito"));
			}
			shownPage = ((view == VIEW_ONE) ? shownPage : -1);
		}
		else if (p->locked)
		{
			sstvNotice(LANG7("Kilitli (uzun ye\226il a\347ar)", "Locked (long green opens)", "Fijada (verde largo)", "\307\340\352\360\373\362\356 (\344\356\353\343\356 \347\345\353\270\355\363\376)", "Fest (Gr\374n lang l\366st)", "Verrouill\351e (vert long)", "Bloqueada (verde longo)", "Blokada (d\210ugo zielony)", "Bloccata (verde lungo)"));
			soundSetMelody(MELODY_ERROR_BEEP);
		}
		else
		{
			asking = true;
		}
	}
	else
	{
		return;
	}
	if (go != selected)
	{
		selected = go;
		notice = NULL;
		shownPage = ((view == VIEW_ONE) ? -1 : shownPage);
	}
	galleryDraw();
}

static bool sstvFreqOk(uint32_t freq)
{
	return (trxGetBandFromFrequency(freq) != FREQUENCY_OUT_OF_BAND);
}

static void sstvTune(uint32_t freq, bool again)
{
	rec.freq = freq;
	followStart();
	aprsToolTune(freq);
	if (again && listening)
	{
		sstvRestart(chosen);
		pictureShown = false;
	}
}

// From here on by the knob: the frequency stays where the satellite was followed to
static void followByHand(void)
{
	int8_t satellite = follow.satellite;

	rec.freq += (uint32_t) (follow.shift - (follow.shift % 10)); // 100 Hz, as it is shown
	follow.shift = 0;
	follow.on = false;
	follow.satellite = satellite;
	aprsToolShift(rec.freq);
}

// The digits typed become the frequency, zeros for the ones left out
static uint32_t typedFreq(void)
{
	uint32_t freq = 0;
	bool end = false;

	for (uint32_t i = 0; i < SSTV_DIGITS; i++)
	{
		end = (end || (typed[i] == 0));
		freq = ((freq * 10u) + (end ? 0u : (uint32_t) (typed[i] - '0')));
	}
	memset(typed, 0, sizeof(typed));
	return (freq * 10u);
}

static void sstvTypedDone(void)
{
	uint32_t freq = typedFreq();

	if (sstvFreqOk(freq))
	{
		sstvTune(freq, true);
	}
	else
	{
		soundSetMelody(MELODY_ERROR_BEEP);
	}
}

static uint16_t sendCheck(void)
{
	uint16_t sum = 0;

	for (size_t i = 0; i < offsetof(sstvSend_t, check); i++)
	{
		sum = (uint16_t) (sum + ((const uint8_t *) &set)[i]);
	}
	return (uint16_t) ~sum;
}

static void sendLoad(void)
{
	if ((EEPROM_Read(SEND_ADDRESS, (uint8_t *) &set, sizeof(set)) == false) || (set.magic != SEND_MAGIC) || (set.check != sendCheck()) ||
			(set.place >= TO_NUM) || (sstvSendModeOk(set.mode) == false) || (set.power > SEND_POWERS) || (set.level < 1u) || (set.level > SEND_LEVELS) ||
			(sstvFreqOk(set.freq) == false))
	{
		set.magic = SEND_MAGIC;
		set.freq = 14450000u;
		set.tone = CODEPLUG_CSS_TONE_NONE;
		set.place = TO_2M;
		set.mode = 6;                  // Robot 36: the shortest, and what most send
		set.power = SEND_POWER_1W;
		set.level = SEND_LEVEL_FIRST;
	}
	setChanged = ownChanged = false;
}

static void sendKeepSettings(void)
{
	if (setChanged)
	{
		set.check = sendCheck();
		(void) EEPROM_Write(SEND_ADDRESS, (uint8_t *) &set, sizeof(set));
	}
	if (ownChanged)
	{
		own.check = ownCheck();
		(void) EEPROM_Write(OWN_ADDRESS, (uint8_t *) &own, sizeof(own));
	}
	setChanged = ownChanged = false;
}

static bool sendPlaceIsThere(int place)
{
	return ((place == TO_CHANNEL) ? (currentChannelData->txFreq != 0u) : (((place >= TO_OWN) && (place < TO_TYPED)) ? (own.own[place - TO_OWN].freq != 0u) : true));
}

static uint32_t sendFreq(void)
{
	switch (set.place)
	{
		case TO_CHANNEL: return currentChannelData->txFreq;
		case TO_2M:      return 14450000u;
		case TO_70CM:    return 43340000u;
		case TO_TYPED:   return set.freq;
		default:         return ((own.own[set.place - TO_OWN].txFreq != 0u) ? own.own[set.place - TO_OWN].txFreq : own.own[set.place - TO_OWN].freq);
	}
}

// What is listened to there: a repeater's output
static uint32_t sendListenFreq(void)
{
	return ((set.place == TO_CHANNEL) ? currentChannelData->rxFreq : (((set.place >= TO_OWN) && (set.place < TO_TYPED)) ? own.own[set.place - TO_OWN].freq : sendFreq()));
}

static uint16_t sendTone(void)
{
	switch (set.place)
	{
		case TO_CHANNEL: return ((currentChannelData->chMode == RADIO_MODE_ANALOG) ? currentChannelData->txTone : CODEPLUG_CSS_TONE_NONE);
		case TO_2M:
		case TO_70CM:    return CODEPLUG_CSS_TONE_NONE;
		case TO_TYPED:   return set.tone;
		default:         return own.own[set.place - TO_OWN].txTone;
	}
}

// Changed by the user: the user's own places keep it; from the channel and the calling frequencies it goes on as one typed in
static void sendSet(uint32_t freq, uint16_t tone)
{
	if ((set.place >= TO_OWN) && (set.place < TO_TYPED))
	{
		own.own[set.place - TO_OWN].txFreq = ((freq == own.own[set.place - TO_OWN].freq) ? 0u : freq);
		own.own[set.place - TO_OWN].txTone = tone;
		ownChanged = true;
		return;
	}
	set.place = TO_TYPED;
	set.freq = freq;
	set.tone = tone;
	setChanged = true;
}

static void sendOpen(void)
{
	int n = listFind();
	int to = -1;

	// Where the picture would be looked for: on the frequency that is listened to, unless that is a satellite's
	if (n == LIST_CHANNEL)
	{
		to = TO_CHANNEL;
	}
	else if (n >= LIST_OWN)
	{
		to = (TO_OWN + (n - LIST_OWN));
	}
	else if ((n < 0) || ((PLACES[n - LIST_PLACES].mode < 0) && (PLACES[n - LIST_PLACES].freq != rec.freq)))
	{
		to = TO_TYPED;
		if (set.freq != rec.freq)
		{
			set.freq = rec.freq;
			set.tone = CODEPLUG_CSS_TONE_NONE;
			setChanged = true;
		}
	}
	else if (PLACES[n - LIST_PLACES].mode < 0)
	{
		to = ((rec.freq < 30000000u) ? TO_2M : TO_70CM);
	}
	if ((to >= 0) && (to != set.place))
	{
		set.place = (uint8_t) to;
		setChanged = true;
	}
	if (sendPlaceIsThere(set.place) == false)
	{
		set.place = TO_2M;
		setChanged = true;
	}
	view = VIEW_SEND;
	item = ITEM_PLACE;
	askBusy = false;
	memset(typed, 0, sizeof(typed));
	keyAt = ticksGetMillis();
	sendDraw();
}

static void sendDraw(void)
{
	static const char *const NAMES[TO_NUM] = { NULL, "SSTV 2m", "SSTV 70cm" };
	uint32_t f = sendFreq();
	uint32_t rx = sendListenFreq();
	uint16_t tone = sendTone();
	char buf[27];

	displayThemeResetToDefault();
	displayClearBuf();
	menuDisplayTitle(LANG7("Resmi g\366nder", "Send picture", "Enviar imagen", "\317\345\360\345\344\340\362\374", "Bild senden", "Envoyer l'image", "Enviar imagem", "Nadaj obraz", "Invia immagine"));
	for (int i = 0; i < ITEM_NUM; i++)
	{
		const char *label = "";
		int y = (16 + (i * 12));
		bool on = (i == item);

		buf[0] = 0;
		switch (i)
		{
			case ITEM_PLACE:
				label = LANG7("Nereye", "Where", "D\363nde", "\312\363\344\340", "Wohin", "O\371", "Onde", "Dok\204d", "Dove");
				if (set.place == TO_CHANNEL)
				{
					listName(LIST_CHANNEL, buf, sizeof(buf));
				}
				else if (set.place == TO_TYPED)
				{
					snprintf(buf, sizeof(buf), "%s", LANG7("Elle girilen", "Typed in", "A mano", "\302\360\363\367\355\363\376", "Von Hand", "Saisie", "Manual", "R\206cznie", "Manuale"));
				}
				else if (set.place >= TO_OWN)
				{
					listName((LIST_OWN + (set.place - TO_OWN)), buf, sizeof(buf));
				}
				else
				{
					snprintf(buf, sizeof(buf), "%s", NAMES[set.place]);
				}
				break;

			case ITEM_FREQ:
				label = "TX MHz";
				if (typed[0] != 0)
				{
					sstvFreqText(buf, sizeof(buf));
				}
				else
				{
					snprintf(buf, sizeof(buf), "%u.%04u", (unsigned) (f / 100000u), (unsigned) ((f % 100000u) / 10u));
				}
				break;

			case ITEM_TONE:
			{
				CodeplugCSSTypes_t type = codeplugGetCSSType(tone);

				label = LANG7("TX tonu", "TX tone", "Tono TX", "\322\356\355 TX", "TX-Ton", "Tonalit\351 TX", "Tom TX", "Ton TX", "Tono TX");
				if (type == CSS_TYPE_CTCSS)
				{
					snprintf(buf, sizeof(buf), "%u.%u Hz", (unsigned) (tone / 10u), (unsigned) (tone % 10u));
				}
				else if ((type & CSS_TYPE_DCS) != 0)
				{
					(void) dcsPrintf(buf, sizeof(buf), NULL, tone);
				}
				else
				{
					snprintf(buf, sizeof(buf), "%s", LANG7("Yok", "None", "No", "\315\345\362", "Keiner", "Aucun", "Nenhum", "Brak", "Nessuno"));
				}
				break;
			}

			case ITEM_MODE:
				label = LANG7("Mod", "Mode", "Modo", "\320\345\346\350\354", "Modus", "Mode", "Modo", "Tryb", "Modo");
				snprintf(buf, sizeof(buf), "%s %d s", sstvModeName(set.mode), sstvSendSeconds(set.mode));
				break;

			case ITEM_POWER:
				label = LANG7("G\374\347", "Power", "Potencia", "\314\356\371\355\356\361\362\374", "Leistung", "Puissance", "Pot\352ncia", "Moc", "Potenza");
				if (set.power == 0u)
				{
					snprintf(buf, sizeof(buf), "%s", LANG7("Telsizin ayar\223", "As the radio", "Como la radio", "\312\340\352 \342 \360\340\366\350\350", "Wie das Ger\344t", "Comme la radio", "Como o r\341dio", "Jak radio", "Come la radio"));
				}
				else
				{
					snprintf(buf, sizeof(buf), "%s%s", getPowerLevel((uint8_t) (set.power - 1u)), getPowerLevelUnit((uint8_t) (set.power - 1u)));
				}
				break;

			default:
				label = LANG7("Ses seviyesi", "Sound level", "Nivel", "\323\360\356\342\345\355\374", "Pegel", "Niveau", "N\355vel", "Poziom", "Livello");
				snprintf(buf, sizeof(buf), "%u/%u", (unsigned) set.level, SEND_LEVELS);
				break;
		}
		if (on)
		{
			fillBox(2, (y - 2), 156, 12, 0x1C3E78U);
		}
		sstvText(6, y, label, FONT_SIZE_1_BOLD, TEXT_ALIGN_LEFT, (on ? 0xFFFFFFU : 0xFF7FB0U), (on ? 0xFFFFFFU : 0x9A1050U));
		sstvText((int16_t) (154 - ((int) strlen(buf) * 6)), y, buf, FONT_SIZE_1_BOLD, TEXT_ALIGN_LEFT, (on ? 0xFFD84AU : 0xC8D2E6U), (on ? 0xFFD84AU : 0x203050U));
	}
	if (askBusy)
	{
		sstvText(0, SCR_SEL(94, 90), LANG7("Frekans dolu", "Frequency in use", "Frecuencia ocupada", "\327\340\361\362\356\362\340 \347\340\355\377\362\340", "Frequenz belegt", "Fr\351quence occup\351e", "Frequ\352ncia ocupada", "Cz\206stotl. zaj\206ta", "Frequenza occupata"), FONT_SIZE_1_BOLD, TEXT_ALIGN_CENTER, 0xFF7070U, 0xA01010U);
		sstvText(0, SCR_SEL(106, 101), LANG7("Ye\226il: yine de g\366nder", "Green: send all the same", "Verde: enviar igual", "\307\345\353\270\355\340\377: \342\361\270 \360\340\342\355\356", "Gr\374n: trotzdem senden", "Vert : envoyer quand m\352me", "Verde: enviar mesmo assim", "Zielony: nadaj mimo to", "Verde: invia comunque"), FONT_SIZE_1, TEXT_ALIGN_CENTER, 0xFFD84AU, 0x7A4A00U);
		sstvText(0, SCR_SEL(117, 111), LANG7("K\223rm\223z\223: vazge\347", "Red: no", "Rojo: no", "\312\360\340\361\355\340\377: \355\345\362", "Rot: nein", "Rouge : non", "Vermelho: n\343o", "Czerwony: nie", "Rosso: no"), FONT_SIZE_1, TEXT_ALIGN_CENTER, 0x9AA6BDU, 0x404858U);
	}
	else
	{
		if (notice != NULL)
		{
			sstvText(0, SCR_SEL(94, 90), notice, FONT_SIZE_1, TEXT_ALIGN_CENTER, 0xFF7070U, 0xA01010U);
		}
		else if (rx != f)
		{
			snprintf(buf, sizeof(buf), "RX %u.%04u", (unsigned) (rx / 100000u), (unsigned) ((rx % 100000u) / 10u));
			sstvText(0, SCR_SEL(94, 90), buf, FONT_SIZE_1, TEXT_ALIGN_CENTER, 0x7FE3FFU, 0x0B4A70U);
		}
		sstvText(0, SCR_SEL(106, 101), LANG7("Ye\226il: G\326NDER", "Green: SEND", "Verde: ENVIAR", "\307\345\353\270\355\340\377: \317\305\320\305\304\300\322\334", "Gr\374n: SENDEN", "Vert : ENVOYER", "Verde: ENVIAR", "Zielony: NADAJ", "Verde: INVIA"), FONT_SIZE_1_BOLD, TEXT_ALIGN_CENTER, 0xFFD84AU, 0x7A4A00U);
		sstvText(0, SCR_SEL(117, 111), LANG7("D\374\230me: de\230i\226tir 0-9: frek.", "Knob: change  0-9: freq.", "Mando: cambiar 0-9: frec.", "\320\363\367\352\340: \342\373\341\356\360 0-9: \367\340\361\362\356\362\340", "Knopf: \344ndern 0-9: Freq.", "Bouton: changer 0-9: fr\351q", "Bot\343o: mudar  0-9: freq.", "Pokr\206t\210o: zmie\213 0-9: MHz", "Manopola: cambia 0-9: MHz"), FONT_SIZE_1, TEXT_ALIGN_CENTER, 0x9AA6BDU, 0x404858U);
	}
	displayRender();
	drawnAt = ticksGetMillis();
}

static void sendRow(int row, int high, uint8_t *rgb)
{
	(void) sstvGalleryRow(selected, row, SSTV_SEND_WIDTH, high, rgb);
}

// The interrupt's
static int16_t sendSample(void)
{
	static const uint16_t PART[SEND_LEVEL_FIRST] = { 91, 128, 181, 256 };  // of 256: below the lowest gain of the C6000

	return (int16_t) (((int) sstvSendSample() * PART[(set.level < SEND_LEVEL_FIRST) ? (set.level - 1u) : (SEND_LEVEL_FIRST - 1u)]) / 256);
}

static uint8_t sendGain(void)
{
	return (uint8_t) ((set.level > SEND_LEVEL_FIRST) ? (set.level - SEND_LEVEL_FIRST) : 0u);
}

static bool sendOnSatellite(uint32_t freq)
{
	for (int i = 0; i < NUM_PLACES; i++)
	{
		uint32_t away = ((PLACES[i].freq > freq) ? (PLACES[i].freq - freq) : (freq - PLACES[i].freq));

		if ((PLACES[i].mode >= 0) && (away <= NEAR_ENOUGH))
		{
			return true;
		}
	}
	return false;
}

static void sendRefuse(const char *why)
{
	sstvNotice(why);
	soundSetMelody(MELODY_ERROR_BEEP);
}

static void sendLine(void)
{
	char buf[27];

	displayClearRows(0, 1, false);
	snprintf(buf, sizeof(buf), "TX %d%%  %d s", sstvSendPercent(), sstvSendSecondsLeft());
	sstvText(1, 0, buf, FONT_SIZE_1, TEXT_ALIGN_LEFT, 0xFF7070U, 0xA01010U);
	snprintf(buf, sizeof(buf), "%s", LANG7("K\223rm\223z\223:dur", "Red:stop", "Rojo:parar", "\312\360.:\361\362\356\357", "Rot:Stopp", "Rouge:stop", "Verm.:parar", "Czerw:stop", "Rosso:stop"));
	sstvText((int16_t) (DISPLAY_SIZE_X - 1 - ((int) strlen(buf) * 6)), 0, buf, FONT_SIZE_1, TEXT_ALIGN_LEFT, 0xFFD84AU, 0x7A4A00U);
	displayRenderRows(0, 1);
	sendDrawnAt = ticksGetMillis();
}

static void sendStart(bool evenBusy)
{
	uint32_t f = sendFreq();
	uint32_t rx = sendListenFreq();
	bool wide = ((set.place == TO_CHANNEL) && (currentChannelData->chMode == RADIO_MODE_ANALOG)) ? (codeplugChannelGetFlag(currentChannelData, CHANNEL_FLAG_BW_25K) != 0) : false;   // narrow is heard by every receiver

	askBusy = false;
	if (listening == false)
	{
		sendRefuse(LANG7("Bir an...", "One moment", "Un momento", "\314\350\355\363\362\363...", "Moment...", "Un instant", "Um momento", "Chwila...", "Un attimo"));
		return;
	}
	switch (aprsAutoBlocked())
	{
		case APRS_AUTO_BLOCK_CABLE:
			sendRefuse(LANG7("USB kablosu tak\223l\223", "The USB cable is in", "Cable USB conectado", "\317\356\344\352\353\376\367\270\355 \352\340\341\345\353\374 USB", "USB-Kabel steckt", "C\342ble USB branch\351", "Cabo USB ligado", "Kabel USB pod\210\204czony", "Cavo USB collegato"));
			return;

		case APRS_AUTO_BLOCK_HOTSPOT:
			sendRefuse(LANG7("Hotspot modunda olmaz", "Not as a hotspot", "No en modo hotspot", "\315\345 \342 \360\345\346\350\354\345 \365\356\362\361\357\356\362\340", "Nicht als Hotspot", "Pas en mode hotspot", "N\343o em modo hotspot", "Nie w trybie hotspot", "Non in modo hotspot"));
			return;

		default:
			break;
	}
	if (sendOnSatellite(f))
	{
		sendRefuse(LANG7("Uydu frekans\223: g\366nderilmez", "A satellite's: not here", "Es de un sat\351lite", "\327\340\361\362\356\362\340 \361\357\363\362\355\350\352\340", "Satellitenfrequenz", "Fr\351quence de satellite", "\311 de um sat\351lite", "Cz\206stotliwo\215\202 satelity", "Frequenza di satellite"));
		return;
	}
	if ((sstvFreqOk(f) == false) || (sstvFreqOk(rx) == false) || (trxCheckFrequencyInAmateurBand(f) == false) ||
			((set.place == TO_CHANNEL) && (codeplugChannelGetFlag(currentChannelData, CHANNEL_FLAG_RX_ONLY) != 0)))
	{
		sendRefuse(LANG7("Burada g\366nderme kapal\223", "No transmitting here", "Aqu\355 no se transmite", "\307\344\345\361\374 \357\345\360\345\344\340\367\340 \347\340\352\360\373\362\340", "Hier kein Senden", "\311mission interdite ici", "Aqui n\343o se transmite", "Tu nie wolno nadawa\202", "Qui non si trasmette"));
		return;
	}
	if ((buttonsRead() & BUTTON_PTT) != 0)
	{
		return;
	}

	// What was being received ends here
	if (sstvGallerySaving())
	{
		sstvKeep();
		if (view != VIEW_SEND)
		{
			return;
		}
	}
	notice = NULL;
	if (aprsToolBusy(rx, f, wide) && (evenBusy == false))
	{
		askBusy = true;
		sstvTune(rec.freq, true);
		sendDraw();
		return;
	}
	sendKeepSettings();
	sstvClose();
	pictureShown = false;
	shownPage = -1;
	keyAt = ticksGetMillis();
	galleryOne();                      // the picture stays on the screen

	sstvSendBegin(modeArenaMem, set.mode, (((rx != f) || (sendTone() != CODEPLUG_CSS_TONE_NONE)) ? SEND_LEAD_RPT_MS : SEND_LEAD_MS), sendRow);
	sstvSendTick();
	sending = true;
	linkPlay(sendSample, sendGain());
	aprsToolTransmit(sendTone(), set.power);
	sendLine();
}

// Off the air at once, and listening again
static void sendStop(void)
{
	if (sending == false)
	{
		return;
	}
	sending = false;
	aprsToolReceive();
	linkPlay(NULL, 0);
	aprsToolTune(rec.freq + (uint32_t) follow.shift);
	sstvOpen(modeArenaMem, SSTV_ROWS, sstvRow);
	sstvRestart(chosen);
	picturesSeen = 0;
}

static void sendTick(uiEvent_t *ev)
{
	bool stop = (ev->hasEvent && (((ev->events & KEY_EVENT) && (KEYCHECK_SHORTUP(ev->keys, KEY_RED) || KEYCHECK_SHORTUP(ev->keys, KEY_GREEN))) ||
			((ev->buttons & BUTTON_PTT) != 0)));

	sstvSendTick();
	if (stop || sstvSendFinished() || sstvSendBroken() || (trxTransmissionEnabled == false))
	{
		bool done = (sstvSendFinished() && (stop == false));

		sendStop();
		sstvNotice(done ? LANG7("Resim g\366nderildi", "Picture sent", "Imagen enviada", "\317\345\360\345\344\340\355\356", "Bild gesendet", "Image envoy\351e", "Imagem enviada", "Obraz nadany", "Immagine inviata") : LANG7("G\366nderme kesildi", "Sending stopped", "Env\355o cortado", "\317\345\360\345\344\340\367\340 \357\360\345\360\342\340\355\340", "Senden abgebrochen", "Envoi interrompu", "Envio interrompido", "Nadawanie przerwane", "Invio interrotto"));
		soundSetMelody(done ? MELODY_ACK_BEEP : MELODY_NACK_BEEP);
		keyAt = ticksGetMillis();
		sendDraw();
		return;
	}
	if ((ticksGetMillis() - sendDrawnAt) >= 500u)
	{
		sendLine();
	}
}

static void sendChange(int by)
{
	switch (item)
	{
		case ITEM_PLACE:
			do
			{
				set.place = (uint8_t) ((set.place + TO_NUM + by) % TO_NUM);
			} while (sendPlaceIsThere(set.place) == false);
			setChanged = true;
			break;

		case ITEM_FREQ:
		{
			uint32_t f = (sendFreq() + (uint32_t) (by * (int) SSTV_KNOB_STEP));

			if (sstvFreqOk(f))
			{
				sendSet(f, sendTone());
			}
			break;
		}

		case ITEM_TONE:
		{
			uint16_t tone = sendTone();
			CodeplugCSSTypes_t type = codeplugGetCSSType(tone);
			uint8_t index = cssGetToneIndex(tone, type);

			if (by > 0)
			{
				cssIncrement(&tone, &index, 1, &type, false, false);
			}
			else
			{
				cssDecrement(&tone, &index, 1, &type, false, false);
			}
			if (tone != sendTone())
			{
				sendSet(sendFreq(), tone);
			}
			break;
		}

		case ITEM_MODE:
			do
			{
				set.mode = (uint8_t) ((set.mode + SSTV_NUM_MODES + by) % SSTV_NUM_MODES);
			} while (sstvSendModeOk(set.mode) == false);
			setChanged = true;
			break;

		case ITEM_POWER:
			set.power = (uint8_t) ((set.power + (SEND_POWERS + 1u) + (uint32_t) by) % (SEND_POWERS + 1u));
			setChanged = true;
			break;

		default:
			set.level = (uint8_t) ((((set.level - 1u) + SEND_LEVELS + (uint32_t) by) % SEND_LEVELS) + 1u);
			setChanged = true;
			break;
	}
}

static void sendTypedDone(void)
{
	uint32_t f = typedFreq();

	if (sstvFreqOk(f))
	{
		sendSet(f, sendTone());
	}
	else
	{
		soundSetMelody(MELODY_ERROR_BEEP);
	}
}

static void sendKeys(uiEvent_t *ev)
{
	bool up = (KEYCHECK_PRESS(ev->keys, KEY_RIGHT) || KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_INCREMENT));
	bool down = (KEYCHECK_PRESS(ev->keys, KEY_LEFT) || KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_DECREMENT));
	size_t n = strlen(typed);

	if (askBusy)
	{
		if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN))
		{
			sendStart(true);
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
		{
			askBusy = false;
		}
		else
		{
			return;
		}
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
	{
		if (n == 0u)
		{
			notice = NULL;
			sendKeepSettings();
			view = VIEW_ONE;
			shownPage = -1;
			keyAt = ticksGetMillis();
			galleryDraw();
			return;
		}
		memset(typed, 0, sizeof(typed));
	}
	else if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN))
	{
		if (n != 0u)
		{
			sendTypedDone();
		}
		else if ((ticksGetMillis() - keyAt) >= 700u)   // not by the press that opened the page, pressed twice
		{
			sendStart(false);
		}
	}
	else if (KEYCHECK_SHORTUP_NUMBER(ev->keys))
	{
		item = ITEM_FREQ;
		notice = NULL;
		typed[n] = (char) ev->keys.key;
		typed[n + 1u] = 0;
		if ((n + 1u) >= SSTV_DIGITS)
		{
			sendTypedDone();
		}
	}
	else if (down && (n != 0u))
	{
		typed[n - 1u] = 0;
	}
	else if (n != 0u)
	{
		return;
	}
	else if (up || down)
	{
		notice = NULL;
		sendChange(up ? 1 : -1);
	}
	else if (KEYCHECK_PRESS(ev->keys, KEY_UP))
	{
		item = ((item + ITEM_NUM - 1) % ITEM_NUM);
	}
	else if (KEYCHECK_PRESS(ev->keys, KEY_DOWN))
	{
		item = ((item + 1) % ITEM_NUM);
	}
	else
	{
		return;
	}
	if (sending == false)
	{
		sstvDraw();
	}
}

static void sstvExit(void *data)
{
	(void) data;
	sendStop();
	sendKeepSettings();
	if (sstvGallerySaving())
	{
		(void) sstvGalleryEnd();
	}
	sstvClose();
	if (listening)
	{
		modeArenaRelease(MODE_ARENA_SSTV);
		listening = false;
	}
	aprsToolBack();
	if (rec.freq != savedFreq)
	{
		rec.magic = SSTV_MAGIC;
		rec.check = ~rec.freq;
		(void) EEPROM_Write(SSTV_ADDRESS, (uint8_t *) &rec, sizeof(rec));
	}
}

menuStatus_t menuSstv(uiEvent_t *ev, bool isFirstRun)
{
	if (isFirstRun)
	{
		if ((EEPROM_Read(SSTV_ADDRESS, (uint8_t *) &rec, sizeof(rec)) == false) || (rec.magic != SSTV_MAGIC) || (rec.check != ~rec.freq) ||
				(sstvFreqOk(rec.freq) == false))
		{
			rec.freq = PLACES[0].freq;
		}
		savedFreq = rec.freq;
		ownLoad();
		sendLoad();
		sending = false;
		askBusy = false;
		memset(typed, 0, sizeof(typed));
		chosen = SSTV_AUTO;
		listening = false;
		pictureShown = false;
		view = VIEW_LIVE;
		selected = 0;
		asking = false;
		notice = NULL;
		keypadAlphaEnable = false;
		sstvGalleryLoad();
		menuSystemRegisterExitCallback(sstvExit, NULL);
		sstvTune(rec.freq, false);
		sstvPage();
		return MENU_STATUS_SUCCESS;
	}

	if (sending)
	{
		sendTick(ev);
		return MENU_STATUS_SUCCESS;
	}
	if (listening == false)
	{
		// A digital mode or a recording may still be giving it back
		if (modeArenaAcquire(MODE_ARENA_SSTV))
		{
			listening = true;
			sstvOpen(modeArenaMem, SSTV_ROWS, sstvRow);
			sstvRestart(chosen);
			picturesSeen = 0;
		}
	}
	else
	{
		sstvTick();
		followTick();
		if (sstvPictures() != picturesSeen)
		{
			sstvStarted();
		}
		if (sstvGallerySaving() && (sstvMode() < 0))
		{
			sstvKeep();
		}
	}
	if ((notice != NULL) && ((ticksGetMillis() - noticeAt) >= SSTV_NOTICE_MS))
	{
		notice = NULL;
	}

	if (ev->hasEvent && (ev->events & FUNCTION_EVENT) && (ev->function == FUNC_REDRAW))
	{
		displayRender();
		return MENU_STATUS_SUCCESS;
	}

	if ((view != VIEW_LIVE) && ev->hasEvent && (ev->events & KEY_EVENT))
	{
		(view == VIEW_LIST) ? listKeys(ev) : ((view == VIEW_SEND) ? sendKeys(ev) : galleryKeys(ev));
	}
	else if (ev->hasEvent && (ev->events & KEY_EVENT))
	{
		bool up = (KEYCHECK_PRESS(ev->keys, KEY_RIGHT) || KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_INCREMENT));
		bool down = (KEYCHECK_PRESS(ev->keys, KEY_LEFT) || KEYCHECK_SHORTUP(ev->keys, KEY_ROTARY_DECREMENT));
		size_t n = strlen(typed);

		if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
		{
			if (n == 0u)
			{
				menuSystemPopPreviousMenu();
				return MENU_STATUS_SUCCESS;
			}
			memset(typed, 0, sizeof(typed));
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN))
		{
			if (n != 0u)
			{
				sstvTypedDone();
			}
			else if (follow.on)
			{
				followByHand();
			}
			else if (follow.satellite >= 0)
			{
				sstvTune(listFreq(listFind()), false); // the picture goes on
			}
		}
		else if (KEYCHECK_SHORTUP_NUMBER(ev->keys))
		{
			typed[n] = (char) ev->keys.key;
			typed[n + 1u] = 0;
			if ((n + 1u) >= SSTV_DIGITS)
			{
				sstvTypedDone();
			}
		}
		else if (down && (n != 0u))
		{
			typed[n - 1u] = 0;
		}
		else if ((up || down) && (n == 0u))
		{
			uint32_t freq;

			if (follow.on)
			{
				followByHand();
			}
			freq = (up ? (rec.freq + SSTV_KNOB_STEP) : (rec.freq - SSTV_KNOB_STEP));
			if (sstvFreqOk(freq))
			{
				sstvTune(freq, false);  // the picture goes on
				follow.on = false;      // also when the knob comes to the satellite's own frequency
			}
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_STAR) && (n == 0u))
		{
			view = VIEW_GALLERY;
			shownPage = -1;
			notice = NULL;
			keyAt = ticksGetMillis();
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_HASH) && (n == 0u))
		{
			listAt = listFind();
			listAt = ((listAt < 0) ? LIST_PLACES : listAt);
			view = VIEW_LIST;
			notice = NULL;
		}
		else if (KEYCHECK_PRESS(ev->keys, KEY_UP) || KEYCHECK_PRESS(ev->keys, KEY_DOWN))
		{
			if (pictureShown == false)      // over a picture the first press only goes back to the page
			{
				chosen += (KEYCHECK_PRESS(ev->keys, KEY_UP) ? -1 : 1);
				chosen = ((chosen < SSTV_AUTO) ? (SSTV_NUM_MODES - 1) : ((chosen >= SSTV_NUM_MODES) ? SSTV_AUTO : chosen));
			}
			if (listening)
			{
				sstvRestart(chosen);
			}
			pictureShown = false;
		}
		else
		{
			return MENU_STATUS_SUCCESS;
		}
		sstvDraw();
	}
	else if ((ticksGetMillis() - drawnAt) >= 1000u)
	{
		sstvDraw();
	}
	return MENU_STATUS_SUCCESS;
}
