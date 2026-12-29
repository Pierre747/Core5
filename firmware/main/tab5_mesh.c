#include "tab5_mesh.h"
#include "app/meshcore_attr.h"
#include "app/meshcore_companion.h"
#include "app/meshcore_radio_link.h"
#include "tab5_usb_radio.h"
#include "tab5_ble_radio.h"
#include "tab5_gps.h"
#include "tab5_wifi.h"
#include "ui/meshcore_device.h"
#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "lvgl/lvgl.h"

static const char *TAG = "radio"; /* 0.9.41: "c6l" before (any radio now) */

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
static meshcore_radio_port_t port = MESHCORE_RADIO_PORT_GROVE; /* where the companion protocol runs (0.9.26) */
static bool port_ready_logged;
static meshcore_grove_watch_t grove_watch; /* 0.9.28: a radio left on the Grove port while USB is used */
static bool grove_warned;
static uint32_t grove_seen_at; /* 0.9.29: last time the Grove radio was known to answer (0: never) */
/* 0.9.31: the device on the USB-A port, to tell the user when it cannot work. */
static uint32_t usb_open_at, usb_unopened_at; /* 0: not now */
static bool usb_answered;
static meshcore_usb_problem_t usb_told;
static bool grove_lent; /* 0.9.53: the Grove pins left to the GPS (issue #4) */

static uint32_t uptime_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

static size_t write_bytes(const uint8_t *data, size_t length, void *user)
{
    (void)user;
    if (port == MESHCORE_RADIO_PORT_USB)
        return tab5_usb_radio_write(data, length);
    if (port == MESHCORE_RADIO_PORT_BLE)
        return tab5_ble_radio_write(data, length);
    if (port == MESHCORE_RADIO_PORT_NONE)
        return 0;
    int n = uart_write_bytes(MESH_UART, data, length);
    return n < 0 ? 0 : (size_t)n;
}

static const char *port_name(meshcore_radio_port_t p)
{
    return p == MESHCORE_RADIO_PORT_USB     ? "USB-A port"
           : p == MESHCORE_RADIO_PORT_BLE   ? "Bluetooth"
           : p == MESHCORE_RADIO_PORT_GROVE ? "Grove port"
                                            : "no port";
}

/* 0.9.26: the port follows the Options (automatic, Grove, USB) and what is
 * plugged into the USB-A port; a change starts the companion again. */
