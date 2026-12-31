#ifndef MESHCORE_QR_READER_H
#define MESHCORE_QR_READER_H
/* QR codes in camera pictures (quirc, third_party/quirc): a grey picture
 * in, the text of the first code that decodes out. A mirrored code (front
 * camera, preview flipped) is tried flipped too. Only printable text is
 * returned (control characters refused). Buffers come from malloc (on the
 * Tab5, large ones go to PSRAM). Not thread-safe: one reader per task. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* What the last decode saw, for the log: codes located in the picture but
 * not read (too small, blurred, glare), and its light (exposure). */
typedef struct {
    unsigned int located;  /* codes found by their three corner squares */
    unsigned int rejected; /* 1.0.5: codes read whole but refused (not text, control characters, too long) */
    int error;             /* quirc error of a located code not read, 0 if none */
    uint8_t low, mean, high; /* grey levels: 2nd percentile, mean, 98th */
} meshcore_qr_look_t;

typedef struct {
    struct quirc *q;
    int width, height;
    meshcore_qr_look_t look; /* of the last meshcore_qr_reader_decode() */
} meshcore_qr_reader_t;

bool meshcore_qr_reader_init(meshcore_qr_reader_t *reader, int width, int height);
void meshcore_qr_reader_free(meshcore_qr_reader_t *reader);
/* The grey picture to fill (width x height bytes, rows packed), NULL if none. */
uint8_t *meshcore_qr_reader_picture(meshcore_qr_reader_t *reader);
/* Looks for codes in the picture filled; true with the text of one. Fills
 * reader->look in any case; a code read whole whose content is refused
 * (binary, control characters, longer than size) counts in look.rejected,
 * so the scanner can say "invalid" instead of nothing (1.0.5). */
bool meshcore_qr_reader_decode(meshcore_qr_reader_t *reader, char *text, size_t size);
/* RGB565 (native order) to grey, taking every step-th pixel of a block of
 * the source (x, y, w, h; rows of stride pixels): out gets (w/step) x (h/step). */
void meshcore_qr_rgb565_to_grey(const uint16_t *src, size_t stride, int x, int y, int w, int h, int step,
                                uint8_t *out);
/* An 8-bit grey picture (width x height, rows packed) as a BMP file, for a
 * look at what the decoder sees. Returns the size written to out, 0 when
 * it does not fit (meshcore_qr_bmp_size bytes needed). */
size_t meshcore_qr_bmp_size(int width, int height);
size_t meshcore_qr_grey_bmp(const uint8_t *grey, int width, int height, uint8_t *out, size_t size);
/* Name of a quirc error (reader->look.error), "" for 0. */
const char *meshcore_qr_error_name(int error);
#endif
