/*
 * Copyright (C) 2026 TA8BMO
 * Changed 2026-12-28 by Thomas Baehler (github.com/tbaehler): TYT MD-2017 build
 *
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
 * 5. The conditions of LICENSE-TA8BMO.txt also apply (SPDX-License-Identifier: LicenseRef-TA8BMO-1.0). Among them: every firmware with
 *    this code, or a part of it, shows "Based on TA8BMO All Mode - github.com/TA8BMO/OpenGD77-TA8BMO" on its Credits screen, and
 *    the source code of changed versions is published under the same license.
 *
 */

// The screens of their own in the new look: satellites, radio information, last
// heard, firmware, lock, power-off and the entry screens. Each one is drawn by the
// file it belongs to, which also keeps the keys, the timers and the voice prompts.

#include <math.h>
#include "user_interface/uiModern.h"
#include "interfaces/batteryAndPowerManagement.h"

static const float BATTERY_CRITICAL_VOLTAGE = 66.7f; // as in menuRadioInfos.c
static const int TEMPERATURE_CRITICAL = 500;         // 50 degrees C, the same

// ---------------------------------------------------------------------------
// Small things the screens below share
// ---------------------------------------------------------------------------
UM_CODE static void umLabel(int x, int y, const char *label, const char *value, uint32_t c)
{
	umText(x, y, label, FONT_SIZE_1, UM_DIM);
	umText(x, (y + 9), value, FONT_SIZE_3, c);
}

UM_CODE static time_t_custom umLocalTime(time_t_custom utc)
{
	return (utc + ((nonVolatileSettings.timezone & 0x80) ? (((nonVolatileSettings.timezone & 0x7F) - 64) * (15 * 60)) : 0));
}

UM_CODE static void umClock(char *buf, size_t len, time_t_custom utc) // "14:42", local if the time zone is set
{
	time_t_custom t = umLocalTime(utc);
	struct tm tm;

	gmtime_r_Custom(&t, &tm);
	snprintf(buf, len, "%02d:%02d", tm.tm_hour, tm.tm_min);
}

UM_CODE static void umSpan(char *buf, size_t len, uint32_t secs) // "04:12" or "3:04:12"
{
	if (secs >= 3600)
	{
		snprintf(buf, len, "%u:%02u:%02u", (unsigned) (secs / 3600), (unsigned) ((secs / 60) % 60), (unsigned) (secs % 60));
	}
	else
	{
		snprintf(buf, len, "%02u:%02u", (unsigned) (secs / 60), (unsigned) (secs % 60));
	}
}

// ---------------------------------------------------------------------------
// Satellites
// ---------------------------------------------------------------------------
UM_CODE static uint32_t umElevationColour(int elevation)
{
	return ((elevation >= 50) ? UM_GREEN : ((elevation >= 20) ? UM_AMBER : UM_DIM));
}

UM_CODE static void umSatName(char *buf, size_t len, const satelliteData_t *sat)
{
	snprintf(buf, len, "%.8s", sat->name);
}

UM_CODE void umSatNoData(void)
{
	umHead(currentLanguage->satellite, NULL);
	umDot(80, 42, 22, UM_LINE);
	umIcon(UM_ICON_SAT, 65, 27, 2, 0x5A6880U);
	umCentre(80, 72, UM_T("Uydu verisi yok", "No satellite data", "Sin datos sat.", "\xcd""\xe5""\xf2"" \xe4""\xe0""\xed""\xed""\xfb""\xf5"" \xf1""\xef""\xf3""\xf2""\xed""\xe8""\xea""\xee""\xe2""", "Keine Sat-Daten", "Pas de donn\xe9""es", "Sem dados sat.", "Brak danych sat.", "Nessun dato sat."), FONT_SIZE_3, UM_WHITE);
	umCentre(80, 93, UM_T("Bilgisayar program\223ndan", "Load the satellites", "Carga los sat\xe9""lites", "\xc7""\xe0""\xe3""\xf0""\xf3""\xe7""\xe8""\xf2""\xe5"" \xf1""\xef""\xf3""\xf2""\xed""\xe8""\xea""\xe8""", "Satelliten laden", "Charger les satellites", "Carregue os sat\xe9""lites", "Wgraj satelity", "Carica i satelliti"), FONT_SIZE_1, UM_GREY);
	umCentre(80, 104, UM_T("uydu bilgisi y\374kle", "with the PC program", "con el programa de PC", "\xf7""\xe5""\xf0""\xe5""\xe7"" \xef""\xf0""\xee""\xe3""\xf0""\xe0""\xec""\xec""\xf3"" \xcf""\xca""", "mit dem PC-Programm", "avec le logiciel PC", "pelo programa de PC", "programem na PC", "con il programma PC"), FONT_SIZE_1, UM_GREY);
	displayThemeResetToDefault();
}

UM_CODE void umSatNoPass(const satelliteData_t *sat)
{
	umHead(((sat != NULL) ? sat->name : currentLanguage->satellite), NULL);
	umDot(80, 42, 22, UM_LINE);
	umIcon(UM_ICON_SAT, 65, 27, 2, 0x5A6880U);
	umCentre(80, 72, UM_T("Ge\347i\226 yok", "No pass", "Sin paso", "\xcd""\xe5""\xf2"" \xef""\xf0""\xee""\xeb""\xb8""\xf2""\xe0""", "Kein \xdc""berflug", "Pas de passage", "Sem passagem", "Brak przelotu", "Nessun passaggio"), FONT_SIZE_3, UM_WHITE);
	umCentre(80, 93, UM_T("Yak\223nda buradan ge\347miyor", "None over here soon", "Sin pasos pr\xf3""ximos", "\xd1""\xea""\xee""\xf0""\xee"" \xef""\xf0""\xee""\xeb""\xb8""\xf2""\xee""\xe2"" \xed""\xe5""\xf2""", "Bald kein \xdc""berflug", "Aucun passage proche", "Sem passagem pr\xf3""xima", "Brak w najbli\222szym czasie", "Nessuno a breve"), FONT_SIZE_1, UM_GREY);
	displayThemeResetToDefault();
}

UM_CODE void umSatPredicting(int done, int total)
{
	char buf[24];
	int w = ((132 * done) / ((total > 0) ? total : 1));

	umHead(currentLanguage->satellite, NULL);
	umDot(80, 44, 22, umMix(UM_PINK, UM_BG, 4));
	umIcon(UM_ICON_SAT, 65, 29, 2, UM_PINK);
	umCentre(80, 74, UM_T("Hesaplan\223yor", "Predicting", "Calculando", "\xd0""\xe0""\xf1""\xf7""\xb8""\xf2""", "Berechnung", "Calcul en cours", "Calculando", "Obliczanie", "Calcolo"), FONT_SIZE_3, UM_WHITE);
	umRound(14, 95, 132, 9, UM_LINE);
	if (w >= 4)
	{
		umRound(14, 95, w, 9, UM_PINK);
	}
	snprintf(buf, sizeof(buf), UM_T("%d / %d uydu", "%d / %d satellites", "%d / %d sat\xe9""lites", "%d / %d \xf1""\xef""\xf3""\xf2""\xed""\xe8""\xea""\xee""\xe2""", "%d / %d Satelliten", "%d / %d satellites", "%d / %d sat\xe9""lites", "%d / %d satelit\363w", "%d / %d satelliti"), done, total);
	umCentre(80, 111, buf, FONT_SIZE_1, UM_GREY);
	displayThemeResetToDefault();
}

UM_CODE void umSatListStart(int passes)
{
	char buf[24];

	snprintf(buf, sizeof(buf), UM_T("%d ge\347i\226%s", "%d passes%s", "%d pasos%s", "%d \xef""\xf0""\xee""\xeb""\xb8""\xf2""\xee""\xe2""%s", "%d \xdc""berfl\xfc""ge%s", "%d passages%s", "%d passagens%s", "Przeloty: %d%s", "%d passaggi%s"), passes, ((nonVolatileSettings.timezone & 0x80) ? "" : " UTC"));
	umHead(currentLanguage->satellite, buf);
	displayThemeResetToDefault();
}

UM_CODE void umSatListRow(int row, satelliteData_t *sat, int passNumber, bool visible)
{
	const satellitePass_t *pass = &sat->predictions.passes[passNumber];
	int elevation = satelliteGetMaximumElevation(sat, passNumber);
	int y = (SCR_SEL(38, 39) + (row * SCR_SEL(18, 16)));
	char name[12];
	char when[12];
	char buf[24];

	umSatName(name, sizeof(name), sat);
	umClock(when, sizeof(when), pass->satelliteAOS);
	snprintf(buf, sizeof(buf), "%d\260", elevation);

	if (row > 0)
	{
		umText(6, y, when, FONT_SIZE_3, 0xB4C0D4U);
		umText(54, y, name, FONT_SIZE_3, UM_TEXT);
		umRight(142, y, buf, FONT_SIZE_3, umElevationColour(elevation));
		umDot(151, (y + 8), 3, (visible ? UM_PINK : umElevationColour(elevation)));
		umFill(6, (y + SCR_SEL(17, 15)), 148, 1, UM_LINE);
	}
	else
	{
		umBox(3, 16, 154, 38, UM_PINK, umMix(UM_PINK, UM_BG, 3));
		umDot(21, 35, 14, UM_PINK);
		umIcon(UM_ICON_SAT, 14, 28, 1, UM_INK);
		umRight(152, 39, buf, FONT_SIZE_1_BOLD, umElevationColour(elevation));
		if (visible)
		{
			int32_t left = (int32_t) (pass->satelliteLOS - uiDataGlobal.dateTimeSecs);

			umTextFit(40, 19, 54, name, UM_WHITE);
			umRound(96, 20, 56, 14, UM_GREEN);
			umCentre(124, 23, UM_T("\225\224MD\224", "NOW", "AHORA", "\xd1""\xc5""\xc9""\xd7""\xc0""\xd1""", "JETZT", "MAINT.", "AGORA", "TERAZ", "ORA"), FONT_SIZE_2, UM_INK);
			snprintf(buf, sizeof(buf), UM_T("%d dk kald\223", "%d min left", "Quedan %d min", "\xce""\xf1""\xf2""\xe0""\xeb""\xee""\xf1""\xfc"" %d \xec""\xe8""\xed""", "Noch %d min", "Reste %d min", "Restam %d min", "Zosta\210o %d min", "%d min rimasti"), (int) ((left > 0) ? ((left + 30) / 60) : 0));
			umText(40, 39, buf, FONT_SIZE_1, UM_GREEN);
		}
		else
		{
			int32_t wait = (int32_t) (pass->satelliteAOS - uiDataGlobal.dateTimeSecs);

			umText(40, 19, name, FONT_SIZE_3, UM_WHITE);
			umRight(152, 19, when, FONT_SIZE_3, UM_AMBER);
			wait = ((wait > 0) ? ((wait + 59) / 60) : 0);
			if (wait >= 60)
			{
				snprintf(buf, sizeof(buf), UM_T("%d sa %d dk", "in %d h %d m", "en %d h %d m", "\xf7""\xe5""\xf0""\xe5""\xe7"" %d \xf7"" %d \xec""", "in %d h %d m", "dans %d h %d m", "em %d h %d m", "za %d h %d m", "tra %d h %d m"), (int) (wait / 60), (int) (wait % 60));
			}
			else
			{
				snprintf(buf, sizeof(buf), UM_T("%d dk sonra", "in %d min", "en %d min", "\xf7""\xe5""\xf0""\xe5""\xe7"" %d \xec""\xe8""\xed""", "in %d min", "dans %d min", "em %d min", "za %d min", "tra %d min"), (int) wait);
			}
			umText(40, 39, buf, FONT_SIZE_1, umMix(UM_PINK, UM_WHITE, 10));
		}
	}
	displayThemeResetToDefault();
}

