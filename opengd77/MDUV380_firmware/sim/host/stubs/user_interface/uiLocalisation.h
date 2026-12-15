// TA8BMO simulation stub: the decoders use no translated text. The release build is Turkish only, so as there
// (application/include/user_interface/uiLocalisation.h) the language tests are constants.
#ifndef SIM_UILOCALISATION_H
#define SIM_UILOCALISATION_H
#include <stdbool.h>
static inline bool languageIsRussian(void) { return false; }
static inline bool languageIsTurkish(void) { return true; }
#define LANG5(tr, en, es, ru, de) (tr)
#define LANG7(tr, en, es, ru, de, fr, pt) (tr)
#endif
