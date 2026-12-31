#include "meshcore_channel.h"
#include "meshcore_sha256.h"
#include <stdio.h>
#include <string.h>

static const uint8_t PUBLIC_SECRET[MESHCORE_CHANNEL_SECRET_SIZE] = {
    0x8b, 0x33, 0x87, 0xe9, 0xc5, 0xcd, 0xea, 0x6a, 0xc9, 0xe5, 0xed, 0xba, 0xa1, 0x15, 0xcd, 0x72};

void meshcore_channel_public_secret(uint8_t secret[MESHCORE_CHANNEL_SECRET_SIZE])
{
    if (secret != NULL)
        memcpy(secret, PUBLIC_SECRET, sizeof(PUBLIC_SECRET));
}

bool meshcore_channel_name_valid(const char *name)
{
    return meshcore_model_name_valid(name) && name[0] != '\0' && strlen(name) <= MESHCORE_CHANNEL_NAME_MAX;
}

bool meshcore_channel_hashtag_name(const char *input, char out[MESHCORE_MODEL_NAME_SIZE])
{
    if (input == NULL || out == NULL)
        return false;
    while (*input == ' ')
        ++input;
    if (*input == '#')
        ++input;
    size_t length = strlen(input);
    while (length > 0 && input[length - 1] == ' ')
        --length;
    if (length == 0 || length + 1U > MESHCORE_CHANNEL_NAME_MAX)
        return false;
    out[0] = '#';
    for (size_t i = 0; i < length; ++i) {
        char c = input[i];
        if (c >= 'A' && c <= 'Z')
            c = (char)(c - 'A' + 'a');
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'))
            return false;
        out[i + 1U] = c;
    }
    out[length + 1U] = '\0';
    return true;
}

bool meshcore_channel_hashtag_secret(const char *name, uint8_t secret[MESHCORE_CHANNEL_SECRET_SIZE])
{
    char normalized[MESHCORE_MODEL_NAME_SIZE];
    if (secret == NULL || name == NULL || name[0] != '#' || !meshcore_channel_hashtag_name(name, normalized) ||
        strcmp(normalized, name) != 0)
        return false;
    uint8_t digest[MESHCORE_SHA256_SIZE];
    meshcore_sha256(name, strlen(name), digest);
    memcpy(secret, digest, MESHCORE_CHANNEL_SECRET_SIZE);
    return true;
}

meshcore_channel_kind_t meshcore_channel_kind(const char *name, const uint8_t secret[MESHCORE_CHANNEL_SECRET_SIZE])
{
    if (secret == NULL)
        return MESHCORE_CHANNEL_PRIVATE;
    if (memcmp(secret, PUBLIC_SECRET, sizeof(PUBLIC_SECRET)) == 0)
        return MESHCORE_CHANNEL_PUBLIC;
    uint8_t derived[MESHCORE_CHANNEL_SECRET_SIZE];
    if (meshcore_channel_hashtag_secret(name, derived) && memcmp(derived, secret, sizeof(derived)) == 0)
        return MESHCORE_CHANNEL_HASHTAG;
    return MESHCORE_CHANNEL_PRIVATE;
}

static int hex_value(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

bool meshcore_channel_parse_secret(const char *hex, uint8_t secret[MESHCORE_CHANNEL_SECRET_SIZE])
{
    if (hex == NULL || secret == NULL)
        return false;
    uint8_t value[MESHCORE_CHANNEL_SECRET_SIZE] = {0};
    size_t digits = 0;
    bool nonzero = false;
    for (; *hex != '\0'; ++hex) {
        if (*hex == ' ' || *hex == ':')
            continue;
        int v = hex_value(*hex);
        if (v < 0 || digits >= 2U * MESHCORE_CHANNEL_SECRET_SIZE)
            return false;
        value[digits / 2U] = (uint8_t)(value[digits / 2U] << 4 | (unsigned int)v);
        nonzero = nonzero || v != 0;
        ++digits;
    }
    if (digits != 2U * MESHCORE_CHANNEL_SECRET_SIZE || !nonzero)
        return false;
    memcpy(secret, value, sizeof(value));
    return true;
}

static void hex_bytes(const uint8_t *bytes, size_t count, char *out)
{
    static const char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < count; ++i) {
        out[2 * i] = digits[bytes[i] >> 4];
        out[2 * i + 1] = digits[bytes[i] & 0x0F];
    }
    out[2 * count] = '\0';
}

