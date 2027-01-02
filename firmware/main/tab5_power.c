#include "tab5_power.h"
#include "app/meshcore_battery.h"
#include "app/meshcore_quick_charge.h"
#include "tab5_board.h"
#include "tab5_boot_guard.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "lvgl/lvgl.h"
#include <stdio.h>

static const char *TAG = "battery";

#define PERIOD_MS 2000
#define SHUNT_UV_PER_MA 5 /* 5 mΩ */

static meshcore_model_t *model;
static meshcore_battery_t battery;
static uint32_t last_mv;
static int32_t last_ma; /* positive into the pack */
static unsigned int errors;
static meshcore_quick_charge_t quick; /* 1.1.1, issue #9 */

static void read_once(void)
{
    uint32_t mv = 0;
    int32_t shunt_uv = 0;
    bool usb = false;
    if (tab5_board_power_read(&mv, &shunt_uv, &usb) != ESP_OK) {
        if (errors++ == 0)
            ESP_LOGW(TAG, "power monitor not answering");
        return;
    }
    /* The INA226 reads positive while the pack discharges (ESPHome's Tab5
     * description); CORE5 counts current into the pack as positive. */
    int32_t ma = -shunt_uv / SHUNT_UV_PER_MA;
    bool was_present = battery.present, was_external = battery.external, was_charging = battery.charging;
    meshcore_battery_feed(&battery, mv, ma, usb, (uint32_t)(esp_timer_get_time() / 1000));
    last_mv = mv;
    last_ma = ma;
    if (battery.present != was_present || battery.external != was_external || battery.charging != was_charging)
        ESP_LOGI(TAG, "%s, USB-C %s, %s: %lu.%02lu V, %+ld mA, level %u %%",
                 battery.present ? "pack present" : "no pack", usb ? "connected" : "not connected",
                 battery.charging ? "charging" : "not charging", (unsigned long)(mv / 1000U),
                 (unsigned long)(mv / 10U % 100U), (long)ma, (unsigned)battery.shown);
    if (meshcore_quick_charge_feed(&quick, battery.present, (uint32_t)(esp_timer_get_time() / 1000))) {
        esp_err_t err = tab5_board_quick_charge(quick.allowed);
        ESP_LOGI(TAG, "quick charge %s%s", quick.allowed ? "allowed (a pack for a minute)" : "off (no pack)",
                 err == ESP_OK ? "" : ": NOT SET, I/O expander error (tried again at the next reading)");
        if (err != ESP_OK)
            quick.allowed = !quick.allowed; /* the pin did not change: seen as a change again next time */
    }
    meshcore_device_status_t d = *meshcore_model_device(model);
    meshcore_battery_apply(&battery, &d);
    meshcore_model_set_device(model, &d); /* notifies only when the bar changes */
}

static void tick(lv_timer_t *t)
{
    (void)t;
    read_once();
}

esp_err_t tab5_power_start(meshcore_model_t *m)
{
    if (m == NULL)
        return ESP_ERR_INVALID_ARG;
    model = m;
    meshcore_battery_init(&battery);
    meshcore_quick_charge_init(&quick, tab5_boot_guard_brownouts() > 0); /* 1.1.5: USB resets during brown-outs too */
    if (quick.brownout)
        ESP_LOGI(TAG, "quick charge off for this run: it began after a brown-out");
    esp_err_t err = tab5_board_power_init();
    if (err != ESP_OK)
        return err;
    read_once();
    return lv_timer_create(tick, PERIOD_MS, NULL) != NULL ? ESP_OK : ESP_ERR_NO_MEM;
}

void tab5_power_describe(char *out, size_t size)
{
    if (out == NULL || size == 0)
        return;
    if (!battery.present)
        snprintf(out, size, "no pack (%lu mV), USB-C %s", (unsigned long)last_mv, battery.external ? "yes" : "no");
    else
        snprintf(out, size, "%lu mV, %+ld mA, %u %%%s%s", (unsigned long)last_mv, (long)last_ma, (unsigned)battery.shown,
                 battery.external ? ", USB-C" : "", battery.charging ? ", charging" : "");
}
