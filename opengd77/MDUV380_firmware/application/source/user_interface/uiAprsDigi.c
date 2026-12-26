/*
 * Copyright (C) 2026 TA8BMO
 *
 * Priority channel of the channel scan (TA8BMO, v2.1): which one it is and how often the scan looks at it.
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
#include <stdio.h>
#include <string.h>
#include "user_interface/uiAprsDigi.h"
#include "user_interface/uiPage.h"
#include "user_interface/uiGlobals.h"
#include "user_interface/uiUtilities.h"
#include "user_interface/uiLocalisation.h"
#include "functions/aprs.h"
#include "functions/aprsAuto.h"
#include "functions/aprsDigi.h"
#include "functions/settings.h"
#include "functions/sound.h"
#include "functions/ticks.h"
#include "hardware/HX8353E.h"

#define FREQ_DIGITS     7u       // to 100 Hz
#define FREQ_STEP       1250u    // 12.5 kHz, in 10 Hz
#define DRAW_MS         500u

enum
{
	DIGI_ITEM_FREQ = 0, DIGI_ITEM_POWER, DIGI_ITEM_SSID, DIGI_ITEM_PATH, DIGI_ITEM_DISTANCE, DIGI_ITEM_NO_POSITION, DIGI_ITEM_LIST, DIGI_ITEM_BEACON,
	DIGI_ITEM_POSITION, DIGI_ITEM_SYMBOL, DIGI_ITEM_BEACON_WAY, DIGI_ITEM_PER_HOUR, DIGI_NUM_ITEMS
};

static aprsDigiSettings_t edit;
static uint32_t drawnAt;
static bool heard;
static bool openSettings;
static aprsDigiStart_t refused;

// ---------------------------------------------------------------------------
// The settings
// ---------------------------------------------------------------------------
static const char *setTitle(void)
{
	return currentLanguage->aprsDigi;
}

static const char *setLabel(int item)
{
	switch (item)
	{
		case DIGI_ITEM_FREQ:        return LANG7("Frekans", "Freq.", "Frec.", "\327\340\361\362\356\362\340", "Frequenz", "Fr\351q.", "Freq.", "Cz\206st.", "Freq.");
		case DIGI_ITEM_POWER:       return LANG7("G\374\347", "Power", "Potencia", "\314\356\371\355.", "Leistung", "Puiss.", "Pot\352ncia", "Moc", "Potenza");
		case DIGI_ITEM_SSID:        return "SSID";
		case DIGI_ITEM_PATH:        return LANG7("Yol", "Path", "Ruta", "\317\363\362\374", "Pfad", "Chemin", "Rota", "\214cie\222ka", "Percorso");
		case DIGI_ITEM_DISTANCE:    return LANG7("Mesafe", "Distance", "Distancia", "\304\340\353\374\355.", "Umkreis", "Distance", "Dist\342ncia", "Zasi\206g", "Distanza");
		case DIGI_ITEM_NO_POSITION: return LANG7("Konumsuz", "No pos.", "Sin pos.", "\301\345\347 \352\356\356\360\344", "Ohne Pos.", "Sans pos.", "Sem pos.", "Bez poz.", "Senza pos.");
		case DIGI_ITEM_LIST:        return LANG7("Liste", "List", "Lista", "\321\357\350\361\356\352", "Liste", "Liste", "Lista", "Lista", "Lista");
		case DIGI_ITEM_BEACON:      return LANG7("Beacon", "Beacon", "Baliza", "\314\340\377\352", "Bake", "Balise", "Beacon", "Beacon", "Beacon");
		case DIGI_ITEM_POSITION:    return LANG7("Konum", "Position", "Posici\363n", "\314\345\361\362\356", "Position", "Position", "Posi\347\343o", "Pozycja", "Posiz.");
		case DIGI_ITEM_SYMBOL:      return LANG7("Sembol", "Symbol", "S\355mbolo", "\307\355\340\367\356\352", "Symbol", "Symbole", "S\355mbolo", "Symbol", "Simbolo");
		case DIGI_ITEM_BEACON_WAY:  return LANG7("Beacon yolu", "Beacon via", "Baliza v\355a", "\314\340\377\352 \367\345\360.", "Bake \374ber", "Balise via", "Beacon via", "Beacon via", "Beacon via");
		default:                    return LANG7("Saatte en \347ok", "Per hour", "Por hora", "\302 \367\340\361", "Pro Stunde", "Par heure", "Por hora", "Na godzin\206", "All'ora");
	}
}

static const char *symbolText(uint8_t i)
{
	switch (i)
	{
		case 0:  return "Digi";
		case 1:  return LANG7("R\366le", "Repeater", "Repetidor", "\320\345\357\350\362\345\360", "Relais", "Relais", "Repetidor", "Przemien.", "Ripetitore");
		case 2:  return LANG7("Ev", "House", "Casa", "\304\356\354", "Haus", "Maison", "Casa", "Dom", "Casa");
		case 3:  return LANG7("\307ad\223r", "Tent", "Tienda", "\317\340\353\340\362\352\340", "Zelt", "Tente", "Barraca", "Namiot", "Tenda");
		case 4:  return LANG7("Ge\347it", "Gateway", "Pasarela", "\330\353\376\347", "Gateway", "Passerelle", "Gateway", "Bramka", "Gateway");
		case 5:  return LANG7("Araba", "Car", "Coche", "\300\342\362\356", "Auto", "Voiture", "Carro", "Auto", "Auto");
		case 6:  return LANG7("Ki\226i", "Person", "Persona", "\327\345\353\356\342\345\352", "Person", "Personne", "Pessoa", "Osoba", "Persona");
		default: return LANG7("Tekne", "Boat", "Barco", "\313\356\344\352\340", "Boot", "Bateau", "Barco", "\207\363d\220", "Barca");
	}
}

static void freqText(uint32_t freq, char *buf, size_t len)
{
	snprintf(buf, len, "%u.%04u", (unsigned) (freq / 100000u), (unsigned) ((freq % 100000u) / 10u));
}

static void powerText(uint8_t power, char *buf, size_t len)
{
	if (power == 0u)
	{
		snprintf(buf, len, "%s", LANG7("Telsiz", "Radio", "Radio", "\320\340\366\350\377", "Ger\344t", "Radio", "R\341dio", "Radio", "Radio"));
	}
	else
	{
		snprintf(buf, len, "%s%s", getPowerLevel((uint8_t) (power - 1u)), getPowerLevelUnit((uint8_t) (power - 1u)));
	}
}

static const char *noLimitText(void)
{
	return LANG7("S\223n\223rs\223z", "No limit", "Sin l\355mite", "\301\345\347 \356\343\360.", "Ohne Limit", "Sans lim.", "Sem limite", "Bez limitu", "Nessuno");
}

static void setValue(int item, char *buf, size_t len)
{
	const char *typed = uiPageTyped();
	const char *text = "";
	unsigned n;

	switch (item)
	{
		case DIGI_ITEM_FREQ:
			if (typed[0] != 0)
			{
				snprintf(buf, len, "%.3s%s%s_", typed, ((strlen(typed) > 3u) ? "." : ""), ((strlen(typed) > 3u) ? &typed[3] : ""));
				return;
			}
			freqText(edit.freq, buf, len);
			return;
		case DIGI_ITEM_POWER:
			powerText(edit.power, buf, len);
			return;
		case DIGI_ITEM_SSID:
			if (typed[0] != 0)
			{
				snprintf(buf, len, "%s_", typed);
				return;
			}
			snprintf(buf, len, "%u", (unsigned) edit.ssid);
			return;
		case DIGI_ITEM_PATH:
			text = ((edit.path == APRS_DIGI_PATH_WIDE) ? "WIDE1+2" : "WIDE1-1");
			break;
		case DIGI_ITEM_DISTANCE:
			n = aprsDigiDistanceKm(edit.distance);
			if (n != 0u)
			{
				snprintf(buf, len, "%u km", n);
				return;
			}
			text = noLimitText();
			break;
		case DIGI_ITEM_NO_POSITION:
			text = ((edit.noPosition != 0u) ? LANG7("Tekrarla", "Repeat", "Repetir", "\317\356\342\362\356\360", "Ja", "R\351p\351ter", "Repetir", "Powtarzaj", "Ripeti") :
					LANG7("Atla", "Skip", "Saltar", "\317\360\356\357\363\361\352", "Nein", "Passer", "Pular", "Pomi\213", "Salta"));
			break;
		case DIGI_ITEM_LIST:
			if (edit.listMode == APRS_DIGI_LIST_OFF)
			{
				text = currentLanguage->off;
				break;
			}
			n = 0;
			for (unsigned i = 0; i < APRS_DIGI_CALLS; i++)
			{
				n += (edit.calls[i][0] != 0);
			}
			snprintf(buf, len, "%s (%u)", ((edit.listMode == APRS_DIGI_LIST_ONLY) ?
					LANG7("Yaln\223z", "Only", "Solo", "\322\356\353\374\352\356", "Nur", "Seul", "S\363", "Tylko", "Solo") :
					LANG7("Hari\347", "Except", "Excepto", "\312\360\356\354\345", "Au\337er", "Sauf", "Exceto", "Opr\363cz", "Eccetto")), n);
			return;
		case DIGI_ITEM_BEACON:
			n = aprsDigiBeaconMinutes(edit.beacon);
			if (n != 0u)
			{
				snprintf(buf, len, "%u %s", n, LANG7("dk", "min", "min", "\354\350\355", "min", "min", "min", "min", "min"));
				return;
			}
			text = currentLanguage->off;
			break;
		case DIGI_ITEM_POSITION:
			text = ((edit.position == APRS_AUTO_POS_GPS) ? "GPS" : ((edit.position == APRS_AUTO_POS_FIXED) ?
					LANG7("Sabit", "Fixed", "Fija", "\324\350\352\361.", "Fest", "Fixe", "Fixa", "Sta\210a", "Fissa") :
					LANG7("GPS/sabit", "GPS/fixed", "GPS/fija", "GPS/\364\350\352\361.", "GPS/fest", "GPS/fixe", "GPS/fixa", "GPS/sta\210a", "GPS/fissa")));
			break;
		case DIGI_ITEM_SYMBOL:
			text = symbolText(edit.symbol);
			break;
		case DIGI_ITEM_BEACON_WAY:
			text = ((edit.beaconWide != 0u) ? "WIDE2-1" : LANG7("Direkt", "Direct", "Directa", "\317\360\377\354\356", "Direkt", "Direct", "Direto", "Wprost", "Diretto"));
			break;
		default:
			n = aprsDigiPerHour(edit.perHour);
			if (n != 0u)
			{
				snprintf(buf, len, "%u", n);
				return;
			}
			text = noLimitText();
			break;
	}
	snprintf(buf, len, "%s", text);
}

static uint8_t stepped(uint8_t v, int direction, unsigned count)
{
	return (uint8_t) (((unsigned) v + count + (unsigned) direction) % count);
}

static void setChange(int item, int direction)
{
	switch (item)
	{
		case DIGI_ITEM_FREQ:
		{
			uint32_t freq = (((edit.freq / FREQ_STEP) * FREQ_STEP) + ((direction > 0) ? FREQ_STEP : 0u));

			if ((direction < 0) && (freq == edit.freq))
			{
				freq -= FREQ_STEP;
			}
			if (aprsDigiFreqOk(freq))
			{
				edit.freq = freq;
			}
			break;
		}
		case DIGI_ITEM_POWER:       edit.power = stepped(edit.power, direction, (APRS_DIGI_POWERS + 1u)); break;
		case DIGI_ITEM_SSID:        edit.ssid = stepped(edit.ssid, direction, 16u); break;
		case DIGI_ITEM_PATH:        edit.path = stepped(edit.path, direction, 2u); break;
		case DIGI_ITEM_DISTANCE:    edit.distance = stepped(edit.distance, direction, APRS_DIGI_DISTANCES); break;
		case DIGI_ITEM_NO_POSITION: edit.noPosition = stepped(edit.noPosition, direction, 2u); break;
		case DIGI_ITEM_LIST:        edit.listMode = stepped(edit.listMode, direction, APRS_DIGI_LISTS); break;
		case DIGI_ITEM_BEACON:      edit.beacon = stepped(edit.beacon, direction, APRS_DIGI_BEACONS); break;
		case DIGI_ITEM_POSITION:    edit.position = stepped(edit.position, direction, APRS_AUTO_POSITIONS); break;
		case DIGI_ITEM_SYMBOL:      edit.symbol = stepped(edit.symbol, direction, APRS_DIGI_SYMBOLS); break;
		case DIGI_ITEM_BEACON_WAY:  edit.beaconWide = stepped(edit.beaconWide, direction, 2u); break;
		default:                    edit.perHour = stepped(edit.perHour, direction, APRS_DIGI_LIMITS); break;
	}
}

static uint8_t setDigits(int item)
{
	return ((item == DIGI_ITEM_FREQ) ? FREQ_DIGITS : ((item == DIGI_ITEM_SSID) ? 2u : 0u));
}

static bool setTyped(int item, const char *text)
{
	uint32_t n = 0;
	unsigned digits = ((item == DIGI_ITEM_FREQ) ? FREQ_DIGITS : (unsigned) strlen(text));

	for (unsigned i = 0, end = 0; i < digits; i++)       // zeros for the ones left out of a frequency
	{
		end |= (text[i] == 0);
		n = (n * 10u) + ((end != 0u) ? 0u : (uint32_t) (text[i] - '0'));
	}
	if (item == DIGI_ITEM_FREQ)
	{
		if (aprsDigiFreqOk(n * 10u) == false)
		{
			return false;
		}
		edit.freq = (n * 10u);
		return true;
	}
	if (n > 15u)
	{
		return false;
	}
	edit.ssid = (uint8_t) n;
	return true;
}

static bool setChanged(void)
{
	return (memcmp(&edit, aprsDigiGet(), sizeof(edit)) != 0);
}

static void setKeep(void)
{
	(void) aprsDigiSet(&edit);
	(void) aprsDigiSave();
}

static const uiPage_t setPage = { DIGI_NUM_ITEMS, setTitle, setLabel, setValue, setChange, setDigits, setTyped, setChanged, setKeep, 0, true };

menuStatus_t menuAprsDigiSet(uiEvent_t *ev, bool isFirstRun)
{
	if (isFirstRun)
	{
		edit = *aprsDigiGet();
	}
	return uiPageRun(&setPage, ev, isFirstRun);
}

// ---------------------------------------------------------------------------
// The digipeater itself
// ---------------------------------------------------------------------------
bool uiAprsDigiIsHeard(void)
{
	return heard;
}

#define WHITE_  0xE8EEF8u, 0x101820u
#define GREY_   0x9AA6BDu, 0x505A6Au
#define GREEN_  0x3BD16Fu, 0x087030u
#define AMBER_  0xFFC857u, 0x8A5A00u
#define RED_    0xFF6A5Du, 0xB01408u
#define CYAN_   0x4FD8FFu, 0x00608Au

static void put(int x, int y, const char *s, ucFont_t font, ucTextAlign_t align, uint32_t onDark, uint32_t onLight)
{
	uint16_t fg, bg;

	displayThemeResetToDefault();
	displayGetForegroundAndBackgroundColours(&fg, &bg);
	displaySetForegroundAndBackgroundColours(uiUtilityScreenColour(onDark, onLight), bg);
	displayPrintCore((int16_t) x, (int16_t) y, s, font, align, false);
	displayThemeResetToDefault();
}

static const char *fateText(aprsDigiFate_t f)
{
	switch (f)
	{
		case APRS_DIGI_REPEATED:  return LANG7("Tekrarland\223", "Repeated", "Repetido", "\317\356\342\362\356\360\345\355", "Wiederholt", "R\351p\351t\351", "Repetido", "Powt\363rzony", "Ripetuto");
		case APRS_DIGI_WAITS:     return LANG7("S\223rada", "Waiting", "En espera", "\302 \356\367\345\360\345\344\350", "Wartet", "En attente", "Em espera", "Czeka", "In attesa");
		case APRS_DIGI_OWN:       return LANG7("Kendi paketi", "Own packet", "Paquete propio", "\321\342\356\351 \357\340\352\345\362", "Eigenes Paket", "Son paquet", "Pacote pr\363prio", "W\210asny pakiet", "Pacch. proprio");
		case APRS_DIGI_NOT_ASKED: return LANG7("Tekrar istemiyor", "No repeat asked", "No pide repetir", "\315\345 \357\360\356\361\350\362", "Nicht gew\374nscht", "Pas demand\351", "N\343o pede repetir", "Nie prosi", "Non richiesto");
		case APRS_DIGI_NOT_MINE:  return LANG7("Yolu ba\226ka", "Another path", "Otra ruta", "\304\360\363\343\356\351 \357\363\362\374", "Anderer Pfad", "Autre chemin", "Outra rota", "Inna \215cie\222ka", "Altro percorso");
		case APRS_DIGI_TOO_LONG:  return LANG7("Yolu \347ok uzun", "Path too long", "Ruta muy larga", "\317\363\362\374 \344\353\350\355\345\355", "Pfad zu lang", "Chemin trop long", "Rota longa", "Za d\210uga trasa", "Percorso lungo");
		case APRS_DIGI_TWICE:     return LANG7("Az \366nce tekrarland\223", "Just repeated", "Ya repetido", "\323\346\345 \341\373\353", "Gerade gesendet", "D\351j\340 r\351p\351t\351", "J\341 repetido", "Ju\222 by\210", "Gi\340 ripetuto");
		case APRS_DIGI_FAR:       return LANG7("\307ok uzak", "Too far", "Muy lejos", "\304\340\353\345\352\356", "Zu weit", "Trop loin", "Muito longe", "Za daleko", "Troppo lontano");
		case APRS_DIGI_NO_PLACE:  return LANG7("Uzakl\223k bilinmiyor", "Distance unknown", "Distancia desc.", "\320\340\361\361\362. \355\345\350\347\342.", "Distanz unbek.", "Dist. inconnue", "Dist. desconh.", "Nieznany dystans", "Distanza ignota");
		case APRS_DIGI_LISTED:    return LANG7("Listeye g\366re ge\347ildi", "By the list", "Por la lista", "\317\356 \361\357\350\361\352\363", "Laut Liste", "Selon la liste", "Pela lista", "Wed\210ug listy", "Per la lista");
		case APRS_DIGI_FULL:      return LANG7("S\223ra dolu", "Queue full", "Cola llena", "\316\367\345\360\345\344\374 \357\356\353\355\340", "Warteschl. voll", "File pleine", "Fila cheia", "Kolejka pe\210na", "Coda piena");
		case APRS_DIGI_LATE:      return LANG7("Frekans dolu kald\223", "Stayed busy", "Sigue ocupada", "\327\340\361\362\356\362\340 \347\340\355\377\362\340", "Blieb belegt", "Rest\351 occup\351", "Ficou ocupada", "Ci\204gle zaj\206ta", "Rimasta occupata");
		default:                  return "";
	}
}

static const char *whyNot(void)
{
	switch (refused)
	{
		case APRS_DIGI_NO_CALL: return LANG7("\307a\230r\223 ad\223n\223 gir", "Set your callsign first", "Pon tu indicativo", "\302\342\345\344\350\362\345 \357\356\347\373\342\355\356\351", "Erst Rufzeichen setzen", "Entrez l'indicatif", "Coloque o indicativo", "Ustaw znak", "Imposta il nominativo");
		case APRS_DIGI_NO_FREQ: return LANG7("Bu frekansta yay\223n yok", "No TX on this frequency", "Sin TX en esta frec.", "\315\345\362 TX \355\340 \375\362\356\351 \367\340\361\362.", "Kein TX auf der Frequenz", "Pas de TX ici", "Sem TX nesta freq.", "Brak TX na tej cz\206st.", "Niente TX su questa fr.");
		case APRS_DIGI_HOTSPOT: return LANG7("Hotspot modunda olmaz", "Not in hotspot mode", "No en modo hotspot", "\315\345 \342 \360\345\346\350\354\345 hotspot", "Nicht im Hotspot-Modus", "Pas en mode hotspot", "N\343o em modo hotspot", "Nie w trybie hotspot", "Non in modo hotspot");
		case APRS_DIGI_LOW:     return LANG7("Pil zay\223f", "Battery low", "Bater\355a baja", "\301\340\362\340\360\345\377 \361\345\353\340", "Batterie schwach", "Batterie faible", "Bateria fraca", "S\210aba bateria", "Batteria scarica");
		default:                break;
	}
	return (aprsDigiStoppedLow() ? LANG7("Pil azald\223, durdu", "Stopped: battery low", "Parado: bater\355a baja", "\321\362\356\357: \341\340\362\340\360\345\377", "Gestoppt: Batterie", "Arr\352t : batterie", "Parou: bateria fraca", "Stop: s\210aba bateria", "Fermo: batteria") : NULL);
}

static void drawStopped(void)
{
	const aprsDigiSettings_t *s = aprsDigiGet();
	char freq[12];
	char power[12];
	char call[APRS_DIGI_CALL_LEN];
	char buf[27];
	const char *why = whyNot();

	freqText(s->freq, freq, sizeof(freq));
	powerText(s->power, power, sizeof(power));
	aprsDigiCall(call, sizeof(call));
	put(0, 17, freq, FONT_SIZE_4, TEXT_ALIGN_CENTER, WHITE_);
	snprintf(buf, sizeof(buf), "%s  %s", call, power);
	put(0, 50, buf, FONT_SIZE_3, TEXT_ALIGN_CENTER, CYAN_);

	if (why != NULL)
	{
		put(0, 76, why, FONT_SIZE_1, TEXT_ALIGN_CENTER, RED_);
	}
	else
	{
		put(0, 71, LANG7("Kendi kendine yay\223n yapar.", "It transmits by itself.", "Transmite solo.", "\317\345\360\345\344\340\345\362 \361\340\354.", "Sendet von selbst.", "\311met tout seul.", "Transmite sozinho.", "Nadaje samodzielnie.", "Trasmette da solo."), FONT_SIZE_1, TEXT_ALIGN_CENTER, AMBER_);
		put(0, 81, LANG7("\334lkende izin gerekebilir.", "A permit may be needed.", "Puede exigir permiso.", "\314\356\346\345\362 \341\373\362\374 \355\363\346\345\355", "Evtl. genehmigungspfl.", "Permis peut-\352tre requis", "Pode exigir licen\347a.", "Mo\222e wymaga\202 zgody.", "Pu\362 servire un permesso"), FONT_SIZE_1, TEXT_ALIGN_CENTER, AMBER_);
	}
	put(2, 98, LANG7("Ye\226il: ba\226lat", "Green: start", "Verde: iniciar", "\307\345\353: \361\362\340\360\362", "Gr\374n: Start", "Vert : d\351marrer", "Verde: iniciar", "Zielony: start", "Verde: avvia"), FONT_SIZE_1, TEXT_ALIGN_LEFT, GREEN_);
	put(2, 109, LANG7("*: ayarlar   K\223rm\223z\223: geri", "*: settings     Red: back", "*: ajustes    Rojo: atr\341s", "*: \355\340\361\362\360.   \312\360\340\361: \355\340\347\340\344", "*: Setup     Rot: zur\374ck", "*: r\351gl.  Rouge : retour", "*: ajustes  Verm: voltar", "*: ustaw.   Czerw: wstecz", "*: impost.  Rosso: ind."), FONT_SIZE_1, TEXT_ALIGN_LEFT, GREY_);
}

static void drawState(void)
{
	switch (aprsDigiState())
	{
		case APRS_DIGI_SENDS: put(0, 16, LANG7("G\326NDER\224YOR", "SENDING", "ENVIANDO", "\317\305\320\305\304\300\327\300", "SENDET", "\311MISSION", "ENVIANDO", "NADAJE", "TRASMETTE"), FONT_SIZE_3, TEXT_ALIGN_CENTER, RED_); break;
		case APRS_DIGI_BUSY:  put(0, 16, LANG7("Frekans dolu", "Frequency busy", "Frec. ocupada", "\327\340\361\362\356\362\340 \347\340\355\377\362\340", "Frequenz belegt", "Fr\351q. occup\351e", "Freq. ocupada", "Cz\206st. zaj\206ta", "Freq. occupata"), FONT_SIZE_3, TEXT_ALIGN_CENTER, AMBER_); break;
		case APRS_DIGI_CABLE: put(0, 16, LANG7("USB kablosu tak\223l\223", "USB cable is in", "Cable USB puesto", "\312\340\341\345\353\374 USB", "USB-Kabel steckt", "C\342ble USB branch\351", "Cabo USB ligado", "Kabel USB w\210\204cz.", "Cavo USB inserito"), FONT_SIZE_3, TEXT_ALIGN_CENTER, AMBER_); break;
		case APRS_DIGI_HOT:   put(0, 16, LANG7("Is\223nd\223, bekliyor", "Hot, cooling down", "Caliente, espera", "\315\340\343\360\345\342, \346\344\345\362", "Hei\337, wartet", "Chaud, attend", "Quente, espera", "Gor\204cy, czeka", "Caldo, attende"), FONT_SIZE_3, TEXT_ALIGN_CENTER, AMBER_); break;
		case APRS_DIGI_LIMIT: put(0, 16, LANG7("Saatlik s\223n\223r", "Hourly limit", "L\355mite por hora", "\313\350\354\350\362 \342 \367\340\361", "Stundenlimit", "Limite horaire", "Limite por hora", "Limit godzinny", "Limite orario"), FONT_SIZE_3, TEXT_ALIGN_CENTER, AMBER_); break;
		default:              put(0, 16, LANG7("Dinliyor", "Listening", "Escuchando", "\317\360\350\342\354", "Empfang", "\311coute", "Ouvindo", "Nas\210uch", "In ascolto"), FONT_SIZE_3, TEXT_ALIGN_CENTER, GREEN_); break;
	}
}

static void drawRunning(void)
{
	const aprsDigiStats_t *s = aprsDigiStats();
	int32_t beacon = aprsDigiBeaconSeconds();
	char buf[32];

	drawState();
	snprintf(buf, sizeof(buf), "%u", (unsigned) s->heard);
	put(4, 32, buf, FONT_SIZE_4, TEXT_ALIGN_LEFT, WHITE_);
	snprintf(buf, sizeof(buf), "%u", (unsigned) s->repeated);
	put(0, 32, buf, FONT_SIZE_4, TEXT_ALIGN_RIGHT, GREEN_);
	put(4, 65, LANG7("duyulan", "heard", "o\355dos", "\357\360\350\355\377\362\356", "geh\366rt", "entendus", "ouvidos", "odebrane", "sentiti"), FONT_SIZE_1, TEXT_ALIGN_LEFT, GREY_);
	put(0, 65, LANG7("tekrarlanan", "repeated", "repetidos", "\357\356\342\362\356\360\345\355\356", "wiederholt", "r\351p\351t\351s", "repetidos", "powt\363rzone", "ripetuti"), FONT_SIZE_1, TEXT_ALIGN_RIGHT, GREY_);

	if (s->from[0] != 0)
	{
		if (s->km >= 0)
		{
			snprintf(buf, sizeof(buf), "%s  %d km", s->from, s->km);
		}
		else
		{
			snprintf(buf, sizeof(buf), "%s", s->from);
		}
		put(4, 77, buf, FONT_SIZE_1, TEXT_ALIGN_LEFT, CYAN_);
		put(4, 87, fateText(s->fate), FONT_SIZE_1, TEXT_ALIGN_LEFT, WHITE_);
	}

	if (beacon != -1)
	{
		if (beacon == -2)
		{
			snprintf(buf, sizeof(buf), "Beacon: %s", LANG7("konum yok", "no position", "sin posici\363n", "\355\345\362 \352\356\356\360\344.", "keine Pos.", "sans pos.", "sem posi\347\343o", "brak pozycji", "senza pos."));
		}
		else
		{
			snprintf(buf, sizeof(buf), "Beacon: %u:%02u", (unsigned) (beacon / 60), (unsigned) (beacon % 60));
		}
		put(4, 98, buf, FONT_SIZE_1, TEXT_ALIGN_LEFT, GREY_);
	}
	put(4, 109, (heard ? LANG7("Ye\226il: durdur  0: sessiz", "Green: stop  0: silent", "Verde: parar  0: silencio", "\307\345\353: \361\362\356\357  0: \341\345\347 \347\342\363\352\340", "Gr\374n: Stopp  0: stumm", "Vert : arr\352t  0: muet", "Verde: parar  0: mudo", "Zielony: stop  0: cisza", "Verde: ferma  0: muto") :
			LANG7("Ye\226il: durdur  0: ses a\347", "Green: stop  0: sound", "Verde: parar  0: sonido", "\307\345\353: \361\362\356\357  0: \347\342\363\352", "Gr\374n: Stopp  0: Ton", "Vert : arr\352t  0: son", "Verde: parar  0: som", "Zielony: stop  0: d\220wi\206k", "Verde: ferma  0: audio")), FONT_SIZE_1, TEXT_ALIGN_LEFT, GREY_);
}

static void draw(void)
{
	displayClearBuf();
	menuDisplayTitle(currentLanguage->aprsDigi);
	if (aprsDigiIsOn())
	{
		drawRunning();
	}
	else
	{
		drawStopped();
	}
	displayRender();
	drawnAt = ticksGetMillis();
}

static void leave(void *data)
{
	(void) data;
	aprsDigiStop();
	aprsToolBack();
}

menuStatus_t menuAprsDigi(uiEvent_t *ev, bool isFirstRun)
{
	if (isFirstRun)
	{
		if (aprsDigiIsOn() == false)             // on: from under the keypad lock, where it went on
		{
			refused = APRS_DIGI_STARTED;
			heard = false;
		}
		openSettings = false;
		menuSystemRegisterExitCallback(leave, NULL);
		draw();
		return MENU_STATUS_SUCCESS;
	}

	if (openSettings)
	{
		openSettings = false;
		menuSystemPushNewMenu(UI_APRS_DIGI_SET);
		return MENU_STATUS_SUCCESS;
	}

	if (ev->hasEvent && (ev->events & KEY_EVENT))
	{
		if (KEYCHECK_SHORTUP(ev->keys, KEY_GREEN) && (aprsDigiIsOn() == false))
		{
			refused = aprsDigiStart();
			if (refused != APRS_DIGI_STARTED)
			{
				soundSetMelody(MELODY_ERROR_BEEP);
			}
		}
		else if ((KEYCHECK_SHORTUP(ev->keys, KEY_GREEN) || KEYCHECK_SHORTUP(ev->keys, KEY_RED)) && aprsDigiIsOn())
		{
			aprsDigiStop();                          // Red leaves the page with the second press
			aprsToolBack();
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_RED))
		{
			menuSystemPopPreviousMenu();
			return MENU_STATUS_SUCCESS;
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_STAR) && (aprsDigiIsOn() == false))
		{
			openSettings = true;
			return MENU_STATUS_SUCCESS;
		}
		else if (KEYCHECK_SHORTUP(ev->keys, KEY_0) && aprsDigiIsOn())
		{
			heard = (heard == false);
		}
		else
		{
			return MENU_STATUS_SUCCESS;
		}
		draw();
		return MENU_STATUS_SUCCESS;
	}

	if ((aprsDigiIsOn() == false) && aprsToolIsAway())
	{
		aprsToolBack();                              // it stopped by itself: the battery
		soundSetMelody(MELODY_ERROR_BEEP);
		draw();
	}
	if ((ev->hasEvent && (ev->events & FUNCTION_EVENT) && (ev->function == FUNC_REDRAW)) || (aprsDigiIsOn() && ((ticksGetMillis() - drawnAt) >= DRAW_MS)))
	{
		draw();
	}
	return MENU_STATUS_SUCCESS;
}
