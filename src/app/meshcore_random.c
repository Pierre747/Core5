#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE /* getrandom() and ssize_t under -std=c99 */
#endif
#include "meshcore_random.h"
#include <stdint.h>

#if defined(ESP_PLATFORM)
#include "esp_random.h"

bool meshcore_random_fill(void *buffer, size_t size)
{
    if (buffer == NULL && size > 0)
        return false;
    esp_fill_random(buffer, size);
    return true;
}
#elif defined(__linux__)
#include <errno.h>
#include <sys/random.h>

bool meshcore_random_fill(void *buffer, size_t size)
{
    if (buffer == NULL && size > 0)
        return false;
    uint8_t *p = buffer;
    while (size > 0) {
        ssize_t got = getrandom(p, size, 0);
        if (got < 0) {
            if (errno == EINTR)
                continue;
            return false;
        }
        p += got;
        size -= (size_t)got;
    }
    return true;
}
#else
#include <stdio.h>

bool meshcore_random_fill(void *buffer, size_t size)
{
    if (buffer == NULL && size > 0)
        return false;
    FILE *f = fopen("/dev/urandom", "rb");
    if (f == NULL)
        return false;
    bool ok = fread(buffer, 1, size, f) == size;
    fclose(f);
    return ok;
}
#endif
