// Host test stand-in for functions/aprs.h: what aprsDecode.c needs of it. Messages are the radio's side: here
// nothing is waiting for an acknowledgement and none is sent.
#ifndef _SIM_STUB_APRS_H_
#define _SIM_STUB_APRS_H_
#include <stdbool.h>
static inline void aprsMessageReceived(const char *from, const char *addressee, const char *id) { (void) from; (void) addressee; (void) id; }
static inline bool aprsMessageAcknowledged(const char *from, const char *id, bool refused) { (void) from; (void) id; (void) refused; return false; }
#define APRS_MESSAGE_NOTE_MS 10000U
#endif
