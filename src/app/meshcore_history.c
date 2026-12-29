#include "meshcore_history.h"
#include "meshcore_attr.h"
#include "meshcore_storage.h"
#include <dirent.h>
#include <stdio.h>
#include <string.h>

#define MAGIC "C5HI"
#define VERSION 1U
#define HEAD 5U /* magic + version */
#define CONV_MAX (1U + 1U + MESHCORE_MODEL_KEY_PREFIX + 2U + 1U + MESHCORE_MODEL_NAME_SIZE + 2U)
#define MSG_MAX (5U + 4U + 1U + MESHCORE_MODEL_NAME_SIZE + 1U + MESHCORE_MODEL_TEXT_MAX)
#define PLAIN_MAX (CONV_MAX + MESHCORE_MODEL_MAX_MESSAGES * MSG_MAX)
#define FILE_MAX (HEAD + PLAIN_MAX + MESHCORE_WIFI_FILE_OVERHEAD)

/* Flags byte of a message. */
#define F_HOPS 0x01U
#define F_UNRELAYED 0x02U
#define F_AWAITING 0x04U
#define F_TRACKED 0x08U

/* Shared buffers (the UI thread only), in PSRAM on the Tab5: about 140 KB. */
static uint8_t plain[PLAIN_MAX] MESHCORE_PSRAM_BSS;
static uint8_t raw[FILE_MAX + 1U] MESHCORE_PSRAM_BSS;
static meshcore_message_t restored[MESHCORE_MODEL_MAX_MESSAGES] MESHCORE_PSRAM_BSS;

static uint32_t fnv(uint32_t h, const void *data, size_t size)
{
    const uint8_t *p = data;
    for (size_t i = 0; i < size; ++i)
        h = (h ^ p[i]) * 16777619U;
    return h;
}

bool meshcore_history_id(const meshcore_conversation_t *c, char id[MESHCORE_HISTORY_ID_SIZE])
{
    if (c == NULL || id == NULL)
        return false;
    if (c->type == MESHCORE_CONVERSATION_CHANNEL) {
        uint32_t h = fnv(2166136261U, c->name, strnlen(c->name, MESHCORE_MODEL_NAME_SIZE));
        snprintf(id, MESHCORE_HISTORY_ID_SIZE, "c%02u-%08lx", (unsigned int)c->channel, (unsigned long)h);
        return true;
    }
    if (c->type != MESHCORE_CONVERSATION_DIRECT && c->type != MESHCORE_CONVERSATION_ROOM)
        return false;
    snprintf(id, MESHCORE_HISTORY_ID_SIZE, "k%02x%02x%02x%02x%02x%02x", c->key[0], c->key[1], c->key[2], c->key[3],
             c->key[4], c->key[5]);
    return true;
}

/* What a file holds of a conversation: a write when it changes. */
static uint32_t signature(const meshcore_model_t *m, size_t index)
{
    const meshcore_conversation_t *c = meshcore_model_conversation(m, index);
    uint32_t h = fnv(2166136261U, &c->unread, sizeof(c->unread));
    h = fnv(h, &c->count, sizeof(c->count));
    for (size_t k = 0; k < c->count; ++k) {
        const meshcore_message_t *msg = meshcore_model_message(m, index, k);
        /* 0.9.44: the copies of a received message are not saved: no write for them. */
        uint8_t relays = msg->status == MESHCORE_MESSAGE_RECEIVED ? 0U : msg->relays;
        uint8_t state[6] = {(uint8_t)msg->status, msg->awaiting, msg->unrelayed, relays, msg->hops, msg->attempts};
        h = fnv(h, &msg->id, sizeof(msg->id));
        h = fnv(h, &msg->epoch, sizeof(msg->epoch));
        h = fnv(h, state, sizeof(state));
    }
    return h;
}

static void path_of(const meshcore_history_t *h, const char *id, char *out, size_t size)
{
    snprintf(out, size, "%s/%s.bin", h->dir, id);
}

/* ---- Format ---------------------------------------------------------------- */

