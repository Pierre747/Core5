/* Message history across restarts (0.9.16, core5/history): a DM, a room and
 * a channel written after the quiet delay, sealed (no text in clear), read
 * back by a fresh model ("restart"): DM and room at once, the channel when
 * the radio lists it; dates set later when unknown at start; pending sends
 * become failed; 200 messages kept; a cleared conversation loses its file,
 * a removed one too; wrong key, changed byte and damaged files refused and
 * left as they are; a failed write tried again. */
#define _GNU_SOURCE /* memmem */
#include "app/meshcore_history.h"
#include "app/meshcore_storage.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(EXIT_FAILURE); } } while (0)

/* Fake cipher (as test_meshcore_keys_file): XOR, a "nonce", a "tag". */
static bool seal(void *context, const uint8_t *in, size_t size, uint8_t *out)
{
    uint8_t key = *(const uint8_t *)context;
    uint32_t sum = key;
    memset(out, 0xA5, 12);
    for (size_t i = 0; i < size; ++i) {
        out[12 + i] = in[i] ^ key;
        sum = sum * 31U + in[i];
    }
    memset(out + 12 + size, 0, 16);
    memcpy(out + 12 + size, &sum, sizeof(sum));
    return true;
}

static bool open_(void *context, const uint8_t *in, size_t size, uint8_t *out)
{
    uint8_t key = *(const uint8_t *)context;
    if (size < MESHCORE_WIFI_FILE_OVERHEAD)
        return false;
    size_t n = size - MESHCORE_WIFI_FILE_OVERHEAD;
    uint32_t sum = key, tag;
    for (size_t i = 0; i < n; ++i) {
        out[i] = in[12 + i] ^ key;
        sum = sum * 31U + out[i];
    }
    memcpy(&tag, in + 12 + n, sizeof(tag));
    return tag == sum;
}

static meshcore_model_t model;
static uint8_t file_buf[64 * 1024];

static size_t count_files(const char *dir)
{
    DIR *d = opendir(dir);
    size_t n = 0;
    struct dirent *e;
    while (d != NULL && (e = readdir(d)) != NULL)
        n += strstr(e->d_name, ".bin") != NULL;
    if (d != NULL)
        closedir(d);
    return n;
}

static size_t find_conv(const char *name)
{
    for (size_t i = 0; i < meshcore_model_conversation_count(&model); ++i)
        if (strcmp(meshcore_model_conversation(&model, i)->name, name) == 0)
            return i;
    return SIZE_MAX;
}

static void restart(meshcore_history_t *h, const char *root, const meshcore_wifi_cipher_t *cipher, uint32_t now_ms,
                    uint32_t now_epoch, size_t expect)
{
    meshcore_model_init(&model);
    CHECK(meshcore_model_set_time(&model, now_ms));
    CHECK(meshcore_history_start(h, root, cipher));
    CHECK(meshcore_history_load(h, &model, now_ms, now_epoch) == expect);
}