#define UM_SKY_X 107
#define UM_SKY_Y SCR_SEL(70, 67)
#define UM_SKY_R 46

UM_CODE static void umSkyPoint(const satelliteResults_t *r, int *x, int *y)
{
	float radius = ((1.0f - (((r->elevationAsInteger > 0) ? r->elevationAsInteger : 0) / 90.0f)) * (UM_SKY_R - 1));
	float azimuth = (r->azimuthAsInteger * (3.14159265f / 180.0f));

	*x = (UM_SKY_X + (int) lroundf(sinf(azimuth) * radius));
	*y = (UM_SKY_Y - (int) lroundf(cosf(azimuth) * radius)); // north at the top
}

UM_CODE static void umSkyLetter(int x, int y, const char *s, uint32_t c)
{
	umFill((x - 4), (y - 4), 8, 9, UM_PANEL);
	umText((x - 2), (y - 3), s, FONT_SIZE_1, c);
}

// The strength meter at the right edge, drawn four times a second
UM_CODE void umSatPolarMeter(void)
{
	int h = trxGetRSSIdBm(RADIO_DEVICE_PRIMARY) - SMETER_S0;

	h = ((MIN(MAX(h, 0), (SMETER_S9 - SMETER_S0)) * (DISPLAY_SIZE_Y - 14)) / (SMETER_S9 - SMETER_S0));
	umFill(155, 14, 5, ((DISPLAY_SIZE_Y - 14) - h), 0x101A2CU);
	umFill(155, (DISPLAY_SIZE_Y - h), 5, h, UM_GREEN);
	displayThemeResetToDefault();
}

UM_CODE void umSatPolar(satelliteData_t *sat, const satelliteResults_t *now)
{
	const satellitePass_t *pass = &sat->predictions.passes[sat->predictions.selectedPassNumber];
	uint32_t t = uiDataGlobal.dateTimeSecs;
	uint32_t step = (pass->satellitePassDuration / 40);
	bool passing = ((t >= pass->satelliteAOS) && (t <= pass->satelliteLOS));
	satelliteResults_t r;
	int x;
	int y;
	int lastX = 0;
	int lastY = 0;
	char buf[24];
	char span[16];

	if (passing)
	{
		umHead(sat->name, UM_T("\226imdi ge\347iyor", "passing now", "pasando ahora", "\xf1""\xe5""\xe9""\xf7""\xe0""\xf1"" \xef""\xf0""\xee""\xeb""\xb8""\xf2""", "\xdc""berflug l\xe4""uft", "passage en cours", "passando agora", "przelatuje teraz", "passa ora"));
		snprintf(buf, sizeof(buf), "%d\260", now->azimuthAsInteger);
		umLabel(3, 20, UM_T("Y\366n", "Azimuth", "Acimut", "\xc0""\xe7""\xe8""\xec""\xf3""\xf2""", "Azimut", "Azimut", "Azimute", "Azymut", "Azimut"), buf, UM_CYAN);
		snprintf(buf, sizeof(buf), "%d\260", now->elevationAsInteger);
		umLabel(3, 55, UM_T("Y\374kseklik", "Elevation", "Elevaci\xf3""n", "\xc2""\xfb""\xf1""\xee""\xf2""\xe0""", "Elevation", "\xc9""l\xe9""vation", "Eleva\xe7""\xe3""o", "Elewacja", "Elevazione"), buf, UM_GREEN);
		umSpan(span, sizeof(span), (pass->satelliteLOS - t));
		umLabel(3, 90, UM_T("Kalan", "Left", "Queda", "\xce""\xf1""\xf2""\xe0""\xeb""\xee""\xf1""\xfc""", "Rest", "Reste", "Restam", "Zost.", "Restano"), span, UM_AMBER);
	}
	else
	{
		if (pass->satelliteAOS > t)
		{
			umSpan(span, sizeof(span), (pass->satelliteAOS - t));
			snprintf(buf, sizeof(buf), (((pass->satelliteAOS - t) >= 3600) ? "-%s" : UM_T("ge\347i\226e %s", "in %s", "en %s", "\xf7""\xe5""\xf0""\xe5""\xe7"" %s", "in %s", "dans %s", "em %s", "za %s", "tra %s")), span);
		}
		else
		{
			snprintf(buf, sizeof(buf), "%s", UM_T("ge\347ti", "over", "terminado", "\xe7""\xe0""\xe2""\xe5""\xf0""\xf8""\xb8""\xed""", "vorbei", "termin\xe9""", "fim", "koniec", "finito"));
		}
		umHead(sat->name, buf);
		umClock(buf, sizeof(buf), pass->satelliteAOS);
		umLabel(3, 20, UM_T("Ba\226lar", "Starts", "Empieza", "\xcd""\xe0""\xf7""\xe0""\xeb""\xee""", "Beginn", "D\xe9""but", "In\xed""cio", "Start", "Inizio"), buf, UM_AMBER);
		snprintf(buf, sizeof(buf), "%d\260", satelliteGetMaximumElevation(sat, sat->predictions.selectedPassNumber));
		umLabel(3, 55, UM_T("En \347ok", "Highest", "M\xe1""ximo", "\xcc""\xe0""\xea""\xf1""\xe8""\xec""\xf3""\xec""", "Maximum", "Maximum", "M\xe1""ximo", "Najwy\222ej", "Massimo"), buf, UM_GREEN);
		umSpan(span, sizeof(span), pass->satellitePassDuration);
		umLabel(3, 90, UM_T("S\374re", "Lasts", "Duraci\xf3""n", "\xc4""\xeb""\xe8""\xf2""\xe5""\xeb""\xfc""\xed""\xee""\xf1""\xf2""\xfc""", "Dauer", "Dur\xe9""e", "Dura\xe7""\xe3""o", "Trwa", "Durata"), span, UM_TEXT);
	}

	umDot(UM_SKY_X, UM_SKY_Y, UM_SKY_R, UM_PANEL);
	umRing(UM_SKY_X, UM_SKY_Y, UM_SKY_R, 0x4A78B0U);
	umRing(UM_SKY_X, UM_SKY_Y, 31, 0x27436BU);
	umRing(UM_SKY_X, UM_SKY_Y, 15, 0x27436BU);
	umFill((UM_SKY_X - UM_SKY_R), UM_SKY_Y, ((2 * UM_SKY_R) + 1), 1, 0x27436BU);
	umFill(UM_SKY_X, (UM_SKY_Y - UM_SKY_R), 1, ((2 * UM_SKY_R) + 1), 0x27436BU);
	umSkyLetter(UM_SKY_X, (UM_SKY_Y - 41), UM_T("K", "N", "N", "\xd1""", "N", "N", "N", "N", "N"), UM_AMBER);
	umSkyLetter(UM_SKY_X, (UM_SKY_Y + 41), UM_T("G", "S", "S", "\xde""", "S", "S", "S", "S", "S"), UM_GREY);
	umSkyLetter((UM_SKY_X + 41), UM_SKY_Y, UM_T("D", "E", "E", "\xc2""", "O", "E", "L", "E", "E"), UM_GREY);
	umSkyLetter((UM_SKY_X - 41), UM_SKY_Y, UM_T("B", "W", "O", "\xc7""", "W", "O", "O", "W", "O"), UM_GREY);

	// the way over the sky, the part already flown darker
	step = ((step < 30) ? 30 : step);
	for (uint32_t at = pass->satelliteAOS; ; at += step)
	{
		bool last = (at >= pass->satelliteLOS);

		at = (last ? pass->satelliteLOS : at);
		satelliteCalculateForDateTimeSecs(sat, at, &r, SATELLITE_PREDICTION_LEVEL_TIME_EL_AND_AZ);
		umSkyPoint(&r, &x, &y);
		if (at > pass->satelliteAOS)
		{
			uint32_t c = ((passing && (at <= t)) ? 0x3A5F86U : UM_CYAN);

			umLine(lastX, lastY, x, y, c);
			umLine(lastX, (lastY + 1), x, (y + 1), c);
		}
		lastX = x;
		lastY = y;
		if (last)
		{
			break;
		}
	}

	if (passing)
	{
		umSkyPoint(now, &x, &y);
		umDot(x, y, 6, 0x3A1A2AU);
	}
	else
	{
		satelliteCalculateForDateTimeSecs(sat, pass->satelliteAOS, &r, SATELLITE_PREDICTION_LEVEL_TIME_EL_AND_AZ);
		umSkyPoint(&r, &x, &y);
	}
	umDot(x, y, 4, UM_PINK);
	umDot(x, y, 2, UM_WHITE);
	displayThemeResetToDefault();
}

UM_CODE static void umSatFrequency(char *buf, size_t len, uint32_t hz)
{
	snprintf(buf, len, "%u.%05u", (unsigned) (hz / 1000000U), (unsigned) ((hz % 1000000U) / 10U));
}

UM_CODE static void umSatAzEl(const satelliteData_t *sat, const satelliteResults_t *now)
{
	char buf[24];

	snprintf(buf, sizeof(buf), "%d\260 / %d\260", now->azimuthAsInteger, now->elevationAsInteger);
	umHead(sat->name, buf);
}

// The strength meter of the working screen, drawn four times a second
UM_CODE void umSatWorkMeter(void)
{
	// S9 is the twelfth of the sixteen blocks
	int blocks = (((trxGetRSSIdBm(RADIO_DEVICE_PRIMARY) - SMETER_S0) * 12) / (SMETER_S9 - SMETER_S0));

	umText(8, SCR_SEL(112, 107), "S", FONT_SIZE_2, UM_DIM);
	for (int i = 0; i < 16; i++)
	{
		umRound((22 + (i * 8)), SCR_SEL(109, 104), 6, 13, ((i < blocks) ? ((i < 12) ? UM_GREEN : UM_AMBER) : UM_LINE));
	}
	displayThemeResetToDefault();
}