static void put16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}
static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; ++i)
        p[i] = (uint8_t)(v >> (8 * i));
}
static uint16_t get16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static size_t pack(const meshcore_model_t *m, size_t index, uint8_t *out)
{
    const meshcore_conversation_t *c = meshcore_model_conversation(m, index);
    size_t n = 0, name = strnlen(c->name, MESHCORE_MODEL_NAME_SIZE - 1U);
    out[n++] = (uint8_t)c->type;
    out[n++] = c->channel;
    memcpy(out + n, c->key, MESHCORE_MODEL_KEY_PREFIX);
    n += MESHCORE_MODEL_KEY_PREFIX;
    put16(out + n, c->unread);
    n += 2;
    out[n++] = (uint8_t)name;
    memcpy(out + n, c->name, name);
    n += name;
    put16(out + n, c->count);
    n += 2;
    for (size_t k = 0; k < c->count; ++k) {
        const meshcore_message_t *msg = meshcore_model_message(m, index, k);
        size_t sender = strnlen(msg->sender, MESHCORE_MODEL_NAME_SIZE - 1U);
        size_t text = strnlen(msg->text, MESHCORE_MODEL_TEXT_MAX);
        out[n++] = (uint8_t)msg->status;
        out[n++] = (uint8_t)((msg->has_hops ? F_HOPS : 0U) | (msg->unrelayed ? F_UNRELAYED : 0U) |
                             (msg->awaiting ? F_AWAITING : 0U) | (msg->relays_tracked ? F_TRACKED : 0U));
        out[n++] = msg->hops;
        out[n++] = msg->status == MESHCORE_MESSAGE_RECEIVED ? 0U : msg->relays; /* 0.9.44: copies not kept */
        out[n++] = msg->attempts;
        put32(out + n, msg->epoch);
        n += 4;
        out[n++] = (uint8_t)sender;
        memcpy(out + n, msg->sender, sender);
        n += sender;
        out[n++] = (uint8_t)text;
        memcpy(out + n, msg->text, text);
        n += text;
    }
    return n;
}

typedef struct {
    meshcore_conversation_type_t type;
    uint8_t channel;
    uint8_t key[MESHCORE_MODEL_KEY_PREFIX];
    uint16_t unread;
    char name[MESHCORE_MODEL_NAME_SIZE];
    size_t count; /* in restored[] */
} unpacked_t;

/* Taken only whole and valid; restored[] receives the messages. */
static bool unpack(const uint8_t *in, size_t size, unpacked_t *u)
{
    memset(u, 0, sizeof(*u));
    size_t n = 0;
    if (size < 1U + 1U + MESHCORE_MODEL_KEY_PREFIX + 2U + 1U)
        return false;
    u->type = (meshcore_conversation_type_t)in[n++];
    u->channel = in[n++];
    memcpy(u->key, in + n, MESHCORE_MODEL_KEY_PREFIX);
    n += MESHCORE_MODEL_KEY_PREFIX;
    u->unread = get16(in + n);
    n += 2;
    size_t name = in[n++];
    if ((u->type != MESHCORE_CONVERSATION_CHANNEL && u->type != MESHCORE_CONVERSATION_DIRECT &&
         u->type != MESHCORE_CONVERSATION_ROOM) ||
        name == 0 || name >= MESHCORE_MODEL_NAME_SIZE || n + name + 2U > size)
        return false;
    memcpy(u->name, in + n, name);
    n += name;
    if (!meshcore_model_name_valid(u->name))
        return false;
    size_t count = get16(in + n);
    n += 2;
    if (count > MESHCORE_MODEL_MAX_MESSAGES)
        return false;
    for (size_t k = 0; k < count; ++k) {
        meshcore_message_t *msg = &restored[k];
        memset(msg, 0, sizeof(*msg));
        if (n + 10U > size)
            return false;
        uint8_t status = in[n++], flags = in[n++];
        if (status > MESHCORE_MESSAGE_FAILED || (flags & ~(F_HOPS | F_UNRELAYED | F_AWAITING | F_TRACKED)) != 0)
            return false;
        msg->status = (meshcore_message_status_t)status;
        msg->has_hops = (flags & F_HOPS) != 0;
        msg->unrelayed = (flags & F_UNRELAYED) != 0;
        msg->awaiting = (flags & F_AWAITING) != 0;
        msg->relays_tracked = (flags & F_TRACKED) != 0;
        msg->hops = in[n++];
        msg->relays = in[n++];
        msg->attempts = in[n++];
        msg->epoch = get32(in + n);
        n += 4;
        size_t sender = in[n++];
        if (sender >= MESHCORE_MODEL_NAME_SIZE || n + sender + 1U > size)
            return false;
        memcpy(msg->sender, in + n, sender);
        n += sender;
        size_t text = in[n++];
        if (text == 0 || text > MESHCORE_MODEL_TEXT_MAX || n + text > size)
            return false;
        memcpy(msg->text, in + n, text);
        n += text;
        if (!meshcore_model_name_valid(msg->sender) || !meshcore_model_text_valid(msg->text))
            return false;
    }
    u->count = count;
    return n == size; /* nothing left over */
}

