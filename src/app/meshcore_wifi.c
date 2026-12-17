#include "meshcore_wifi.h"
#include "meshcore_i18n.h"
#include "meshcore_keys.h"
#include <stdio.h>
#include <string.h>

#define CONNECT_TIMEOUT_MS 20000U
#define PROBE_OK_MS 60000U    /* Internet checked again every minute */
#define PROBE_NONE_MS 15000U  /* sooner while it is missing */
#define AUTO_FIRST_MS 10000U
#define AUTO_MAX_MS 120000U

static void touch(meshcore_wifi_t *w) { ++w->status.generation; }

static bool time_reached(uint32_t now, uint32_t when) { return (int32_t)(now - when) >= 0; }

static void load_known(meshcore_wifi_t *w)
{
    w->status.known_count = 0;
    for (unsigned int i = 0; i < MESHCORE_WIFI_KNOWN; ++i) {
        char ssid[MESHCORE_WIFI_SSID_SIZE], password[MESHCORE_WIFI_PASSWORD_SIZE];
        if (w->store.load != NULL && w->store.load(w->store.context, i, ssid, password) && ssid[0] != '\0')
            snprintf(w->status.known[w->status.known_count++], MESHCORE_WIFI_SSID_SIZE, "%s", ssid);
        meshcore_keys_wipe(password, sizeof(password));
    }
}

void meshcore_wifi_reload_known(meshcore_wifi_t *w)
{
    if (w == NULL)
        return;
    load_known(w);
    touch(w);
}

static int known_index(meshcore_wifi_t *w, const char *ssid, char *password)
{
    for (unsigned int i = 0; i < MESHCORE_WIFI_KNOWN; ++i) {
        char s[MESHCORE_WIFI_SSID_SIZE], p[MESHCORE_WIFI_PASSWORD_SIZE];
        bool ok = w->store.load != NULL && w->store.load(w->store.context, i, s, p) && strcmp(s, ssid) == 0;
        if (ok && password != NULL)
            memcpy(password, p, sizeof(p));
        meshcore_keys_wipe(p, sizeof(p));
        if (ok)
            return (int)i;
    }
    return -1;
}

static void mark_known(meshcore_wifi_t *w)
{
    for (size_t i = 0; i < w->status.network_count; ++i) {
        w->status.networks[i].known = false;
        for (size_t k = 0; k < w->status.known_count; ++k)
            if (strcmp(w->status.networks[i].ssid, w->status.known[k]) == 0)
                w->status.networks[i].known = true;
    }
}

void meshcore_wifi_init(meshcore_wifi_t *w, const meshcore_wifi_backend_t *backend, const meshcore_wifi_store_t *store,
                        const meshcore_wifi_probe_t *probe)
{
    if (w == NULL)
        return;
    memset(w, 0, sizeof(*w));
    if (backend != NULL)
        w->backend = *backend;
    if (store != NULL)
        w->store = *store;
    if (probe != NULL)
        w->probe = *probe;
    w->status.link = MESHCORE_WIFI_LINK_OFF;
    w->status.auto_connect = true;
    load_known(w);
}

void meshcore_wifi_deinit(meshcore_wifi_t *w)
{
    if (w != NULL)
        meshcore_keys_wipe(w->pending_password, sizeof(w->pending_password));
}

bool meshcore_wifi_enable(meshcore_wifi_t *w, bool on)
{
    if (w == NULL || w->backend.enable == NULL || !w->backend.enable(w->backend.context, on))
        return false;
    w->status.enabled = on;
    w->status.link = on ? MESHCORE_WIFI_LINK_IDLE : MESHCORE_WIFI_LINK_OFF;
    w->status.internet = MESHCORE_INTERNET_UNKNOWN;
    w->status.error = MESHCORE_WIFI_ERROR_NONE;
    w->status.scanning = false;
    w->status.ssid[0] = '\0';
    w->probing = false;
    meshcore_keys_wipe(w->pending_password, sizeof(w->pending_password));
    if (!on)
        w->status.network_count = 0;
    w->status.auto_connect = true;
    w->auto_backoff = AUTO_FIRST_MS;
    w->next_auto = w->now; /* known networks: try at once */
    w->direct_done = false; /* the last network joined, without a scan */
    w->retry_pending = false;
    touch(w);
    return true;
}

