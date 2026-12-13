#include "meshcore_png.h"
#include <string.h>

/* ---- CRC-32, nibble table (no table built at run time) --------------------- */

uint32_t meshcore_png_crc32(uint32_t crc, const uint8_t *data, size_t size)
{
    static const uint32_t table[16] = {0x00000000, 0x1DB71064, 0x3B6E20C8, 0x26D930AC, 0x76DC4190, 0x6B6B51F4,
                                       0x4DB26158, 0x5005713C, 0xEDB88320, 0xF00F9344, 0xD6D6A3E8, 0xCB61B38C,
                                       0x9B64C2B0, 0x86D3D2D4, 0xA00AE278, 0xBDBDF21C};
    crc = ~crc;
    for (size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        crc = (crc >> 4) ^ table[crc & 15];
        crc = (crc >> 4) ^ table[crc & 15];
    }
    return ~crc;
}

static uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static const uint8_t signature[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};

bool meshcore_png_is_png(const uint8_t *data, size_t size)
{
    return data != NULL && size >= sizeof(signature) && memcmp(data, signature, sizeof(signature)) == 0;
}

/* ---- Inflate (RFC 1951), canonical Huffman decoding, output = window ------- */

typedef struct {
    /* Input: the IDAT chunks of the file, read one after the other. */
    const uint8_t *file;
    size_t file_size, pos, end; /* pos..end: rest of the current IDAT payload */
    uint32_t bitbuf;
    int bitcnt;
    uint8_t *out;
    size_t out_size, out_pos;
    bool error;
} inflate_t;

#define MAX_BITS 15
#define MAX_LCODES 286
#define MAX_DCODES 30
#define FIX_LCODES 288

typedef struct {
    short count[MAX_BITS + 1];
    short symbol[FIX_LCODES];
} huffman_t;

/* Next byte of compressed data, crossing into the next IDAT chunk. */
static int next_byte(inflate_t *s)
{
    while (s->pos == s->end) {
        size_t chunk = s->end + 4U; /* skip the CRC of the chunk just read */
        if (chunk + 8U > s->file_size || memcmp(s->file + chunk + 4, "IDAT", 4) != 0) {
            s->error = true;
            return 0;
        }
        uint32_t length = be32(s->file + chunk);
        s->pos = chunk + 8U;
        s->end = s->pos + length; /* checked by the chunk walk */
    }
    return s->file[s->pos++];
}

static int bits(inflate_t *s, int need)
{
    uint32_t value = s->bitbuf;
    while (s->bitcnt < need) {
        if (s->error)
            return 0;
        value |= (uint32_t)next_byte(s) << s->bitcnt;
        s->bitcnt += 8;
    }
    s->bitbuf = value >> need;
    s->bitcnt -= need;
    return (int)(value & ((1UL << need) - 1UL));
}

static int decode(inflate_t *s, const huffman_t *h)
{
    int code = 0, first = 0, index = 0;
    for (int len = 1; len <= MAX_BITS; ++len) {
        code |= bits(s, 1);
        int count = h->count[len];
        if (code - count < first)
            return h->symbol[index + (code - first)];
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
        if (s->error)
            break;
    }
    s->error = true;
    return 0;
}

/* Returns 0 for a complete code, > 0 incomplete, < 0 over-subscribed. */
static int construct(huffman_t *h, const short *length, int n)
{
    short offs[MAX_BITS + 1];
    memset(h->count, 0, sizeof(h->count));
    for (int symbol = 0; symbol < n; ++symbol)
        h->count[length[symbol]]++;
    if (h->count[0] == n)
        return 0;
    int left = 1;
    for (int len = 1; len <= MAX_BITS; ++len) {
        left <<= 1;
        left -= h->count[len];
        if (left < 0)
            return left;
    }
    offs[1] = 0;
    for (int len = 1; len < MAX_BITS; ++len)
        offs[len + 1] = (short)(offs[len] + h->count[len]);
    for (int symbol = 0; symbol < n; ++symbol)
        if (length[symbol] != 0)
            h->symbol[offs[length[symbol]]++] = (short)symbol;
    return left;
}

static bool put(inflate_t *s, uint8_t byte)
{
    if (s->out_pos >= s->out_size) {
        s->error = true;
        return false;
    }
    s->out[s->out_pos++] = byte;
    return true;
}

static void stored(inflate_t *s)
{
    s->bitbuf = 0;
    s->bitcnt = 0;
    unsigned int len = (unsigned int)next_byte(s);
    len |= (unsigned int)next_byte(s) << 8;
    unsigned int nlen = (unsigned int)next_byte(s);
    nlen |= (unsigned int)next_byte(s) << 8;
    if (s->error || len != (~nlen & 0xFFFFU)) {
        s->error = true;
        return;
    }
    while (len-- > 0 && !s->error)
        put(s, (uint8_t)next_byte(s));
}