static bool read_file(meshcore_history_t *h, const char *id, unpacked_t *u)
{
    char path[sizeof(h->dir) + MESHCORE_HISTORY_ID_SIZE + 8];
    path_of(h, id, path, sizeof(path));
    size_t size = 0;
    bool ok = meshcore_storage_read(path, raw, sizeof(raw), &size) && size > HEAD + MESHCORE_WIFI_FILE_OVERHEAD &&
              size <= FILE_MAX && memcmp(raw, MAGIC, 4) == 0 && raw[4] == VERSION &&
              h->cipher.open(h->cipher.context, raw + HEAD, size - HEAD, plain) &&
              unpack(plain, size - HEAD - MESHCORE_WIFI_FILE_OVERHEAD, u);
    memset(plain, 0, sizeof(plain));
    memset(raw, 0, sizeof(raw));
    if (!ok) {
        memset(restored, 0, sizeof(restored));
        ++h->refused;
    }
    return ok;
}

static bool write_file(meshcore_history_t *h, const meshcore_model_t *m, size_t index, const char *id)
{
    char path[sizeof(h->dir) + MESHCORE_HISTORY_ID_SIZE + 8];
    path_of(h, id, path, sizeof(path));
    const meshcore_conversation_t *c = meshcore_model_conversation(m, index);
    if (c->count == 0) /* cleared: no file */
        return !meshcore_storage_is_file(path) || remove(path) == 0;
    size_t n = pack(m, index, plain);
    memcpy(raw, MAGIC, 4);
    raw[4] = VERSION;
    bool ok = meshcore_storage_make_dirs(h->dir) && h->cipher.seal(h->cipher.context, plain, n, raw + HEAD) &&
              meshcore_storage_write_atomic(path, raw, HEAD + n + MESHCORE_WIFI_FILE_OVERHEAD);
    memset(plain, 0, sizeof(plain));
    memset(raw, 0, sizeof(raw));
    return ok;
}

/* ---- Bookkeeping ---------------------------------------------------------- */

static size_t known_index(const meshcore_history_t *h, const char *id)
{
    for (size_t i = 0; i < h->known_count; ++i)
        if (strcmp(h->known[i].id, id) == 0)
            return i;
    return SIZE_MAX;
}

static void remember(meshcore_history_t *h, const char *id, uint32_t sig)
{
    size_t i = known_index(h, id);
    if (i == SIZE_MAX) {
        if (h->known_count >= MESHCORE_MODEL_MAX_CONVERSATIONS)
            return;
        i = h->known_count++;
        snprintf(h->known[i].id, sizeof(h->known[i].id), "%s", id);
    }
    h->known[i].signature = sig;
}

static void forget(meshcore_history_t *h, size_t i)
{
    h->known[i] = h->known[--h->known_count];
    memset(&h->known[h->known_count], 0, sizeof(h->known[0]));
}