UM_CODE void umSatWork(const satelliteData_t *sat, const satelliteResults_t *now, int frequencyIndex)
{
	const char *names[3] = { UM_T("1 Ses", "1 Voice", "1 Voz", "1 \xc3""\xee""\xeb""\xee""\xf1""", "1 Sprache", "1 Voix", "1 Voz", "1 G\210os", "1 Voce"), "2 APRS", "3 CW" };
	const satellite_txRxFreqs *f = &now->freqs[frequencyIndex];
	char buf[16];

	umSatAzEl(sat, now);
	for (int i = 0; i < 3; i++)
	{
		bool used = (now->freqs[i].rxFreq != 0);

		umRound((4 + (i * 52)), 17, 48, 15, ((i == frequencyIndex) ? UM_PINK : UM_BAND));
		umCentre((28 + (i * 52)), 21, names[i], FONT_SIZE_1_BOLD, ((i == frequencyIndex) ? UM_INK : (used ? UM_GREY : 0x44506AU)));
	}

	umBox(3, 36, 154, 45, UM_GREEN, umMix(UM_GREEN, UM_BG, 2));
	umText(8, 39, UM_T("Dinleme", "Receive", "Recepci\xf3""n", "\xcf""\xf0""\xe8""\xb8""\xec""", "Empfang", "R\xe9""ception", "Recep\xe7""\xe3""o", "Odbi\363r", "Ricezione"), FONT_SIZE_1, UM_GREEN);
	if (f->rxFreq != 0)
	{
		umSatFrequency(buf, sizeof(buf), f->rxFreq);
		umCentre(80, 48, buf, FONT_SIZE_4, UM_WHITE);
	}
	else
	{
		umCentre(80, 54, UM_T("Frekans yok", "No frequency", "Sin frecuencia", "\xcd""\xe5""\xf2"" \xf7""\xe0""\xf1""\xf2""\xee""\xf2""\xfb""", "Keine Frequenz", "Pas de fr\xe9""quence", "Sem frequ\xea""ncia", "Brak cz\206st.", "Nessuna frequenza"), FONT_SIZE_3, UM_GREY);
	}

	umText(8, 87, UM_T("G\366nderme", "Transmit", "Transmisi\xf3""n", "\xcf""\xe5""\xf0""\xe5""\xe4""\xe0""\xf7""\xe0""", "Senden", "\xc9""mission", "Transmiss\xe3""o", "Nadawanie", "Trasmissione"), FONT_SIZE_1, 0xFF8A7AU);
	if ((f->rxFreq != 0) && (f->txFreq != 0))
	{
		umSatFrequency(buf, sizeof(buf), f->txFreq);
		umRight(152, 84, buf, FONT_SIZE_3, UM_TEXT);
	}
	else
	{
		umRight(152, 87, UM_T("yok", "none", "ninguna", "\xed""\xe5""\xf2""", "keine", "aucune", "nenhuma", "brak", "nessuna"), FONT_SIZE_1, UM_DIM);
	}
	umFill(6, SCR_SEL(102, 101), 148, 1, UM_LINE);
	umSatWorkMeter();
}

UM_CODE void umSatTx(const satelliteData_t *sat, const satelliteResults_t *now, uint32_t frequency, uint32_t secs)
{
	char buf[24];

	umSatAzEl(sat, now);
	umBox(3, 18, 154, 50, UM_RED, umMix(UM_RED, UM_BG, 3));
	umText(8, 22, UM_T("G\366nderiliyor", "Transmitting", "Transmitiendo", "\xcf""\xe5""\xf0""\xe5""\xe4""\xe0""\xf7""\xe0""", "Sendet", "\xc9""mission", "Transmitindo", "Nadaj\206", "In trasmissione"), FONT_SIZE_1_BOLD, 0xFF8A7AU);
	snprintf(buf, sizeof(buf), "%u.%05u", (unsigned) (frequency / 100000U), (unsigned) (frequency % 100000U));
	umCentre(80, 32, buf, FONT_SIZE_4, UM_WHITE);
	umSpan(buf, sizeof(buf), secs);
	umCentre(80, 78, buf, FONT_SIZE_4, UM_AMBER);
	umCentre(80, SCR_SEL(113, 110), UM_T("Anteni uyduya \347evir", "Aim at the satellite", "Apunta al sat\xe9""lite", "\xcd""\xe0""\xef""\xf0""\xe0""\xe2""\xfc""\xf2""\xe5"" \xed""\xe0"" \xf1""\xef""\xf3""\xf2""\xed""\xe8""\xea""", "Auf Satellit ausrichten", "Viser le satellite", "Mire no sat\xe9""lite", "Celuj w satelit\206", "Punta il satellite"), FONT_SIZE_1, UM_GREY);
	displayThemeResetToDefault();
}

// One pass as an arc over the horizon
UM_CODE void umSatPass(satelliteData_t *sat)
{
	const satellitePass_t *pass = &sat->predictions.passes[sat->predictions.selectedPassNumber];
	int elevation = satelliteGetMaximumElevation(sat, sat->predictions.selectedPassNumber);
	char buf[24];

	snprintf(buf, sizeof(buf), UM_T("ge\347i\226 %u/%u", "pass %u/%u", "paso %u/%u", "\xef""\xf0""\xee""\xeb""\xb8""\xf2"" %u/%u", "\xdc""berflug %u/%u", "passage %u/%u", "passagem %u/%u", "przelot %u/%u", "passaggio %u/%u"), (unsigned) (sat->predictions.selectedPassNumber + 1), (unsigned) sat->predictions.numPasses);
	umHead(sat->name, buf);

	for (int x = -58; x <= 58; x++)
	{
		int h = (62 - ((62 * x * x) / (58 * 58)));

		umFill((80 + x), (96 - h), 1, h, 0x10243AU);
		umFill((80 + x), (95 - h), 1, 3, UM_CYAN);
	}
	umFill(10, 96, 140, 1, 0x4A78B0U);
	for (int y = 36; y < 96; y += 6)
	{
		umFill(80, y, 1, 3, 0x35557FU);
	}
	umDot(80, 33, 5, UM_PINK);
	umDot(80, 33, 2, UM_WHITE);
	snprintf(buf, sizeof(buf), "%d\260", elevation);
	umFill(64, 50, 33, 26, 0x10243AU);
	umCentre(81, 50, buf, FONT_SIZE_3, umElevationColour(elevation));
	umCentre(81, 67, UM_T("en \347ok", "highest", "m\xe1""ximo", "\xec""\xe0""\xea""\xf1""\xe8""\xec""\xf3""\xec""", "Maximum", "maximum", "m\xe1""ximo", "najwy\222ej", "massimo"), FONT_SIZE_1, UM_GREY);

	umClock(buf, sizeof(buf), pass->satelliteAOS);
	umText(4, SCR_SEL(101, 97), buf, FONT_SIZE_3, UM_AMBER);
	umClock(buf, sizeof(buf), pass->satelliteLOS);
	umRight(156, SCR_SEL(101, 97), buf, FONT_SIZE_3, UM_AMBER);
	snprintf(buf, sizeof(buf), UM_T("%u dk %u sn", "%u m %u s", "%u m %u s", "%u \xec"" %u \xf1""", "%u m %u s", "%u m %u s", "%u m %u s", "%u m %u s", "%u m %u s"), (unsigned) (pass->satellitePassDuration / 60), (unsigned) (pass->satellitePassDuration % 60));
	umCentre(80, SCR_SEL(104, 100), buf, FONT_SIZE_1, UM_TEXT);
	umText(4, SCR_SEL(118, 112), UM_T("ba\226lar", "starts", "inicio", "\xed""\xe0""\xf7""\xe0""\xeb""\xee""", "Beginn", "d\xe9""but", "in\xed""cio", "start", "inizio"), FONT_SIZE_1, UM_DIM);
	if ((nonVolatileSettings.timezone & 0x80) == 0)
	{
		umCentre(80, SCR_SEL(118, 112), "UTC", FONT_SIZE_1, UM_DIM);
	}
	umRight(156, SCR_SEL(118, 112), UM_T("biter", "ends", "fin", "\xea""\xee""\xed""\xe5""\xf6""", "Ende", "fin", "fim", "koniec", "fine"), FONT_SIZE_1, UM_DIM);
	displayThemeResetToDefault();
}

// ---------------------------------------------------------------------------
// Radio information
// ---------------------------------------------------------------------------
UM_CODE static const char *umMonth(int m)
{
	switch (m)
	{
		case 0:  return UM_T("Ocak", "January", "Enero", "\xdf""\xed""\xe2""\xe0""\xf0""\xfc""", "Januar", "Janvier", "Janeiro", "Stycze\213", "Gennaio");
		case 1:  return UM_T("\225ubat", "February", "Febrero", "\xd4""\xe5""\xe2""\xf0""\xe0""\xeb""\xfc""", "Februar", "F\xe9""vrier", "Fevereiro", "Luty", "Febbraio");
		case 2:  return UM_T("Mart", "March", "Marzo", "\xcc""\xe0""\xf0""\xf2""", "M\xe4""rz", "Mars", "Mar\xe7""o", "Marzec", "Marzo");
		case 3:  return UM_T("Nisan", "April", "Abril", "\xc0""\xef""\xf0""\xe5""\xeb""\xfc""", "April", "Avril", "Abril", "Kwiecie\213", "Aprile");
		case 4:  return UM_T("May\223s", "May", "Mayo", "\xcc""\xe0""\xe9""", "Mai", "Mai", "Maio", "Maj", "Maggio");
		case 5:  return UM_T("Haziran", "June", "Junio", "\xc8""\xfe""\xed""\xfc""", "Juni", "Juin", "Junho", "Czerwiec", "Giugno");
		case 6:  return UM_T("Temmuz", "July", "Julio", "\xc8""\xfe""\xeb""\xfc""", "Juli", "Juillet", "Julho", "Lipiec", "Luglio");
		case 7:  return UM_T("A\230ustos", "August", "Agosto", "\xc0""\xe2""\xe3""\xf3""\xf1""\xf2""", "August", "Ao\xfb""t", "Agosto", "Sierpie\213", "Agosto");
		case 8:  return UM_T("Eyl\374l", "September", "Septiembre", "\xd1""\xe5""\xed""\xf2""\xff""\xe1""\xf0""\xfc""", "September", "Septembre", "Setembro", "Wrzesie\213", "Settembre");
		case 9:  return UM_T("Ekim", "October", "Octubre", "\xce""\xea""\xf2""\xff""\xe1""\xf0""\xfc""", "Oktober", "Octobre", "Outubro", "Pa\220dziernik", "Ottobre");
		case 10: return UM_T("Kas\223m", "November", "Noviembre", "\xcd""\xee""\xff""\xe1""\xf0""\xfc""", "November", "Novembre", "Novembro", "Listopad", "Novembre");
		default: return UM_T("Aral\223k", "December", "Diciembre", "\xc4""\xe5""\xea""\xe0""\xe1""\xf0""\xfc""", "Dezember", "D\xe9""cembre", "Dezembro", "Grudzie\213", "Dicembre");
	}
}

