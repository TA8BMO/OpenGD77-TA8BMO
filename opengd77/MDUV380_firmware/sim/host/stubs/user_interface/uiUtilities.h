// TA8BMO simulation stub: the notification a received APRS message shows; nothing is drawn on the PC
#ifndef SIM_UIUTILITIES_H
#define SIM_UIUTILITIES_H
#include <stdbool.h>
#include <stdint.h>
enum { NOTIFICATION_TYPE_MESSAGE, NOTIFICATION_ID_MESSAGE };
static inline void uiNotificationShow(int type, int id, uint32_t msTimeout, const char *message, bool immediateRender)
{
	(void) type; (void) id; (void) msTimeout; (void) message; (void) immediateRender;
}
static inline void displayLightTrigger(bool fromKeyEvent) { (void) fromKeyEvent; }
#endif
