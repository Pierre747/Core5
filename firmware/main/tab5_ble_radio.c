#include "tab5_ble_radio.h"
#include "app/meshcore_attr.h"
#include "eh_host_feat_bt.h"
#include "esp_hosted_bt_host_stack.h"
#include "esp_timer.h"
#include "tab5_wifi.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/stream_buffer.h"
#include "freertos/task.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "store/config/ble_store_config.h"
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

void ble_store_config_init(void);

static const char *TAG = "ble-radio";

#define RX_SIZE 4096
#define QUEUE 8              /* frames waiting to be written */
#define CONNECT_MS 8000      /* a companion not answering for that long: given up */
#define RETRY_FIRST_MS 5000U /* the paired companion, again after that, doubling */
#define RETRY_MAX_MS 60000U
#define MTU 247
#define SYNC_MS 10000U       /* 0.9.37: the ESP32-C6 silent over HCI for that long: said */
#define UNNAMED_MAX 32       /* devices without a name counted per search */

typedef enum { STACK_OFF, STACK_STARTING, STACK_UP, STACK_FAILED } stack_t_;

static SemaphoreHandle_t lock;
static StaticSemaphore_t lock_struct;
static StreamBufferHandle_t rx;
static StaticStreamBuffer_t rx_struct;
static uint8_t rx_storage[RX_SIZE + 1] MESHCORE_PSRAM_BSS;

static volatile stack_t_ stack;
static uint8_t own_addr_type;
static volatile bool synced;
static volatile uint32_t host_started_ms; /* 0.9.37: when NimBLE was started, 0 not yet */
static uint8_t unnamed[UNNAMED_MAX][6];
static size_t unnamed_count, unnamed_more;

/* Shared with the host task, under lock. */
static meshcore_ble_status_t st;
static uint16_t conn = BLE_HS_CONN_HANDLE_NONE;
static uint16_t svc_start, svc_end, rx_handle, tx_handle, cccd_handle;
static bool rx_no_rsp;
static uint32_t pin = MESHCORE_BLE_DEFAULT_PIN;
static bool secured, security_asked, subscribing;
static bool notify_on; /* 0.9.37: the notifications are on (subscription done) */
static bool by_us;     /* 0.9.38: the link was dropped or stopped here: no failure to tell */
static uint8_t last_frame[MESHCORE_BLE_FRAME_MAX]; /* the frame being written, for a retry once paired */
static uint16_t last_len;
static meshcore_ble_found_t target;
static bool target_new; /* connected for the first time from the Options: paired when ready */
static bool paired_now;

/* Write queue (LVGL thread in, host task out). */
static uint8_t queue[QUEUE][MESHCORE_BLE_FRAME_MAX];
static uint16_t queue_len[QUEUE];
static unsigned int q_head, q_count;
static bool writing;
static meshcore_ble_unframer_t unframer;

static uint32_t next_try, retry_wait = RETRY_FIRST_MS;
static atomic_bool present;

/* 6E400001-B5A3-F393-E0A9-E50E24DCCA9E and its two characteristics. */
static const ble_uuid128_t nus_svc = BLE_UUID128_INIT(0x9E, 0xCA, 0xDC, 0x24, 0x0E, 0xE5, 0xA9, 0xE0, 0x93, 0xF3, 0xA3,
                                                      0xB5, 0x01, 0x00, 0x40, 0x6E);
static const ble_uuid128_t nus_rx = BLE_UUID128_INIT(0x9E, 0xCA, 0xDC, 0x24, 0x0E, 0xE5, 0xA9, 0xE0, 0x93, 0xF3, 0xA3,
                                                     0xB5, 0x02, 0x00, 0x40, 0x6E);
static const ble_uuid128_t nus_tx = BLE_UUID128_INIT(0x9E, 0xCA, 0xDC, 0x24, 0x0E, 0xE5, 0xA9, 0xE0, 0x93, 0xF3, 0xA3,
                                                     0xB5, 0x03, 0x00, 0x40, 0x6E);

static void take(void) { xSemaphoreTake(lock, portMAX_DELAY); }
static void give(void) { xSemaphoreGive(lock); }

static int gap_event(struct ble_gap_event *event, void *arg);

/* ---- Writes ------------------------------------------------------------- */

static int written(uint16_t conn_handle, const struct ble_gatt_error *error, struct ble_gatt_attr *attr, void *arg);