static void choose_port(uint32_t now)
{
    meshcore_radio_link_mode_t mode = (meshcore_radio_link_mode_t)meshcore_device_prefs()->radio_link;
    if (mode != MESHCORE_RADIO_LINK_GROVE && !tab5_usb_radio_started() && tab5_usb_radio_start() != ESP_OK) {
        static bool told;
        if (!told)
            ESP_LOGE(TAG, "USB-A port unavailable: only the Grove port is used");
        told = true;
    }
    bool usb = tab5_usb_radio_present();
    /* 0.9.31: what the USB-A port holds, and whether it can work. */
    char unopened_ids[16] = "";
    bool unopened = !usb && tab5_usb_radio_unopened(unopened_ids);
    if (usb && usb_open_at == 0) {
        usb_open_at = now != 0 ? now : 1;
        usb_answered = false;
    } else if (!usb) {
        usb_open_at = 0;
        usb_answered = false;
    }
    if (unopened && usb_unopened_at == 0)
        usb_unopened_at = now != 0 ? now : 1;
    else if (!unopened)
        usb_unopened_at = 0;
    /* 0.9.51: any frame from it proves a companion (issue #2: a Xiao S3 that
     * answered, then lost a burst of contacts, was called "not compatible"). */
    if (usb && port == MESHCORE_RADIO_PORT_USB &&
        (meshcore_companion_state(&companion) == MESHCORE_COMPANION_READY || meshcore_companion_answered(&companion) > 0))
        usb_answered = true;
    meshcore_usb_seen_t seen = {.unopened = unopened,
                                .unopened_ms = unopened ? now - usb_unopened_at : 0,
                                .open = usb,
                                .vid = tab5_usb_radio_vid(),
                                .answered = usb_answered,
                                .open_ms = usb ? now - usb_open_at : 0,
                                .not_used = mode == MESHCORE_RADIO_LINK_BLUETOOTH || mode == MESHCORE_RADIO_LINK_GROVE};
    meshcore_usb_problem_t problem = meshcore_radio_link_usb_problem(&seen);
    if (problem != usb_told) {
        static const char *const why[] = {"", "it is no serial port", "its USB-to-serial chip (PL2303) has no driver",
                                          "it does not answer as a MeshCore companion (USB firmware needed)"};
        if (problem != MESHCORE_USB_FINE)
            ESP_LOGW(TAG, "USB-A port: %s cannot be used: %s", usb ? tab5_usb_radio_ids() : unopened_ids, why[problem]);
        usb_told = problem;
    }
    /* In AUTOMATIC, a USB board that cannot work gives the Grove port back. */
    bool usb_usable = usb && (mode == MESHCORE_RADIO_LINK_USB ||
                              (problem != MESHCORE_USB_BRIDGE && problem != MESHCORE_USB_NO_COMPANION));
    /* 0.9.36: a companion over Bluetooth: kept connected in the Bluetooth
     * mode, and in automatic once one is paired. */
    const meshcore_prefs_t *prefs = meshcore_device_prefs();
    bool ble_wanted = mode == MESHCORE_RADIO_LINK_BLUETOOTH ||
                      (mode == MESHCORE_RADIO_LINK_AUTO && prefs->ble_address[0] != '\0');
    meshcore_ble_found_t paired;
    bool forget = false;
    if (tab5_ble_radio_poll(now, tab5_wifi_c6_ready(), ble_wanted, prefs->ble_address, prefs->ble_type,
                            prefs->ble_name, &paired, &forget)) {
        meshcore_prefs_t p = *prefs;
        meshcore_prefs_ble_paired(&p, paired.address, paired.type, paired.name); /* 0.9.40: the one before kept */
        meshcore_device_set_prefs(&p);
        ESP_LOGI(TAG, "Bluetooth companion paired and kept: %s (%s)", paired.name, paired.address);
    }
    (void)forget; /* 0.9.40: the Options update the settings themselves (the next companion, if any) */
    bool ble = tab5_ble_radio_present();
    meshcore_radio_port_t want = meshcore_radio_link_choose(mode, usb_usable, ble);
    /* 0.9.53 (issue #4): in AUTOMATIC, a GPS found on the Grove port keeps
     * it; the radio waits for a USB or Bluetooth companion. */
    if (mode == MESHCORE_RADIO_LINK_AUTO && want == MESHCORE_RADIO_PORT_GROVE && tab5_gps_grove_found())
        want = MESHCORE_RADIO_PORT_NONE;
    if (want != port) {
        /* 0.9.42: clearer at start: "waiting (Bluetooth mode)" rather than
         * "no port (was the Grove port)", and no "was the no port". */
        if (want == MESHCORE_RADIO_PORT_NONE)
            ESP_LOGI(TAG, "radio link: waiting for the radio (%s mode)",
                     meshcore_radio_link_mode_name((meshcore_radio_link_mode_t)mode));
        else if (port == MESHCORE_RADIO_PORT_NONE)
            ESP_LOGI(TAG, "radio link: %s", port_name(want));
        else
            ESP_LOGI(TAG, "radio link: %s (was the %s)", port_name(want), port_name(port));
        /* A short USB cut (a hub reset) must not forget a radio heard on the
         * Grove port just before (0.9.29). */
        bool grove_was_ready = (port == MESHCORE_RADIO_PORT_GROVE &&
                                meshcore_companion_state(&companion) == MESHCORE_COMPANION_READY) ||
                               (grove_seen_at != 0 && now - grove_seen_at < MESHCORE_GROVE_WATCH_GONE_MS);
        if (want == MESHCORE_RADIO_PORT_USB || want == MESHCORE_RADIO_PORT_BLE) /* 0.9.36: Bluetooth too */
            meshcore_grove_watch_start(&grove_watch, now, grove_was_ready);
        else
            meshcore_grove_watch_stop(&grove_watch);
        port = want;
        port_ready_logged = false;
        uart_flush_input(MESH_UART);
        tab5_usb_radio_flush();
        tab5_ble_radio_flush();
        meshcore_companion_start(&companion, now);
    }
    bool ready = meshcore_companion_state(&companion) == MESHCORE_COMPANION_READY;
    bool grove_also = (port == MESHCORE_RADIO_PORT_USB || port == MESHCORE_RADIO_PORT_BLE) &&
                      meshcore_grove_watch_present(&grove_watch, now);
    if (grove_also || (port == MESHCORE_RADIO_PORT_GROVE && meshcore_companion_state(&companion) == MESHCORE_COMPANION_READY))
        grove_seen_at = now != 0 ? now : 1;
    if (grove_also != grove_warned) {
        if (grove_also)
            ESP_LOGW(TAG, "two radios: the %s one is used, the one on the Grove port still answers (unplug it)",
                     port == MESHCORE_RADIO_PORT_BLE ? "Bluetooth" : "USB");
        else
            ESP_LOGI(TAG, "%s", port == MESHCORE_RADIO_PORT_USB || port == MESHCORE_RADIO_PORT_BLE
                                    ? "Grove port: no radio answers any more"
                                    : "two radios: the other one is gone, the Grove port is used again");
        grove_warned = grove_also;
    }
    meshcore_radio_link_status_t st = {.available = true, .port = port, .usb_present = usb, .ready = ready,
                                       .grove_also = grove_also, .usb_problem = problem, .mode = mode};
    snprintf(st.usb_ids, sizeof(st.usb_ids), "%s", usb ? tab5_usb_radio_ids() : unopened ? unopened_ids : "");
    if (ready) {
        const meshcore_companion_info_t *info = meshcore_companion_info(&companion);
        snprintf(st.device, sizeof(st.device), "%s", info->manufacturer[0] ? info->manufacturer : "MeshCore");
        st.battery_mv = info->has_battery ? info->battery_mv : 0; /* 0.9.40 */
        if (!port_ready_logged)
            ESP_LOGI(TAG, "radio ready on the %s: %s%s%s", port_name(port), st.device,
                     port == MESHCORE_RADIO_PORT_USB ? ", USB " : port == MESHCORE_RADIO_PORT_BLE ? ", " : "",
                     port == MESHCORE_RADIO_PORT_USB   ? tab5_usb_radio_ids()
                     : port == MESHCORE_RADIO_PORT_BLE ? meshcore_ble_status()->peer_name
                                                       : "");
        port_ready_logged = true;
    }
    meshcore_radio_link_publish(&st);
}

