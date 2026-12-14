#include "tab5_usb_radio.h"
#include "app/meshcore_attr.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/stream_buffer.h"
#include "freertos/task.h"
#include "freertos/idf_additions.h"
#include "esp_heap_caps.h"
#include "tab5_board.h"
#include "usb/cdc_acm_host.h"
#include "usb/usb_host.h"
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

static const char *TAG = "usb-radio";

#define RX_SIZE 8192           /* about 4 s of a busy companion before the LVGL thread reads it */
#define LIB_STACK 3072
#define CONNECT_STACK 3072
#define OPEN_TIMEOUT_MS 1000
#define TX_TIMEOUT_MS 200

static bool started;
static StreamBufferHandle_t rx;
static StaticStreamBuffer_t rx_struct;
static uint8_t rx_storage[RX_SIZE + 1] MESHCORE_PSRAM_BSS;
static cdc_acm_dev_hdl_t dev;       /* set and cleared by the connect task */
static atomic_bool present;
static atomic_bool gone;            /* the device went away: the connect task closes it */
static atomic_uint dropped;         /* bytes lost because the buffer was full */
static TaskHandle_t connect_task;
static SemaphoreHandle_t lock;      /* a write and the close never overlap */
static StaticSemaphore_t lock_struct;
static char ids[16];                /* "239a:8029" */
static uint16_t seen_vid, seen_pid; /* last device enumerated */
static atomic_bool unopened;        /* 0.9.31: a device is plugged in but is no serial port */
static uint16_t open_vid;           /* vendor ID of the open device */

/* USB host library events (enumeration, freeing): its own task. */
static void lib_task(void *arg)
{
    (void)arg;
    for (;;) {
        uint32_t flags = 0;
        usb_host_lib_handle_events(portMAX_DELAY, &flags);
        if (flags & USB_HOST_LIB_EVENT_FLAGS_NO_CLIENTS)
            usb_host_device_free_all();
    }
}

/* From the USB host context: note what was plugged in and wake the task
 * that opens it (it cannot be opened here). */
static void new_device(usb_device_handle_t usb_dev)
{
    const usb_device_desc_t *desc = NULL;
    if (usb_host_get_device_descriptor(usb_dev, &desc) == ESP_OK && desc != NULL) {
        seen_vid = desc->idVendor;
        seen_pid = desc->idProduct;
    }
    if (connect_task != NULL)
        xTaskNotifyGive(connect_task);
}

static bool received(const uint8_t *data, size_t length, void *user)
{
    (void)user;
    size_t sent = xStreamBufferSend(rx, data, length, 0);
    if (sent < length)
        atomic_fetch_add(&dropped, (unsigned int)(length - sent));
    return true;
}

static void device_event(const cdc_acm_host_dev_event_data_t *event, void *user)
{
    (void)user;
    if (event->type == CDC_ACM_HOST_DEVICE_DISCONNECTED) {
        atomic_store(&present, false);
        atomic_store(&gone, true);
        if (connect_task != NULL)
            xTaskNotifyGive(connect_task);
    } else if (event->type == CDC_ACM_HOST_ERROR) {
        ESP_LOGW(TAG, "USB device error %d", event->data.error);
    }
}

/* Opens the first CDC-ACM device, closes it when it goes away. */
static void connect_loop(void *arg)
{
    (void)arg;
    const cdc_acm_host_device_config_t config = {
        .connection_timeout_ms = OPEN_TIMEOUT_MS,
        .out_buffer_size = 512,
        .in_buffer_size = 512,
        .event_cb = device_event,
        .data_cb = received,
        .user_arg = NULL,
    };
    for (;;) {
        if (atomic_load(&gone) && dev != NULL) {
            xSemaphoreTake(lock, portMAX_DELAY);
            cdc_acm_host_close(dev);
            dev = NULL;
            xSemaphoreGive(lock);
            ids[0] = '\0';
            atomic_store(&gone, false);
            ESP_LOGI(TAG, "USB companion unplugged");
        }
        if (dev == NULL) {
            cdc_acm_dev_hdl_t h = NULL;
            if (cdc_acm_host_open(CDC_HOST_ANY_VID, CDC_HOST_ANY_PID, 0, &config, &h) == ESP_OK) {
                /* DTR on: the nRF52 USB serial (TinyUSB) talks only to an open
                 * port. RTS off: on an ESP32's own USB serial, RTS alone does
                 * not reset it. */
                cdc_acm_line_coding_t coding = {.dwDTERate = 115200, .bCharFormat = 0, .bParityType = 0,
                                                .bDataBits = 8};
                (void)cdc_acm_host_line_coding_set(h, &coding);
                (void)cdc_acm_host_set_control_line_state(h, true, false);
                xStreamBufferReset(rx);
                snprintf(ids, sizeof(ids), "%04x:%04x", seen_vid, seen_pid);
                open_vid = seen_vid;
                atomic_store(&unopened, false);
                dev = h;
                atomic_store(&gone, false);
                atomic_store(&present, true);
                ESP_LOGI(TAG, "USB serial device open (%s): MeshCore companion expected", ids);
            }
        }
        /* 0.9.31: still nothing open, but something is plugged in (a
         * keyboard, a memory stick, a hub): say so, the user may expect a
         * radio there. */
        if (dev == NULL) {
            uint8_t addresses[8];
            int count = 0;
            bool plugged = usb_host_device_addr_list_fill((int)sizeof(addresses), addresses, &count) == ESP_OK &&
                           count > 0;
            if (plugged != atomic_load(&unopened)) {
                if (plugged)
                    ESP_LOGW(TAG, "USB device %04x:%04x plugged in, but it is no serial port", seen_vid, seen_pid);
                atomic_store(&unopened, plugged);
            }
        }
        /* Woken by a new device or an unplug; else try again in 2 s (a device
         * plugged in before the driver started is not announced). */
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(dev == NULL ? 2000 : portMAX_DELAY));
    }
}

