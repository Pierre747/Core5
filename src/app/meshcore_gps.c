#include "meshcore_gps.h"
#include <pthread.h>
#include <string.h>

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static meshcore_nmea_t parser;
static meshcore_gps_snapshot_t state;

void meshcore_gps_reset(void)
{
    pthread_mutex_lock(&lock);
    meshcore_nmea_init(&parser);
    memset(&state, 0, sizeof(state));
    pthread_mutex_unlock(&lock);
}

void meshcore_gps_feed(const uint8_t *data, size_t length, uint32_t now_ms)
{
    if (data == NULL || length == 0)
        return;
    pthread_mutex_lock(&lock);
    unsigned int accepted = meshcore_nmea_feed(&parser, data, length);
    if (accepted > 0) {
        state.present = true;
        state.last_sentence_ms = now_ms;
        if (parser.fix.valid)
            state.last_fix_ms = now_ms;
        state.serial += accepted;
    }
    state.fix = parser.fix;
    state.sentences = parser.sentences;
    state.rejected = parser.rejected;
    pthread_mutex_unlock(&lock);
}

void meshcore_gps_snapshot(meshcore_gps_snapshot_t *out)
{
    if (out == NULL)
        return;
    pthread_mutex_lock(&lock);
    *out = state;
    pthread_mutex_unlock(&lock);
}