bool meshcore_wifi_scan(meshcore_wifi_t *w)
{
    if (w == NULL || !w->status.enabled || w->status.scanning || w->backend.scan_start == NULL ||
        !w->backend.scan_start(w->backend.context))
        return false;
    w->status.scanning = true;
    touch(w);
    return true;
}

static bool join(meshcore_wifi_t *w, const char *ssid, const char *password, bool retry);

bool meshcore_wifi_connect(meshcore_wifi_t *w, const char *ssid, const char *password)
{
    return join(w, ssid, password, false);
}

static bool join(meshcore_wifi_t *w, const char *ssid, const char *password, bool retry)
{
    if (w == NULL || ssid == NULL || !w->status.enabled || w->backend.connect == NULL)
        return false;
    size_t n = strlen(ssid);
    if (n == 0 || n >= MESHCORE_WIFI_SSID_SIZE)
        return false;
    char secret[MESHCORE_WIFI_PASSWORD_SIZE] = "";
    if (password != NULL) {
        size_t p = strlen(password);
        if (p != 0 && (p < 8 || p >= MESHCORE_WIFI_PASSWORD_SIZE))
            return false; /* WPA2: 8 to 63 characters */
        memcpy(secret, password, p + 1U);
    }
    bool remembered = password == NULL && known_index(w, ssid, secret) >= 0; /* else an open network */
    char name[MESHCORE_WIFI_SSID_SIZE];
    snprintf(name, sizeof(name), "%s", ssid); /* ssid may be status.ssid itself (a retry) */
    bool ok = w->backend.connect(w->backend.context, name, secret);
    w->retry_pending = false;
    if (ok) {
        w->remembered = remembered;
        if (!retry)
            w->quick_left = MESHCORE_WIFI_QUICK_RETRIES;
        memcpy(w->pending_password, secret, sizeof(secret));
        w->pending_save = !remembered; /* already in the store: no write at each join */
        w->status.link = MESHCORE_WIFI_LINK_CONNECTING;
        snprintf(w->status.ssid, sizeof(w->status.ssid), "%s", name);
        w->status.error = MESHCORE_WIFI_ERROR_NONE;
        w->status.internet = MESHCORE_INTERNET_UNKNOWN;
        w->status.auto_connect = true;
        w->connect_started = w->now;
        touch(w);
    }
    meshcore_keys_wipe(secret, sizeof(secret));
    return ok;
}

void meshcore_wifi_disconnect(meshcore_wifi_t *w)
{
    if (w == NULL || !w->status.enabled)
        return;
    if (w->backend.disconnect != NULL)
        w->backend.disconnect(w->backend.context);
    meshcore_keys_wipe(w->pending_password, sizeof(w->pending_password));
    w->status.link = MESHCORE_WIFI_LINK_IDLE;
    w->status.internet = MESHCORE_INTERNET_UNKNOWN;
    w->status.error = MESHCORE_WIFI_ERROR_NONE;
    w->status.auto_connect = false; /* the user chose: no reconnection behind their back */
    w->probing = false;
    w->retry_pending = false;
    touch(w);
}

bool meshcore_wifi_forget(meshcore_wifi_t *w, const char *ssid)
{
    int i = w != NULL && ssid != NULL ? known_index(w, ssid, NULL) : -1;
    if (i < 0 || w->store.erase == NULL || !w->store.erase(w->store.context, (unsigned int)i))
        return false;
    load_known(w);
    mark_known(w);
    touch(w);
    return true;
}

void meshcore_wifi_check_internet(meshcore_wifi_t *w)
{
    if (w != NULL && w->status.link == MESHCORE_WIFI_LINK_CONNECTED && !w->probing)
        w->next_probe = w->now;
}