static void codes(inflate_t *s, const huffman_t *lencode, const huffman_t *distcode)
{
    static const short lbase[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                    31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static const short lext[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static const short dbase[30] = {1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
                                    193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    static const short dext[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
    for (;;) {
        int symbol = decode(s, lencode);
        if (s->error)
            return;
        if (symbol < 256) {
            if (!put(s, (uint8_t)symbol))
                return;
        } else if (symbol == 256) {
            return;
        } else {
            symbol -= 257;
            if (symbol >= 29) {
                s->error = true;
                return;
            }
            size_t len = (size_t)(lbase[symbol] + bits(s, lext[symbol]));
            int d = decode(s, distcode);
            if (s->error || d >= 30) {
                s->error = true;
                return;
            }
            size_t dist = (size_t)(dbase[d] + bits(s, dext[d]));
            if (s->error || dist > s->out_pos || len > s->out_size - s->out_pos) {
                s->error = true;
                return;
            }
            for (size_t i = 0; i < len; ++i, ++s->out_pos)
                s->out[s->out_pos] = s->out[s->out_pos - dist];
        }
    }
}

static void fixed(inflate_t *s)
{
    huffman_t lencode, distcode;
    short lengths[FIX_LCODES];
    int symbol = 0;
    for (; symbol < 144; ++symbol)
        lengths[symbol] = 8;
    for (; symbol < 256; ++symbol)
        lengths[symbol] = 9;
    for (; symbol < 280; ++symbol)
        lengths[symbol] = 7;
    for (; symbol < FIX_LCODES; ++symbol)
        lengths[symbol] = 8;
    construct(&lencode, lengths, FIX_LCODES);
    for (symbol = 0; symbol < MAX_DCODES; ++symbol)
        lengths[symbol] = 5;
    construct(&distcode, lengths, MAX_DCODES);
    codes(s, &lencode, &distcode);
}

static void dynamic(inflate_t *s)
{
    static const short order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    short lengths[MAX_LCODES + MAX_DCODES];
    huffman_t lencode, distcode;
    int nlen = bits(s, 5) + 257, ndist = bits(s, 5) + 1, ncode = bits(s, 4) + 4;
    if (s->error || nlen > MAX_LCODES || ndist > MAX_DCODES) {
        s->error = true;
        return;
    }
    int index = 0;
    for (; index < ncode; ++index)
        lengths[order[index]] = (short)bits(s, 3);
    for (; index < 19; ++index)
        lengths[order[index]] = 0;
    if (s->error || construct(&lencode, lengths, 19) != 0) {
        s->error = true;
        return;
    }
    index = 0;
    while (index < nlen + ndist) {
        int symbol = decode(s, &lencode), len = 0, repeat;
        if (s->error)
            return;
        if (symbol < 16) {
            lengths[index++] = (short)symbol;
            continue;
        }
        if (symbol == 16) {
            if (index == 0) {
                s->error = true;
                return;
            }
            len = lengths[index - 1];
            repeat = 3 + bits(s, 2);
        } else if (symbol == 17) {
            repeat = 3 + bits(s, 3);
        } else {
            repeat = 11 + bits(s, 7);
        }
        if (s->error || index + repeat > nlen + ndist) {
            s->error = true;
            return;
        }
        while (repeat-- > 0)
            lengths[index++] = (short)len;
    }
    if (lengths[256] == 0) { /* no end-of-block code */
        s->error = true;
        return;
    }
    int err = construct(&lencode, lengths, nlen);
    if (err < 0 || (err > 0 && nlen - lencode.count[0] != 1)) {
        s->error = true;
        return;
    }
    err = construct(&distcode, lengths + nlen, ndist);
    if (err < 0 || (err > 0 && ndist - distcode.count[0] != 1)) {
        s->error = true;
        return;
    }
    codes(s, &lencode, &distcode);
}

/* zlib stream (RFC 1950) of the IDAT chunks into out; exact size required. */
static bool inflate_idat(inflate_t *s)
{
    int cmf = next_byte(s), flg = next_byte(s);
    if (s->error || (cmf & 15) != 8 || (cmf >> 4) > 7 || ((cmf << 8) | flg) % 31 != 0 || (flg & 0x20) != 0)
        return false;
    int last;
    do {
        last = bits(s, 1);
        int type = bits(s, 2);
        if (s->error)
            return false;
        if (type == 0)
            stored(s);
        else if (type == 1)
            fixed(s);
        else if (type == 2)
            dynamic(s);
        else
            s->error = true;
    } while (!last && !s->error);
    if (s->error || s->out_pos != s->out_size)
        return false;
    s->bitbuf = 0; /* the Adler-32 starts on a byte boundary */
    s->bitcnt = 0;
    uint32_t expected = 0;
    for (int i = 0; i < 4; ++i)
        expected = (expected << 8) | (uint32_t)next_byte(s);
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < s->out_size; ++i) {
        a = (a + s->out[i]) % 65521U;
        b = (b + a) % 65521U;
    }
    return !s->error && ((b << 16) | a) == expected;
}

/* ---- PNG -------------------------------------------------------------------- */

static int paeth(int a, int b, int c)
{
    int p = a + b - c, pa = p > a ? p - a : a - p, pb = p > b ? p - b : b - p, pc = p > c ? p - c : c - p;
    return pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
}

static uint16_t rgb565(unsigned int r, unsigned int g, unsigned int b)
{
    return (uint16_t)(((r & 0xF8U) << 8) | ((g & 0xFCU) << 3) | (b >> 3));
}

static unsigned int blend(unsigned int value, unsigned int ground, unsigned int alpha)
{
    return (value * alpha + ground * (255U - alpha) + 127U) / 255U;
}

/* Sample n of a row, at depth bits (1..16), as 0..255 (16 bits: high byte). */
static unsigned int sample(const uint8_t *row, size_t n, unsigned int depth, unsigned int *raw)
{
    if (depth == 8) {
        *raw = row[n];
        return row[n];
    }
    if (depth == 16) {
        *raw = ((unsigned int)row[2 * n] << 8) | row[2 * n + 1];
        return row[2 * n];
    }
    size_t bit = n * depth;
    unsigned int v = (row[bit / 8] >> (8 - depth - bit % 8)) & ((1U << depth) - 1U);
    *raw = v;
    return v * 255U / ((1U << depth) - 1U);
}

meshcore_png_result_t meshcore_png_decode_rgb565(const uint8_t *data, size_t size, unsigned int width,
                                                 unsigned int height, uint16_t *pixels, uint8_t *work,
                                                 size_t work_size, uint32_t ground)
{
    if (!meshcore_png_is_png(data, size))
        return MESHCORE_PNG_NOT_PNG;
    if (pixels == NULL || work == NULL || width == 0 || height == 0)
        return MESHCORE_PNG_NO_ROOM;
    /* Walk the chunks once: every CRC, IHDR first, palette, first IDAT, IEND. */
    uint32_t w = 0, h = 0;
    unsigned int depth = 0, color = 0;
    uint8_t palette[256][4];
    size_t palette_count = 0, first_idat = 0;
    bool seen_header = false, seen_end = false, has_key = false;
    unsigned int key[3] = {0, 0, 0};
    memset(palette, 0xFF, sizeof(palette));
    for (size_t at = sizeof(signature); !seen_end;) {
        if (at + 12U > size)
            return MESHCORE_PNG_DAMAGED;
        uint32_t length = be32(data + at);
        if (length > size - at - 12U)
            return MESHCORE_PNG_DAMAGED;
        const uint8_t *type = data + at + 4, *body = data + at + 8;
        if (meshcore_png_crc32(0, type, length + 4U) != be32(body + length))
            return MESHCORE_PNG_DAMAGED;
        if (!seen_header && memcmp(type, "IHDR", 4) != 0)
            return MESHCORE_PNG_DAMAGED;
        if (memcmp(type, "IHDR", 4) == 0) {
            if (seen_header || length != 13)
                return MESHCORE_PNG_DAMAGED;
            seen_header = true;
            w = be32(body);
            h = be32(body + 4);
            depth = body[8];
            color = body[9];
            if (body[10] != 0 || body[11] != 0)
                return MESHCORE_PNG_DAMAGED;
            if (body[12] != 0)
                return MESHCORE_PNG_UNSUPPORTED; /* interlaced */
            bool ok = (color == 0 && (depth == 1 || depth == 2 || depth == 4 || depth == 8 || depth == 16)) ||
                      (color == 3 && (depth == 1 || depth == 2 || depth == 4 || depth == 8)) ||
                      ((color == 2 || color == 4 || color == 6) && (depth == 8 || depth == 16));
            if (!ok)
                return MESHCORE_PNG_UNSUPPORTED;
        } else if (memcmp(type, "PLTE", 4) == 0) {
            if (length % 3 != 0 || length / 3 > 256 || length == 0)
                return MESHCORE_PNG_DAMAGED;
            palette_count = length / 3;
            for (size_t i = 0; i < palette_count; ++i)
                memcpy(palette[i], body + 3 * i, 3);
        } else if (memcmp(type, "tRNS", 4) == 0) {
            if (color == 3) {
                for (size_t i = 0; i < length && i < 256; ++i)
                    palette[i][3] = body[i];
            } else if (color == 0 && length == 2) {
                has_key = true;
                key[0] = ((unsigned int)body[0] << 8) | body[1];
            } else if (color == 2 && length == 6) {
                has_key = true;
                for (int i = 0; i < 3; ++i)
                    key[i] = ((unsigned int)body[2 * i] << 8) | body[2 * i + 1];
            }
        } else if (memcmp(type, "IDAT", 4) == 0) {
            if (first_idat == 0)
                first_idat = at;
        } else if (memcmp(type, "IEND", 4) == 0) {
            seen_end = true;
        } else if ((type[0] & 0x20) == 0) {
            return MESHCORE_PNG_UNSUPPORTED; /* unknown critical chunk */
        }
        at += 12U + length;
    }
    if (first_idat == 0 || (color == 3 && palette_count == 0))
        return MESHCORE_PNG_DAMAGED;
    if (w != width || h != height)
        return MESHCORE_PNG_WRONG_SIZE;
    unsigned int channels = color == 2 ? 3 : color == 4 ? 2 : color == 6 ? 4 : 1;
    size_t bpp_bits = (size_t)channels * depth, row_bytes = ((size_t)w * bpp_bits + 7U) / 8U;
    size_t stride = row_bytes + 1U, need = stride * h, bpp = bpp_bits >= 8 ? bpp_bits / 8 : 1;
    if (need > work_size)
        return MESHCORE_PNG_NO_ROOM;

    inflate_t s;
    memset(&s, 0, sizeof(s));
    s.file = data;
    s.file_size = size;
    s.pos = first_idat + 8U;
    s.end = s.pos + be32(data + first_idat);
    s.out = work;
    s.out_size = need;
    if (!inflate_idat(&s))
        return MESHCORE_PNG_DAMAGED;

    unsigned int gr = (ground >> 16) & 0xFF, gg = (ground >> 8) & 0xFF, gb = ground & 0xFF;
    for (size_t y = 0; y < h; ++y) {
        uint8_t *row = work + y * stride, *cur = row + 1;
        const uint8_t *prev = y > 0 ? work + (y - 1) * stride + 1 : NULL;
        unsigned int filter = row[0];
        if (filter > 4)
            return MESHCORE_PNG_DAMAGED;
        for (size_t i = 0; i < row_bytes; ++i) {
            int a = i >= bpp ? cur[i - bpp] : 0, b = prev ? prev[i] : 0, c = prev && i >= bpp ? prev[i - bpp] : 0;
            int add = filter == 1 ? a : filter == 2 ? b : filter == 3 ? (a + b) / 2 : filter == 4 ? paeth(a, b, c) : 0;
            cur[i] = (uint8_t)(cur[i] + add);
        }
        uint16_t *out = pixels + y * w;
        for (size_t x = 0; x < w; ++x) {
            unsigned int r, g, b, alpha = 255, raw0, raw1, raw2, raw3;
            if (color == 3) {
                sample(cur, x, depth, &raw0);
                if (raw0 >= palette_count)
                    return MESHCORE_PNG_DAMAGED;
                r = palette[raw0][0];
                g = palette[raw0][1];
                b = palette[raw0][2];
                alpha = palette[raw0][3];
            } else if (color == 0 || color == 4) {
                r = g = b = sample(cur, x * channels, depth, &raw0);
                if (color == 4)
                    alpha = sample(cur, x * channels + 1, depth, &raw1);
                else if (has_key && raw0 == key[0])
                    alpha = 0;
            } else {
                r = sample(cur, x * channels, depth, &raw0);
                g = sample(cur, x * channels + 1, depth, &raw1);
                b = sample(cur, x * channels + 2, depth, &raw2);
                if (color == 6)
                    alpha = sample(cur, x * channels + 3, depth, &raw3);
                else if (has_key && raw0 == key[0] && raw1 == key[1] && raw2 == key[2])
                    alpha = 0;
            }
            if (alpha != 255) {
                r = blend(r, gr, alpha);
                g = blend(g, gg, alpha);
                b = blend(b, gb, alpha);
            }
            out[x] = rgb565(r, g, b);
        }
    }
    return MESHCORE_PNG_OK;
}