/* Under lock: the next queued frame, if the link is ready and idle. */
static void send_next_locked(void)
{
    if (writing || q_count == 0 || conn == BLE_HS_CONN_HANDLE_NONE || st.state != MESHCORE_BLE_READY)
        return;
    const uint8_t *f = queue[q_head];
    uint16_t n = queue_len[q_head];
    memcpy(last_frame, f, n);
    last_len = n;
    int rc = rx_no_rsp ? ble_gattc_write_no_rsp_flat(conn, rx_handle, f, n)
                       : ble_gattc_write_flat(conn, rx_handle, f, n, written, NULL);
    if (rc != 0) {
        ESP_LOGW(TAG, "write of %u bytes not sent (%d)", n, rc);
        return; /* kept: tried again with the next write or poll */
    }
    q_head = (q_head + 1) % QUEUE;
    --q_count;
    writing = !rx_no_rsp;
}

static bool needs_pairing(int status)
{
    return status == BLE_HS_ATT_ERR(BLE_ATT_ERR_INSUFFICIENT_AUTHEN) ||
           status == BLE_HS_ATT_ERR(BLE_ATT_ERR_INSUFFICIENT_ENC);
}

static void drop_locked(meshcore_ble_fail_t fail);

/* 0.9.37: MeshCore companions only take writes over an encrypted link (the
 * PIN); some let the subscription through without it. Under lock. */
static void secure_locked(uint16_t conn_handle)
{
    security_asked = true;
    ESP_LOGI(TAG, "securing the link (keys of the last pairing, or the PIN)");
    int rc = ble_gap_security_initiate(conn_handle);
    if (rc != 0 && rc != BLE_HS_EALREADY) {
        ESP_LOGW(TAG, "pairing not started (%d)", rc);
        drop_locked(MESHCORE_BLE_FAIL_PIN);
    }
}

static int written(uint16_t conn_handle, const struct ble_gatt_error *error, struct ble_gatt_attr *attr, void *arg)
{
    (void)attr;
    (void)arg;
    take();
    writing = false;
    if (error != NULL && error->status != 0 && needs_pairing(error->status) && !secured &&
        conn != BLE_HS_CONN_HANDLE_NONE) {
        /* Not paired yet: the frame waits at the head of the queue. */
        if (q_count < QUEUE && last_len > 0) {
            q_head = (q_head + QUEUE - 1) % QUEUE;
            memcpy(queue[q_head], last_frame, last_len);
            queue_len[q_head] = last_len;
            ++q_count;
        }
        writing = true; /* held until the link is encrypted */
        if (!security_asked)
            secure_locked(conn_handle);
        give();
        return 0;
    }
    if (error != NULL && error->status != 0)
        ESP_LOGW(TAG, "write refused by the companion (%d)", error->status);
    send_next_locked();
    give();
    return 0;
}

static void enqueue(const uint8_t *payload, size_t length, void *user)
{
    (void)user;
    if (q_count == QUEUE) {
        ESP_LOGW(TAG, "write queue full: a frame of %u bytes dropped", (unsigned)length);
        return;
    }
    unsigned int at = (q_head + q_count) % QUEUE;
    memcpy(queue[at], payload, length);
    queue_len[at] = (uint16_t)length;
    ++q_count;
}

size_t tab5_ble_radio_write(const uint8_t *data, size_t length)
{
    if (lock == NULL || data == NULL)
        return 0;
    take();
    meshcore_ble_unframe(&unframer, data, length, enqueue, NULL);
    send_next_locked();
    give();
    return length;
}

size_t tab5_ble_radio_read(uint8_t *out, size_t max)
{
    return rx != NULL && out != NULL ? xStreamBufferReceive(rx, out, max, 0) : 0;
}

void tab5_ble_radio_flush(void)
{
    if (rx != NULL)
        xStreamBufferReset(rx);
    if (lock != NULL) {
        take();
        q_count = 0;
        meshcore_ble_unframer_reset(&unframer);
        give();
    }
}

bool tab5_ble_radio_present(void) { return atomic_load(&present); }

/* ---- Connection: service, characteristics, subscription ---------------- */

static void drop_locked(meshcore_ble_fail_t fail)
{
    if (conn != BLE_HS_CONN_HANDLE_NONE)
        ble_gap_terminate(conn, BLE_ERR_REM_USER_CONN_TERM);
    if (conn != BLE_HS_CONN_HANDLE_NONE)
        by_us = true;
    conn = BLE_HS_CONN_HANDLE_NONE;
    st.state = MESHCORE_BLE_IDLE;
    st.fail = fail;
    atomic_store(&present, false);
}

/* 0.9.38: CANCEL in the panel, or the panel left: the search, the
 * connection or the pairing under way stops; a companion ready stays. */
