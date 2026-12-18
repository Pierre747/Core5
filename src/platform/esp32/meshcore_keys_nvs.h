#ifndef MESHCORE_KEYS_NVS_H
#define MESHCORE_KEYS_NVS_H
/* API keys of the Tab5 in ESP-IDF's encrypted NVS (meshcore_keys.h).
 *
 * NOT BUILT NOR TESTED in this repository yet (no ESP-IDF target): to be
 * validated on the Tab5 (docs/archive/VERIFICATION_TAB5.md).
 *
 * What it relies on (sdkconfig and partitions, docs/MAPS.md):
 * - a dedicated NVS partition "core5_keys" (partitions.csv), apart from
 *   the default "nvs" used by Wi-Fi and the rest;
 * - the HMAC scheme (CONFIG_NVS_SEC_KEY_PROTECT_USING_HMAC=y, eFuse key
 *   block 0 to 5 set by CONFIG_NVS_SEC_HMAC_EFUSE_KEY_ID, default -1 must
 *   be changed; CONFIG_NVS_ENCRYPTION=y also encrypts the default "nvs"
 *   with the Wi-Fi credentials): the XTS keys of the NVS are derived
 *   from a secret burnt in eFuse that software cannot read, so a copy of
 *   the flash alone does not give the API keys;
 * - flash encryption (release mode) and secure boot for a device that
 *   leaves your hands: without them, firmware you did not sign could ask
 *   the HMAC peripheral for the same keys.
 * Values are never logged; failures log the ESP error name only. */
#include "app/meshcore_keys.h"

/* Initialises the encrypted partition (keys made on first use) and
 * returns the backend; false (backend untouched) when the partition or
 * the HMAC key is missing: the caller then keeps keys in RAM only and
 * says so on screen. */
bool meshcore_keys_nvs_backend(meshcore_key_backend_t *backend);
#endif