/* The conversation of a file: found, or added (DMs and rooms only). */
static size_t conversation_for(meshcore_model_t *m, const unpacked_t *u, bool add)
{
    for (size_t i = 0; i < meshcore_model_conversation_count(m); ++i) {
        const meshcore_conversation_t *c = meshcore_model_conversation(m, i);
        if (u->type == MESHCORE_CONVERSATION_CHANNEL ? c->type == u->type && c->channel == u->channel &&
                                                           strcmp(c->name, u->name) == 0
                                                     : c->type != MESHCORE_CONVERSATION_CHANNEL &&
                                                           memcmp(c->key, u->key, MESHCORE_MODEL_KEY_PREFIX) == 0)
            return i;
    }
    size_t index = SIZE_MAX;
    if (add && u->type != MESHCORE_CONVERSATION_CHANNEL &&
        !meshcore_model_add_conversation(m, u->type, u->name, u->key, 0, &index))
        index = SIZE_MAX;
    return index;
}

static size_t put_back(meshcore_history_t *h, meshcore_model_t *m, const char *id, bool add, uint32_t now_ms,
                       uint32_t now_epoch)
{
    unpacked_t u;
    if (!read_file(h, id, &u))
        return 0;
    size_t index = conversation_for(m, &u, add);
    size_t n = 0;
    char check[MESHCORE_HISTORY_ID_SIZE];
    if (index != SIZE_MAX && meshcore_history_id(meshcore_model_conversation(m, index), check) &&
        strcmp(check, id) == 0 &&
        /* 0.9.19: they come back read. They were seen in their session; only
         * what arrives in this one counts as new (Pierre, 13/12). */
        meshcore_model_restore_messages(m, index, restored, u.count, 0, now_ms, now_epoch)) {
        n = u.count;
        remember(h, id, signature(m, index));
        ++h->loaded;
    }
    memset(restored, 0, sizeof(restored));
    return n;
}

static void apply_pending(meshcore_history_t *h, meshcore_model_t *m, uint32_t now_ms, uint32_t now_epoch)
{
    for (size_t p = 0; p < h->pending_count;) {
        bool listed = false;
        char id[MESHCORE_HISTORY_ID_SIZE];
        for (size_t i = 0; i < meshcore_model_conversation_count(m) && !listed; ++i)
            listed = meshcore_history_id(meshcore_model_conversation(m, i), id) && strcmp(id, h->pending[p]) == 0;
        if (!listed) {
            ++p;
            continue;
        }
        put_back(h, m, h->pending[p], false, now_ms, now_epoch);
        memmove(h->pending[p], h->pending[p + 1], (h->pending_count - p - 1U) * sizeof(h->pending[0]));
        --h->pending_count;
    }
}

/* ---- API -------------------------------------------------------------------- */

bool meshcore_history_start(meshcore_history_t *h, const char *root, const meshcore_wifi_cipher_t *cipher)
{
    if (h == NULL)
        return false;
    memset(h, 0, sizeof(*h));
    if (root == NULL || root[0] == '\0' || cipher == NULL || cipher->seal == NULL || cipher->open == NULL)
        return false;
    int n = snprintf(h->dir, sizeof(h->dir), "%s/core5/history", root);
    if (n <= 0 || (size_t)n >= sizeof(h->dir))
        return false;
    h->cipher = *cipher;
    h->ready = true;
    return true;
}

size_t meshcore_history_load(meshcore_history_t *h, meshcore_model_t *m, uint32_t now_ms, uint32_t now_epoch)
{
    if (h == NULL || !h->ready || m == NULL)
        return 0;
    DIR *d = opendir(h->dir);
    if (d == NULL)
        return 0;
    size_t total = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        size_t len = strlen(e->d_name);
        if (len < 6 || len - 4U >= MESHCORE_HISTORY_ID_SIZE || strcmp(e->d_name + len - 4U, ".bin") != 0 ||
            (e->d_name[0] != 'k' && e->d_name[0] != 'c'))
            continue;
        char id[MESHCORE_HISTORY_ID_SIZE];
        memcpy(id, e->d_name, len - 4U);
        id[len - 4U] = '\0';
        if (id[0] == 'c') {
            if (h->pending_count < MESHCORE_HISTORY_PENDING)
                snprintf(h->pending[h->pending_count++], MESHCORE_HISTORY_ID_SIZE, "%s", id);
        } else {
            total += put_back(h, m, id, true, now_ms, now_epoch);
        }
    }
    closedir(d);
    apply_pending(h, m, now_ms, now_epoch);
    return total;
}

