#ifndef TAB5_ROMLOG_H
#define TAB5_ROMLOG_H
/* ROM printf messages (ESP_DRAM_LOGx, ESP_EARLY_LOGx) copied to the USB log,
 * and the display underruns they report counted. */
#include <stdbool.h>

/* Installs the second ROM output channel: call once, early. */
void tab5_romlog_start(void);
/* Writes the waiting messages into the log (not from an interrupt). */
void tab5_romlog_drain(void);
/* Display underruns since start; new_period lets the next one be logged in full. */
unsigned int tab5_romlog_underruns(bool new_period);
/* The start's test line came through: underruns would show (0.9.19). */
bool tab5_romlog_checked(void);
/* Characters lost while the ring was full. */
unsigned int tab5_romlog_lost(void);
#endif