static void remember(meshcore_wifi_t *w)
{
    if (w->store.save == NULL)
        return;
    int i = known_index(w, w->status.ssid, NULL);
    if (i < 0) {
        for (unsigned int k = 0; k < MESHCORE_WIFI_KNOWN && i < 0; ++k) {
            char s[MESHCORE_WIFI_SSID_SIZE], p[MESHCORE_WIFI_PASSWORD_SIZE];
            if (w->store.load == NULL || !w->store.load(w->store.context, k, s, p))
                i = (int)k;
            meshcore_keys_wipe(p, sizeof(p));
        }
        if (i < 0)
            i = MESHCORE_WIFI_KNOWN - 1; /* full: the last one makes room */
    }
    w->store.save(w->store.context, (unsigned int)i, w->status.ssid, w->pending_password);
    load_known(w);
    mark_known(w);
}

/* The network just joined goes first in the store: the next start asks it
 * directly. Nothing is written when it is first already. */
static void promote(meshcore_wifi_t *w)
{
    int i = known_index(w, w->status.ssid, NULL);
    if (i <= 0 || w->store.load == NULL || w->store.save == NULL)
        return;
    char s0[MESHCORE_WIFI_SSID_SIZE], p0[MESHCORE_WIFI_PASSWORD_SIZE] = "";
    char si[MESHCORE_WIFI_SSID_SIZE], pi[MESHCORE_WIFI_PASSWORD_SIZE] = "";
    bool first = w->store.load(w->store.context, 0, s0, p0);
    if (w->store.load(w->store.context, (unsigned int)i, si, pi) && w->store.save(w->store.context, 0, si, pi)) {
        if (first)
            w->store.save(w->store.context, (unsigned int)i, s0, p0);
        else if (w->store.erase != NULL)
            w->store.erase(w->store.context, (unsigned int)i);
    }
    meshcore_keys_wipe(p0, sizeof(p0));
    meshcore_keys_wipe(pi, sizeof(pi));
    load_known(w);
    mark_known(w);
}

static void schedule_auto(meshcore_wifi_t *w)
{
    w->next_auto = w->now + w->auto_backoff;
    w->auto_backoff = w->auto_backoff * 2U > AUTO_MAX_MS ? AUTO_MAX_MS : w->auto_backoff * 2U;
}

