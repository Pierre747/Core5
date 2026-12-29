#include "tab5_gps.h"
#include "tab5_board.h"
#include "app/meshcore_gps.h"
#include "app/meshcore_gps_hunt.h"
#include "driver/uart.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/idf_additions.h"
#include "esp_heap_caps.h"
#include <stdatomic.h>

static const char *TAG = "tab5-gps";

#define GPS_UART  UART_NUM_2
#define RX_BUFFER 2048

/* 0.9.53 (issue #4): the Grove port is shared with the radio link; while the
 * GPS listens there (or was found there) the radio lets go of its pins. */
static atomic_bool grove_wanted, grove_found;

bool tab5_gps_grove_wanted(void) { return atomic_load(&grove_wanted); }
bool tab5_gps_grove_found(void) { return atomic_load(&grove_found); }

static uint32_t now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

/* 0.9.51: listens on one line (socket and speed) of the hunt. */
static void listen_on(const meshcore_gps_line_t *line)
{
    bool grove = line->port == MESHCORE_GPS_PORT_GROVE;
    /* Only the receiving pin moves: TX stays on G6 from the start (setting it
     * again warned "GPIO 6 is not usable" at each round, 0.9.52); on the
     * Grove port nothing is driven. */
    esp_err_t err = uart_set_pin(GPS_UART, UART_PIN_NO_CHANGE, grove ? TAB5_GPS_GROVE_RX_PIN : TAB5_GPS_RX_PIN,
                                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if (err == ESP_OK)
        err = uart_set_baudrate(GPS_UART, line->baud);
    if (err != ESP_OK)
        ESP_LOGW(TAG, "cannot listen on %s at %lu bauds: %s", meshcore_gps_port_name(line->port),
                 (unsigned long)line->baud, esp_err_to_name(err));
    uart_flush_input(GPS_UART);
}

static void reader(void *arg)
{
    (void)arg;
    static uint8_t chunk[256];
    static meshcore_gps_hunt_t hunt;
    meshcore_gps_snapshot_t snap;
    bool was_found = false, said_none = false;
    uint32_t started = now_ms();
    meshcore_gps_snapshot(&snap);
    meshcore_gps_hunt_start(&hunt, snap.sentences, started);
    for (;;) {
        int got = uart_read_bytes(GPS_UART, chunk, sizeof(chunk), pdMS_TO_TICKS(200));
        uint32_t now = now_ms();
        if (got > 0)
            meshcore_gps_feed(chunk, (size_t)got, now);
        meshcore_gps_snapshot(&snap);
        if (meshcore_gps_hunt_tick(&hunt, snap.sentences, now))
            listen_on(meshcore_gps_hunt_line(&hunt));
        bool found = meshcore_gps_hunt_found(&hunt);
        bool on_grove = meshcore_gps_hunt_line(&hunt)->port == MESHCORE_GPS_PORT_GROVE;
        atomic_store(&grove_wanted, on_grove);
        atomic_store(&grove_found, on_grove && found);
        if (found != was_found) {
            const meshcore_gps_line_t *line = meshcore_gps_hunt_line(&hunt);
            if (found)
                ESP_LOGI(TAG, "GPS found on %s at %lu bauds", meshcore_gps_port_name(line->port),
                         (unsigned long)line->baud);
            else
                ESP_LOGW(TAG, "GPS silent on %s for %u s: looking for it again", meshcore_gps_port_name(line->port),
                         MESHCORE_GPS_HUNT_LOST_MS / 1000u);
            was_found = found;
        }
        /* Once, after a whole round without anything (no module plugged). */
        if (!found && !said_none && !snap.present &&
            (uint32_t)(now - started) >= meshcore_gps_hunt_line_count() * MESHCORE_GPS_HUNT_DWELL_MS + 1000u) {
            ESP_LOGI(TAG, "no GPS heard on the M5-Bus nor the Grove port (still listening)");
            said_none = true;
        }
    }
}

esp_err_t tab5_gps_start(void)
{
    const meshcore_gps_line_t *first = meshcore_gps_hunt_line_at(0);
    const uart_config_t config = {
        .baud_rate = (int)first->baud,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_RETURN_ON_ERROR(uart_driver_install(GPS_UART, RX_BUFFER, 0, 0, NULL, 0), TAG, "UART driver");
    ESP_RETURN_ON_ERROR(uart_param_config(GPS_UART, &config), TAG, "UART settings");
    ESP_RETURN_ON_ERROR(uart_set_pin(GPS_UART, TAB5_GPS_TX_PIN, TAB5_GPS_RX_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE),
                        TAG, "UART pins");
    meshcore_gps_reset();
    /* Its stack in PSRAM (0.9.26): it reads the UART and parses, nothing more. */
    if (xTaskCreatePinnedToCoreWithCaps(reader, "gps", 4096, NULL, 5, NULL, tskNO_AFFINITY, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) !=
        pdPASS)
        return ESP_ERR_NO_MEM;
    ESP_LOGI(TAG, "listening: M5-Bus (RX G%d, TX G%d) and Grove port (RX G%d), 115 200, 38 400 or 9 600 bauds",
             TAB5_GPS_RX_PIN, TAB5_GPS_TX_PIN, TAB5_GPS_GROVE_RX_PIN);
    return ESP_OK;
}