esp_err_t tab5_usb_radio_start(void)
{
    if (started)
        return ESP_OK;
    lock = xSemaphoreCreateMutexStatic(&lock_struct);
    rx = xStreamBufferCreateStatic(RX_SIZE, 1, rx_storage, &rx_struct);
    ESP_RETURN_ON_FALSE(rx != NULL, ESP_ERR_NO_MEM, TAG, "receive buffer");
    ESP_RETURN_ON_ERROR(tab5_board_usb_a_power(true), TAG, "USB-A 5 V");
    const usb_host_config_t host = {.skip_phy_setup = false, .intr_flags = ESP_INTR_FLAG_LEVEL1};
    ESP_RETURN_ON_ERROR(usb_host_install(&host), TAG, "USB host");
    /* Stacks in PSRAM (0.9.26): these tasks never write the flash, and the
     * internal RAM is what the Wi-Fi and the display need. */
    if (xTaskCreatePinnedToCoreWithCaps(lib_task, "usb_lib", LIB_STACK, NULL, 10, NULL, 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) !=
        pdPASS) {
        usb_host_uninstall();
        return ESP_ERR_NO_MEM;
    }
    const cdc_acm_host_driver_config_t driver = {
        .driver_task_stack_size = 3072,
        .driver_task_priority = 10,
        .xCoreID = 1,
        .new_dev_cb = new_device,
    };
    ESP_RETURN_ON_ERROR(cdc_acm_host_install(&driver), TAG, "CDC-ACM driver");
    if (xTaskCreatePinnedToCoreWithCaps(connect_loop, "usb_radio", CONNECT_STACK, NULL, 5, &connect_task, 1,
                                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS)
        return ESP_ERR_NO_MEM;
    started = true;
    ESP_LOGI(TAG, "USB-A port ready for a MeshCore companion (USB firmware)");
    return ESP_OK;
}

bool tab5_usb_radio_started(void) { return started; }

bool tab5_usb_radio_present(void) { return started && atomic_load(&present); }

size_t tab5_usb_radio_read(uint8_t *out, size_t max)
{
    if (!started || out == NULL || max == 0)
        return 0;
    unsigned int lost = atomic_exchange(&dropped, 0);
    if (lost > 0)
        ESP_LOGW(TAG, "%u bytes from the USB companion lost (the screen was busy)", lost);
    return xStreamBufferReceive(rx, out, max, 0);
}

size_t tab5_usb_radio_write(const uint8_t *data, size_t length)
{
    if (!tab5_usb_radio_present() || data == NULL || length == 0)
        return 0;
    if (xSemaphoreTake(lock, pdMS_TO_TICKS(TX_TIMEOUT_MS)) != pdTRUE)
        return 0;
    size_t sent = 0;
    if (dev != NULL && !atomic_load(&gone))
        sent = cdc_acm_host_data_tx_blocking(dev, data, length, TX_TIMEOUT_MS) == ESP_OK ? length : 0;
    xSemaphoreGive(lock);
    return sent;
}

void tab5_usb_radio_flush(void)
{
    if (started)
        xStreamBufferReset(rx);
}

const char *tab5_usb_radio_ids(void) { return tab5_usb_radio_present() ? ids : ""; }

bool tab5_usb_radio_unopened(char ids_out[16])
{
    bool u = atomic_load(&unopened);
    if (ids_out != NULL)
        snprintf(ids_out, 16, "%04x:%04x", seen_vid, seen_pid);
    return u;
}

uint16_t tab5_usb_radio_vid(void) { return atomic_load(&present) ? open_vid : 0; }
