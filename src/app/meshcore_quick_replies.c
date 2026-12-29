#include "meshcore_quick_replies.h"
#include "meshcore_attr.h"
#include "meshcore_i18n.h"
#include "meshcore_model.h"
#include "meshcore_storage.h"
#include <stdio.h>
#include <string.h>

/* Offered until the user changes the list, in the interface's language. */
static const char *const examples[] = {N_("Hello everyone"), N_("Received"),  N_("Coming"),
                                       N_("Where are you?"), N_("On my way"), N_("Need help")};
#define EXAMPLES (sizeof(examples) / sizeof(examples[0]))

static struct {
    char replies[MESHCORE_QUICK_REPLIES_MAX][MESHCORE_QUICK_REPLY_BYTES + 1U];
    size_t count;
    bool custom;
    uint32_t generation;
    char root[MESHCORE_STORAGE_PATH_SIZE];
    char text[MESHCORE_QUICK_REPLIES_TEXT + 1U];
} q MESHCORE_PSRAM_BSS; /* statics live in the scarce internal RAM on the Tab5 */

static bool path_of(char *out, size_t size)
{
    if (q.root[0] == '\0')
        return false;
    int n = snprintf(out, size, "%s/%s", q.root, MESHCORE_QUICK_REPLIES_PATH);
    return n > 0 && (size_t)n < size;
}

bool meshcore_quick_replies_clean(const char *text, char *out)
{
    if (text == NULL || out == NULL)
        return false;
    while (*text == ' ')
        ++text;
    size_t n = strlen(text);
    while (n > 0 && text[n - 1] == ' ')
        --n;
    if (n == 0 || n > MESHCORE_QUICK_REPLY_BYTES)
        return false;
    for (size_t i = 0; i < n; ++i)
        if ((unsigned char)text[i] < 0x20U || (unsigned char)text[i] == 0x7FU)
            return false; /* one line of the file */
    memcpy(out, text, n);
    out[n] = '\0';
    return meshcore_model_text_valid(out); /* UTF-8 */
}

size_t meshcore_quick_replies_compose(char *out, size_t size)
{
    if (out == NULL || size == 0)
        return 0;
    int n = snprintf(out, size, "# CORE5: quick replies, one per line.\n");
    size_t used = n > 0 && (size_t)n < size ? (size_t)n : size;
    for (size_t i = 0; used < size && i < meshcore_quick_replies_count(); ++i) {
        n = snprintf(out + used, size - used, "%s\n", meshcore_quick_replies_at(i));
        used = n > 0 && (size_t)n < size - used ? used + (size_t)n : size;
    }
    if (used >= size) {
        out[0] = '\0';
        return 0;
    }
    return used;
}

size_t meshcore_quick_replies_parse(const char *text)
{
    size_t taken = 0;
    char line[512], clean[MESHCORE_QUICK_REPLY_BYTES + 1U];
    q.count = 0;
    for (const char *p = text; p != NULL && *p != '\0' && taken < MESHCORE_QUICK_REPLIES_MAX;) {
        const char *end = strchr(p, '\n');
        size_t len = end != NULL ? (size_t)(end - p) : strlen(p);
        if (len > 0 && p[len - 1] == '\r')
            --len;
        if (len < sizeof(line) && p[0] != '#') {
            memcpy(line, p, len);
            line[len] = '\0';
            if (meshcore_quick_replies_clean(line, clean)) {
                memcpy(q.replies[q.count++], clean, strlen(clean) + 1U);
                ++taken;
            }
        }
        p = end != NULL ? end + 1 : NULL;
    }
    q.custom = true;
    ++q.generation;
    return taken;
}

static void save(void)
{
    char path[MESHCORE_STORAGE_PATH_SIZE + 48];
    if (!path_of(path, sizeof(path)))
        return;
    size_t n = meshcore_quick_replies_compose(q.text, sizeof(q.text));
    if (n == 0 || !meshcore_storage_write_atomic(path, q.text, n))
        fprintf(stderr, "quick replies: not written to %s\n", path);
}

