/* Wi-Fi manager on the simulator backend: on/off, scan (strongest first),
 * wrong and right passwords, remembered networks, Internet checked apart
 * from the link (with and without access), connection lost and automatic
 * reconnection, user disconnection, forgetting, open networks, timeouts;
 * and the Internet probe over a scripted transport. */
#define _POSIX_C_SOURCE 200809L
#include "app/meshcore_net_probe.h"
#include "app/meshcore_wifi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CHECK(condition)                                                                                   \
    do {                                                                                                   \
        if (!(condition)) {                                                                                \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                                \
            exit(EXIT_FAILURE);                                                                            \
        }                                                                                                  \
    } while (0)

static meshcore_internet_t probe_answer = MESHCORE_INTERNET_OK;
static unsigned int probe_starts;
static bool probe_running;
static bool fake_start(void *c)
{
    (void)c;
    ++probe_starts;
    probe_running = true;
    return true;
}
static meshcore_internet_t fake_result(void *c)
{
    (void)c;
    if (probe_running) { /* one step "checking", then the answer */
        probe_running = false;
        return MESHCORE_INTERNET_CHECKING;
    }
    return probe_answer;
}

static uint32_t now;
static void run(meshcore_wifi_t *w, uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 50) {
        now += 50;
        meshcore_wifi_step(w, now);
    }
}

static bool all_zero(const void *p, size_t n)
{
    const unsigned char *b = p;
    for (size_t i = 0; i < n; ++i)
        if (b[i])
            return false;
    return true;
}

static int outcome = MESHCORE_HTTP_DONE;
static unsigned int asked;
static meshcore_http_outcome_t probe_get(void *context, const meshcore_http_request_t *rq, meshcore_http_response_t *rs,
                                         meshcore_http_cancel_t cancel, void *user)
{
    (void)context;
    (void)cancel;
    (void)user;
    __atomic_add_fetch(&asked, 1U, __ATOMIC_SEQ_CST);
    CHECK(strcmp(rq->path, "/") == 0 && strstr(rq->path, "key") == NULL);
    CHECK(strcmp(rq->host, "basemaps.cartocdn.com") == 0 || strcmp(rq->host, "maps.geoapify.com") == 0);
    rs->status = 403; /* any answer proves Internet */
    return rs->outcome = (meshcore_http_outcome_t)__atomic_load_n(&outcome, __ATOMIC_SEQ_CST);
}

static meshcore_internet_t wait_probe(meshcore_wifi_probe_t *i)
{
    meshcore_internet_t r = MESHCORE_INTERNET_CHECKING;
    for (int k = 0; k < 2000 && r == MESHCORE_INTERNET_CHECKING; ++k) {
        struct timespec ms = {0, 1000000};
        nanosleep(&ms, NULL);
        r = i->result(i->context);
    }
    return r;
}

