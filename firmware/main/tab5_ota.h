#ifndef TAB5_OTA_H
#define TAB5_OTA_H
/* Updates without a terminal (0.9.20): Options > Device > Update > INSTALL.
 *
 * The image comes from the GitHub Release (meshcore_update_image_ok checked
 * its address and size) and is written to the other app slot (ota_0/ota_1,
 * firmware/partitions.csv). The IDF refuses it unless it is signed with the
 * same key as the running program (CONFIG_SECURE_SIGNED_ON_UPDATE_NO_SECURE_BOOT,
 * RSA-3072): no eFuse is touched. The new program starts "on trial"
 * (CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE): if it does not reach
 * tab5_ota_confirm(), the bootloader goes back to the previous one. */
#include "lvgl/lvgl.h"
#include <stdbool.h>

/* Logs the slot in use, its state, and a program the bootloader refused. */
void tab5_ota_boot_report(void);
/* Sets the hooks of meshcore_device (meshcore_device_set_install_hooks);
 * display: the drawings an installation chunk never overlaps (0.9.22). */
void tab5_ota_attach(lv_display_t *display);
/* The program started "on trial" (first start after an update). */
bool tab5_ota_on_trial(void);
/* Keeps the running program: no going back to the previous one any more. */
void tab5_ota_confirm(void);
#endif