UM_CODE static const char *umWeekday(time_t_custom t)
{
	switch (((t / 86400U) + 4U) % 7U) // 1 January 1970 was a Thursday
	{
		case 0:  return UM_T("Pazar", "Sunday", "Domingo", "\xc2""\xee""\xf1""\xea""\xf0""\xe5""\xf1""\xe5""\xed""\xfc""\xe5""", "Sonntag", "Dimanche", "Domingo", "Niedziela", "Domenica");
		case 1:  return UM_T("Pazartesi", "Monday", "Lunes", "\xcf""\xee""\xed""\xe5""\xe4""\xe5""\xeb""\xfc""\xed""\xe8""\xea""", "Montag", "Lundi", "Segunda", "Poniedzia\210ek", "Luned\354");
		case 2:  return UM_T("Sal\223", "Tuesday", "Martes", "\xc2""\xf2""\xee""\xf0""\xed""\xe8""\xea""", "Dienstag", "Mardi", "Ter\xe7""a", "Wtorek", "Marted\354");
		case 3:  return UM_T("\307ar\226amba", "Wednesday", "Mi\xe9""rcoles", "\xd1""\xf0""\xe5""\xe4""\xe0""", "Mittwoch", "Mercredi", "Quarta", "\214roda", "Mercoled\354");
		case 4:  return UM_T("Per\226embe", "Thursday", "Jueves", "\xd7""\xe5""\xf2""\xe2""\xe5""\xf0""\xe3""", "Donnerstag", "Jeudi", "Quinta", "Czwartek", "Gioved\354");
		case 5:  return UM_T("Cuma", "Friday", "Viernes", "\xcf""\xff""\xf2""\xed""\xe8""\xf6""\xe0""", "Freitag", "Vendredi", "Sexta", "Pi\204tek", "Venerd\354");
		default: return UM_T("Cumartesi", "Saturday", "S\xe1""bado", "\xd1""\xf3""\xe1""\xe1""\xee""\xf2""\xe0""", "Samstag", "Samedi", "S\xe1""bado", "Sobota", "Sabato");
	}
}

UM_CODE static const char *umZone(void)
{
	return ((nonVolatileSettings.timezone & 0x80) ? "" : "UTC");
}

UM_CODE static void umInfoBattery(bool raw, bool blink)
{
	int percent = getBatteryPercentage();
	bool low = (averageBatteryVoltage < BATTERY_CRITICAL_VOLTAGE);
	uint32_t c = ((low || (percent < 20)) ? UM_RED : ((percent < 50) ? UM_AMBER : UM_GREEN));
	int volts;
	int mvolts;
	char buf[16];

	percent = ((percent < 0) ? 0 : ((percent > 100) ? 100 : percent));
	if (raw) // SK2 held: the voltage of this moment, not the average
	{
		volts = (int) (batteryVoltage / 10);
		mvolts = (int) (batteryVoltage - (volts * 10));
	}
	else
	{
		getBatteryVoltage(&volts, &mvolts);
	}

	umHead(currentLanguage->battery, NULL);
	umBox(14, 26, 48, 82, c, UM_BG);
	umRound(28, 20, 20, 7, c);
	for (int i = 0; i < 7; i++)
	{
		umRound(19, (97 - (i * 11)), 38, 9, (((i * 100) < (percent * 7)) && ((low == false) || blink)) ? c : 0x14302AU);
	}
	snprintf(buf, sizeof(buf), "%d%%", percent);
	umCentre(112, 30, buf, FONT_SIZE_4, UM_WHITE);
	snprintf(buf, sizeof(buf), "%d.%d V", volts, mvolts);
	umCentre(112, 66, buf, FONT_SIZE_3, UM_AMBER);
	umCentre(112, 88, (raw ? UM_T("Anl\223k \366l\347\374m", "Right now", "Ahora", "\xd1""\xe5""\xe9""\xf7""\xe0""\xf1""", "Jetzt", "Maintenant", "Agora", "Teraz", "Adesso") : (low ? UM_T("\225arj et", "Charge it", "Recargar", "\xc7""\xe0""\xf0""\xff""\xe4""\xe8""\xf2""\xe5""", "Aufladen", "Recharger", "Recarregue", "Na\210aduj", "Da caricare") : ((percent < 20) ? UM_T("Azald\223", "Low", "Baja", "\xcd""\xe8""\xe7""\xea""\xe8""\xe9""", "Niedrig", "Faible", "Baixa", "Niski", "Basso") : UM_T("Durum iyi", "Good", "Buena", "\xd5""\xee""\xf0""\xee""\xf8""\xee""", "Gut", "Bon", "Boa", "Dobry", "Buono")))),
			FONT_SIZE_1, (raw ? UM_CYAN : c));
}

UM_CODE void umInfoGraph(const int32_t *hist, int n, bool fill)
{
	const int low = CUTOFF_VOLTAGE_UPPER_HYST;
	const int span = (BATTERY_MAX_VOLTAGE - CUTOFF_VOLTAGE_UPPER_HYST);

	umHead(UM_T("Batarya Ge\347mi\226i", "Battery History", "Historial bater\xed""a", "\xc8""\xf1""\xf2""\xee""\xf0""\xe8""\xff"" \xe1""\xe0""\xf2""\xe0""\xf0""\xe5""\xe8""", "Akkuverlauf", "Historique batterie", "Hist\xf3""rico da bateria", "Historia baterii", "Storico batteria"), NULL);
	umBox(22, 18, 134, 92, 0x27436BU, UM_PANEL);
	for (int v = 70; v <= 80; v += 10)
	{
		int y = (107 - (((v - low) * 86) / span));

		for (int x = 25; x < 153; x += 6)
		{
			umFill(x, y, 3, 1, 0x35557FU);
		}
		umText(3, (y - 3), ((v == 70) ? "7V" : "8V"), FONT_SIZE_1, UM_GREY);
	}
	for (int i = 0; i < n; i++)
	{
		int v = (int) hist[i];
		int h = (((((v < low) ? low : ((v > BATTERY_MAX_VOLTAGE) ? BATTERY_MAX_VOLTAGE : v)) - low) * 86) / span);
		uint32_t c = ((v >= 74) ? UM_GREEN : ((v >= 70) ? UM_AMBER : UM_RED));

		if (fill)
		{
			umFill((37 + i), (108 - h), 1, h, umMix(c, UM_BG, 5));
		}
		umFill((37 + i), (107 - h), 1, 2, c);
	}
	displayThemeResetToDefault();
}

UM_CODE static void umInfoTemperature(bool blink)
{
	int t = getTemperature(); // tenths of a degree
	bool hot = (t > TEMPERATURE_CRITICAL);
	uint32_t c = (hot ? UM_RED : ((t < 100) ? UM_CYAN : 0xFF9F40U));
	int h = ((((t < 100) ? 0 : ((t > 700) ? 600 : (t - 100))) * 62) / 600);
	char buf[16];

	umHead(currentLanguage->temperature, NULL);
	umRound(30, 20, 18, 70, 0x3A455AU);
	umRound(32, 22, 14, 68, UM_BG);
	umDot(39, 95, 13, 0x3A455AU);
	if ((hot == false) || blink)
	{
		umDot(39, 95, 10, c);
		umFill(36, (88 - h), 7, (h + 4), c);
	}
	for (int i = 0; i < 6; i++)
	{
		umFill(51, (28 + (i * 11)), ((i & 1) ? 4 : 8), 1, UM_GREY);
	}
	snprintf(buf, sizeof(buf), "%s%d.%d", ((t < 0) ? "-" : ""), (abs(t) / 10), (abs(t) % 10));
	umCentre(108, 38, buf, FONT_SIZE_4, UM_WHITE);
	umCentre(108, 72, "\260C", FONT_SIZE_3, c);
	umCentre(108, 94, (hot ? UM_T("\307ok s\223cak", "Too hot", "Muy caliente", "\xcf""\xe5""\xf0""\xe5""\xe3""\xf0""\xe5""\xe2""", "Zu hei\xdf""", "Trop chaud", "Muito quente", "Za gor\204co", "Troppo calda") : UM_T("Normal", "Normal", "Normal", "\xcd""\xee""\xf0""\xec""\xe0""", "Normal", "Normal", "Normal", "Normalny", "Normale")), FONT_SIZE_1, (hot ? UM_RED : UM_GREEN));
}

// Whatever is being typed on a page: the time, the date, the place
UM_CODE static void umInfoEntry(const char *title, const char *typed)
{
	umHead(title, umZone());
	umBox(3, 38, 154, 42, UM_CYAN, umMix(UM_CYAN, UM_BG, 2));
	umCentre(80, ((strlen(typed) <= 9) ? 43 : 51), typed, ((strlen(typed) <= 9) ? FONT_SIZE_4 : FONT_SIZE_3), UM_WHITE);
	umFoot(UM_T("Kaydet", "Save", "Guardar", "\xd1""\xee""\xf5""\xf0""\xe0""\xed""\xe8""\xf2""\xfc""", "Speichern", "Enregistrer", "Salvar", "Zapisz", "Salva"), UM_T("Sil", "Delete", "Borrar", "\xd3""\xe4""\xe0""\xeb""\xe8""\xf2""\xfc""", "L\xf6""schen", "Supprimer", "Apagar", "Usu\213", "Cancella"));
}

