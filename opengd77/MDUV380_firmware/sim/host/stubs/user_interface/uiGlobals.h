// TA8BMO simulation stub: the one field of the UI's globals the decoders touch
#ifndef SIM_UIGLOBALS_H
#define SIM_UIGLOBALS_H
typedef enum
{
	QSO_DISPLAY_IDLE,
	QSO_DISPLAY_DEFAULT_SCREEN,
	QSO_DISPLAY_CALLER_DATA
} sim_qso_display_t;

typedef struct
{
	int displayQSOState;
} sim_ui_data_t;

extern sim_ui_data_t uiDataGlobal;
#endif
