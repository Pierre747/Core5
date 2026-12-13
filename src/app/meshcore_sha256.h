#ifndef MESHCORE_SHA256_H
#define MESHCORE_SHA256_H
/* SHA-256 (FIPS 180-4), one shot. Plain C99, no allocation.
 * MeshCore derives the key of a #hashtag channel from it. */
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_SHA256_SIZE 32U

/* data may be NULL when size is 0. */
void meshcore_sha256(const void *data, size_t size, uint8_t digest[MESHCORE_SHA256_SIZE]);
#endif