UM_CODE void umInfoPage(int page, const char *typed, bool raw, bool blink)
{
	time_t_custom t = umLocalTime(uiDataGlobal.dateTimeSecs);
	struct tm tm;
	char buf[LOCATION_TEXT_BUFFER_SIZE];
	bool entry = (typed != NULL);
	int dot = page;

	gmtime_r_Custom(&t, &tm);

	switch (page)
	{
		case RADIO_INFOS_BATTERY_LEVEL:
			umInfoBattery(raw, blink);
			break;

		case RADIO_INFOS_TEMPERATURE_LEVEL:
			umInfoTemperature(blink);
			break;

		case RADIO_INFOS_CURRENT_TIME:
			if (entry)
			{
				umInfoEntry(currentLanguage->time, typed);
				break;
			}
			umHead(currentLanguage->time, umZone());
			snprintf(buf, sizeof(buf), "%02d:%02d:%02d", tm.tm_hour, tm.tm_min, tm.tm_sec);
			umCentre(80, 36, buf, FONT_SIZE_4, UM_WHITE);
			umRound(16, 76, 128, 4, UM_LINE);
			umFill(16, 77, ((128 * tm.tm_sec) / 59), 2, UM_CYAN);
			snprintf(buf, sizeof(buf), "%d %s", tm.tm_mday, umMonth(tm.tm_mon));
			umCentre(80, 88, buf, FONT_SIZE_3, UM_AMBER);
			break;

		case RADIO_INFOS_DATE:
			if (entry)
			{
				umInfoEntry(currentLanguage->date, typed);
				break;
			}
			umHead(currentLanguage->date, umZone());
			umRound(48, 18, 64, 64, UM_TEXT);
			umRound(48, 18, 64, 16, UM_RED);
			umFill(48, 28, 64, 6, UM_RED);
			umUpper(buf, sizeof(buf), umMonth(tm.tm_mon));
			umCentre(80, 23, buf, FONT_SIZE_1_BOLD, UM_WHITE);
			snprintf(buf, sizeof(buf), "%d", tm.tm_mday);
			umCentre(80, 41, buf, FONT_SIZE_4, UM_INK);
			snprintf(buf, sizeof(buf), "%s, %d", umWeekday(t), (tm.tm_year + 1900));
			umCentre(80, 88, buf, FONT_SIZE_3, UM_WHITE);
			break;

		case RADIO_INFOS_LOCATION:
		{
			char locator[8] = { 0 };
			char *lon;

			if (entry)
			{
				umInfoEntry(currentLanguage->location, typed);
				break;
			}
			umHead(currentLanguage->location, NULL);
			umDot(26, 47, 19, umMix(0xFF6A5AU, UM_BG, 4));
			umIcon(UM_ICON_PIN, 11, 32, 2, 0xFF6A5AU);
			if (nonVolatileSettings.locationLat == SETTINGS_UNITIALISED_LOCATION_LAT)
			{
				umCentre(102, 34, currentLanguage->not_set, FONT_SIZE_3, UM_WHITE);
				umCentre(80, 88, UM_T("Rakamla yaz ya da GPS a\347", "Type it, or use the GPS", "Escribe o usa GPS", "\xc2""\xe2""\xee""\xe4"" \xe8""\xeb""\xe8"" GPS", "Eingabe oder GPS", "Saisir ou GPS", "Digite ou use GPS", "Wpisz lub u\222yj GPS", "Scrivi o usa il GPS"), FONT_SIZE_1, UM_GREY);
				break;
			}
			buildLocationAndMaidenheadStrings(buf, locator, true);
			lon = strchr(buf, ' ');
			if (lon != NULL)
			{
				*lon++ = 0;
			}
			umText(54, 22, UM_T("Enlem", "Latitude", "Latitud", "\xd8""\xe8""\xf0""\xee""\xf2""\xe0""", "Breite", "Latitude", "Latitude", "Szeroko\215\202", "Latitudine"), FONT_SIZE_1, UM_DIM);
			umText(54, 31, buf, FONT_SIZE_3, UM_WHITE);
			umText(54, 52, UM_T("Boylam", "Longitude", "Longitud", "\xc4""\xee""\xeb""\xe3""\xee""\xf2""\xe0""", "L\xe4""nge", "Longitude", "Longitude", "D\210ugo\215\202", "Longitudine"), FONT_SIZE_1, UM_DIM);
			umText(54, 61, ((lon != NULL) ? lon : ""), FONT_SIZE_3, UM_WHITE);
			umBox(12, 84, 136, 25, UM_CYAN, umMix(UM_CYAN, UM_BG, 3));
			umText(19, 93, UM_T("Lokator", "Locator", "Localizador", "\xcb""\xee""\xea""\xe0""\xf2""\xee""\xf0""", "Locator", "Locator", "Localizador", "Lokator", "Locatore"), FONT_SIZE_1, UM_GREY);
			umRight(141, 89, locator, FONT_SIZE_3, UM_CYAN);
			break;
		}

		case RADIO_INFOS_TIME_ALARM:
		{
			uint32_t alarm = (uiDataGlobal.SatelliteAndAlarmData.alarmTime % 86400U);

			dot = -1;
			if (entry)
			{
				umInfoEntry(currentLanguage->alarm_time, typed);
				break;
			}
			umHead(currentLanguage->alarm_time, NULL);
			umDot(80, 47, 28, 0x3A455AU);
			umDot(80, 47, 26, umMix(UM_LILAC, UM_BG, 4));
			umIcon(UM_ICON_CLOCK, 65, 32, 2, UM_LILAC);
			snprintf(buf, sizeof(buf), "%02u:%02u:%02u", (unsigned) (alarm / 3600U), (unsigned) ((alarm / 60U) % 60U), (unsigned) (alarm % 60U));
			umCentre(80, 80, buf, FONT_SIZE_4, UM_WHITE);
			break;
		}

		case RADIO_INFOS_BATTERY_GRAPH: // umInfoGraph() has drawn it
			break;

		default:
			return; // the other pages keep what they have
	}

	if ((entry == false) && (dot >= 0))
	{
		umFill(0, (DISPLAY_SIZE_Y - 12), DISPLAY_SIZE_X, 12, UM_BG);
		umPageDots(dot, 7); // the seventh is the memory page
	}
	displayThemeResetToDefault();
}

// ---------------------------------------------------------------------------
// Last heard: the selected station on a card, the next ones under it
// ---------------------------------------------------------------------------
UM_CODE static const char *umHeardName(const LinkItem_t *item)
{
	int prio = nonVolatileSettings.contactDisplayPriority;
	bool alias = (item->talkerAlias[0] != 0);

	if ((prio == CONTACT_DISPLAY_PRIO_CC_DB_TA) || (prio == CONTACT_DISPLAY_PRIO_DB_CC_TA))
	{
		alias = (alias && (strncmp(item->contact, "ID:", 3) == 0));
	}

	return (alias ? item->talkerAlias : item->contact);
}

UM_CODE static void umHeardText(char *buf, size_t len, const LinkItem_t *item, unsigned int max)
{
	const char *s = umHeardName(item);
	size_t n = 0;

	// call sign and first name: up to the second blank, unless it is "... DMR ID:"
	for (int blanks = 0; (s[n] != 0) && (n < (len - 1)) && (n < max); n++)
	{
		if ((s[n] == ' ') && (strncmp(s, "ID:", 3) != 0) && ((++blanks == 2) || (strncmp((s + n + 1), "DMR ID", 6) == 0)))
		{
			break;
		}
		buf[n] = s[n];
	}
	buf[n] = 0;
}

UM_CODE static void umHeardAgo(char *buf, size_t len, const LinkItem_t *item, uint32_t now)
{
	uint32_t minutes = ((now - item->time) / 60000U);

	if (minutes >= 60)
	{
		snprintf(buf, len, UM_T("%usa", "%uh", "%uh", "%u\xf7""", "%uh", "%uh", "%uh", "%uh", "%uh"), (unsigned) (minutes / 60));
	}
	else
	{
		snprintf(buf, len, UM_T("%udk", "%um", "%um", "%u\xec""", "%um", "%um", "%um", "%um", "%um"), (unsigned) minutes);
	}
}

UM_CODE static void umHeardTarget(char *buf, size_t len, const LinkItem_t *item)
{
	bool isPC = ((item->talkGroupOrPcId >> 24) == PC_CALL_FLAG);

	snprintf(buf, len, "%s %u", (isPC ? currentLanguage->pc : currentLanguage->tg), (unsigned) (item->talkGroupOrPcId & 0x00FFFFFFU));
}

UM_CODE void umHeardList(const LinkItem_t *item, int index, int count, bool details)
{
	uint32_t now = ticksGetMillis();
	char buf[28];

	if ((item == NULL) || (item->id == 0) || (count <= 0))
	{
		umHead(currentLanguage->last_heard, NULL);
		umDot(80, 48, 22, UM_LINE);
		umIcon(UM_ICON_PERSON, 65, 33, 2, 0x5A6880U);
		umCentre(80, 80, currentLanguage->list_empty, FONT_SIZE_3, UM_WHITE);
		displayThemeResetToDefault();
		return;
	}

	snprintf(buf, sizeof(buf), "%d/%d", (index + 1), count);
	umHead(currentLanguage->last_heard, buf);

	umBox(3, 16, 154, 38, UM_LILAC, umMix(UM_LILAC, UM_BG, 3));
	umDot(20, 35, 13, UM_LILAC);
	umIcon(UM_ICON_PERSON, 13, 28, 1, UM_INK);
	umHeardText(buf, sizeof(buf), item, 19);
	umTextFit(39, 19, 115, buf, UM_WHITE);
	umHeardTarget(buf, sizeof(buf), item);
	umText(39, 40, buf, FONT_SIZE_1, UM_CYAN);
	if (item->receivedTS <= 1)
	{
		umText((39 + umTextWidth(buf, FONT_SIZE_1) + 6), 40, ((item->receivedTS == 0) ? "TS1" : "TS2"), FONT_SIZE_1, UM_GREEN);
	}
	umHeardAgo(buf, sizeof(buf), item, now);
	umRight(152, 40, buf, FONT_SIZE_1, UM_AMBER);

	item = item->next;
	for (int row = 0; (row < 4) && (item != NULL) && (item->id != 0); row++)
	{
		int y = (SCR_SEL(56, 55) + (row * SCR_SEL(18, 16)));

		umDot(10, (y + 8), 3, (((item->talkGroupOrPcId >> 24) == PC_CALL_FLAG) ? UM_LILAC : UM_CYAN));
		if (details) // SK2 held: who they were calling
		{
			umHeardTarget(buf, sizeof(buf), item);
		}
		else
		{
			umHeardText(buf, sizeof(buf), item, 17);
		}
		umTextFit(19, y, 100, buf, UM_SOFT);
		umHeardAgo(buf, sizeof(buf), item, now);
		umRight(154, y, buf, FONT_SIZE_3, 0xC08A3AU);
		umFill(6, (y + SCR_SEL(17, 15)), 148, 1, UM_LINE);
		item = item->next;
	}
	displayThemeResetToDefault();
}

// ---------------------------------------------------------------------------
// Firmware information
// ---------------------------------------------------------------------------
UM_CODE static void umInfoRow(int y, const char *label, const char *value, uint32_t c)
{
	char shown[24];
	int valueLen = (int) strlen(value);
	ucFont_t font = FONT_SIZE_2;
	int valueW = (valueLen * 8);
	int room;

	// The value at the right, as large as fits; the label gives way rather than
	// running under it.
	if ((8 + ((int) strlen(label) * 6) + 6 + valueW) > 152)
	{
		font = FONT_SIZE_1;
		valueW = (valueLen * 6);
	}
	room = ((152 - valueW - 6 - 8) / 6);
	snprintf(shown, sizeof(shown), "%.*s", ((room > 0) ? room : 0), label);
	umText(8, y, shown, FONT_SIZE_1, UM_DIM);
	umRight(152, (y + ((font == FONT_SIZE_1) ? 1 : 0)), value, font, c);
	umFill(8, (y + 11), 144, 1, UM_LINE);
}

UM_CODE void umFirmwareBuild(const char *built, const char *version, bool genuineCpu, int signature, int revision, int package, int flashSize)
{
	char buf[28];
	char ver[24];

	umHead(UM_T("Yaz\223l\223m Bilgisi", "Firmware", "Firmware", "\xcf""\xf0""\xee""\xf8""\xe8""\xe2""\xea""\xe0""", "Firmware", "Firmware", "Firmware", "Firmware", "Firmware"), "1/4");
	umRound(8, 17, 28, 28, UM_CYAN);
	umIcon(UM_ICON_CHIP, 14, 23, 1, UM_INK);
	umText(44, 16, "OpenGD77", FONT_SIZE_3, UM_WHITE);
	#if defined(PLATFORM_VARIANT_UV380_PLUS_10W)
	umText(44, 34, "MD-UV390 Plus 10W", FONT_SIZE_1, UM_CYAN);
#elif defined(PLATFORM_VARIANT_DM1701)
	umText(44, 34, "DM-1701", FONT_SIZE_1, UM_CYAN);
#elif defined(PLATFORM_MD2017)
	umText(44, 34, "MD-2017", FONT_SIZE_1, UM_CYAN);
#else
	umText(44, 34, "MD-UV390", FONT_SIZE_1, UM_CYAN);
#endif
	// The date alone: the time made the row run over its label
	snprintf(buf, sizeof(buf), "%s", built);
	if (strchr(buf, ' ') != NULL)
	{
		*strchr(buf, ' ') = 0;
	}
	umInfoRow(SCR_SEL(49, 48), UM_T("Derleme", "Built", "Compilado", "\xd1""\xe1""\xee""\xf0""\xea""\xe0""", "Erstellt", "Compil\xe9""", "Compilado", "Zbudowano", "Compilato"), buf, UM_AMBER);
	snprintf(ver, sizeof(ver), TA8BMO_RELEASE " %s", version);
	umInfoRow(SCR_SEL(62, 60), UM_T("S\374r\374m", "Version", "Versi\xf3""n", "\xc2""\xe5""\xf0""\xf1""\xe8""\xff""", "Version", "Version", "Vers\xe3""o", "Wersja", "Versione"), ver, UM_TEXT);
	snprintf(buf, sizeof(buf), "%s %04X", (genuineCpu ? "STM" : "TYT"), signature);
	umInfoRow(SCR_SEL(75, 72), UM_T("\224\226lemci", "CPU", "CPU", "\xd6""\xcf""", "CPU", "CPU", "CPU", "CPU", "CPU"), buf, UM_TEXT);
	snprintf(buf, sizeof(buf), "%04X / %04X", revision, package);
	umInfoRow(SCR_SEL(88, 84), UM_T("Rev/k\223l\223f", "Rev/pkg", "Rev/enc.", "\xd0""\xe5""\xe2""/\xea""\xee""\xf0""\xef"".", "Rev/Geh.", "R\xe9""v/bo\xee""t.", "Rev/enc.", "Rew/obud", "Rev/pkg"), buf, UM_TEXT);
	snprintf(buf, sizeof(buf), "%d KB", flashSize);
	umInfoRow(SCR_SEL(101, 96), UM_T("Bellek", "Flash", "Flash", "\xcf""\xe0""\xec""\xff""\xf2""\xfc""", "Flash", "Flash", "Flash", "Flash", "Flash"), buf, UM_TEXT);
	umPageDots(0, 4);
	displayThemeResetToDefault();
}

