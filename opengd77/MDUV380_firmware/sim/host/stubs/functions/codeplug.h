// TA8BMO simulation stub: the radio's own callsign (sim_env.c, settable by the test)
#ifndef SIM_CODEPLUG_H
#define SIM_CODEPLUG_H
void codeplugGetRadioName(char *buf);
extern char sim_radio_name[17];
#endif
