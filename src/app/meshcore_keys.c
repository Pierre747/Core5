#define _POSIX_C_SOURCE 200809L
#include "meshcore_keys.h"
#include <stdio.h>
#include <string.h>

void meshcore_keys_wipe(void *buffer, size_t size)
{
    volatile unsigned char *p = buffer;
    while (p != NULL && size-- > 0)
        *p++ = 0;
}

static bool valid_id(meshcore_key_id_t id) { return (unsigned int)id < MESHCORE_KEY_COUNT; }

static void describe(meshcore_keys_t *k, meshcore_key_id_t id, meshcore_key_status_t status)
{
    meshcore_key_info_t *info = &k->info[id];
    size_t n = strlen(k->secret[id]);
    info->status = n == 0 ? MESHCORE_KEY_ABSENT : status;
    info->simulated = false;
    info->length = (unsigned int)n;
    memset(info->last4, 0, sizeof(info->last4));
    if (n >= 4)
        memcpy(info->last4, k->secret[id] + n - 4, 4);
}

void meshcore_keys_init(meshcore_keys_t *k, const meshcore_key_backend_t *backend, bool test_answers)
{
    if (k == NULL)
        return;
    memset(k, 0, sizeof(*k));
    if (backend != NULL)
        k->backend = *backend;
    k->test_answers = test_answers;
    for (unsigned int i = 0; i < MESHCORE_KEY_COUNT; ++i) {
        char loaded[MESHCORE_KEY_MAX + 1];
        bool ok = k->backend.load != NULL && k->backend.load(k->backend.context, (meshcore_key_id_t)i, loaded, sizeof(loaded));
        size_t n = ok ? strnlen(loaded, sizeof(loaded)) : 0;
        if (n >= meshcore_keys_min_length((meshcore_key_id_t)i) && n <= MESHCORE_KEY_MAX)
            memcpy(k->secret[i], loaded, n + 1U);
        meshcore_keys_wipe(loaded, sizeof(loaded));
        describe(k, (meshcore_key_id_t)i, MESHCORE_KEY_SET);
    }
}

void meshcore_keys_deinit(meshcore_keys_t *k)
{
    if (k != NULL)
        meshcore_keys_wipe(k->secret, sizeof(k->secret));
}

static bool allowed(char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';
}

meshcore_key_save_t meshcore_keys_save(meshcore_keys_t *k, meshcore_key_id_t id, const char *key)
{
    if (k == NULL || !valid_id(id) || key == NULL)
        return MESHCORE_KEY_STORE_FAILED;
    while (*key == ' ')
        ++key;
    size_t n = strlen(key);
    while (n > 0 && key[n - 1] == ' ')
        --n;
    if (n == 0)
        return MESHCORE_KEY_EMPTY;
    if (n < meshcore_keys_min_length(id))
        return MESHCORE_KEY_TOO_SHORT;
    if (n > MESHCORE_KEY_MAX)
        return MESHCORE_KEY_TOO_LONG;
    for (size_t i = 0; i < n; ++i)
        if (!allowed(key[i]))
            return MESHCORE_KEY_BAD_CHARACTER;
    char clean[MESHCORE_KEY_MAX + 1];
    memcpy(clean, key, n);
    clean[n] = '\0';
    bool stored = k->backend.save == NULL || k->backend.save(k->backend.context, id, clean);
    if (stored) {
        meshcore_keys_wipe(k->secret[id], sizeof(k->secret[id]));
        memcpy(k->secret[id], clean, n + 1U);
        describe(k, id, MESHCORE_KEY_SET); /* a new key proves nothing yet */
    }
    meshcore_keys_wipe(clean, sizeof(clean));
    return stored ? MESHCORE_KEY_SAVED : MESHCORE_KEY_STORE_FAILED;
}

const char *meshcore_keys_save_text(meshcore_key_save_t r)
{
    switch (r) {
    case MESHCORE_KEY_SAVED:
        return "Clé enregistrée : pas encore vérifiée auprès du fournisseur.";
    case MESHCORE_KEY_EMPTY:
        return "Saisis la clé, ou SUPPRIMER pour l’effacer.";
    case MESHCORE_KEY_TOO_SHORT:
        return "Clé trop courte pour ce fournisseur (16 caractères au moins, 8 pour what3words).";
    case MESHCORE_KEY_TOO_LONG:
        return "Clé trop longue : 256 caractères au plus.";
    case MESHCORE_KEY_BAD_CHARACTER:
        return "Caractère refusé : lettres, chiffres, point, tiret et soulignement seulement.";
    default:
        return "Échec de l’enregistrement de la clé.";
    }
}

bool meshcore_keys_erase(meshcore_keys_t *k, meshcore_key_id_t id)
{
    if (k == NULL || !valid_id(id))
        return false;
    bool ok = k->backend.erase == NULL || k->backend.erase(k->backend.context, id);
    meshcore_keys_wipe(k->secret[id], sizeof(k->secret[id])); /* gone from memory in any case */
    describe(k, id, MESHCORE_KEY_ABSENT);
    return ok;
}