static bool save(meshcore_history_t *h, meshcore_model_t *m)
{
    bool ok = true;
    char id[MESHCORE_HISTORY_ID_SIZE];
    for (size_t i = 0; i < meshcore_model_conversation_count(m); ++i) {
        const meshcore_conversation_t *c = meshcore_model_conversation(m, i);
        if (!meshcore_history_id(c, id))
            continue;
        uint32_t sig = signature(m, i);
        size_t k = known_index(h, id);
        if ((k == SIZE_MAX && c->count == 0) || (k != SIZE_MAX && h->known[k].signature == sig))
            continue; /* nothing new */
        bool pending = false;
        for (size_t p = 0; p < h->pending_count && !pending; ++p)
            pending = strcmp(h->pending[p], id) == 0;
        if (pending)
            continue; /* its file is not read yet: never written over */
        if (write_file(h, m, i, id)) {
            remember(h, id, sig);
            ++h->written;
        } else {
            ok = false;
            ++h->failed;
        }
    }
    return ok;
}

/* Conversations gone from the model: their files go too. */
static void prune(meshcore_history_t *h, const meshcore_model_t *m)
{
    for (size_t k = 0; k < h->known_count;) {
        bool present = false;
        char id[MESHCORE_HISTORY_ID_SIZE];
        for (size_t i = 0; i < meshcore_model_conversation_count(m) && !present; ++i)
            present = meshcore_history_id(meshcore_model_conversation(m, i), id) && strcmp(id, h->known[k].id) == 0;
        if (present) {
            ++k;
            continue;
        }
        char path[sizeof(h->dir) + MESHCORE_HISTORY_ID_SIZE + 8];
        path_of(h, h->known[k].id, path, sizeof(path));
        if (!meshcore_storage_is_file(path) || remove(path) == 0)
            ++h->removed;
        forget(h, k);
    }
}

static bool changed(const meshcore_history_t *h, const meshcore_model_t *m)
{
    char id[MESHCORE_HISTORY_ID_SIZE];
    for (size_t i = 0; i < meshcore_model_conversation_count(m); ++i) {
        const meshcore_conversation_t *c = meshcore_model_conversation(m, i);
        if (!meshcore_history_id(c, id))
            continue;
        size_t k = known_index(h, id);
        if (k == SIZE_MAX ? c->count > 0 : h->known[k].signature != signature(m, i))
            return true;
    }
    return false;
}

void meshcore_history_tick(meshcore_history_t *h, meshcore_model_t *m, uint32_t now_ms, uint32_t now_epoch)
{
    if (h == NULL || !h->ready || m == NULL)
        return;
    meshcore_model_date_messages(m, now_ms, now_epoch);
    apply_pending(h, m, now_ms, now_epoch);
    prune(h, m);
    if (!changed(h, m)) {
        h->changed = false;
        return;
    }
    if (!h->changed) { /* the quiet delay starts */
        h->changed = true;
        h->changed_ms = now_ms;
        return;
    }
    if (now_ms - h->changed_ms >= MESHCORE_HISTORY_QUIET_MS) {
        save(h, m);
        h->changed = false; /* a failed write is tried again after the next delay */
    }
}

bool meshcore_history_flush(meshcore_history_t *h, meshcore_model_t *m, uint32_t now_ms, uint32_t now_epoch)
{
    if (h == NULL || !h->ready || m == NULL)
        return false;
    meshcore_model_date_messages(m, now_ms, now_epoch);
    prune(h, m);
    h->changed = false;
    return save(h, m);
}