void meshcore_wifi_step(meshcore_wifi_t *w, uint32_t now)
{
    if (w == NULL)
        return;
    w->now = now;
    if (!w->status.enabled || w->backend.poll == NULL)
        return;
    meshcore_wifi_report_t r;
    memset(&r, 0, sizeof(r));
    w->backend.poll(w->backend.context, now, &r);
    meshcore_wifi_status_t *s = &w->status;

    if (s->scanning && r.scan_done) {
        meshcore_wifi_network_t found[MESHCORE_WIFI_NETWORKS];
        size_t n = w->backend.scan_results != NULL ? w->backend.scan_results(w->backend.context, found, MESHCORE_WIFI_NETWORKS) : 0;
        for (size_t i = 1; i < n; ++i) /* strongest first */
            for (size_t k = i; k > 0 && found[k - 1].rssi < found[k].rssi; --k) {
                meshcore_wifi_network_t t = found[k];
                found[k] = found[k - 1];
                found[k - 1] = t;
            }
        memcpy(s->networks, found, n * sizeof(found[0]));
        s->network_count = n;
        s->scanning = false;
        mark_known(w);
        touch(w);
        /* Automatic reconnection: the strongest remembered network in view. */
        if (s->link == MESHCORE_WIFI_LINK_IDLE && s->auto_connect && s->known_count > 0) {
            for (size_t i = 0; i < n; ++i)
                if (s->networks[i].known) {
                    meshcore_wifi_connect(w, s->networks[i].ssid, NULL);
                    return;
                }
            schedule_auto(w);
        }
    }

    switch (s->link) {
    case MESHCORE_WIFI_LINK_CONNECTING:
        if (w->retry_pending) { /* a quick retry: same network, nothing shown */
            if (time_reached(now, w->retry_at) && !join(w, s->ssid, NULL, true)) {
                s->link = MESHCORE_WIFI_LINK_IDLE;
                s->error = MESHCORE_WIFI_ERROR_FAILED;
                w->retry_pending = false;
                schedule_auto(w);
                touch(w);
            }
            break;
        }
        if (r.link == MESHCORE_WIFI_LINK_CONNECTED) {
            s->link = MESHCORE_WIFI_LINK_CONNECTED;
            s->rssi = r.rssi;
            s->error = MESHCORE_WIFI_ERROR_NONE;
            if (w->pending_save)
                remember(w);
            promote(w);
            meshcore_keys_wipe(w->pending_password, sizeof(w->pending_password));
            w->pending_save = false;
            w->auto_backoff = AUTO_FIRST_MS;
            w->direct_done = false; /* after a loss: the direct attempt first again */
            w->next_probe = now;
            if (w->probe.start == NULL)
                s->internet = MESHCORE_INTERNET_OK; /* nothing to check with: assumed */
            touch(w);
        } else if (r.link == MESHCORE_WIFI_LINK_IDLE && r.error != MESHCORE_WIFI_ERROR_NONE) {
            if (w->remembered && w->quick_left > 0 && r.error != MESHCORE_WIFI_ERROR_NOT_FOUND) {
                /* a network that worked before: ask again soon, the first time at once */
                bool first = w->quick_left == MESHCORE_WIFI_QUICK_RETRIES;
                --w->quick_left;
                w->retry_pending = true;
                w->retry_at = now + (first ? MESHCORE_WIFI_FIRST_RETRY_MS : MESHCORE_WIFI_QUICK_RETRY_MS);
                break;
            }
            s->link = MESHCORE_WIFI_LINK_IDLE;
            s->error = r.error;
            meshcore_keys_wipe(w->pending_password, sizeof(w->pending_password));
            w->pending_save = false;
            if (r.error == MESHCORE_WIFI_ERROR_NOT_FOUND && w->remembered)
                w->next_auto = now; /* not here: a scan finds the networks around, at once */
            else
                schedule_auto(w);
            touch(w);
        } else if (now - w->connect_started > CONNECT_TIMEOUT_MS) {
            if (w->backend.disconnect != NULL)
                w->backend.disconnect(w->backend.context);
            s->link = MESHCORE_WIFI_LINK_IDLE;
            s->error = MESHCORE_WIFI_ERROR_TIMEOUT;
            meshcore_keys_wipe(w->pending_password, sizeof(w->pending_password));
            schedule_auto(w);
            touch(w);
        }
        break;
    case MESHCORE_WIFI_LINK_CONNECTED:
        if (r.link != MESHCORE_WIFI_LINK_CONNECTED) {
            s->link = MESHCORE_WIFI_LINK_IDLE;
            s->error = MESHCORE_WIFI_ERROR_LOST;
            s->internet = MESHCORE_INTERNET_UNKNOWN;
            w->probing = false;
            w->next_auto = now + 3000U; /* try again soon */
            w->auto_backoff = AUTO_FIRST_MS;
            w->direct_done = false;
            touch(w);
            break;
        }
        if (r.rssi - s->rssi >= 3 || s->rssi - r.rssi >= 3) {
            s->rssi = r.rssi;
            touch(w);
        }
        if (w->probing) {
            meshcore_internet_t result = w->probe.result(w->probe.context);
            if (result != MESHCORE_INTERNET_CHECKING) {
                w->probing = false;
                w->next_probe = now + (result == MESHCORE_INTERNET_OK ? PROBE_OK_MS : PROBE_NONE_MS);
                if (s->internet != result) {
                    s->internet = result;
                    touch(w);
                }
            }
        } else if (w->probe.start != NULL && time_reached(now, w->next_probe) && w->probe.start(w->probe.context)) {
            w->probing = true;
            if (s->internet == MESHCORE_INTERNET_UNKNOWN) {
                s->internet = MESHCORE_INTERNET_CHECKING;
                touch(w);
            }
        }
        break;
    case MESHCORE_WIFI_LINK_IDLE:
        if (s->auto_connect && s->known_count > 0 && !s->scanning && time_reached(now, w->next_auto)) {
            if (!w->direct_done) { /* the last network joined, without waiting for a scan */
                w->direct_done = true;
                if (meshcore_wifi_connect(w, s->known[0], NULL))
                    break;
            }
            if (!meshcore_wifi_scan(w))
                schedule_auto(w);
        }
        break;
    default:
        break;
    }
}