UM_CODE void umFirmwareCredits(int page, const char * const *team, int teamSize)
{
	if (page == 1) // the flag is drawn below it by the caller
	{
		umHead(currentLanguage->credits, "2/4");
		umBox(8, 17, 144, 40, UM_AMBER, umMix(UM_AMBER, UM_BG, 2));
		umCentre(80, 21, UM_T("Geli\226tiren", "Developed by", "Desarrollado por", "\xd0""\xe0""\xe7""\xf0""\xe0""\xe1""\xee""\xf2""\xf7""\xe8""\xea""", "Entwickelt von", "D\xe9""velopp\xe9"" par", "Desenvolvido por", "Autor", "Sviluppato da"), FONT_SIZE_1, UM_GREY);
		umCentre(80, 34, "TA8BMO", FONT_SIZE_3, UM_AMBER);
		umCentre(80, 61, "All Mode " TA8BMO_RELEASE, FONT_SIZE_3, UM_WHITE);
	}
	else
	{
		umHead(currentLanguage->credits, "3/4");
		umCentre(80, 18, "OpenGD77", FONT_SIZE_3, UM_AMBER);
		for (int i = 0; i < teamSize; i++)
		{
			umCentre(80, (38 + (i * 13)), team[i], FONT_SIZE_2, UM_TEXT);
		}
	}
	umPageDots(page, 4);
	displayThemeResetToDefault();
}

// ---------------------------------------------------------------------------
// Lock and power-off
// ---------------------------------------------------------------------------
UM_CODE static void umLockedPart(int x, const char *name, bool locked)
{
	uint32_t c = (locked ? UM_RED : 0x3A455AU);

	umBox(x, 80, 62, 17, c, umMix(c, UM_BG, 3));
	umCentre((x + 31), 85, name, FONT_SIZE_1, (locked ? UM_WHITE : UM_DIM));
}

UM_CODE void umLockScreen(bool locked, bool keys, bool ptt)
{
	umClear();
	if (locked)
	{
		umPadlock(80, 8, UM_RED, false);
		umCentre(80, 60, UM_T("K\224L\224TL\224", "LOCKED", "BLOQUEADO", "\xc1""\xcb""\xce""\xca""\xc8""\xd0""\xce""\xc2""\xca""\xc0""", "GESPERRT", "VERROUILL\xc9""", "BLOQUEADO", "ZABLOKOWANY", "BLOCCATO"), FONT_SIZE_3, UM_WHITE);
		umLockedPart(14, UM_T("Tu\226lar", "Keys", "Teclas", "\xca""\xeb""\xe0""\xe2""\xe8""\xf8""\xe8""", "Tasten", "Touches", "Teclas", "Klawisze", "Tasti"), keys);
		umLockedPart(84, UM_T("Mandal", "PTT", "PTT", "PTT", "PTT", "PTT", "PTT", "PTT", "PTT"), ptt);
		umCentre(80, 108, UM_T("A\347mak i\347in: SK2 + *", "To unlock: SK2 + *", "Desbloq.: SK2 + *", "\xd1""\xed""\xff""\xf2""\xfc"": SK2 + *", "Entsperren: SK2 + *", "D\xe9""verr.: SK2 + *", "Desbloq.: SK2 + *", "Odblokuj: SK2 + *", "Sblocca: SK2 + *"), FONT_SIZE_1, UM_GREY);
	}
	else
	{
		umPadlock(74, 20, UM_GREEN, true);
		umCentre(80, 82, UM_T("Kilit A\347\223k", "Unlocked", "Desbloqueado", "\xd0""\xe0""\xe7""\xe1""\xeb""\xee""\xea""\xe8""\xf0""\xee""\xe2""\xe0""\xed""\xee""", "Entsperrt", "D\xe9""verrouill\xe9""", "Desbloqueado", "Odblokowany", "Sbloccato"), FONT_SIZE_3, UM_WHITE);
	}
	displayThemeResetToDefault();
}

UM_CODE void umPowerOff(void)
{
	char name[SCREEN_LINE_BUFFER_SIZE];

	memset(name, 0, sizeof(name));
	codeplugGetRadioName(name);
	umClear();
	umRing(80, 48, 36, 0x27436BU);
	umRing(80, 48, 35, 0x4A78B0U);
	umRing(80, 48, 30, UM_BAND);
	umCentre(80, 33, "73", FONT_SIZE_4, UM_AMBER);
	umCentre(80, 92, UM_T("Kapan\223yor...", "Power off...", "Apagando...", "\xc2""\xfb""\xea""\xeb""\xfe""\xf7""\xe5""\xed""\xe8""\xe5""...", "Ausschalten...", "Arr\xea""t...", "Desligando...", "Wy\210\204czanie...", "Spegnimento..."), FONT_SIZE_3, UM_WHITE);
	umCentre(80, 112, name, FONT_SIZE_2, UM_CYAN);
	displayThemeResetToDefault();
}

// ---------------------------------------------------------------------------
// Entry screens
// ---------------------------------------------------------------------------
UM_CODE void umNumberEntry(const char *title, const char *digits, const char *name, bool cursor)
{
	int len = strlen(digits);
	ucFont_t font = ((len <= 8) ? FONT_SIZE_4 : FONT_SIZE_3);
	int w = umTextWidth(digits, font);

	umHead(title, NULL);
	umBox(4, 30, 152, 46, UM_CYAN, umMix(UM_CYAN, UM_BG, 2));
	if (w <= 146)
	{
		umCentre(80, ((font == FONT_SIZE_4) ? 37 : 45), digits, font, UM_WHITE);
	}
	else
	{
		umCentreFit(80, 45, 146, digits, UM_WHITE);
	}
	if (cursor && (w <= 138))
	{
		umFill((82 + (w / 2)), 66, ((font == FONT_SIZE_4) ? 12 : 7), 3, UM_CYAN);
	}
	if (name != NULL)
	{
		umCentreFit(80, 86, 150, name, UM_AMBER);
	}
	umFoot(UM_T("Se\347", "Select", "Elegir", "\xc2""\xfb""\xe1""\xf0""\xe0""\xf2""\xfc""", "Ausw\xe4""hlen", "Choisir", "Selecionar", "Wybierz", "Scegli"), UM_T("Sil", "Delete", "Borrar", "\xd3""\xe4""\xe0""\xeb""\xe8""\xf2""\xfc""", "L\xf6""schen", "Supprimer", "Apagar", "Usu\213", "Cancella"));
	displayThemeResetToDefault();
}

UM_CODE void umSelectiveCall(const uint8_t *digits, int typed, bool sending)
{
	char buf[24];

	umHead(UM_T("Se\347meli \307a\230r\223", "Selective Call", "Llamada selectiva", "\xc2""\xfb""\xe1""\xee""\xf0""\xee""\xf7""\xed""\xfb""\xe9"" \xe2""\xfb""\xe7""\xee""\xe2""", "Selektivruf", "Appel s\xe9""lectif", "Chamada seletiva", "Wywo\210anie selekt.", "Chiamata selettiva"), UM_T("5 Ton", "5 Tone", "5 tonos", "5 \xf2""\xee""\xed""\xee""\xe2""", "5-Ton", "5 tons", "5 tons", "5 Ton", "5 Toni"));
	for (int i = 0; i < 5; i++)
	{
		bool here = ((sending == false) && (i == typed));
		uint32_t c = ((sending) ? UM_RED : (here ? UM_CYAN : 0x35557FU));

		umBox((6 + (i * 30)), 34, 27, 42, c, (here ? umMix(UM_CYAN, UM_BG, 3) : UM_PANEL));
		if (i < typed)
		{
			buf[0] = ('0' + digits[i]);
			buf[1] = 0;
			umCentre((20 + (i * 30)), 39, buf, FONT_SIZE_4, UM_WHITE);
		}
		else if (here)
		{
			umFill((13 + (i * 30)), 66, 13, 3, UM_CYAN);
		}
	}
	if (sending)
	{
		umCentre(80, 90, UM_T("G\366nderiliyor...", "Sending...", "Enviando...", "\xce""\xf2""\xef""\xf0""\xe0""\xe2""\xea""\xe0""...", "Sende...", "Envoi...", "Enviando...", "Wysy\210anie...", "Invio..."), FONT_SIZE_3, UM_RED);
	}
	else
	{
		if (typed < 5)
		{
			snprintf(buf, sizeof(buf), UM_T("%d rakam daha", "%d more digits", "%d d\xed""gitos m\xe1""s", "\xc5""\xf9""\xb8"" %d \xf6""\xe8""\xf4""\xf0""", "Noch %d Ziffern", "Encore %d chiffres", "Mais %d d\xed""gitos", "Jeszcze %d cyfr", "Ancora %d cifre"), (5 - typed));
			umCentre(80, 90, buf, FONT_SIZE_1, UM_GREY);
		}
		else
		{
			umCentre(80, 90, UM_T("Haz\223r", "Ready", "Listo", "\xc3""\xee""\xf2""\xee""\xe2""\xee""", "Bereit", "Pr\xea""t", "Pronto", "Gotowe", "Pronto"), FONT_SIZE_1, UM_GREEN);
		}
		umFoot(UM_T("G\366nder", "Send", "Enviar", "\xce""\xf2""\xef""\xf0""\xe0""\xe2""\xe8""\xf2""\xfc""", "Senden", "Envoyer", "Enviar", "Wy\215lij", "Invia"), UM_T("Sil", "Delete", "Borrar", "\xd3""\xe4""\xe0""\xeb""\xe8""\xf2""\xfc""", "L\xf6""schen", "Supprimer", "Apagar", "Usu\213", "Cancella"));
	}
	displayThemeResetToDefault();
}