/* The examples become the user's list before a first change. */
static void own(void)
{
    if (q.custom)
        return;
    q.count = 0;
    for (size_t i = 0; i < EXAMPLES && i < MESHCORE_QUICK_REPLIES_MAX; ++i) {
        char clean[MESHCORE_QUICK_REPLY_BYTES + 1U];
        if (meshcore_quick_replies_clean(_(examples[i]), clean))
            memcpy(q.replies[q.count++], clean, strlen(clean) + 1U);
    }
    q.custom = true;
}

static void changed(void)
{
    ++q.generation;
    save();
}

void meshcore_quick_replies_set_storage(const char *root)
{
    snprintf(q.root, sizeof(q.root), "%s", root != NULL ? root : "");
    q.custom = false;
    q.count = 0;
    ++q.generation;
    char path[MESHCORE_STORAGE_PATH_SIZE + 48];
    size_t size = 0;
    if (path_of(path, sizeof(path)) &&
        meshcore_storage_read(path, (uint8_t *)q.text, sizeof(q.text) - 1U, &size)) {
        q.text[size] = '\0';
        (void)meshcore_quick_replies_parse(q.text);
    }
}

size_t meshcore_quick_replies_count(void) { return q.custom ? q.count : EXAMPLES; }

const char *meshcore_quick_replies_at(size_t index)
{
    if (index >= meshcore_quick_replies_count())
        return NULL;
    return q.custom ? q.replies[index] : _(examples[index]);
}

bool meshcore_quick_replies_custom(void) { return q.custom; }
uint32_t meshcore_quick_replies_generation(void) { return q.generation; }

bool meshcore_quick_replies_set(size_t index, const char *text)
{
    char clean[MESHCORE_QUICK_REPLY_BYTES + 1U];
    if (index >= meshcore_quick_replies_count() || !meshcore_quick_replies_clean(text, clean))
        return false;
    own();
    if (strcmp(q.replies[index], clean) == 0)
        return false;
    memcpy(q.replies[index], clean, strlen(clean) + 1U);
    changed();
    return true;
}

bool meshcore_quick_replies_add(const char *text)
{
    char clean[MESHCORE_QUICK_REPLY_BYTES + 1U];
    if (meshcore_quick_replies_count() >= MESHCORE_QUICK_REPLIES_MAX || !meshcore_quick_replies_clean(text, clean))
        return false;
    own();
    memcpy(q.replies[q.count++], clean, strlen(clean) + 1U);
    changed();
    return true;
}

bool meshcore_quick_replies_remove(size_t index)
{
    if (index >= meshcore_quick_replies_count())
        return false;
    own();
    memmove(q.replies[index], q.replies[index + 1], (q.count - index - 1U) * sizeof(q.replies[0]));
    --q.count;
    changed();
    return true;
}

bool meshcore_quick_replies_move(size_t index, bool up)
{
    size_t count = meshcore_quick_replies_count();
    if (index >= count || (up && index == 0) || (!up && index + 1U >= count))
        return false;
    own();
    size_t other = up ? index - 1U : index + 1U;
    char keep[MESHCORE_QUICK_REPLY_BYTES + 1U];
    memcpy(keep, q.replies[index], sizeof(keep));
    memcpy(q.replies[index], q.replies[other], sizeof(keep));
    memcpy(q.replies[other], keep, sizeof(keep));
    changed();
    return true;
}

void meshcore_quick_replies_replace(const char *const *texts, size_t count)
{
    q.count = 0;
    for (size_t i = 0; texts != NULL && i < count && q.count < MESHCORE_QUICK_REPLIES_MAX; ++i) {
        char clean[MESHCORE_QUICK_REPLY_BYTES + 1U];
        if (meshcore_quick_replies_clean(texts[i], clean))
            memcpy(q.replies[q.count++], clean, strlen(clean) + 1U);
    }
    q.custom = true;
    changed();
}

void meshcore_quick_replies_reset(void)
{
    q.custom = false;
    q.count = 0;
    ++q.generation;
    char path[MESHCORE_STORAGE_PATH_SIZE + 48];
    if (path_of(path, sizeof(path)) && meshcore_storage_is_file(path))
        (void)remove(path);
}

void meshcore_quick_replies_forget(void)
{
    q.root[0] = '\0'; /* nothing written any more */
    q.custom = false;
    q.count = 0;
    memset(q.replies, 0, sizeof(q.replies));
    ++q.generation;
}