static void log_line(const char *line, void *user)
{
    (void)user;
    ESP_LOGI(TAG, "%s", line);
}

static esp_err_t set_pins_quiet(bool quiet)
{
    int rx = swapped ? GROVE_WHITE : GROVE_YELLOW, tx = swapped ? GROVE_YELLOW : GROVE_WHITE;
    ESP_RETURN_ON_ERROR(uart_set_pin(MESH_UART, tx, rx, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE), TAG, "pins");
    uart_flush_input(MESH_UART);
    if (!quiet)
        ESP_LOGI(TAG, "Grove port: RX G%d, TX G%d, %d bauds", rx, tx, MESH_BAUD);
    return ESP_OK;
}

static esp_err_t set_pins(void) { return set_pins_quiet(false); }

/* 0.9.53 (issue #4): while the radio runs elsewhere (USB, Bluetooth or no
 * port) and the GPS listens on the Grove port, nothing drives its wires: the
 * radio's TX held the white wire high, against a Unit GPS sending on it. */
static void lend_grove(void)
{
    bool lend = port != MESHCORE_RADIO_PORT_GROVE && tab5_gps_grove_wanted();
    if (lend == grove_lent)
        return;
    grove_lent = lend;
    if (lend) {
        gpio_set_direction(GROVE_YELLOW, GPIO_MODE_INPUT);
        gpio_set_direction(GROVE_WHITE, GPIO_MODE_INPUT);
        uart_flush_input(MESH_UART);
        static bool told;
        if (!told)
            ESP_LOGI(TAG, "Grove port left to the GPS (radio link: %s)", port_name(port));
        told = true;
    } else {
        set_pins_quiet(true);
    }
}