int main(void)
{
    char root[] = "/tmp/meshcore-history-XXXXXX", dir[300], path[400];
    CHECK(mkdtemp(root) != NULL);
    snprintf(dir, sizeof(dir), "%s/core5/history", root);
    uint8_t key = 0x5C, other = 0x33;
    meshcore_wifi_cipher_t cipher = {seal, open_, &key}, wrong = {seal, open_, &other};
    meshcore_history_t h;

    /* Validation. */
    CHECK(!meshcore_history_start(&h, NULL, &cipher) && !meshcore_history_start(&h, root, NULL));
    meshcore_wifi_cipher_t half = {seal, NULL, &key};
    CHECK(!meshcore_history_start(&h, root, &half));
    CHECK(meshcore_history_load(&h, &model, 0, 0) == 0); /* not started: nothing */

    /* Session 1: the clock is known (epoch 1 800 000 000 at 10 s of uptime). */
    const uint32_t E = 1800000000U;
    meshcore_model_init(&model);
    CHECK(meshcore_model_set_time(&model, 10000));
    CHECK(meshcore_history_start(&h, root, &cipher));
    CHECK(meshcore_history_load(&h, &model, 10000, E) == 0 && count_files(dir) == 0);
    uint8_t alpha[6] = {0xA1, 2, 3, 4, 5, 6}, salon[6] = {0xB2, 7, 8, 9, 10, 11};
    size_t dm = 0, room = 0, chan = 0;
    CHECK(meshcore_model_add_conversation(&model, MESHCORE_CONVERSATION_DIRECT, "Alpha", alpha, 0, &dm));
    CHECK(meshcore_model_add_conversation(&model, MESHCORE_CONVERSATION_ROOM, "Salon", salon, 0, &room));
    CHECK(meshcore_model_add_conversation(&model, MESHCORE_CONVERSATION_CHANNEL, "#marmande", NULL, 1, &chan));
    CHECK(meshcore_model_receive_message(&model, dm, NULL, "Secret du soir", 2, 11000));
    uint32_t id = 0;
    CHECK(meshcore_model_send_message(&model, dm, "Reçu, merci", 12000, &id));
    CHECK(meshcore_model_take_outgoing(&model, &id) &&
          meshcore_model_message_result(&model, id, MESHCORE_MESSAGE_DELIVERED, 12500));
    uint32_t pending = 0;
    CHECK(meshcore_model_send_message(&model, dm, "Encore là ?", 13000, &pending)); /* cut by the restart */
    CHECK(meshcore_model_receive_message(&model, room, "Charlie", "Réunion à 18 h", 0, 13500));
    CHECK(meshcore_model_receive_message(&model, chan, "Bob", "Bonjour Marmande", 1, 14000));

    /* Nothing written before the quiet delay, then everything. */
    meshcore_history_tick(&h, &model, 14000, E + 4);
    meshcore_history_tick(&h, &model, 14000 + MESHCORE_HISTORY_QUIET_MS - 1U, E + 9);
    CHECK(count_files(dir) == 0 && h.written == 0);
    meshcore_history_tick(&h, &model, 14000 + MESHCORE_HISTORY_QUIET_MS, E + 9);
    CHECK(count_files(dir) == 3 && h.written == 3);
    meshcore_history_tick(&h, &model, 30000, E + 25); /* unchanged: no write */
    meshcore_history_tick(&h, &model, 40000, E + 35);
    CHECK(h.written == 3);
    /* Sealed: no text in clear, the magic and version in front. */
    char id_text[MESHCORE_HISTORY_ID_SIZE];
    CHECK(meshcore_history_id(meshcore_model_conversation(&model, dm), id_text) && strcmp(id_text, "ka10203040506") == 0);
    snprintf(path, sizeof(path), "%s/%s.bin", dir, id_text);
    size_t size = 0;
    CHECK(meshcore_storage_read(path, file_buf, sizeof(file_buf), &size) && size > 5 && memcmp(file_buf, "C5HI", 4) == 0 &&
          file_buf[4] == 1);
    CHECK(memmem(file_buf, size, "Secret", 6) == NULL && memmem(file_buf, size, "Alpha", 5) == NULL);
    CHECK(meshcore_history_id(meshcore_model_conversation(&model, chan), id_text) && id_text[0] == 'c' &&
          strncmp(id_text, "c01-", 4) == 0);
    /* The pending send is still pending here; flush before a restart. */
    CHECK(meshcore_history_flush(&h, &model, 41000, E + 36));

    /* Session 2 ("restart"), the date known at start: DM and room come back. */
    restart(&h, root, &cipher, 5000, E + 3600, 4);
    CHECK(h.loaded == 2 && h.refused == 0 && h.pending_count == 1);
    dm = find_conv("Alpha");
    room = find_conv("Salon");
    CHECK(dm != SIZE_MAX && room != SIZE_MAX && find_conv("#marmande") == SIZE_MAX);
    const meshcore_conversation_t *c = meshcore_model_conversation(&model, dm);
    CHECK(c->type == MESHCORE_CONVERSATION_DIRECT && c->count == 3 && memcmp(c->key, alpha, 6) == 0);
    const meshcore_message_t *m0 = meshcore_model_message(&model, dm, 0), *m1 = meshcore_model_message(&model, dm, 1),
                             *m2 = meshcore_model_message(&model, dm, 2);
    CHECK(strcmp(m0->text, "Secret du soir") == 0 && m0->status == MESHCORE_MESSAGE_RECEIVED && m0->has_hops &&
          m0->hops == 2);
    CHECK(m1->status == MESHCORE_MESSAGE_DELIVERED && strcmp(m1->text, "Reçu, merci") == 0);
    CHECK(m2->status == MESHCORE_MESSAGE_FAILED && !m2->queued); /* not sent again by itself */
    CHECK(c->unread == 0 && m0->restored && m1->restored); /* 0.9.19: back read, never new */
    /* Received about an hour before: its age follows from the date. */
    CHECK(!m0->undated && m0->epoch == E + 1 && 5000U - m0->time_ms == (3600U - 1U) * 1000U);
    CHECK(meshcore_model_message(&model, room, 0)->sender[0] == 'C' &&
          strcmp(meshcore_model_message(&model, room, 0)->text, "Réunion à 18 h") == 0);
    /* The radio lists the channel: its messages come back. */
    CHECK(meshcore_model_add_conversation(&model, MESHCORE_CONVERSATION_CHANNEL, "#marmande", NULL, 1, &chan));
    meshcore_history_tick(&h, &model, 6000, E + 3601);
    CHECK(h.pending_count == 0 && meshcore_model_conversation(&model, chan)->count == 1 &&
          strcmp(meshcore_model_message(&model, chan, 0)->sender, "Bob") == 0);
    CHECK(meshcore_model_conversation(&model, chan)->unread == 0 && meshcore_model_unread(&model) == 0);
    /* A new message after the restart lands after the old ones. */
    CHECK(meshcore_model_receive_message(&model, dm, NULL, "Toujours là", 0, 7000));
    CHECK(strcmp(meshcore_model_message(&model, dm, 3)->text, "Toujours là") == 0);
    CHECK(!meshcore_model_message(&model, dm, 3)->restored && meshcore_model_conversation(&model, dm)->unread == 1);
    unsigned int before = h.written;
    meshcore_history_tick(&h, &model, 7000, E + 3602);
    meshcore_history_tick(&h, &model, 7000 + MESHCORE_HISTORY_QUIET_MS, E + 3607);
    CHECK(h.written == before + 1); /* only the DM changed */

    /* A cleared conversation loses its file; a removed channel too. */
    CHECK(meshcore_model_clear_conversation(&model, room));
    CHECK(meshcore_history_flush(&h, &model, 20000, E + 3620));
    CHECK(count_files(dir) == 2);
    CHECK(meshcore_model_request_remove(&model, chan)); /* as Messages asks it */
    meshcore_conversation_type_t type;
    uint8_t k[6], slot = 0;
    CHECK(meshcore_model_take_remove(&model, &type, k, &slot) && type == MESHCORE_CONVERSATION_CHANNEL && slot == 1);
    CHECK(meshcore_model_remove_result(&model, true) && find_conv("#marmande") == SIZE_MAX);
    meshcore_history_tick(&h, &model, 21000, E + 3621);
    CHECK(count_files(dir) == 1 && h.removed == 1);

    /* Session 3: the date unknown at start, known later. */
    restart(&h, root, &cipher, 2000, 0, 4);
    dm = find_conv("Alpha");
    m0 = meshcore_model_message(&model, dm, 0);
    CHECK(m0->undated && m0->epoch == E + 1);
    meshcore_history_tick(&h, &model, 3000, 0); /* still unknown */
    CHECK(m0->undated);
    meshcore_history_tick(&h, &model, 4000, E + 7200);
    CHECK(!m0->undated && 4000U - m0->time_ms == (7200U - 1U) * 1000U);
    /* A message of this session dated once the date is known. */
    CHECK(meshcore_model_receive_message(&model, dm, NULL, "Nouveau", 0, 4500));
    meshcore_history_tick(&h, &model, 5500, E + 7201);
    CHECK(meshcore_model_message(&model, dm, 4)->epoch == E + 7200);

    /* 200 messages kept, the oldest dropped past them. */
    for (unsigned int i = 0; i < MESHCORE_MODEL_MAX_MESSAGES + 10U; ++i) {
        char t[16];
        snprintf(t, sizeof(t), "n%u", i);
        CHECK(meshcore_model_receive_message(&model, dm, NULL, t, 0, 6000 + i));
    }
    CHECK(meshcore_history_flush(&h, &model, 9000, E + 7210));
    restart(&h, root, &cipher, 1000, E + 7300, MESHCORE_MODEL_MAX_MESSAGES);
    dm = find_conv("Alpha");
    c = meshcore_model_conversation(&model, dm);
    CHECK(c->count == MESHCORE_MODEL_MAX_MESSAGES && strcmp(meshcore_model_message(&model, dm, 0)->text, "n10") == 0);

    /* Another Tab5's key: refused, left as it is, nothing put back. */
    snprintf(path, sizeof(path), "%s/ka10203040506.bin", dir);
    size_t before_size = 0;
    CHECK(meshcore_storage_read(path, file_buf, sizeof(file_buf), &before_size));
    restart(&h, root, &wrong, 1000, E, 0);
    CHECK(h.refused == 1 && find_conv("Alpha") == SIZE_MAX);
    meshcore_history_tick(&h, &model, 1000 + MESHCORE_HISTORY_QUIET_MS * 2U, E + 20);
    CHECK(meshcore_storage_read(path, file_buf, sizeof(file_buf), &size) && size == before_size);
    /* A changed byte, then a cut file: refused. */
    file_buf[size / 2] ^= 0x01;
    CHECK(meshcore_storage_write_atomic(path, file_buf, size));
    restart(&h, root, &cipher, 1000, E, 0);
    CHECK(h.refused == 1);
    CHECK(meshcore_storage_write_atomic(path, file_buf, 40));
    restart(&h, root, &cipher, 1000, E, 0);
    CHECK(h.refused == 1);
    /* Junk names are ignored. */
    snprintf(path, sizeof(path), "%s/notes.txt", dir);
    CHECK(meshcore_storage_write_atomic(path, "x", 1));
    restart(&h, root, &cipher, 1000, E, 0);

    /* A failed write (the folder is a file) is counted and tried again. */
    char broken[] = "/tmp/meshcore-history-broken-XXXXXX";
    CHECK(mkdtemp(broken) != NULL);
    snprintf(path, sizeof(path), "%s/core5", broken);
    CHECK(meshcore_storage_write_atomic(path, "x", 1)); /* core5 is a file: no folder under it */
    meshcore_model_init(&model);
    CHECK(meshcore_history_start(&h, broken, &cipher));
    CHECK(meshcore_model_add_conversation(&model, MESHCORE_CONVERSATION_DIRECT, "Alpha", alpha, 0, &dm));
    CHECK(meshcore_model_receive_message(&model, dm, NULL, "test", 0, 100));
    CHECK(!meshcore_history_flush(&h, &model, 200, E) && h.failed == 1);
    meshcore_history_tick(&h, &model, 300, E);
    meshcore_history_tick(&h, &model, 300 + MESHCORE_HISTORY_QUIET_MS, E);
    CHECK(h.failed == 2);

    CHECK(meshcore_storage_remove_tree(root) && meshcore_storage_remove_tree(broken));
    puts("History: sealed per conversation, quiet delay, restart, channels when listed, dates, 200 kept, refusals");
    return 0;
}