const meshcore_wifi_status_t *meshcore_wifi_status(const meshcore_wifi_t *w) { return w ? &w->status : NULL; }

bool meshcore_wifi_online(const meshcore_wifi_t *w)
{
    return w != NULL && w->status.link == MESHCORE_WIFI_LINK_CONNECTED && w->status.internet == MESHCORE_INTERNET_OK;
}

unsigned int meshcore_wifi_bars(int rssi)
{
    return rssi >= -55 ? 4 : rssi >= -65 ? 3 : rssi >= -75 ? 2 : rssi >= -85 ? 1 : 0;
}

void meshcore_wifi_status_text(const meshcore_wifi_status_t *s, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return;
    if (s == NULL || !s->enabled) {
        snprintf(out, size, "%s", _("Wi-Fi off"));
    } else if (s->link == MESHCORE_WIFI_LINK_CONNECTING) {
        snprintf(out, size, _("Connecting to %s…"), s->ssid);
    } else if (s->link == MESHCORE_WIFI_LINK_CONNECTED) {
        static const char *internet[] = {N_("Internet not checked"), N_("checking Internet…"), N_("Internet OK"),
                                         N_("no Internet access")};
        snprintf(out, size, _("Connected to %s • %s • %d dBm"), s->ssid, _(internet[s->internet]), s->rssi);
    } else if (s->error != MESHCORE_WIFI_ERROR_NONE) {
        static const char *errors[] = {"", N_("Password refused"), N_("Network not found"), N_("Connection timed out"),
                                       N_("Connection failed"), N_("Connection lost")};
        snprintf(out, size, "%s%s%s", _(errors[s->error]), s->ssid[0] ? _(": ") : "", s->ssid);
    } else if (s->scanning) {
        snprintf(out, size, "%s", _("Searching for networks…"));
    } else {
        snprintf(out, size, "%s", _("Not connected"));
    }
}

/* ---- RAM store -------------------------------------------------------------------------- */

static bool memory_load(void *context, unsigned int i, char *ssid, char *password)
{
    meshcore_wifi_memory_t *m = context;
    if (i >= MESHCORE_WIFI_KNOWN || !m->set[i])
        return false;
    memcpy(ssid, m->ssid[i], MESHCORE_WIFI_SSID_SIZE);
    memcpy(password, m->password[i], MESHCORE_WIFI_PASSWORD_SIZE);
    return true;
}

static bool memory_save(void *context, unsigned int i, const char *ssid, const char *password)
{
    meshcore_wifi_memory_t *m = context;
    if (i >= MESHCORE_WIFI_KNOWN || strlen(ssid) >= MESHCORE_WIFI_SSID_SIZE || strlen(password) >= MESHCORE_WIFI_PASSWORD_SIZE)
        return false;
    meshcore_keys_wipe(m->password[i], MESHCORE_WIFI_PASSWORD_SIZE);
    memcpy(m->ssid[i], ssid, strlen(ssid) + 1U);
    memcpy(m->password[i], password, strlen(password) + 1U);
    m->set[i] = true;
    return true;
}

static bool memory_erase(void *context, unsigned int i)
{
    meshcore_wifi_memory_t *m = context;
    if (i >= MESHCORE_WIFI_KNOWN)
        return false;
    meshcore_keys_wipe(m->password[i], MESHCORE_WIFI_PASSWORD_SIZE);
    memset(m->ssid[i], 0, MESHCORE_WIFI_SSID_SIZE);
    m->set[i] = false;
    return true;
}

meshcore_wifi_store_t meshcore_wifi_memory_store(meshcore_wifi_memory_t *memory)
{
    meshcore_wifi_store_t s = {N_("RAM"), false, memory_load, memory_save, memory_erase, memory};
    return s;
}

/* ---- Simulator backend -------------------------------------------------------------------- */