static void cancel_locked(void)
{
    if (st.state == MESHCORE_BLE_SCANNING) {
        ble_gap_disc_cancel();
        st.state = MESHCORE_BLE_IDLE;
    } else if (st.state == MESHCORE_BLE_CONNECTING && conn == BLE_HS_CONN_HANDLE_NONE) {
        ble_gap_conn_cancel();
        by_us = true; /* a connection made meanwhile is closed when it comes */
        st.state = MESHCORE_BLE_IDLE;
    } else if (conn != BLE_HS_CONN_HANDLE_NONE && st.state != MESHCORE_BLE_READY) {
        drop_locked(MESHCORE_BLE_FAIL_NONE);
    } else {
        return;
    }
    st.fail = MESHCORE_BLE_FAIL_NONE;
    target_new = false;
    ESP_LOGI(TAG, "cancelled from the Options");
}

static void ready_locked(void)
{
    st.state = MESHCORE_BLE_READY;
    st.fail = MESHCORE_BLE_FAIL_NONE;
    atomic_store(&present, true);
    xStreamBufferReset(rx);
    q_count = 0;
    writing = false;
    meshcore_ble_unframer_reset(&unframer);
    if (target_new)
        paired_now = true;
    target_new = false;
    ESP_LOGI(TAG, "companion ready: %s (%s), MTU %u%s", st.peer_name, st.peer_address,
             (unsigned)ble_att_mtu(conn), rx_no_rsp ? ", writes without answer" : "");
}

static int subscribed(uint16_t conn_handle, const struct ble_gatt_error *error, struct ble_gatt_attr *attr, void *arg);

static void subscribe_locked(void)
{
    static const uint8_t on[2] = {1, 0};
    subscribing = true;
    int rc = ble_gattc_write_flat(conn, cccd_handle, on, sizeof(on), subscribed, NULL);
    if (rc != 0) {
        ESP_LOGW(TAG, "subscription not sent (%d)", rc);
        drop_locked(MESHCORE_BLE_FAIL_NOT_MESHCORE);
    }
}

static int subscribed(uint16_t conn_handle, const struct ble_gatt_error *error, struct ble_gatt_attr *attr, void *arg)
{
    (void)attr;
    (void)arg;
    take();
    subscribing = false;
    if (error->status == 0) {
        notify_on = true;
        if (secured) {
            ready_locked();
        } else if (!security_asked) {
            /* 0.9.37: paired (or the keys of the last time) before it is
             * ready: the companion refuses writes on a plain link. */
            st.state = MESHCORE_BLE_PAIRING;
            secure_locked(conn_handle);
        }
    } else if (needs_pairing(error->status) && !secured && !security_asked) {
        /* The service wants an encrypted link: pair (the PIN), then again. */
        st.state = MESHCORE_BLE_PAIRING;
        secure_locked(conn_handle);
    } else {
        ESP_LOGW(TAG, "subscription refused (%d)", error->status);
        drop_locked(error->status == BLE_HS_ATT_ERR(BLE_ATT_ERR_INSUFFICIENT_AUTHEN) ? MESHCORE_BLE_FAIL_PIN
                                                                                     : MESHCORE_BLE_FAIL_NOT_MESHCORE);
    }
    give();
    return 0;
}

static int descriptor(uint16_t conn_handle, const struct ble_gatt_error *error, uint16_t chr_val_handle,
                      const struct ble_gatt_dsc *dsc, void *arg)
{
    (void)conn_handle;
    (void)chr_val_handle;
    (void)arg;
    take();
    if (error->status == 0 && dsc != NULL) {
        if (ble_uuid_cmp(&dsc->uuid.u, BLE_UUID16_DECLARE(BLE_GATT_DSC_CLT_CFG_UUID16)) == 0 && cccd_handle == 0)
            cccd_handle = dsc->handle;
    } else if (error->status == BLE_HS_EDONE) {
        if (cccd_handle == 0)
            cccd_handle = tx_handle + 1; /* usual place */
        subscribe_locked();
    } else {
        drop_locked(MESHCORE_BLE_FAIL_NOT_MESHCORE);
    }
    give();
    return 0;
}

static int characteristic(uint16_t conn_handle, const struct ble_gatt_error *error, const struct ble_gatt_chr *chr,
                          void *arg)
{
    (void)arg;
    take();
    if (error->status == 0 && chr != NULL) {
        if (ble_uuid_cmp(&chr->uuid.u, &nus_rx.u) == 0) {
            rx_handle = chr->val_handle;
            rx_no_rsp = !(chr->properties & BLE_GATT_CHR_PROP_WRITE) && (chr->properties & BLE_GATT_CHR_PROP_WRITE_NO_RSP);
        } else if (ble_uuid_cmp(&chr->uuid.u, &nus_tx.u) == 0) {
            tx_handle = chr->val_handle;
        }
    } else if (error->status == BLE_HS_EDONE) {
        if (rx_handle == 0 || tx_handle == 0) {
            ESP_LOGW(TAG, "companion service without its two characteristics");
            drop_locked(MESHCORE_BLE_FAIL_NOT_MESHCORE);
        } else if (ble_gattc_disc_all_dscs(conn_handle, tx_handle, svc_end, descriptor, NULL) != 0) {
            drop_locked(MESHCORE_BLE_FAIL_NOT_MESHCORE);
        }
    } else {
        drop_locked(MESHCORE_BLE_FAIL_NOT_MESHCORE);
    }
    give();
    return 0;
}

