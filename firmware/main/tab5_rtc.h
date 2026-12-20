#ifndef TAB5_RTC_H
#define TAB5_RTC_H
/* The Tab5's own clock, an Epson RX8130CE on the internal I2C bus, address
 * 0x32 (0.9.51). It counts while the Tab5 is off, as long as the battery is
 * in. CORE5 keeps UTC in it; the time zone and summer time stay in CORE5.
 * The registers are app/meshcore_rtc's. */
#include "app/meshcore_rtc.h"
#include "esp_err.h"
#include <stdbool.h>
#include <stdint.h>

/* Finds the clock on the bus (after tab5_board_init). */
esp_err_t tab5_rtc_start(void);
bool tab5_rtc_present(void);
/* The time it holds (UTC) and where it came from; ESP_ERR_INVALID_STATE
 * when it lost its time (battery out and flat) or was never set. */
esp_err_t tab5_rtc_read(int64_t *epoch, meshcore_rtc_source_t *source);
/* Writes the time when it is off by 2 s or more, or its source changes;
 * *written says whether it did. */
esp_err_t tab5_rtc_keep(int64_t epoch, meshcore_rtc_source_t source, bool *written);
#endif
