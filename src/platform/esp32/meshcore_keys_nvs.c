/* Encrypted NVS backend of the API keys (see meshcore_keys_nvs.h).
 * ESP-IDF 5.2 or later; the component needs REQUIRES nvs_flash
 * nvs_sec_provider. Built only for the Tab5. To check against the headers
 * of the ESP-IDF version used (nvs_flash_generate_keys_v2 signature). */
#ifdef ESP_PLATFORM
#include "meshcore_keys_nvs.h"
#include "esp_err.h"
#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "nvs_sec_provider.h"
#include <string.h>

#define PARTITION "core5_keys"
#define NAMESPACE "api_keys"

static const char *TAG = "core5_keys";
static bool ready;

static const char *slot(meshcore_key_id_t id)
{
    return id == MESHCORE_KEY_CARTO ? "carto" : id == MESHCORE_KEY_GEOAPIFY ? "geoapify" : id == MESHCORE_KEY_W3W ? "w3w" : NULL;
}

static bool nvs_load(void *context, meshcore_key_id_t id, char *out, size_t capacity)
{
    (void)context;
    nvs_handle_t h;
    size_t size = capacity;
    if (!ready || slot(id) == NULL || nvs_open_from_partition(PARTITION, NAMESPACE, NVS_READONLY, &h) != ESP_OK)
        return false;
    esp_err_t err = nvs_get_str(h, slot(id), out, &size);
    nvs_close(h);
    if (err != ESP_OK) {
        meshcore_keys_wipe(out, capacity);
        if (err != ESP_ERR_NVS_NOT_FOUND)
            ESP_LOGW(TAG, "read %s: %s", slot(id), esp_err_to_name(err)); /* never the value */
        return false;
    }
    return true;
}

static bool nvs_store(void *context, meshcore_key_id_t id, const char *key)
{
    (void)context;
    nvs_handle_t h;
    if (!ready || slot(id) == NULL || nvs_open_from_partition(PARTITION, NAMESPACE, NVS_READWRITE, &h) != ESP_OK)
        return false;
    esp_err_t err = nvs_set_str(h, slot(id), key);
    if (err == ESP_OK)
        err = nvs_commit(h);
    nvs_close(h);
    if (err != ESP_OK)
        ESP_LOGE(TAG, "write %s: %s", slot(id), esp_err_to_name(err));
    return err == ESP_OK;
}

static bool nvs_remove(void *context, meshcore_key_id_t id)
{
    (void)context;
    nvs_handle_t h;
    if (!ready || slot(id) == NULL || nvs_open_from_partition(PARTITION, NAMESPACE, NVS_READWRITE, &h) != ESP_OK)
        return false;
    esp_err_t err = nvs_erase_key(h, slot(id));
    if (err == ESP_ERR_NVS_NOT_FOUND)
        err = ESP_OK;
    if (err == ESP_OK)
        err = nvs_commit(h);
    nvs_close(h);
    if (err != ESP_OK)
        ESP_LOGE(TAG, "erase %s: %s", slot(id), esp_err_to_name(err));
    return err == ESP_OK;
}

bool meshcore_keys_nvs_backend(meshcore_key_backend_t *backend)
{
    if (backend == NULL)
        return false;
    if (!ready) {
        nvs_sec_scheme_t *scheme = NULL;
        nvs_sec_config_hmac_t hmac = NVS_SEC_PROVIDER_CFG_HMAC_DEFAULT();
        esp_err_t err = nvs_sec_provider_register_hmac(&hmac, &scheme);
        nvs_sec_cfg_t cfg;
        if (err == ESP_OK) {
            err = nvs_flash_read_security_cfg_v2(scheme, &cfg);
            /* First start, no HMAC key in eFuse yet: ESP-IDF generates and
             * burns one (HMAC_UP purpose), then derives the XTS keys. */
            if (err == ESP_ERR_NVS_SEC_HMAC_KEY_NOT_FOUND)
                err = nvs_flash_generate_keys_v2(scheme, &cfg);
        }
        if (err == ESP_OK)
            err = nvs_flash_secure_init_partition(PARTITION, &cfg);
        meshcore_keys_wipe(&cfg, sizeof(cfg));
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "encrypted NVS unavailable: %s; keys kept in RAM only", esp_err_to_name(err));
            return false;
        }
        ready = true;
    }
    backend->description = "NVS chiffrée de la Tab5";
    backend->persistent = true;
    backend->load = nvs_load;
    backend->save = nvs_store;
    backend->erase = nvs_remove;
    backend->context = NULL;
    return true;
}
#endif /* ESP_PLATFORM */