static const struct {
    const char *ssid;
    int8_t rssi;
    bool secure;
} pretend[] = {
    {"Core5-Atelier", -48, true},
    {"Livebox-Marmande", -66, true},
    {"Café du Port", -74, false},
    {"Voisin-5G", -86, true},
};
#define PRETEND (sizeof(pretend) / sizeof(pretend[0]))

static bool sim_enable(void *context, bool on)
{
    meshcore_wifi_sim_t *s = context;
    s->on = on;
    s->scanning = s->scan_done = s->connecting = s->connected = false;
    return true;
}

static bool sim_scan(void *context)
{
    meshcore_wifi_sim_t *s = context;
    if (!s->on)
        return false;
    s->scanning = true;
    s->scan_done = false;
    s->scan_until = s->now + 900U;
    return true;
}

static size_t sim_results(void *context, meshcore_wifi_network_t *out, size_t capacity)
{
    (void)context;
    size_t n = 0;
    for (size_t i = 0; i < PRETEND && n < capacity; ++i, ++n) {
        memset(&out[n], 0, sizeof(out[n]));
        snprintf(out[n].ssid, sizeof(out[n].ssid), "%s", pretend[i].ssid);
        out[n].rssi = pretend[i].rssi;
        out[n].secure = pretend[i].secure;
    }
    return n;
}

static bool sim_connect(void *context, const char *ssid, const char *password)
{
    meshcore_wifi_sim_t *s = context;
    if (!s->on)
        return false;
    s->target = -1;
    for (size_t i = 0; i < PRETEND; ++i)
        if (strcmp(pretend[i].ssid, ssid) == 0)
            s->target = (int)i;
    s->wrong_password = s->target >= 0 && pretend[s->target].secure && strcmp(password, MESHCORE_WIFI_SIM_PASSWORD) != 0;
    s->connecting = true;
    s->connected = false;
    s->connect_until = s->now + 1500U;
    s->error = MESHCORE_WIFI_ERROR_NONE;
    return true;
}

static void sim_disconnect(void *context)
{
    meshcore_wifi_sim_t *s = context;
    s->connecting = s->connected = false;
}

static void sim_poll(void *context, uint32_t now, meshcore_wifi_report_t *r)
{
    meshcore_wifi_sim_t *s = context;
    s->now = now;
    if (s->scanning && time_reached(now, s->scan_until)) {
        s->scanning = false;
        s->scan_done = true;
    }
    r->scan_done = s->scan_done;
    s->scan_done = false; /* reported once */
    if (s->connecting && time_reached(now, s->connect_until)) {
        s->connecting = false;
        if (s->target < 0)
            s->error = MESHCORE_WIFI_ERROR_NOT_FOUND;
        else if (s->wrong_password)
            s->error = MESHCORE_WIFI_ERROR_PASSWORD;
        else
            s->connected = true;
    }
    r->link = !s->on ? MESHCORE_WIFI_LINK_OFF
              : s->connected ? MESHCORE_WIFI_LINK_CONNECTED
              : s->connecting ? MESHCORE_WIFI_LINK_CONNECTING
                              : MESHCORE_WIFI_LINK_IDLE;
    r->error = s->error;
    if (s->connected) {
        snprintf(r->ssid, sizeof(r->ssid), "%s", pretend[s->target].ssid);
        r->rssi = (int8_t)(pretend[s->target].rssi + (int)((now / 30000U) % 5U) - 2); /* drifts slowly */
    }
}

meshcore_wifi_backend_t meshcore_wifi_sim_backend(meshcore_wifi_sim_t *sim)
{
    memset(sim, 0, sizeof(*sim));
    sim->target = -1;
    meshcore_wifi_backend_t b = {"simulator", sim_enable, sim_scan, sim_results, sim_connect, sim_disconnect, sim_poll, sim};
    return b;
}

void meshcore_wifi_sim_drop(meshcore_wifi_sim_t *sim)
{
    if (sim != NULL && sim->connected) {
        sim->connected = false;
        sim->error = MESHCORE_WIFI_ERROR_LOST;
    }
}