static void tick_body(void);

static void tick(lv_timer_t *t)
{
    (void)t;
    int64_t t0 = esp_timer_get_time();
    tick_body();
    uint32_t spent = (uint32_t)(esp_timer_get_time() - t0);
    busy_us += spent;
    /* 0.9.53 (issue #6): a pass that holds the screen, told (at most every
     * 10 s) so a frozen screen shows its cause in the log. */
    static uint32_t told_at;
    uint32_t now = uptime_ms();
    if (spent >= 500000U && (told_at == 0 || now - told_at >= 10000U)) {
        told_at = now != 0 ? now : 1;
        ESP_LOGW(TAG, "radio link: one pass took %u ms (the screen waited)", (unsigned)(spent / 1000U));
    }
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
    choose_port(now);
    lend_grove();
    static uint8_t chunk[256];
    for (int round = 0; round < 8; ++round) { /* at most 2 KB per tick */
        int got;
        if (port == MESHCORE_RADIO_PORT_USB) {
            got = (int)tab5_usb_radio_read(chunk, sizeof(chunk));
        } else if (port == MESHCORE_RADIO_PORT_BLE) {
            got = (int)tab5_ble_radio_read(chunk, sizeof(chunk));
        } else {
            got = uart_read_bytes(MESH_UART, chunk, sizeof(chunk), 0);
            if (port == MESHCORE_RADIO_PORT_NONE)
                got = 0; /* read and dropped */
        }
        if (got <= 0)
            break;
        meshcore_companion_feed(&companion, chunk, (size_t)got, now);
    }
    if (grove_lent) {
        uart_flush_input(MESH_UART); /* the GPS's sentences: not for the radio */
    } else if (port == MESHCORE_RADIO_PORT_USB || port == MESHCORE_RADIO_PORT_BLE) {
        /* 0.9.28: a radio left on the Grove port: asked every 10 s, its
         * answers only tell that it is there. */
        uint8_t ask[4];
        size_t n = meshcore_grove_watch_poll(&grove_watch, now, ask, sizeof(ask));
        if (n > 0)
            uart_write_bytes(MESH_UART, ask, n);
        int got;
        while ((got = uart_read_bytes(MESH_UART, chunk, sizeof(chunk), 0)) > 0)
            meshcore_grove_watch_feed(&grove_watch, chunk, (size_t)got, now);
    } else if (port != MESHCORE_RADIO_PORT_GROVE) {
        uart_flush_input(MESH_UART); /* a C6L still plugged in: its bytes are not for this link */
    }
    meshcore_companion_tick(&companion, now);
    /* 0.9.52 (issue #2): a USB companion that stopped answering after a
     * failed transfer: the board is opened again (the driver no longer reads
     * a pipe that failed). Only then, never on the failure itself. */
    if (port == MESHCORE_RADIO_PORT_USB && meshcore_companion_state(&companion) == MESHCORE_COMPANION_WAITING &&
        tab5_usb_radio_recover())
        ESP_LOGI(TAG, "USB companion opened again after a failed transfer");
    if (port != MESHCORE_RADIO_PORT_GROVE) /* the Grove wiring is not guessed from another port's silence */
        silent_seen = meshcore_companion_silent_starts(&companion);
    if (!wiring_known && port == MESHCORE_RADIO_PORT_GROVE && meshcore_companion_state(&companion) == MESHCORE_COMPANION_READY) {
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
            ESP_LOGW(TAG, "no answer on the Grove port: trying the other wiring");
        else if (silent % 10 == 0)
            ESP_LOGW(TAG, "still no radio on the Grove port after %u attempts (fine without a Unit C6L: a USB "
                     "companion is used as soon as it is plugged in)", silent);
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