UM_CODE void umMorse(const char *text, const char *live, int wpm, bool sending)
{
	char buf[16];
	int x = 12;

	snprintf(buf, sizeof(buf), "%d WPM", wpm);
	umHead(UM_T("Mors G\366nder", "Send Morse", "Enviar Morse", "\xcf""\xe5""\xf0""\xe5""\xe4""\xe0""\xf2""\xfc"" \xcc""\xee""\xf0""\xe7""\xe5""", "Morse senden", "Envoyer Morse", "Enviar Morse", "Wy\215lij Morse", "Invia Morse"), buf);
	umBox(4, 18, 152, 28, (sending ? UM_RED : UM_CYAN), UM_PANEL);
	umTextFit(10, 24, 142, text, UM_WHITE);
	if (sending)
	{
		umCentre(80, 72, UM_T("G\366nderiliyor...", "Sending...", "Enviando...", "\xce""\xf2""\xef""\xf0""\xe0""\xe2""\xea""\xe0""...", "Sende...", "Envoi...", "Enviando...", "Wysy\210anie...", "Invio..."), FONT_SIZE_3, UM_RED);
		displayThemeResetToDefault();
		return;
	}
	for (int i = 0; (live[i] != 0) && (x < 142); i++) // what the PTT is keying right now
	{
		if (live[i] == '-')
		{
			umRound(x, 60, 14, 7, UM_AMBER);
			x += 18;
		}
		else if (live[i] == '.')
		{
			umRound(x, 60, 6, 7, UM_AMBER);
			x += 10;
		}
	}
	umText(6, 80, "PTT", FONT_SIZE_1_BOLD, UM_CYAN);
	umText(36, 80, UM_T("elle mors yaz", "key it by hand", "teclear a mano", "\xe2""\xe2""\xee""\xe4"" \xe2""\xf0""\xf3""\xf7""\xed""\xf3""\xfe""", "manuell tasten", "saisie manuelle", "digitar \xe0"" m\xe3""o", "nadawaj r\206cznie", "manipola a mano"), FONT_SIZE_1, UM_GREY);
	umText(6, 94, UM_T("Ok", "Up", "Sube", "\xc2""\xe2""\xe5""\xf0""\xf5""", "Hoch", "Haut", "Cima", "G\363ra", "Su"), FONT_SIZE_1_BOLD, UM_CYAN);
	umText(36, 94, UM_T("h\223z\223 de\230i\226tir", "and Down: speed", "y Baja: velocidad", "\xe8"" \xe2""\xed""\xe8""\xe7"": \xf1""\xea""\xee""\xf0""\xee""\xf1""\xf2""\xfc""", "und runter: Tempo", "et bas: vitesse", "e baixo: velocidade", "i D\363\210: pr\206dko\215\202", "e Gi\371: velocit\340"), FONT_SIZE_1, UM_GREY);
	umFoot(UM_T("G\366nder", "Send", "Enviar", "\xce""\xf2""\xef""\xf0""\xe0""\xe2""\xe8""\xf2""\xfc""", "Senden", "Envoyer", "Enviar", "Wy\215lij", "Invia"), UM_T("Sil", "Delete", "Borrar", "\xd3""\xe4""\xe0""\xeb""\xe8""\xf2""\xfc""", "L\xf6""schen", "Supprimer", "Apagar", "Usu\213", "Cancella"));
	displayThemeResetToDefault();
}

// The password inside the menus (menuChannelZone.c)
UM_CODE void umMenuPin(int step, const char *digits, int length, int places) // step 0: the current one, 1: a new one, 2: again
{
	umHead(((step == 0) ? UM_T("Parola", "Password", "Contrase\xf1""a", "\xcf""\xe0""\xf0""\xee""\xeb""\xfc""", "Passwort", "Mot de passe", "Senha", "Has\210o", "Password") : UM_T("Yeni Parola", "New Password", "Nueva clave", "\xcd""\xee""\xe2""\xfb""\xe9"" \xef""\xe0""\xf0""\xee""\xeb""\xfc""", "Neues Passwort", "Nouveau code", "Nova senha", "Nowe has\210o", "Nuova password")), NULL);
	if (step > 0)
	{
		umRound(130, 3, 11, 7, UM_CYAN);
		umRound(143, 3, 11, 7, ((step == 2) ? UM_CYAN : 0x2A374CU));
	}
	umCentre(80, 22, ((step == 0) ? UM_T("Parolay\223 gir", "Enter password", "Introducir clave", "\xc2""\xe2""\xe5""\xe4""\xe8""\xf2""\xe5"" \xef""\xe0""\xf0""\xee""\xeb""\xfc""", "Passwort eingeben", "Saisir le code", "Digite a senha", "Wpisz has\210o", "Inserisci password") : ((step == 1) ? UM_T("Yeni parola yaz", "Type a new one", "Escribe la nueva", "\xc2""\xe2""\xe5""\xe4""\xe8""\xf2""\xe5"" \xed""\xee""\xe2""\xfb""\xe9""", "Neues eingeben", "Saisir le nouveau", "Digite a nova", "Wpisz nowe", "Scrivine una nuova") : UM_T("Bir daha yaz", "Type it again", "Repetir clave", "\xcf""\xee""\xe2""\xf2""\xee""\xf0""\xe8""\xf2""\xe5""", "Wiederholen", "Retaper le code", "Repita a senha", "Wpisz ponownie", "Riscrivila"))), FONT_SIZE_3, UM_WHITE);
	umPinBoxes(46, digits, length, places, ((step == 0) ? UM_PIN_SHOW_NONE : UM_PIN_SHOW_ALL), true, UM_CYAN);
	if (step == 1)
	{
		umCentre(80, 80, UM_T("1-6 rakam", "1-6 digits", "1-6 d\xed""gitos", "1-6 \xf6""\xe8""\xf4""\xf0""", "1-6 Ziffern", "1-6 chiffres", "1-6 d\xed""gitos", "1-6 cyfr", "1-6 cifre"), FONT_SIZE_1, UM_GREY);
		umCentre(80, 92, UM_T("Bo\226 b\223rak: parola kalkar", "Empty: no password", "Vac\xed""o: sin clave", "\xcf""\xf3""\xf1""\xf2""\xee"": \xe1""\xe5""\xe7"" \xef""\xe0""\xf0""\xee""\xeb""\xff""", "Leer: kein Passwort", "Vide: aucun code", "Vazio: sem senha", "Puste: bez has\210a", "Vuota: nessuna"), FONT_SIZE_1, UM_DIM);
	}
	else if (step == 2)
	{
		umCentre(80, 80, UM_T("Ayn\223s\223n\223 yaz", "The same again", "Repetir la misma", "\xd2""\xee""\xf2"" \xe6""\xe5"" \xe5""\xf9""\xb8"" \xf0""\xe0""\xe7""", "Noch einmal", "Encore le m\xea""me", "Repita a mesma", "Jeszcze raz", "Di nuovo la stessa"), FONT_SIZE_1, UM_GREY);
	}
	umFoot(((step == 1) ? UM_T("\224leri", "Next", "Siguiente", "\xc4""\xe0""\xeb""\xe5""\xe5""", "Weiter", "Suivant", "Pr\xf3""ximo", "Dalej", "Avanti") : ((step == 2) ? UM_T("Kaydet", "Save", "Guardar", "\xd1""\xee""\xf5""\xf0""\xe0""\xed""\xe8""\xf2""\xfc""", "Speichern", "Enregistrer", "Salvar", "Zapisz", "Salva") : UM_T("Devam", "Go on", "Continuar", "\xcf""\xf0""\xee""\xe4""\xee""\xeb""\xe6""\xe8""\xf2""\xfc""", "Weiter", "Continuer", "Continuar", "Dalej", "Continua"))), UM_T("Sil", "Delete", "Borrar", "\xd3""\xe4""\xe0""\xeb""\xe8""\xf2""\xfc""", "L\xf6""schen", "Supprimer", "Apagar", "Usu\213", "Cancella"));
	displayThemeResetToDefault();
}

UM_CODE void umConfirm(const char *title, const char *name, const char *line1, const char *line2, const char *note, bool yes)
{
	umHeadColour(title, UM_RED);
	umBox(4, 17, 152, 24, UM_RED, umMix(UM_RED, UM_BG, 2));
	umCentreFit(80, 21, 144, name, UM_AMBER);
	umCentreFit(80, 44, 150, line1, UM_WHITE);
	umCentreFit(80, 60, 150, line2, UM_WHITE);
	if (note != NULL)
	{
		umCentre(80, 82, note, FONT_SIZE_1, UM_GREY);
	}
	umBox(14, 96, 60, 22, (yes ? UM_RED : 0x2A374CU), (yes ? UM_RED : UM_PANEL));
	umCentre(44, 99, UM_T("EVET", "YES", "S\xcd""", "\xc4""\xc0""", "JA", "OUI", "SIM", "TAK", "S\314"), FONT_SIZE_3, (yes ? UM_WHITE : UM_GREY));
	umBox(86, 96, 60, 22, (yes ? 0x2A374CU : UM_CYAN), (yes ? UM_PANEL : UM_CYAN));
	umCentre(116, 99, UM_T("HAYIR", "NO", "NO", "\xcd""\xc5""\xd2""", "NEIN", "NON", "N\xc3""O", "NIE", "NO"), FONT_SIZE_3, (yes ? UM_GREY : UM_INK));
	displayThemeResetToDefault();
}

// ---------------------------------------------------------------------------
// The main menu as a live keypad: the twelve entries where their keys are on
// the radio, each showing what it holds now. The number (or * and #) opens it,
// Up/Down walk through them. Firmware information moved under Radio info: it
// opens past that menu's last page.
// ---------------------------------------------------------------------------
#include "interfaces/gps.h"
#include "functions/trx.h"
#include "functions/ticks.h"

extern int8_t lastVolume; // applicationMain.c

typedef struct
{
	char    key;
	int16_t menu;
} umKey_t;

static const umKey_t UM_KEYPAD[12] UM_CONST =
{
	{ '1', MENU_GROUP_CHANNEL },
	{ '2', MENU_CONTACTS_MENU },
	{ '3', MENU_GROUP_LOGS    },
	{ '4', MENU_GROUP_TOOLS   },
	{ '5', MENU_GROUP_APRS    },
	{ '6', MENU_GROUP_GPS     },
	{ '7', MENU_SATELLITE     },
	{ '8', MENU_SOUND         },
	{ '9', MENU_GROUP_DISPLAY },
	{ '*', MENU_GROUP_RADIO   },
	{ '0', MENU_GROUP_SYSTEM  },
	{ '#', UI_HELP            },
};

UM_CODE bool umKeypadOn(const menuItemsList_t *list)
{
	return (uiUtilityNewScreen() && settingsIsOptionBitSet(BIT_MENU_LOOK_KEYPAD) && (list == &menuDataMainMenu));
}

UM_CODE int umKeypadListIndex(const menuItemsList_t *list, int tile)
{
	for (int i = 0; i < list->numItems; i++)
	{
		if (list->items[i].menuNum == UM_KEYPAD[tile].menu)
		{
			return i;
		}
	}
	return -1;
}