static int service(uint16_t conn_handle, const struct ble_gatt_error *error, const struct ble_gatt_svc *svc, void *arg)
{
    (void)arg;
    take();
    if (error->status == 0 && svc != NULL) {
        svc_start = svc->start_handle;
        svc_end = svc->end_handle;
    } else if (error->status == BLE_HS_EDONE) {
        if (svc_start == 0) {
            ESP_LOGW(TAG, "%s has no MeshCore companion service", st.peer_address);
            drop_locked(MESHCORE_BLE_FAIL_NOT_MESHCORE);
        } else if (ble_gattc_disc_all_chrs(conn_handle, svc_start, svc_end, characteristic, NULL) != 0) {
            drop_locked(MESHCORE_BLE_FAIL_NOT_MESHCORE);
        }
    } else {
        drop_locked(MESHCORE_BLE_FAIL_NOT_MESHCORE);
    }
    give();
    return 0;
}

static int mtu_done(uint16_t conn_handle, const struct ble_gatt_error *error, uint16_t mtu, void *arg)
{
    (void)arg;
    (void)mtu;
    (void)error;
    take();
    svc_start = svc_end = rx_handle = tx_handle = cccd_handle = 0;
    if (ble_gattc_disc_svc_by_uuid(conn_handle, &nus_svc.u, service, NULL) != 0)
        drop_locked(MESHCORE_BLE_FAIL_NOT_MESHCORE);
    give();
    return 0;
}

/* ---- Scan ---------------------------------------------------------------- */

static void seen_locked(const struct ble_gap_disc_desc *d)
{
    char name[MESHCORE_BLE_NAME_SIZE] = "";
    bool nus = false;
    meshcore_ble_adv_parse(d->data, d->length_data, name, sizeof(name), &nus);
    char address[MESHCORE_BLE_ADDRESS_SIZE];
    meshcore_ble_address_text(d->addr.val, address);
    meshcore_ble_seen_t what = meshcore_ble_seen(&st, address, d->addr.type, name, nus, d->rssi);
    if (what == MESHCORE_BLE_SEEN_COMPANION) {
        const meshcore_ble_found_t *f = &st.found[st.found_count - 1];
        ESP_LOGI(TAG, "companion seen: %s (%s), %d dBm%s", f->name, f->address, f->rssi,
                 nus ? ", MeshCore service advertised" : ", by its name");
    } else if (what == MESHCORE_BLE_SEEN_OTHER) {
        const meshcore_ble_found_t *f = &st.others[st.others_count - 1];
        ESP_LOGI(TAG, "other device seen: %s (%s), %d dBm, no MeshCore service advertised", f->name, f->address,
                 f->rssi);
    } else if (what == MESHCORE_BLE_SEEN_IGNORED && name[0] == '\0' && !nus) {
        /* 0.9.37: counted, to tell "Bluetooth hears nothing" from "nothing named" */
        for (size_t i = 0; i < unnamed_count; ++i)
            if (memcmp(unnamed[i], d->addr.val, 6) == 0)
                return;
        if (unnamed_count < UNNAMED_MAX)
            memcpy(unnamed[unnamed_count++], d->addr.val, 6);
        else
            ++unnamed_more;
    }
}

static void start_scan_locked(void)
{
    if (!synced || conn != BLE_HS_CONN_HANDLE_NONE || st.state == MESHCORE_BLE_CONNECTING)
        return;
    struct ble_gap_disc_params p = {0};
    p.passive = 0; /* active: the names often come in the scan answer */
    p.filter_duplicates = 0;
    p.itvl = 0x50;
    p.window = 0x30;
    st.found_count = 0;
    st.others_count = 0;
    unnamed_count = unnamed_more = 0;
    int rc = ble_gap_disc(own_addr_type, MESHCORE_BLE_SCAN_MS, &p, gap_event, NULL);
    if (rc == 0) {
        st.state = MESHCORE_BLE_SCANNING;
        st.fail = MESHCORE_BLE_FAIL_NONE;
        ESP_LOGI(TAG, "searching for companions (%u s)", MESHCORE_BLE_SCAN_MS / 1000U);
    } else {
        ESP_LOGW(TAG, "search not started (%d)", rc);
    }
}

