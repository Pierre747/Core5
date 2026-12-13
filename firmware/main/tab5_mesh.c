#include "tab5_mesh.h"
#include "app/meshcore_attr.h"
#include "app/meshcore_companion.h"
#include "driver/uart.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "lvgl/lvgl.h"

static const char *TAG = "c6l";

#define MESH_UART UART_NUM_1
#define MESH_BAUD 115200
#define GROVE_YELLOW 53
#define GROVE_WHITE 54
#define RX_BUFFER 4096
#define TICK_MS 20

static meshcore_companion_t companion MESHCORE_PSRAM_BSS; /* about 21 KB (512 keys, 0.9.14) */
static bool swapped;              /* RX on the white wire */
static bool wiring_known;         /* the C6L answered on this wiring: keep it */
static unsigned int silent_seen;  /* silent start-ups already handled */
static int64_t gps_epoch;         /* last GPS time, and when */
static uint32_t gps_epoch_ms;
static bool clock_request;        /* send the time to the radio at the next tick */
static uint32_t busy_us;          /* time spent in tick(), for the perf line */

static uint32_t uptime_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

static size_t write_bytes(const uint8_t *data, size_t length, void *user)
{
    (void)user;
    int n = uart_write_bytes(MESH_UART, data, length);
    return n < 0 ? 0 : (size_t)n;
}

static void log_line(const char *line, void *user)
{
    (void)user;
    ESP_LOGI(TAG, "%s", line);
}

static esp_err_t set_pins(void)
{
    int rx = swapped ? GROVE_WHITE : GROVE_YELLOW, tx = swapped ? GROVE_YELLOW : GROVE_WHITE;
    ESP_RETURN_ON_ERROR(uart_set_pin(MESH_UART, tx, rx, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE), TAG, "pins");
    uart_flush_input(MESH_UART);
    ESP_LOGI(TAG, "Grove port: RX G%d, TX G%d, %d bauds", rx, tx, MESH_BAUD);
    return ESP_OK;
}

static void tick_body(void);

static void tick(lv_timer_t *t)
{
    (void)t;
    int64_t t0 = esp_timer_get_time();
    tick_body();
    busy_us += (uint32_t)(esp_timer_get_time() - t0);
}

uint32_t tab5_mesh_busy_us(void) { return busy_us; }

static void tick_body(void)
{
    uint32_t now = uptime_ms();
    if (gps_epoch != 0)
        meshcore_companion_set_host_time(&companion, (uint32_t)(gps_epoch + (now - gps_epoch_ms) / 1000U), now);
    if (clock_request) {
        clock_request = false;
        meshcore_companion_request_clock(&companion);
    }
    static uint8_t chunk[256];
    for (int round = 0; round < 8; ++round) { /* at most 2 KB per tick */
        int got = uart_read_bytes(MESH_UART, chunk, sizeof(chunk), 0);
        if (got <= 0)
            break;
        meshcore_companion_feed(&companion, chunk, (size_t)got, now);
    }
    meshcore_companion_tick(&companion, now);
    if (!wiring_known && meshcore_companion_state(&companion) == MESHCORE_COMPANION_READY) {
        wiring_known = true; /* 0.4.2: after an unplug it swapped pins for nothing */
        ESP_LOGI(TAG, "wiring found: RX G%d, TX G%d (kept from now on)", swapped ? GROVE_WHITE : GROVE_YELLOW,
                 swapped ? GROVE_YELLOW : GROVE_WHITE);
    }
    unsigned int silent = meshcore_companion_silent_starts(&companion);
    if (silent != silent_seen && wiring_known) {
        silent_seen = silent; /* unplugged: wait on the wiring that worked */
    } else if (silent != silent_seen) { /* not a word: maybe the wires are the other way */
        silent_seen = silent;
        swapped = !swapped;
        if (silent == 1)
            ESP_LOGW(TAG, "no answer from the Unit C6L: trying the other wiring");
        else if (silent % 10 == 0)
            ESP_LOGW(TAG, "still no answer from the Unit C6L after %u attempts: is it plugged in, with the MeshCore "
                     "companion firmware for the Grove port?", silent);
        set_pins();
    }
}

esp_err_t tab5_mesh_start(meshcore_model_t *model)
{
    const uart_config_t config = {
        .baud_rate = MESH_BAUD,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_RETURN_ON_ERROR(uart_driver_install(MESH_UART, RX_BUFFER, 0, 0, NULL, 0), TAG, "UART driver");
    ESP_RETURN_ON_ERROR(uart_param_config(MESH_UART, &config), TAG, "UART settings");
    ESP_RETURN_ON_ERROR(set_pins(), TAG, "UART pins");
    if (!meshcore_companion_init(&companion, model, write_bytes, NULL))
        return ESP_ERR_INVALID_ARG;
    meshcore_companion_set_log(&companion, log_line, NULL);
    if (lv_timer_create(tick, TICK_MS, NULL) == NULL)
        return ESP_ERR_NO_MEM;
    meshcore_companion_start(&companion, uptime_ms());
    return ESP_OK;
}

void tab5_mesh_set_time(int64_t epoch)
{
    gps_epoch = epoch;
    gps_epoch_ms = uptime_ms();
}

void tab5_mesh_sync_clock(int64_t epoch)
{
    tab5_mesh_set_time(epoch);
    clock_request = true;
}
