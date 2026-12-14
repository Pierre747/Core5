#include "tab5_gps.h"
#include "tab5_board.h"
#include "app/meshcore_gps.h"
#include "driver/uart.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/idf_additions.h"
#include "esp_heap_caps.h"

static const char *TAG = "tab5-gps";

#define GPS_UART  UART_NUM_2
#define RX_BUFFER 2048

static void reader(void *arg)
{
    (void)arg;
    static uint8_t chunk[256];
    bool heard = false;
    for (;;) {
        int got = uart_read_bytes(GPS_UART, chunk, sizeof(chunk), pdMS_TO_TICKS(200));
        if (got > 0) {
            meshcore_gps_feed(chunk, (size_t)got, (uint32_t)(esp_timer_get_time() / 1000));
            if (!heard) {
                heard = true;
                ESP_LOGI(TAG, "first bytes from the GPS module");
            }
        }
    }
}

esp_err_t tab5_gps_start(void)
{
    const uart_config_t config = {
        .baud_rate = TAB5_GPS_BAUD,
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
    ESP_LOGI(TAG, "listening: RX G%d, TX G%d, %d bauds", TAB5_GPS_RX_PIN, TAB5_GPS_TX_PIN, TAB5_GPS_BAUD);
    return ESP_OK;
}
