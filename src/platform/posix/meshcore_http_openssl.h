#ifndef MESHCORE_HTTP_OPENSSL_H
#define MESHCORE_HTTP_OPENSSL_H
/* HTTPS transport of the simulator (meshcore_http.h) over OpenSSL: the
 * computer's own Internet connection and certificate store.
 *
 * - TLS 1.2 or later, certificate chain checked against the system store
 *   (or the PEM file in MESHCORE_CA_FILE, used by the tests), host name
 *   checked, SNI sent;
 * - one request per connection (Connection: close), deadline on the whole
 *   request, cancellation polled every 100 ms;
 * - nothing logged: errors come back as outcomes. */
#include "app/meshcore_http.h"

/* A transport for the worker threads (thread-safe: one SSL per request).
 * False when OpenSSL cannot be set up. */
bool meshcore_http_openssl_transport(meshcore_http_transport_t *transport);
#endif