static void connect_locked(const meshcore_ble_found_t *d, uint32_t with_pin, bool from_options)
{
    if (!synced || conn != BLE_HS_CONN_HANDLE_NONE || st.state == MESHCORE_BLE_CONNECTING)
        return;
    ble_addr_t a = {.type = d->type};
    if (!meshcore_ble_address_parse(d->address, a.val))
        return;
    if (st.state == MESHCORE_BLE_SCANNING)
        ble_gap_disc_cancel();
    target = *d;
    target_new = from_options;
    pin = with_pin;
    secured = security_asked = notify_on = by_us = false;
    last_len = 0;
    snprintf(st.peer_name, sizeof(st.peer_name), "%s", d->name);
    snprintf(st.peer_address, sizeof(st.peer_address), "%s", d->address);
    int rc = ble_gap_connect(own_addr_type, &a, CONNECT_MS, NULL, gap_event, NULL);
    if (rc == 0) {
        st.state = MESHCORE_BLE_CONNECTING;
        ESP_LOGI(TAG, "connecting to %s (%s)", d->name, d->address);
    } else {
        ESP_LOGW(TAG, "connection to %s not started (%d)", d->address, rc);
        st.fail = MESHCORE_BLE_FAIL_NO_ANSWER;
    }
}

/* ---- GAP events (host task) --------------------------------------------- */

static int gap_event(struct ble_gap_event *event, void *arg)
{
    (void)arg;
    take();
    switch (event->type) {
    case BLE_GAP_EVENT_DISC:
        seen_locked(&event->disc);
        break;
    case BLE_GAP_EVENT_DISC_COMPLETE:
        if (st.state == MESHCORE_BLE_SCANNING)
            st.state = MESHCORE_BLE_IDLE;
        ++st.searches;
        ESP_LOGI(TAG, "search done: %u companion(s), %u other named device(s), %u%s without a name",
                 (unsigned)st.found_count, (unsigned)st.others_count, (unsigned)unnamed_count,
                 unnamed_more ? "+" : "");
        break;
    case BLE_GAP_EVENT_CONNECT:
        if (event->connect.status == 0) {
            if (by_us) { /* cancelled while it was being made */
                ble_gap_terminate(event->connect.conn_handle, BLE_ERR_REM_USER_CONN_TERM);
                break;
            }
            conn = event->connect.conn_handle;
            ESP_LOGI(TAG, "connected to %s", st.peer_address);
            if (ble_gattc_exchange_mtu(conn, mtu_done, NULL) != 0) {
                give();
                mtu_done(conn, NULL, 23, NULL);
                return 0;
            }
        } else {
            conn = BLE_HS_CONN_HANDLE_NONE;
            st.state = MESHCORE_BLE_IDLE;
            if (by_us) {
                by_us = false; /* cancelled */
            } else {
                ESP_LOGW(TAG, "%s does not answer (%d)", st.peer_address, event->connect.status);
                st.fail = MESHCORE_BLE_FAIL_NO_ANSWER;
            }
        }
        break;
    case BLE_GAP_EVENT_DISCONNECT: {
        bool was_ready = st.state == MESHCORE_BLE_READY;
        bool pairing = st.state == MESHCORE_BLE_PAIRING;
        ESP_LOGW(TAG, "disconnected from %s (reason 0x%x)", st.peer_address, event->disconnect.reason);
        conn = BLE_HS_CONN_HANDLE_NONE;
        atomic_store(&present, false);
        st.state = MESHCORE_BLE_IDLE;
        if (st.fail == MESHCORE_BLE_FAIL_NONE && !by_us)
            st.fail = was_ready ? MESHCORE_BLE_FAIL_LOST : pairing ? MESHCORE_BLE_FAIL_PIN : MESHCORE_BLE_FAIL_NO_ANSWER;
        by_us = false;
        writing = false;
        break;
    }
    case BLE_GAP_EVENT_CONN_UPDATE:
        break;
    case BLE_GAP_EVENT_ENC_CHANGE:
        if (event->enc_change.status == 0) {
            secured = true;
            ESP_LOGI(TAG, "link encrypted (paired)");
            if (st.state == MESHCORE_BLE_READY) {
                writing = false; /* a write refused before: sent again now */
                send_next_locked();
            } else if (notify_on) {
                ready_locked();
            } else if (cccd_handle != 0 && !subscribing) {
                st.state = MESHCORE_BLE_CONNECTING;
                subscribe_locked();
            }
        } else if (notify_on && (event->enc_change.status == BLE_HS_SM_PEER_ERR(BLE_SM_ERR_PAIR_NOT_SUPP) ||
                                 event->enc_change.status == BLE_HS_SM_US_ERR(BLE_SM_ERR_PAIR_NOT_SUPP))) {
            ESP_LOGW(TAG, "the companion does not pair: plain link");
            if (st.state != MESHCORE_BLE_READY)
                ready_locked();
        } else {
            ESP_LOGW(TAG, "pairing failed (%d): wrong PIN?", event->enc_change.status);
            drop_locked(MESHCORE_BLE_FAIL_PIN);
        }
        break;
    case BLE_GAP_EVENT_PASSKEY_ACTION: {
        struct ble_sm_io io = {0};
        io.action = event->passkey.params.action;
        if (io.action == BLE_SM_IOACT_INPUT) {
            io.passkey = pin;
            ESP_LOGI(TAG, "PIN given to the companion");
        } else if (io.action == BLE_SM_IOACT_NUMCMP) {
            io.numcmp_accept = 1;
        } else if (io.action == BLE_SM_IOACT_DISP) {
            io.passkey = pin;
        }
        st.state = MESHCORE_BLE_PAIRING;
        ble_sm_inject_io(event->passkey.conn_handle, &io);
        break;
    }
    case BLE_GAP_EVENT_REPEAT_PAIRING: {
        /* The companion forgot us (reflashed): drop the old keys, pair again. */
        struct ble_gap_conn_desc desc;
        if (ble_gap_conn_find(event->repeat_pairing.conn_handle, &desc) == 0)
            ble_store_util_delete_peer(&desc.peer_id_addr);
        give();
        return BLE_GAP_REPEAT_PAIRING_RETRY;
    }
    case BLE_GAP_EVENT_NOTIFY_RX:
        if (event->notify_rx.attr_handle == tx_handle && event->notify_rx.om != NULL) {
            uint8_t payload[MESHCORE_BLE_FRAME_MAX], framed[MESHCORE_BLE_FRAME_MAX + 3];
            uint16_t n = 0;
            if (ble_hs_mbuf_to_flat(event->notify_rx.om, payload, sizeof(payload), &n) == 0) {
                size_t m = meshcore_ble_frame(payload, n, framed, sizeof(framed));
                if (m > 0 && xStreamBufferSend(rx, framed, m, 0) < m)
                    ESP_LOGW(TAG, "receive buffer full: a frame dropped");
            } else {
                ESP_LOGW(TAG, "notification too long (%u bytes)", (unsigned)OS_MBUF_PKTLEN(event->notify_rx.om));
            }
        }
        break;
    case BLE_GAP_EVENT_MTU:
        break;
    default:
        break;
    }
    give();
    return 0;
}