UM_CODE static int umKeypadTile(const menuItemsList_t *list, int index)
{
	if ((index >= 0) && (index < list->numItems))
	{
		for (int t = 0; t < 12; t++)
		{
			if (UM_KEYPAD[t].menu == list->items[index].menuNum)
			{
				return t;
			}
		}
	}
	return 0;
}

// The next (dir 1) or previous (-1) tile, as an index in the menu's list.
UM_CODE int umKeypadStep(const menuItemsList_t *list, int index, int dir)
{
	int t = umKeypadTile(list, index);

	for (int n = 0; n < 12; n++)
	{
		int i;

		t = ((t + dir + 12) % 12);
		i = umKeypadListIndex(list, t);
		if (i >= 0)
		{
			return i;
		}
	}
	return index;
}

// The entry a key opens, or -1.
UM_CODE int umKeypadKeyIndex(const menuItemsList_t *list, char key)
{
	for (int t = 0; t < 12; t++)
	{
		if (UM_KEYPAD[t].key == key)
		{
			return umKeypadListIndex(list, t);
		}
	}
	return -1;
}

UM_CODE static const char *umKeypadLabel(int t)
{
	switch (t)
	{
		case 0:  return UM_T("Kanal", "Channel", "Canal", "\xca""\xe0""\xed""\xe0""\xeb""", "Kanal", "Canal", "Canal", "Kana\210", "Canale");
		case 1:  return UM_T("Ki\226iler", "Contact", "Contacto", "\xca""\xee""\xed""\xf2""\xe0""\xea""\xf2""", "Kontakt", "Contact", "Contato", "Kontakt", "Contatto");
		case 2:  return UM_T("Kay\223t", "Logs", "Registros", "\xc6""\xf3""\xf0""\xed""\xe0""\xeb""", "Protokoll", "Journaux", "Registros", "Dzienniki", "Registri");
		case 3:  return UM_T("Ara\347lar", "Tools", "Herram.", "\xc8""\xed""\xf1""\xf2""\xf0""\xf3""\xec"".", "Werkzeuge", "Outils", "Ferram.", "Narz\206dzia", "Strumenti");
		case 4:  return "APRS";
		case 5:  return "GPS";
		case 6:  return UM_T("Uydu", "Sat", "Sat", "\xd1""\xef""\xf3""\xf2""\xed""\xe8""\xea""", "Sat", "Sat", "Sat", "Sat", "Sat");
		case 7:  return UM_T("Ses", "Sound", "Sonido", "\xc7""\xe2""\xf3""\xea""", "Ton", "Son", "Som", "D\220wi\206k", "Suono");
		case 8:  return UM_T("Ekran", "Display", "Pantalla", "\xdd""\xea""\xf0""\xe0""\xed""", "Anzeige", "\xc9""cran", "Tela", "Ekran", "Display");
		case 9:  return UM_T("Telsiz", "Radio", "Radio", "\xd0""\xe0""\xe4""\xe8""\xee""", "Funk", "Radio", "R\xe1""dio", "Radio", "Radio");
		case 10: return UM_T("Sistem", "System", "Sistema", "\xd1""\xe8""\xf1""\xf2""\xe5""\xec""\xe0""", "System", "Syst\xe8""me", "Sistema", "System", "Sistema");
		default: return UM_T("K\223lavuz", "Manual", "Manual", "\xd0""\xf3""\xea""\xee""\xe2""\xee""\xe4""\xf1""\xf2""\xe2""\xee""", "Handbuch", "Manuel", "Manual", "Instrukcja", "Manuale");
	}
}

// What a tile shows now, in at most 8 characters.
UM_CODE static void umKeypadValue(int t, char *buf, size_t len, uint32_t *c)
{
	static int contacts = -1;
	static uint32_t contactsTime = 0;

	*c = UM_GREY;
	buf[0] = 0;
	switch (UM_KEYPAD[t].menu)
	{
		case MENU_GROUP_CHANNEL:
			if (currentChannelData != NULL)
			{
				snprintf(buf, len, "%u.%03u", (unsigned) (currentChannelData->rxFreq / 100000U), (unsigned) ((currentChannelData->rxFreq / 100U) % 1000U));
				*c = UM_CYAN;
			}
			break;

		case MENU_CONTACTS_MENU:
			if ((contacts < 0) || ((ticksGetMillis() - contactsTime) > 30000U))
			{
				contacts = (codeplugContactsGetCount(CONTACT_CALLTYPE_TG) + codeplugContactsGetCount(CONTACT_CALLTYPE_PC));
				contactsTime = ticksGetMillis();
			}
			snprintf(buf, len, "%d", contacts);
			break;

		case MENU_GROUP_LOGS:
			if ((LinkHead != NULL) && (LinkHead->id != 0))
			{
				umHeardText(buf, len, LinkHead, 8);
				*c = UM_GREEN;
			}
			else
			{
				snprintf(buf, len, "-");
			}
			break;

		case MENU_GROUP_TOOLS:
		{
			int dbm = trxGetRSSIdBm(RADIO_DEVICE_PRIMARY);
			int s = 0;

			for (int i = 15; i > 0; i--)
			{
				if (dbm >= DBM_LEVELS[i])
				{
					s = i;
					break;
				}
			}
			if (s <= 9)
			{
				snprintf(buf, len, "S%d %d", s, dbm);
			}
			else
			{
				snprintf(buf, len, "S9+%d", ((s - 9) * 10));
			}
			*c = ((s <= 9) ? UM_GREEN : ((s <= 12) ? 0xFF9F40U : UM_RED));
		}
		break;

		case MENU_GROUP_APRS:
			snprintf(buf, len, "%s", UM_T("\224stasyon", "Stations", "Estaciones", "\xd1""\xf2""\xe0""\xed""\xf6""\xe8""\xe8""", "Stationen", "Stations", "Esta\xe7""\xf5""es", "Stacje", "Stazioni"));
			*c = UM_DIM;
			break;

		case MENU_GROUP_GPS:
			switch (uiUtilityGpsState())
			{
				case 0:
					snprintf(buf, len, "%s", UM_T("Kapal\223", "Off", "No", "\xc2""\xfb""\xea""\xeb""", "Aus", "Non", "Desl.", "Wy\210.", "Off"));
					*c = UM_DIM;
					break;
				case 1:
					snprintf(buf, len, "%s", UM_T("Aran\223yor", "Search", "Buscar", "\xcf""\xee""\xe8""\xf1""\xea""", "Suche", "Recherche", "Busca", "Szukaj", "Cerca"));
					break;
				case 2:
					snprintf(buf, len, "%s %u", UM_T("Uydu", "Sat", "Sat", "\xd1""\xef""\xf3""\xf2""\xed""\xe8""\xea""", "Sat", "Sat", "Sat", "Sat", "Sat"), (unsigned) (gpsData.SatsInViewGP + gpsData.SatsInViewBD));
					*c = UM_AMBER;
					break;
				default:
					snprintf(buf, len, "Fix %u", (unsigned) (gpsData.SatsInViewGP + gpsData.SatsInViewBD));
					*c = UM_GREEN;
					break;
			}
			break;

		case MENU_SATELLITE:
			snprintf(buf, len, "%s", UM_T("Ge\347i\226", "Passes", "Pasos", "\xcf""\xf0""\xee""\xeb""\xb8""\xf2""\xfb""", "\xdc""berfl\xfc""ge", "Passages", "Passagens", "Przeloty", "Passaggi"));
			*c = UM_DIM;
			break;

		case MENU_SOUND:
			if (lastVolume == -99)
			{
				snprintf(buf, len, "%s", UM_T("Sessiz", "Muted", "Silenciado", "\xc1""\xe5""\xe7"" \xe7""\xe2""\xf3""\xea""\xe0""", "Stumm", "Muet", "Mudo", "Wyciszony", "Muto"));
				*c = UM_DIM;
			}
			else
			{
				snprintf(buf, len, "%d%%", ((CLAMP((lastVolume + 32), 0, 62) * 100) / 62));
				*c = UM_GREEN;
			}
			break;

		case MENU_GROUP_DISPLAY:
			snprintf(buf, len, "%d%%", nonVolatileSettings.displayBacklightPercentage[DAY]);
			*c = UM_AMBER;
			break;

		case MENU_GROUP_SYSTEM:
		{
			int volts, mvolts;

			getBatteryVoltage(&volts, &mvolts);
			snprintf(buf, len, "%d.%dV %d\260", volts, mvolts, (getTemperature() / 10));
			*c = 0xFFD84AU;
		}
		break;

		case MENU_GROUP_RADIO:
		{
			uint8_t power = trxGetPowerLevel();

			snprintf(buf, len, "%s %s%s", UM_T("G\374\347", "Pwr", "Pot.", "\xcc""\xee""\xf9""\xed"".", "Leist.", "Pui.", "Pot.", "Moc", "Pot."), getPowerLevel(power), getPowerLevelUnit(power));
			*c = 0xFF9F40U;
		}
		break;

		default:
			snprintf(buf, len, "%s", UM_T("Yard\223m", "Help", "Ayuda", "\xcf""\xee""\xec""\xee""\xf9""\xfc""", "Hilfe", "Aide", "Ajuda", "Pomoc", "Aiuto"));
			*c = UM_DIM;
			break;
	}
}

UM_CODE void umKeypad(const menuItemsList_t *list, int selected)
{
	char buf[28];
	char line[44];
	uint32_t c;
	int sel = umKeypadTile(list, selected);

	for (int t = 0; t < 12; t++)
	{
		int x = ((t % 3) * 53);
		int y = (15 + ((t / 3) * SCR_SEL(25, 23)));
		bool on = (t == sel);
		bool there = (umKeypadListIndex(list, t) >= 0);
		char key[2] = { UM_KEYPAD[t].key, 0 };

		if (on)
		{
			umRound(x, y, 53, SCR_SEL(24, 22), UM_CYAN);
			umRound((x + 1), (y + 1), 51, SCR_SEL(22, 20), UM_BAND);
		}
		else
		{
			umRound(x, y, 53, SCR_SEL(24, 22), UM_PANEL);
		}
		// Key, a gap, then at most 7 letters: all inside the 53 pixels of the tile
		umText((x + 2), (y + 3), key, FONT_SIZE_1, UM_AMBER);
		snprintf(line, sizeof(line), "%.7s", umKeypadLabel(t));
		umText((x + 10), (y + 3), line, FONT_SIZE_1, (there ? (on ? UM_WHITE : UM_TEXT) : UM_DIM));
		umKeypadValue(t, buf, sizeof(buf), &c);
		buf[8] = 0;
		umText((x + 2), (y + SCR_SEL(14, 13)), buf, FONT_SIZE_1, c);
	}

	// The selected tile in full, under the same name as on the tile, in one 8 pixel
	// line that fits the 13 pixel band (19 characters at most)
	umFill(0, (DISPLAY_SIZE_Y - 13), DISPLAY_SIZE_X, 13, UM_PANEL);
	umKeypadValue(sel, buf, sizeof(buf), &c);
	snprintf(line, sizeof(line), "%s: %s", umKeypadLabel(sel), buf);
	line[19] = 0;
	umText(4, (DISPLAY_SIZE_Y - 10), line, FONT_SIZE_2, UM_CYAN);
}
