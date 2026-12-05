#ifndef MESHCORE_RANDOM_H
#define MESHCORE_RANDOM_H
/* Cryptographic random bytes from the platform: esp_fill_random() on
 * ESP-IDF (true random once the radio or the RNG source is on), getrandom()
 * on Linux, /dev/urandom elsewhere. Used for the key of a new private
 * channel. False when the platform gives no random bytes. */
#include <stdbool.h>
#include <stddef.h>

bool meshcore_random_fill(void *buffer, size_t size);
#endif
