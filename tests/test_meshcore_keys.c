/* API keys: format, masking, copies, states (never VALID without an answer,
 * simulated answers marked), erase and wiping, RAM backend, failing
 * backend, reload. */
#include "app/meshcore_keys.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                                   \
    do {                                                                                                   \
        if (!(condition)) {                                                                                \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                                \
            exit(EXIT_FAILURE);                                                                            \
        }                                                                                                  \
    } while (0)

static bool refuse_save(void *context, meshcore_key_id_t id, const char *key)
{
    (void)context;
    (void)id;
    (void)key;
    return false;
}

static bool all_zero(const void *p, size_t n)
{
    const unsigned char *b = p;
    for (size_t i = 0; i < n; ++i)
        if (b[i] != 0)
            return false;
    return true;
}

int main(void)
{
    static meshcore_keys_memory_t memory;
    meshcore_key_backend_t ram = meshcore_keys_memory_backend(&memory);
    CHECK(!ram.persistent && strcmp(ram.description, "mémoire vive") == 0);
    static meshcore_keys_t keys;
    meshcore_keys_init(&keys, &ram, true);
    CHECK(!meshcore_keys_has(&keys, MESHCORE_KEY_CARTO) && !meshcore_keys_has(&keys, MESHCORE_KEY_GEOAPIFY));
    char text[96];
    meshcore_keys_status_text(meshcore_keys_info(&keys, MESHCORE_KEY_CARTO), text, sizeof(text));
    CHECK(strcmp(text, "Absente") == 0);
    meshcore_keys_masked(&keys, MESHCORE_KEY_CARTO, text, sizeof(text));
    CHECK(text[0] == '\0');

    /* Format. */
    CHECK(meshcore_keys_save(&keys, MESHCORE_KEY_GEOAPIFY, "   ") == MESHCORE_KEY_EMPTY);
    CHECK(meshcore_keys_save(&keys, MESHCORE_KEY_GEOAPIFY, "abc123") == MESHCORE_KEY_TOO_SHORT);
    CHECK(meshcore_keys_save(&keys, MESHCORE_KEY_GEOAPIFY, "abcdefgh ijklmnop") == MESHCORE_KEY_BAD_CHARACTER);
    CHECK(meshcore_keys_save(&keys, MESHCORE_KEY_GEOAPIFY, "abcdefghijklmnop&") == MESHCORE_KEY_BAD_CHARACTER);
    char longer[300];
    memset(longer, 'a', sizeof(longer) - 1);
    longer[sizeof(longer) - 1] = '\0';
    CHECK(meshcore_keys_save(&keys, MESHCORE_KEY_GEOAPIFY, longer) == MESHCORE_KEY_TOO_LONG);
    CHECK(!meshcore_keys_has(&keys, MESHCORE_KEY_GEOAPIFY));
    CHECK(strstr(meshcore_keys_save_text(MESHCORE_KEY_BAD_CHARACTER), "Caractère refusé") != NULL);

    /* Saved: masked to its last four characters, state SET (never valid). */
    const char *secret = "6dc7fb95a3b246cfa0f3bcef5ce9ed9a";
    char typed[64];
    snprintf(typed, sizeof(typed), "  %s ", secret);
    CHECK(meshcore_keys_save(&keys, MESHCORE_KEY_GEOAPIFY, typed) == MESHCORE_KEY_SAVED);
    const meshcore_key_info_t *g = meshcore_keys_info(&keys, MESHCORE_KEY_GEOAPIFY);
    CHECK(g->status == MESHCORE_KEY_SET && !g->simulated && g->length == 32 && strcmp(g->last4, "ed9a") == 0);
    meshcore_keys_masked(&keys, MESHCORE_KEY_GEOAPIFY, text, sizeof(text));
    CHECK(strcmp(text, "•••• ed9a") == 0);
    meshcore_keys_status_text(g, text, sizeof(text));
    CHECK(strcmp(text, "Renseignée • non vérifiée") == 0);
    char copy[MESHCORE_KEY_MAX + 1];
    CHECK(meshcore_keys_copy(&keys, MESHCORE_KEY_GEOAPIFY, copy, sizeof(copy)) && strcmp(copy, secret) == 0);
    meshcore_keys_wipe(copy, sizeof(copy));
    CHECK(all_zero(copy, sizeof(copy)));
    CHECK(!meshcore_keys_copy(&keys, MESHCORE_KEY_GEOAPIFY, copy, 10));          /* too small */
    CHECK(!meshcore_keys_copy(&keys, MESHCORE_KEY_CARTO, copy, sizeof(copy)));  /* absent */

    /* Answers: simulated ones say so; a real one reads plainly. */
    meshcore_keys_checking(&keys, MESHCORE_KEY_GEOAPIFY);
    meshcore_keys_status_text(g, text, sizeof(text));
    CHECK(g->status == MESHCORE_KEY_CHECKING && strcmp(text, "Vérification…") == 0);
    static const struct {
        meshcore_key_answer_t answer;
        meshcore_key_status_t status;
        const char *simulated, *real;
    } cases[] = {
        {MESHCORE_KEY_ANSWER_ACCEPTED, MESHCORE_KEY_VALID, "Valide (test simulé)", "Valide"},
        {MESHCORE_KEY_ANSWER_REFUSED, MESHCORE_KEY_INVALID, "Invalide (test simulé)", "Invalide : refusée par le fournisseur"},
        {MESHCORE_KEY_ANSWER_QUOTA, MESHCORE_KEY_QUOTA, "Quota atteint (test simulé)", "Quota atteint"},
        {MESHCORE_KEY_ANSWER_UNAVAILABLE, MESHCORE_KEY_UNAVAILABLE, "Service indisponible (test simulé)", "Service indisponible"},
    };
    for (size_t i = 0; i < 4; ++i) {
        meshcore_keys_answer(&keys, MESHCORE_KEY_GEOAPIFY, cases[i].answer, true);
        meshcore_keys_status_text(g, text, sizeof(text));
        CHECK(g->status == cases[i].status && g->simulated && strcmp(text, cases[i].simulated) == 0);
        meshcore_keys_answer(&keys, MESHCORE_KEY_GEOAPIFY, cases[i].answer, false);
        meshcore_keys_status_text(g, text, sizeof(text));
        CHECK(!g->simulated && strcmp(text, cases[i].real) == 0);
    }
    meshcore_keys_answer(&keys, MESHCORE_KEY_CARTO, MESHCORE_KEY_ANSWER_ACCEPTED, false); /* no key: nothing */
    CHECK(meshcore_keys_info(&keys, MESHCORE_KEY_CARTO)->status == MESHCORE_KEY_ABSENT);
    /* A new key forgets the old verdict. */
    meshcore_keys_answer(&keys, MESHCORE_KEY_GEOAPIFY, MESHCORE_KEY_ANSWER_ACCEPTED, true);
    CHECK(meshcore_keys_save(&keys, MESHCORE_KEY_GEOAPIFY, "0123456789abcdef0123") == MESHCORE_KEY_SAVED);
    CHECK(g->status == MESHCORE_KEY_SET && !g->simulated && strcmp(g->last4, "0123") == 0);

    /* RAM backend: a second store of the same run reads it back (SET). */
    static meshcore_keys_t again;
    meshcore_keys_init(&again, &ram, true);
    CHECK(meshcore_keys_info(&again, MESHCORE_KEY_GEOAPIFY)->status == MESHCORE_KEY_SET);
    meshcore_keys_deinit(&again);
    CHECK(all_zero(again.secret, sizeof(again.secret)));

    /* Erase: gone from the store and from the backend, buffers cleared. */
    CHECK(meshcore_keys_erase(&keys, MESHCORE_KEY_GEOAPIFY) && !meshcore_keys_has(&keys, MESHCORE_KEY_GEOAPIFY));
    CHECK(all_zero(keys.secret[MESHCORE_KEY_GEOAPIFY], sizeof(keys.secret[0])));
    CHECK(!memory.set[MESHCORE_KEY_GEOAPIFY] && all_zero(memory.keys[MESHCORE_KEY_GEOAPIFY], sizeof(memory.keys[0])));
    CHECK(g->last4[0] == '\0' && g->length == 0);

    /* A backend that cannot store: refused, nothing changes. */
    meshcore_key_backend_t broken = ram;
    broken.save = refuse_save;
    static meshcore_keys_t failing;
    meshcore_keys_init(&failing, &broken, false);
    CHECK(meshcore_keys_save(&failing, MESHCORE_KEY_CARTO, "abcdefghijklmnopqrst") == MESHCORE_KEY_STORE_FAILED);
    CHECK(!meshcore_keys_has(&failing, MESHCORE_KEY_CARTO));
    CHECK(meshcore_keys_info(&keys, MESHCORE_KEY_COUNT) == NULL && !meshcore_keys_erase(NULL, MESHCORE_KEY_CARTO));
    /* what3words keys are 8 characters: accepted there, not for the maps. */
    CHECK(meshcore_keys_save(&keys, MESHCORE_KEY_W3W, "ABCD1234") == MESHCORE_KEY_SAVED);
    CHECK(meshcore_keys_save(&keys, MESHCORE_KEY_CARTO, "ABCD1234") == MESHCORE_KEY_TOO_SHORT);
    CHECK(meshcore_keys_save(&keys, MESHCORE_KEY_W3W, "ABC123") == MESHCORE_KEY_TOO_SHORT);
    CHECK(strcmp(meshcore_keys_name(MESHCORE_KEY_W3W), "what3words") == 0 && meshcore_keys_min_length(MESHCORE_KEY_W3W) == 8);
    static meshcore_keys_t reload;
    meshcore_keys_init(&reload, &ram, false);
    CHECK(meshcore_keys_has(&reload, MESHCORE_KEY_W3W)); /* a short key reloads too */
    meshcore_keys_deinit(&reload);
    meshcore_keys_deinit(&keys);
    puts("Keys: format, masking, copies, states, simulated answers, erase, wiping and backends passed");
    return EXIT_SUCCESS;
}
