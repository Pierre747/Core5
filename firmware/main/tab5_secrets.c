#include "tab5_secrets.h"
#include "app/meshcore_keys.h" /* meshcore_keys_wipe */
#include "esp_efuse.h"
#include "esp_efuse_table.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_random.h"
#include "mbedtls/gcm.h"
#include "mbedtls/sha256.h"
#include "nvs.h"
#include "nvs_flash.h"
#include <string.h>

static const char *TAG = "secrets";

#define KEY_SIZE 32U
#define NONCE 12U
#define TAG_SIZE 16U

static uint8_t chip_key[KEY_SIZE];
static uint8_t legacy_key[KEY_SIZE];
static bool ready, has_legacy, legacy_used;

/* The 0.6.6 key in the NVS, read only: never created, never erased. */
static void read_legacy(void)
{
    esp_err_t err = nvs_flash_init(); /* ESP_OK when already done */
    if (err != ESP_OK)
        return; /* the Wi-Fi start deals with a damaged NVS */
    nvs_handle_t h;
    if (nvs_open("core5", NVS_READONLY, &h) != ESP_OK)
        return;
    size_t size = sizeof(legacy_key);
    has_legacy = nvs_get_blob(h, "wifi_key", legacy_key, &size) == ESP_OK && size == sizeof(legacy_key);
    nvs_close(h);
    if (!has_legacy)
        meshcore_keys_wipe(legacy_key, sizeof(legacy_key));
}

bool tab5_secrets_ready(void)
{
    if (ready)
        return true;
    uint8_t id[16] = {0}, mac[6] = {0};
    bool have_id = esp_efuse_read_field_blob(ESP_EFUSE_OPTIONAL_UNIQUE_ID, id, 128) == ESP_OK;
    bool have_mac = esp_efuse_mac_get_default(mac) == ESP_OK;
    bool id_set = false;
    if (!have_id)
        memset(id, 0, sizeof(id)); /* not readable: the MAC alone */
    for (size_t i = 0; i < sizeof(id); ++i)
        id_set = id_set || id[i] != 0;
    if (!have_mac) {
        ESP_LOGE(TAG, "chip identity not readable: secrets kept in RAM only");
        return false;
    }
    static const char label[] = "CORE5 microSD secrets v1";
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    bool ok = mbedtls_sha256_starts(&sha, 0) == 0 &&
              mbedtls_sha256_update(&sha, (const uint8_t *)label, sizeof(label) - 1U) == 0 &&
              mbedtls_sha256_update(&sha, id, sizeof(id)) == 0 && mbedtls_sha256_update(&sha, mac, sizeof(mac)) == 0 &&
              mbedtls_sha256_finish(&sha, chip_key) == 0;
    mbedtls_sha256_free(&sha);
    meshcore_keys_wipe(id, sizeof(id));
    meshcore_keys_wipe(mac, sizeof(mac));
    if (!ok) {
        meshcore_keys_wipe(chip_key, sizeof(chip_key));
        ESP_LOGE(TAG, "chip key not derived: secrets kept in RAM only");
        return false;
    }
    read_legacy();
    ready = true;
    /* Never the key, nor the identity: only where it comes from. */
    ESP_LOGI(TAG, "microSD secrets: key from this chip's identity (%s)%s",
             id_set ? "unique ID and MAC" : "MAC only: no unique ID in this chip's eFuses",
             has_legacy ? "; the 0.6.6 key (NVS) still opens older files" : "");
    return true;
}

static bool gcm_seal_with(const uint8_t *key, const char *label, const uint8_t *in, size_t size, uint8_t *out)
{
    mbedtls_gcm_context gcm;
    mbedtls_gcm_init(&gcm);
    esp_fill_random(out, NONCE); /* nonce, then ciphertext, then tag */
    bool ok = mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, key, KEY_SIZE * 8U) == 0 &&
              mbedtls_gcm_crypt_and_tag(&gcm, MBEDTLS_GCM_ENCRYPT, size, out, NONCE, (const uint8_t *)label,
                                        strlen(label), in, out + NONCE, TAG_SIZE, out + NONCE + size) == 0;
    mbedtls_gcm_free(&gcm);
    return ok;
}

static bool gcm_open_with(const uint8_t *key, const char *label, const uint8_t *in, size_t size, uint8_t *out)
{
    if (size < MESHCORE_WIFI_FILE_OVERHEAD)
        return false;
    size_t n = size - MESHCORE_WIFI_FILE_OVERHEAD;
    mbedtls_gcm_context gcm;
    mbedtls_gcm_init(&gcm);
    bool ok = mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, key, KEY_SIZE * 8U) == 0 &&
              mbedtls_gcm_auth_decrypt(&gcm, n, in, NONCE, (const uint8_t *)label, strlen(label), in + NONCE + n,
                                       TAG_SIZE, in + NONCE, out) == 0;
    mbedtls_gcm_free(&gcm);
    if (!ok)
        meshcore_keys_wipe(out, n);
    return ok;
}

static bool seal(void *context, const uint8_t *in, size_t size, uint8_t *out)
{
    return ready && gcm_seal_with(chip_key, context, in, size, out);
}

static bool open_sealed(void *context, const uint8_t *in, size_t size, uint8_t *out)
{
    if (!ready)
        return false;
    if (gcm_open_with(chip_key, context, in, size, out))
        return true;
    if (has_legacy && gcm_open_with(legacy_key, context, in, size, out)) {
        legacy_used = true;
        return true;
    }
    return false;
}

meshcore_wifi_cipher_t tab5_secrets_cipher(const char *label)
{
    meshcore_wifi_cipher_t c = {seal, open_sealed, (void *)label};
    return c;
}

bool tab5_secrets_legacy_opened(void)
{
    bool used = legacy_used;
    legacy_used = false;
    return used;
}