void meshcore_channel_format_secret(const uint8_t secret[MESHCORE_CHANNEL_SECRET_SIZE],
                                    char out[MESHCORE_CHANNEL_SECRET_HEX_SIZE])
{
    if (secret != NULL && out != NULL)
        hex_bytes(secret, MESHCORE_CHANNEL_SECRET_SIZE, out);
}

/* Form encoding: unreserved characters kept, space as '+', the rest %XX. */
static bool escape(const char *text, char *out, size_t size, size_t *used)
{
    static const char digits[] = "0123456789ABCDEF";
    for (const unsigned char *p = (const unsigned char *)text; *p != '\0'; ++p) {
        bool keep = (*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') ||
                    *p == '-' || *p == '_' || *p == '.' || *p == '~';
        size_t need = keep || *p == ' ' ? 1U : 3U;
        if (*used + need >= size)
            return false;
        if (keep)
            out[(*used)++] = (char)*p;
        else if (*p == ' ')
            out[(*used)++] = '+';
        else {
            out[(*used)++] = '%';
            out[(*used)++] = digits[*p >> 4];
            out[(*used)++] = digits[*p & 0x0F];
        }
    }
    out[*used] = '\0';
    return true;
}

static bool append(const char *text, char *out, size_t size, size_t *used)
{
    size_t length = strlen(text);
    if (*used + length >= size)
        return false;
    memcpy(out + *used, text, length + 1U);
    *used += length;
    return true;
}

static bool any_set(const uint8_t *bytes, size_t count)
{
    for (size_t i = 0; i < count; ++i)
        if (bytes[i] != 0)
            return true;
    return false;
}

bool meshcore_channel_share_url(const char *name, const uint8_t secret[MESHCORE_CHANNEL_SECRET_SIZE], char *out,
                                size_t size)
{
    if (out == NULL || size == 0 || !meshcore_channel_name_valid(name) || secret == NULL ||
        !any_set(secret, MESHCORE_CHANNEL_SECRET_SIZE))
        return false;
    char hex[MESHCORE_CHANNEL_SECRET_HEX_SIZE];
    hex_bytes(secret, MESHCORE_CHANNEL_SECRET_SIZE, hex);
    size_t used = 0;
    out[0] = '\0';
    bool ok = append("meshcore://channel/add?name=", out, size, &used) && escape(name, out, size, &used) &&
              append("&secret=", out, size, &used) && append(hex, out, size, &used);
    if (!ok)
        out[0] = '\0';
    return ok;
}

/* Percent-decoding of one value, '+' as a space; false on a bad escape, a
 * NUL byte or when it does not fit. */
static bool unescape(const char *p, size_t length, char *out, size_t size)
{
    size_t o = 0;
    for (size_t i = 0; i < length; ++i) {
        int c = (unsigned char)p[i];
        if (c == '+')
            c = ' ';
        else if (c == '%') {
            if (i + 2 >= length) /* two hex digits must follow */
                return false;
            int hi = hex_value(p[i + 1]), lo = hex_value(p[i + 2]);
            if (hi < 0 || lo < 0)
                return false;
            c = hi << 4 | lo;
            i += 2;
        }
        /* 1.0.5: no control character (a line break would cut the line a
         * name is kept on in core5/ files, an escape could reach a log). */
        if (c < 0x20 || c == 0x7F || o + 1 >= size)
            return false;
        out[o++] = (char)c;
    }
    out[o] = '\0';
    return true;
}

static bool parse_hex(const char *p, size_t length, uint8_t *out, size_t bytes)
{
    if (length != 2 * bytes)
        return false;
    bool any = false;
    for (size_t i = 0; i < bytes; ++i) {
        int hi = hex_value(p[2 * i]), lo = hex_value(p[2 * i + 1]);
        if (hi < 0 || lo < 0)
            return false;
        out[i] = (uint8_t)(hi << 4 | lo);
        any = any || out[i] != 0;
    }
    return any;
}

bool meshcore_share_parse(const char *url, meshcore_share_link_t *out)
{
    if (out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    if (url == NULL)
        return false;
    static const char contact[] = "meshcore://contact/add?", channel[] = "meshcore://channel/add?";
    meshcore_share_kind_t kind = MESHCORE_SHARE_NONE;
    const char *p = url;
    if (strncmp(url, contact, sizeof(contact) - 1) == 0) {
        kind = MESHCORE_SHARE_CONTACT;
        p += sizeof(contact) - 1;
    } else if (strncmp(url, channel, sizeof(channel) - 1) == 0) {
        kind = MESHCORE_SHARE_CHANNEL;
        p += sizeof(channel) - 1;
    } else
        return false;
    bool has_name = false, has_key = false, has_secret = false, has_type = false;
    meshcore_share_link_t link;
    memset(&link, 0, sizeof(link));
    link.type = MESHCORE_NODE_CHAT;
    while (*p != '\0') {
        const char *end = strchr(p, '&');
        size_t length = end ? (size_t)(end - p) : strlen(p);
        const char *eq = memchr(p, '=', length);
        if (eq != NULL) {
            size_t klen = (size_t)(eq - p), vlen = length - klen - 1;
            const char *v = eq + 1;
            /* 1.0.5: a parameter given twice is refused (which one would be
             * meant?). */
            if (klen == 4 && strncmp(p, "name", 4) == 0) {
                if (has_name || !unescape(v, vlen, link.name, sizeof(link.name)))
                    return false;
                has_name = true;
            } else if (klen == 10 && strncmp(p, "public_key", 10) == 0) {
                if (has_key)
                    return false;
                has_key = parse_hex(v, vlen, link.key, sizeof(link.key));
                if (!has_key)
                    return false;
            } else if (klen == 6 && strncmp(p, "secret", 6) == 0) {
                if (has_secret)
                    return false;
                has_secret = parse_hex(v, vlen, link.secret, sizeof(link.secret));
                if (!has_secret)
                    return false;
            } else if (klen == 4 && strncmp(p, "type", 4) == 0) {
                if (has_type || vlen != 1 || v[0] < '1' || v[0] > '4')
                    return false;
                link.type = (meshcore_node_type_t)(v[0] - '0');
                has_type = true;
            }
        }
        p += length;
        if (*p == '&')
            ++p;
    }
    if (!has_name || !meshcore_model_name_valid(link.name) || link.name[0] == '\0')
        return false;
    if (kind == MESHCORE_SHARE_CONTACT ? !has_key : (!has_secret || !meshcore_channel_name_valid(link.name)))
        return false;
    link.kind = kind;
    *out = link;
    return true;
}

bool meshcore_contact_share_url(const char *name, const uint8_t key[MESHCORE_PUBLIC_KEY_SIZE],
                                meshcore_node_type_t type, char *out, size_t size)
{
    if (out == NULL || size == 0 || !meshcore_model_name_valid(name) || name[0] == '\0' || key == NULL ||
        !any_set(key, MESHCORE_PUBLIC_KEY_SIZE) || type < MESHCORE_NODE_CHAT || type > MESHCORE_NODE_SENSOR)
        return false;
    char hex[2U * MESHCORE_PUBLIC_KEY_SIZE + 1U], kind[4];
    hex_bytes(key, MESHCORE_PUBLIC_KEY_SIZE, hex);
    snprintf(kind, sizeof(kind), "%d", (int)type);
    size_t used = 0;
    out[0] = '\0';
    bool ok = append("meshcore://contact/add?name=", out, size, &used) && escape(name, out, size, &used) &&
              append("&public_key=", out, size, &used) && append(hex, out, size, &used) &&
              append("&type=", out, size, &used) && append(kind, out, size, &used);
    if (!ok)
        out[0] = '\0';
    return ok;
}
