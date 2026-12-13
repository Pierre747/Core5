#ifndef MESHCORE_NET_PROBE_H
#define MESHCORE_NET_PROBE_H
/* Internet check for the Wi-Fi manager (meshcore_wifi_probe_t): a thread
 * asks the map providers' own servers for "/" (CARTO, then Geoapify),
 * without any key. Any HTTP answer, whatever its status, proves Internet;
 * DNS, connection or TLS failure on both means none (no uplink, captive
 * portal). Never blocks the caller. */
#include "meshcore_http.h"
#include "meshcore_wifi.h"
#include <pthread.h>

typedef struct {
    meshcore_http_transport_t transport;
    pthread_mutex_t lock;
    pthread_t thread;
    bool started, running;
    meshcore_internet_t result;
    unsigned int timeout_ms;
} meshcore_net_probe_t;

bool meshcore_net_probe_init(meshcore_net_probe_t *probe, const meshcore_http_transport_t *transport);
void meshcore_net_probe_deinit(meshcore_net_probe_t *probe); /* joins a running check */
meshcore_wifi_probe_t meshcore_net_probe_interface(meshcore_net_probe_t *probe);
#endif
