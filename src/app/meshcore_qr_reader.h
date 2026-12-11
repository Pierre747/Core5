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

typedef struct {
    struct quirc *q;
    int width, height;
} meshcore_qr_reader_t;

bool meshcore_qr_reader_init(meshcore_qr_reader_t *reader, int width, int height);
void meshcore_qr_reader_free(meshcore_qr_reader_t *reader);
/* The grey picture to fill (width x height bytes, rows packed), NULL if none. */
uint8_t *meshcore_qr_reader_picture(meshcore_qr_reader_t *reader);
/* Looks for codes in the picture filled; true with the text of one. */
bool meshcore_qr_reader_decode(meshcore_qr_reader_t *reader, char *text, size_t size);
/* RGB565 (native order) to grey, taking every step-th pixel of a block of
 * the source (x, y, w, h; rows of stride pixels): out gets (w/step) x (h/step). */
void meshcore_qr_rgb565_to_grey(const uint16_t *src, size_t stride, int x, int y, int w, int h, int step,
                                uint8_t *out);
#endif