/* ---- Stack -------------------------------------------------------------- */

static void on_sync(void)
{
    if (ble_hs_util_ensure_addr(0) != 0 || ble_hs_id_infer_auto(0, &own_addr_type) != 0)
        ESP_LOGW(TAG, "no Bluetooth address");
    synced = true;
    stack = STACK_UP;
    uint32_t took = host_started_ms ? (uint32_t)(esp_timer_get_time() / 1000) - host_started_ms : 0;
    ESP_LOGI(TAG, "Bluetooth ready (ESP32-C6 controller), %u ms after the host start", (unsigned)took);
}

static void on_reset(int reason)
{
    synced = false;
    ESP_LOGW(TAG, "Bluetooth host reset (%d)", reason);
}

static void host_task(void *param)
{
    (void)param;
    nimble_port_run();
    nimble_port_freertos_deinit();
}

static void start_task(void *arg)
{
    (void)arg;
    /* 0.9.37: the ESP-Hosted 1.4.1 of the Tab5's ESP32-C6 starts its
     * Bluetooth controller by itself and knows no "BT init" request: asked
     * anyway, each try waited 5 s and the library tried 20 times (100 s
     * before 0.9.36 gave up). Asked only of a newer C6 firmware, once. */
    int major = tab5_wifi_c6_major();
    if (major >= 2) {
        esp_err_t r = eh_host_bt_controller_init();
        if (r == ESP_OK || r == ESP_ERR_INVALID_STATE)
            r = eh_host_bt_controller_enable();
        if (r == ESP_OK || r == ESP_ERR_INVALID_STATE)
            ESP_LOGI(TAG, "Bluetooth controller of the ESP32-C6 started by request (ESP-Hosted %d)", major);
        else
            ESP_LOGW(TAG, "Bluetooth controller of the ESP32-C6 not started by request (0x%x): HCI alone", r);
    } else {
        ESP_LOGI(TAG, "ESP-Hosted %s on the ESP32-C6: its Bluetooth controller is already on, HCI alone",
                 major == 1 ? "1.x" : "of unknown version");
    }
    esp_hosted_bt_host_stack_cfg_t cfg = ESP_HOSTED_BT_HOST_STACK_CONFIG_DEFAULT();
    cfg.bring_up_controller = false;
    esp_err_t r = esp_hosted_bt_host_stack_setup(&cfg);
    if (r == ESP_OK)
        r = nimble_port_init();
    if (r != ESP_OK) {
        ESP_LOGE(TAG, "Bluetooth not started (0x%x)", r);
        stack = STACK_FAILED;
        vTaskDelete(NULL);
        return;
    }
    ble_hs_cfg.sync_cb = on_sync;
    ble_hs_cfg.reset_cb = on_reset;
    ble_hs_cfg.store_status_cb = ble_store_util_status_rr;
    ble_hs_cfg.sm_io_cap = BLE_SM_IO_CAP_KEYBOARD_ONLY; /* the PIN is typed on the Tab5 */
    ble_hs_cfg.sm_bonding = 1;
    ble_hs_cfg.sm_mitm = 1;
    ble_hs_cfg.sm_sc = 1;
    ble_hs_cfg.sm_our_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_store_config_init();
    uint32_t t = (uint32_t)(esp_timer_get_time() / 1000);
    host_started_ms = t != 0 ? t : 1;
    nimble_port_freertos_init(host_task);
    ESP_LOGI(TAG, "Bluetooth host started, waiting for the ESP32-C6");
    vTaskDelete(NULL);
}

