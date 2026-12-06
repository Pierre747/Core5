#include "meshcore_clipboard.h"
#include <string.h>

/* RAM clipboard (Tab5 default). */
static char ram[MESHCORE_CLIPBOARD_MAX];

static bool ram_has(void *context)
{
    (void)context;
    return ram[0] != '\0';
}

static size_t ram_get(void *context, char *out, size_t size)
{
    (void)context;
    if (out == NULL || size == 0)
        return 0;
    size_t n = strlen(ram);
    if (n >= size)
        n = size - 1;
    memcpy(out, ram, n);
    out[n] = '\0';
    return n;
}

static bool ram_set(void *context, const char *text)
{
    (void)context;
    if (text == NULL)
        return false;
    size_t n = strlen(text);
    if (n >= sizeof(ram))
        return false; /* never a cut piece of what was copied */
    memset(ram, 0, sizeof(ram));
    memcpy(ram, text, n);
    return true;
}

static const meshcore_clipboard_backend_t ram_backend = {"mémoire", ram_has, ram_get, ram_set, NULL};
static meshcore_clipboard_backend_t current = {"mémoire", ram_has, ram_get, ram_set, NULL};

void meshcore_clipboard_set_backend(const meshcore_clipboard_backend_t *backend)
{
    current = backend != NULL && backend->has_text && backend->get && backend->set ? *backend : ram_backend;
}

const char *meshcore_clipboard_name(void) { return current.name ? current.name : ""; }
bool meshcore_clipboard_has_text(void) { return current.has_text(current.context); }

size_t meshcore_clipboard_get(char *out, size_t size)
{
    if (out == NULL || size == 0)
        return 0;
    out[0] = '\0';
    size_t n = current.get(current.context, out, size);
    return n < size ? n : 0;
}

bool meshcore_clipboard_set(const char *text) { return text != NULL && current.set(current.context, text); }