const meshcore_key_info_t *meshcore_keys_info(const meshcore_keys_t *k, meshcore_key_id_t id)
{
    return k != NULL && valid_id(id) ? &k->info[id] : NULL;
}

bool meshcore_keys_has(const meshcore_keys_t *k, meshcore_key_id_t id)
{
    return k != NULL && valid_id(id) && k->info[id].status != MESHCORE_KEY_ABSENT;
}

void meshcore_keys_masked(const meshcore_keys_t *k, meshcore_key_id_t id, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return;
    out[0] = '\0';
    if (meshcore_keys_has(k, id))
        snprintf(out, size, "•••• %s", k->info[id].last4);
}

bool meshcore_keys_copy(const meshcore_keys_t *k, meshcore_key_id_t id, char *out, size_t size)
{
    if (!meshcore_keys_has(k, id) || out == NULL || size <= strlen(k->secret[id]))
        return false;
    memcpy(out, k->secret[id], strlen(k->secret[id]) + 1U);
    return true;
}

void meshcore_keys_checking(meshcore_keys_t *k, meshcore_key_id_t id)
{
    if (meshcore_keys_has(k, id)) {
        k->info[id].status = MESHCORE_KEY_CHECKING;
        k->info[id].simulated = false;
    }
}

void meshcore_keys_answer(meshcore_keys_t *k, meshcore_key_id_t id, meshcore_key_answer_t answer, bool simulated)
{
    if (!meshcore_keys_has(k, id))
        return;
    static const meshcore_key_status_t map[] = {MESHCORE_KEY_VALID, MESHCORE_KEY_INVALID, MESHCORE_KEY_QUOTA,
                                                MESHCORE_KEY_UNAVAILABLE, MESHCORE_KEY_RESTRICTED};
    k->info[id].status = (unsigned int)answer < 5 ? map[answer] : MESHCORE_KEY_UNAVAILABLE;
    k->info[id].simulated = simulated;
}

const char *meshcore_keys_name(meshcore_key_id_t id)
{
    return id == MESHCORE_KEY_CARTO ? "CARTO" : id == MESHCORE_KEY_GEOAPIFY ? "Geoapify" : id == MESHCORE_KEY_W3W ? "what3words" : "?";
}

size_t meshcore_keys_min_length(meshcore_key_id_t id) { return id == MESHCORE_KEY_W3W ? MESHCORE_KEY_MIN_W3W : MESHCORE_KEY_MIN; }

void meshcore_keys_status_text(const meshcore_key_info_t *info, char *out, size_t size)
{
    static const char *const texts[] = {
        "Absente",
        "Renseignée • non vérifiée",
        "Vérification…",
        "Valide",
        "Invalide : refusée par le fournisseur",
        "Quota atteint",
        "Service indisponible",
        "Accès restreint : clé limitée à certains sites",
    };
    if (out == NULL || size == 0)
        return;
    if (info == NULL || (unsigned int)info->status >= sizeof(texts) / sizeof(texts[0])) {
        snprintf(out, size, "—");
        return;
    }
    /* An answer from a test double never reads as the provider's own. */
    if (info->simulated && info->status >= MESHCORE_KEY_VALID)
        snprintf(out, size, "%s (test simulé)",
                 info->status == MESHCORE_KEY_INVALID      ? "Invalide"
                 : info->status == MESHCORE_KEY_RESTRICTED ? "Accès restreint"
                                                           : texts[info->status]);
    else
        snprintf(out, size, "%s", texts[info->status]);
}

/* ---- RAM backend ---------------------------------------------------------------------- */

static bool memory_load(void *context, meshcore_key_id_t id, char *out, size_t capacity)
{
    meshcore_keys_memory_t *m = context;
    size_t n = strlen(m->keys[id]);
    if (!m->set[id] || capacity <= n)
        return false;
    memcpy(out, m->keys[id], n + 1U);
    return true;
}

static bool memory_save(void *context, meshcore_key_id_t id, const char *key)
{
    meshcore_keys_memory_t *m = context;
    size_t n = strlen(key);
    if (n > MESHCORE_KEY_MAX)
        return false;
    meshcore_keys_wipe(m->keys[id], sizeof(m->keys[id]));
    memcpy(m->keys[id], key, n + 1U);
    m->set[id] = true;
    return true;
}

static bool memory_erase(void *context, meshcore_key_id_t id)
{
    meshcore_keys_memory_t *m = context;
    meshcore_keys_wipe(m->keys[id], sizeof(m->keys[id]));
    m->set[id] = false;
    return true;
}

meshcore_key_backend_t meshcore_keys_memory_backend(meshcore_keys_memory_t *memory)
{
    meshcore_key_backend_t b = {"mémoire vive", false, memory_load, memory_save, memory_erase, memory};
    if (memory == NULL)
        b.load = NULL, b.save = NULL, b.erase = NULL;
    return b;
}