static void start(void)
{
    if (stack != STACK_OFF)
        return;
    stack = STACK_STARTING;
    if (xTaskCreatePinnedToCore(start_task, "ble_start", 4096, NULL, 4, NULL, 1) != pdPASS)
        stack = STACK_FAILED;
}

bool tab5_ble_radio_poll(uint32_t now_ms, bool c6_ready, bool wanted, const char *address, unsigned int type,
                         const char *name, meshcore_ble_found_t *paired, bool *forget)
{
    if (forget != NULL)
        *forget = false;
    if (lock == NULL) {
        lock = xSemaphoreCreateMutexStatic(&lock_struct);
        rx = xStreamBufferCreateStatic(RX_SIZE, 1, rx_storage, &rx_struct);
        conn = BLE_HS_CONN_HANDLE_NONE;
    }
    /* A request made while Bluetooth is still starting waits for it. */
    static meshcore_ble_request_t deferred;
    static bool has_deferred;
    meshcore_ble_request_t ask = {0};
    bool asked = meshcore_ble_take_request(&ask);
    if (!asked && has_deferred && stack == STACK_UP && synced) {
        ask = deferred;
        asked = true;
        has_deferred = false;
    }
    bool has_peer = address != NULL && address[0] != '\0';
    if ((wanted || asked || has_deferred) && c6_ready)
        start(); /* the Bluetooth mode, a companion paired in automatic, or a request */
    bool newly = false;
    take();
    st.available = stack == STACK_UP && synced;
    /* 0.9.39: ready means idle. The state stayed UNAVAILABLE until a first
     * search, and the paired companion was only reconnected when idle:
     * after a restart, nothing happened until SEARCH. */
    if (st.available && st.state == MESHCORE_BLE_UNAVAILABLE)
        st.state = MESHCORE_BLE_IDLE;
    else if (!st.available && st.state == MESHCORE_BLE_IDLE)
        st.state = MESHCORE_BLE_UNAVAILABLE;
    if (asked && ask.ask == MESHCORE_BLE_ASK_CANCEL) {
        has_deferred = false; /* a search waiting for Bluetooth goes too */
        if (st.available)
            cancel_locked();
        asked = false;
    }
    st.starting = !st.available && stack == STACK_STARTING;
    /* 0.9.37: started, but the ESP32-C6 never answers over HCI. */
    static bool silent_told;
    uint32_t hs = host_started_ms;
    bool silent = stack == STACK_STARTING && !synced && hs != 0 &&
                  (uint32_t)(esp_timer_get_time() / 1000) - hs >= SYNC_MS;
    if (silent && !silent_told) {
        ESP_LOGW(TAG, "the ESP32-C6 does not answer over Bluetooth HCI after %u s", SYNC_MS / 1000U);
        silent_told = true;
    }
    if (stack == STACK_FAILED || silent) {
        st.fail = MESHCORE_BLE_FAIL_NO_STACK;
        st.starting = false;
    } else if (st.fail == MESHCORE_BLE_FAIL_NO_STACK) {
        st.fail = MESHCORE_BLE_FAIL_NONE; /* it answered after all */
    }
    if (asked && !st.available && ask.ask != MESHCORE_BLE_ASK_FORGET && stack != STACK_FAILED) {
        deferred = ask;
        has_deferred = true;
        asked = false;
        ESP_LOGI(TAG, "Bluetooth asked while it starts (%s): done once ready", c6_ready ? "starting" : "ESP32-C6 not ready");
    }
    if (st.available && asked) {
        if (ask.ask == MESHCORE_BLE_ASK_SCAN) {
            start_scan_locked();
        } else if (ask.ask == MESHCORE_BLE_ASK_CONNECT) {
            if (conn != BLE_HS_CONN_HANDLE_NONE && strcmp(st.peer_address, ask.device.address) != 0)
                drop_locked(MESHCORE_BLE_FAIL_NONE);
            connect_locked(&ask.device, ask.pin, true);
            retry_wait = RETRY_FIRST_MS;
        } else if (ask.ask == MESHCORE_BLE_ASK_FORGET) {
            /* 0.9.40: the companion named in the request (the settings may
             * already hold the next one). */
            const char *gone = ask.device.address[0] ? ask.device.address : address;
            ble_addr_t a = {.type = ask.device.address[0] ? ask.device.type : (uint8_t)type};
            if (gone != NULL && meshcore_ble_address_parse(gone, a.val))
                ble_store_util_delete_peer(&a);
            if (conn != BLE_HS_CONN_HANDLE_NONE && gone != NULL && strcmp(st.peer_address, gone) == 0)
                drop_locked(MESHCORE_BLE_FAIL_NONE);
            st.peer_name[0] = st.peer_address[0] = '\0';
            if (forget != NULL)
                *forget = true;
            ESP_LOGI(TAG, "paired companion forgotten");
        }
    } else if (!st.available && asked && ask.ask == MESHCORE_BLE_ASK_FORGET && forget != NULL) {
        *forget = true; /* the keys go at the next start (a new pairing replaces them) */
    }
    /* 0.9.40: another paired companion chosen: the one connected goes, the
     * chosen one is reached at once. */
    if (st.available && has_peer && conn != BLE_HS_CONN_HANDLE_NONE && !target_new && !paired_now &&
        strcmp(st.peer_address, address) != 0) {
        ESP_LOGI(TAG, "another companion chosen: %s leaves", st.peer_address);
        drop_locked(MESHCORE_BLE_FAIL_NONE);
        next_try = now_ms;
        retry_wait = RETRY_FIRST_MS;
    }
    /* The paired companion, kept connected while wanted. */
    if (st.available && wanted && has_peer && conn == BLE_HS_CONN_HANDLE_NONE && st.state == MESHCORE_BLE_IDLE &&
        (int32_t)(now_ms - next_try) >= 0) {
        ESP_LOGI(TAG, "reconnecting to the paired companion%s", retry_wait > RETRY_FIRST_MS ? " (again)" : "");
        meshcore_ble_found_t d = {.type = (uint8_t)type};
        snprintf(d.address, sizeof(d.address), "%s", address);
        snprintf(d.name, sizeof(d.name), "%s", name != NULL && name[0] ? name : "MeshCore");
        connect_locked(&d, MESHCORE_BLE_DEFAULT_PIN, false);
        next_try = now_ms + retry_wait;
        retry_wait = retry_wait * 2 > RETRY_MAX_MS ? RETRY_MAX_MS : retry_wait * 2;
    }
    if (st.state == MESHCORE_BLE_READY)
        retry_wait = RETRY_FIRST_MS;
    /* 0.9.41: the signal of the companion connected, every 5 s. */
    static uint32_t rssi_at;
    if (st.state == MESHCORE_BLE_READY && conn != BLE_HS_CONN_HANDLE_NONE) {
        if ((int32_t)(now_ms - rssi_at) >= 0) {
            int8_t rssi = 0;
            rssi_at = now_ms + 5000U;
            if (ble_gap_conn_rssi(conn, &rssi) == 0 && rssi != 127) {
                st.peer_rssi = rssi;
                st.has_peer_rssi = true;
            }
        }
    } else {
        st.has_peer_rssi = false;
        rssi_at = now_ms;
    }
    if (!wanted && conn != BLE_HS_CONN_HANDLE_NONE && !target_new && st.state == MESHCORE_BLE_READY)
        drop_locked(MESHCORE_BLE_FAIL_NONE); /* another port chosen in the Options */
    send_next_locked();
    if (paired_now) {
        paired_now = false;
        newly = true;
        if (paired != NULL)
            *paired = target;
    }
    meshcore_ble_status_t copy = st;
    give();
    meshcore_ble_publish(&copy);
    return newly;
}
