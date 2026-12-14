/*
 * Copyright (C) 2019-2024 Roger Clark, VK3KYY / G4KYF
 *                         Daniel Caujolle-Bert, F1RMB
 *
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
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 * HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
 * ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE
 * USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 */
#ifndef _OPENGD77_UILOCALISATION_H_
#define _OPENGD77_UILOCALISATION_H_

#include "user_interface/languages/uiLanguage.h"

extern const stringsTable_t languages[];
extern const stringsTable_t *currentLanguage;

typedef enum
{
	englishLanguageName = 0,
#if ! defined(LANGUAGE_BUILD_JAPANESE)
	userLanguageName
#else
	japaneseLanguageName
#endif
} languageNamesOrder_t;

extern const languageNamesOrder_t LANGUAGE_DISPLAY_ORDER[];

typedef enum
{
	SYMBOLS_NORTH = 0,
	SYMBOLS_SOUTH,
	SYMBOLS_EAST,
	SYMBOLS_WEST
} LanguageSymbol_t;


uint8_t languagesGetCount(void);
char currentLanguageGetSymbol(LanguageSymbol_t s);

// The built-in languages, in the order of languages[]: English, Turkish, Spanish,
// Russian. The index is kept in option bits (BIT_SECONDARY_LANGUAGE,
// BIT_LANGUAGE_SPANISH, BIT_LANGUAGE_RUSSIAN) rather than a settings field, so
// the settings layout does not change.
// One-language build: the flash is full, and four of the five languages (their menu
// tables, their user manuals and every inline text in them) are about 150KB of it.
// With this defined there is one language, and the languageIs*() tests are
// constants, so the compiler drops the unused texts. LANGUAGE_BUILD_ONLY picks it:
// 0 English, 1 Turkish, 2 Spanish, 3 Russian, 4 German. The release script writes
// it into user_interface/languageBuild.h, one build per language; with no such
// file the build is Turkish. Remove LANGUAGE_BUILD_SINGLE to get the five-language
// build back.
#define LANGUAGE_BUILD_SINGLE
#if __has_include("user_interface/languageBuild.h")
#include "user_interface/languageBuild.h"
#endif
#if ! defined(LANGUAGE_BUILD_ONLY)
#define LANGUAGE_BUILD_ONLY 1
#endif

#if defined(LANGUAGE_BUILD_SINGLE)
#define LANGUAGE_INDEX_ENGLISH 0 // the fallback index; the one language in this build
#define LANGUAGE_INDEX_TURKISH ((LANGUAGE_BUILD_ONLY == 1) ? 0 : (-1)) // -1: not built in, matches no index
#define LANGUAGE_INDEX_SPANISH ((LANGUAGE_BUILD_ONLY == 2) ? 0 : (-1))
#define LANGUAGE_INDEX_RUSSIAN ((LANGUAGE_BUILD_ONLY == 3) ? 0 : (-1))
#define LANGUAGE_INDEX_GERMAN  ((LANGUAGE_BUILD_ONLY == 4) ? 0 : (-1))
#else
#define LANGUAGE_INDEX_ENGLISH 0
#define LANGUAGE_INDEX_TURKISH 1
#define LANGUAGE_INDEX_SPANISH 2
#define LANGUAGE_INDEX_RUSSIAN 3
#define LANGUAGE_INDEX_GERMAN  4
#endif

int languageGetSavedIndex(void);          // what the option bits say, clamped to what exists
void languageApply(int index);            // currentLanguage and the display's Cyrillic mode, nothing saved
void languageSetIndex(int index);         // languageApply() plus the option bits; the caller saves
#if defined(LANGUAGE_BUILD_SINGLE)
static inline bool languageIsTurkish(void) { return (LANGUAGE_BUILD_ONLY == 1); }
static inline bool languageIsSpanish(void) { return (LANGUAGE_BUILD_ONLY == 2); }
static inline bool languageIsRussian(void) { return (LANGUAGE_BUILD_ONLY == 3); }
static inline bool languageIsGerman(void)  { return (LANGUAGE_BUILD_ONLY == 4); }
#else
bool languageIsTurkish(void);
bool languageIsSpanish(void);
bool languageIsRussian(void);
bool languageIsGerman(void);
#endif

// My own screens pick their text with these: Turkish, English, Spanish, Russian,
// German. Russian text is Windows-1251 (see HX8353E_charset_cyrillic.h); the rest
// are Latin-1. Where a shorter macro leaves a language out, it falls back to the
// English text.
#if defined(LANGUAGE_BUILD_SINGLE)
// sizeof only marks the other texts as used, so their arrays raise no "unused"
// warnings; nothing is evaluated and nothing of them reaches the binary.
#if (LANGUAGE_BUILD_ONLY == 1)
#define LANG5(tr, en, es, ru, de) ((void) sizeof(en), (void) sizeof(es), (void) sizeof(ru), (void) sizeof(de), (tr))
#elif (LANGUAGE_BUILD_ONLY == 2)
#define LANG5(tr, en, es, ru, de) ((void) sizeof(tr), (void) sizeof(en), (void) sizeof(ru), (void) sizeof(de), (es))
#elif (LANGUAGE_BUILD_ONLY == 3)
#define LANG5(tr, en, es, ru, de) ((void) sizeof(tr), (void) sizeof(en), (void) sizeof(es), (void) sizeof(de), (ru))
#elif (LANGUAGE_BUILD_ONLY == 4)
#define LANG5(tr, en, es, ru, de) ((void) sizeof(tr), (void) sizeof(en), (void) sizeof(es), (void) sizeof(ru), (de))
#else
#define LANG5(tr, en, es, ru, de) ((void) sizeof(tr), (void) sizeof(es), (void) sizeof(ru), (void) sizeof(de), (en))
#endif
#else
#define LANG5(tr, en, es, ru, de) (languageIsTurkish() ? (tr) : (languageIsSpanish() ? (es) : (languageIsRussian() ? (ru) : (languageIsGerman() ? (de) : (en)))))
#endif
// LANG5C: the same choice as a constant expression, for static tables (LANG5's sizeof list is not one).
#if defined(LANGUAGE_BUILD_SINGLE) && (LANGUAGE_BUILD_ONLY == 1)
#define LANG5C(tr, en, es, ru, de) tr
#elif defined(LANGUAGE_BUILD_SINGLE) && (LANGUAGE_BUILD_ONLY == 2)
#define LANG5C(tr, en, es, ru, de) es
#elif defined(LANGUAGE_BUILD_SINGLE) && (LANGUAGE_BUILD_ONLY == 3)
#define LANG5C(tr, en, es, ru, de) ru
#elif defined(LANGUAGE_BUILD_SINGLE) && (LANGUAGE_BUILD_ONLY == 4)
#define LANG5C(tr, en, es, ru, de) de
#elif defined(LANGUAGE_BUILD_SINGLE)
#define LANG5C(tr, en, es, ru, de) en
#else
#define LANG5C(tr, en, es, ru, de) tr
#endif
#define LANG4(tr, en, es, ru) LANG5((tr), (en), (es), (ru), (en))
#define LANG3(tr, en, es) LANG5((tr), (en), (es), (en), (en))

#endif