int main(void)
{
    static meshcore_wifi_sim_t sim;
    static meshcore_wifi_memory_t memory;
    meshcore_wifi_backend_t backend = meshcore_wifi_sim_backend(&sim);
    meshcore_wifi_store_t store = meshcore_wifi_memory_store(&memory);
    meshcore_wifi_probe_t probe = {fake_start, fake_result, NULL};
    static meshcore_wifi_t w;
    meshcore_wifi_init(&w, &backend, &store, &probe);
    const meshcore_wifi_status_t *s = meshcore_wifi_status(&w);
    char text[128];
    meshcore_wifi_status_text(s, text, sizeof(text));
    CHECK(!s->enabled && s->link == MESHCORE_WIFI_LINK_OFF && strcmp(text, "Wi-Fi désactivé") == 0);
    CHECK(!meshcore_wifi_scan(&w) && !meshcore_wifi_connect(&w, "Core5-Atelier", MESHCORE_WIFI_SIM_PASSWORD));

    /* On, scan: strongest first, lock and bars. */
    CHECK(meshcore_wifi_enable(&w, true) && s->enabled && s->link == MESHCORE_WIFI_LINK_IDLE);
    CHECK(meshcore_wifi_scan(&w) && s->scanning && !meshcore_wifi_scan(&w));
    meshcore_wifi_status_text(s, text, sizeof(text));
    CHECK(strcmp(text, "Recherche des réseaux…") == 0);
    run(&w, 1000);
    CHECK(!s->scanning && s->network_count == 4 && strcmp(s->networks[0].ssid, "Core5-Atelier") == 0);
    CHECK(s->networks[0].secure && !s->networks[2].secure && s->networks[3].rssi == -86);
    CHECK(meshcore_wifi_bars(-48) == 4 && meshcore_wifi_bars(-66) == 2 && meshcore_wifi_bars(-74) == 2 &&
          meshcore_wifi_bars(-86) == 0 && meshcore_wifi_bars(-80) == 1);

    /* Wrong password: refused, nothing remembered. Too short: not even tried. */
    CHECK(!meshcore_wifi_connect(&w, "Core5-Atelier", "court"));
    CHECK(meshcore_wifi_connect(&w, "Core5-Atelier", "pas-le-bon-mot"));
    meshcore_wifi_status_text(s, text, sizeof(text));
    CHECK(s->link == MESHCORE_WIFI_LINK_CONNECTING && strcmp(text, "Connexion à Core5-Atelier…") == 0);
    run(&w, 1600);
    meshcore_wifi_status_text(s, text, sizeof(text));
    CHECK(s->link == MESHCORE_WIFI_LINK_IDLE && s->error == MESHCORE_WIFI_ERROR_PASSWORD);
    CHECK(strcmp(text, "Mot de passe refusé : Core5-Atelier") == 0 && s->known_count == 0);
    CHECK(all_zero(w.pending_password, sizeof(w.pending_password)));

    /* Right password: connected, remembered, Internet checked apart. */
    probe_starts = 0;
    CHECK(meshcore_wifi_connect(&w, "Core5-Atelier", MESHCORE_WIFI_SIM_PASSWORD));
    run(&w, 1600);
    CHECK(s->link == MESHCORE_WIFI_LINK_CONNECTED && s->known_count == 1 && strcmp(s->known[0], "Core5-Atelier") == 0);
    CHECK(s->networks[0].known && all_zero(w.pending_password, sizeof(w.pending_password)));
    run(&w, 200);
    CHECK(probe_starts == 1 && s->internet == MESHCORE_INTERNET_OK && meshcore_wifi_online(&w));
    meshcore_wifi_status_text(s, text, sizeof(text));
    CHECK(strncmp(text, "Connecté à Core5-Atelier • Internet OK • -", 42) == 0);
    /* Internet goes (captive portal): link up, not online; checked again soon. */
    probe_answer = MESHCORE_INTERNET_NONE;
    meshcore_wifi_check_internet(&w);
    run(&w, 200);
    CHECK(s->link == MESHCORE_WIFI_LINK_CONNECTED && s->internet == MESHCORE_INTERNET_NONE && !meshcore_wifi_online(&w));
    meshcore_wifi_status_text(s, text, sizeof(text));
    CHECK(strstr(text, "pas d’accès Internet") != NULL);
    probe_answer = MESHCORE_INTERNET_OK;
    unsigned int before = probe_starts;
    run(&w, 15200);
    CHECK(probe_starts > before && meshcore_wifi_online(&w));

    /* Lost: back automatically with the remembered password. */
    meshcore_wifi_sim_drop(&sim);
    run(&w, 100);
    meshcore_wifi_status_text(s, text, sizeof(text));
    CHECK(s->link == MESHCORE_WIFI_LINK_IDLE && s->error == MESHCORE_WIFI_ERROR_LOST && !meshcore_wifi_online(&w));
    CHECK(strcmp(text, "Connexion perdue : Core5-Atelier") == 0);
    run(&w, 3000 + 1000 + 1600 + 300); /* wait, scan, join, probe */
    CHECK(s->link == MESHCORE_WIFI_LINK_CONNECTED && strcmp(s->ssid, "Core5-Atelier") == 0 && meshcore_wifi_online(&w));

    /* The user disconnects: no reconnection behind their back. */
    meshcore_wifi_disconnect(&w);
    run(&w, 30000);
    CHECK(s->link == MESHCORE_WIFI_LINK_IDLE && !s->auto_connect && !meshcore_wifi_online(&w));

    /* Open network, then remembered network joined without a password. */
    CHECK(meshcore_wifi_connect(&w, "Café du Port", NULL));
    run(&w, 1800);
    CHECK(s->link == MESHCORE_WIFI_LINK_CONNECTED && s->known_count == 2);
    CHECK(meshcore_wifi_connect(&w, "Core5-Atelier", NULL));
    run(&w, 1800);
    CHECK(s->link == MESHCORE_WIFI_LINK_CONNECTED && strcmp(s->ssid, "Core5-Atelier") == 0);
    /* Unknown name: not found. */
    CHECK(meshcore_wifi_connect(&w, "Absent", NULL));
    run(&w, 1600);
    CHECK(s->error == MESHCORE_WIFI_ERROR_NOT_FOUND);

    /* Forget; off and on: remembered networks come back automatically. */
    CHECK(meshcore_wifi_forget(&w, "Café du Port") && s->known_count == 1 && !meshcore_wifi_forget(&w, "Café du Port"));
    CHECK(meshcore_wifi_enable(&w, false) && s->link == MESHCORE_WIFI_LINK_OFF && s->network_count == 0);
    CHECK(meshcore_wifi_enable(&w, true));
    run(&w, 100 + 1000 + 1600 + 300);
    CHECK(meshcore_wifi_online(&w) && strcmp(s->ssid, "Core5-Atelier") == 0);
    /* A second manager over the same store reads the remembered network. */
    static meshcore_wifi_t again;
    meshcore_wifi_init(&again, &backend, &store, NULL);
    CHECK(again.status.known_count == 1);
    meshcore_wifi_deinit(&w);

    /* Internet probe over a transport: any answer is Internet; failures on
     * both hosts are none. */
    meshcore_http_transport_t t = {"test", false, probe_get, NULL};
    static meshcore_net_probe_t p;
    CHECK(meshcore_net_probe_init(&p, &t));
    meshcore_wifi_probe_t i = meshcore_net_probe_interface(&p);
    CHECK(i.start(i.context) && wait_probe(&i) == MESHCORE_INTERNET_OK && asked == 1);
    __atomic_store_n(&outcome, MESHCORE_HTTP_ERR_DNS, __ATOMIC_SEQ_CST);
    CHECK(i.start(i.context) && wait_probe(&i) == MESHCORE_INTERNET_NONE && asked == 3);
    __atomic_store_n(&outcome, MESHCORE_HTTP_ERR_TLS, __ATOMIC_SEQ_CST);
    CHECK(i.start(i.context));
    meshcore_net_probe_deinit(&p); /* joins the running check */
    puts("Wi-Fi: on/off, scan, passwords, remembered networks, Internet check, loss, reconnection, probe passed");
    return EXIT_SUCCESS;
}
