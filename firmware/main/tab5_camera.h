#ifndef TAB5_CAMERA_H
#define TAB5_CAMERA_H
/* Front camera of the Tab5 for the QR code scanner (ui/meshcore_scanner).
 *
 * Hardware, as M5Stack's factory firmware drives it: SmartSens SC202CS
 * (2 MP) on MIPI-CSI, 24 MHz clock from LEDC on GPIO 36, reset on expander
 * 0x43 P6, registers over the system I2C bus (SCCB). esp_video (Espressif)
 * runs sensor + ISP and gives 1280 x 720 RGB565 frames at 30 fps.
 *
 * Only while a scanner is on screen and aiming (meshcore_scanner_set_camera
 * hooks): a task takes each frame, the PPA cuts its centre square and makes
 * a mirrored 225 x 225 preview for the viewfinder and, every other frame, a
 * 450 x 450 picture that app/meshcore_qr_reader decodes; a code found goes
 * to meshcore_scanner_feed() in the LVGL thread. Everything is set up on
 * first use, in PSRAM (frames, previews, decoder); stopping halts the
 * stream. Failures are logged and said under the viewfinder. */
#include "esp_err.h"

/* Registers the scanner hooks and the LVGL timer; the camera itself starts
 * on first scan. LVGL thread. */
esp_err_t tab5_camera_attach(void);
#endif
