/* QR reader: MeshCore links drawn as QR codes (LVGL's encoder), straight,
 * mirrored (front camera), small in a large picture, with a grey gradient
 * and noise; RGB565 to grey; nothing in a blank picture; too long text
 * refused; then the scanner's camera hooks and live frames. */
#include "ui_test_helpers.h"
#include "app/meshcore_qr_reader.h"
#include "lvgl/src/libs/qrcode/qrcodegen.h"
#include "ui/meshcore_scanner.h"
#include <stdlib.h>
#include <string.h>

#define W 480
#define H 480

static uint32_t seed = 12345;
static unsigned rnd(void) { return (seed = seed * 1103515245U + 12345U) >> 16; }

/* Draws text as a QR code of `scale` px per module at (ox, oy), quiet zone
 * included in the white background, optionally mirrored. */
static void draw(uint8_t *img, const char *text, int ox, int oy, int scale, bool mirror, bool noisy)
{
    static uint8_t qr[qrcodegen_BUFFER_LEN_MAX], tmp[qrcodegen_BUFFER_LEN_MAX];
    CHECK(qrcodegen_encodeText(text, tmp, qr, qrcodegen_Ecc_MEDIUM, qrcodegen_VERSION_MIN, qrcodegen_VERSION_MAX,
                               qrcodegen_Mask_AUTO, true));
    int n = qrcodegen_getSize(qr);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            int v = 200 + (x * 40) / W - 20; /* uneven lighting */
            if (noisy)
                v += (int)(rnd() % 31) - 15;
            img[y * W + x] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
        }
    for (int my = 0; my < n; ++my)
        for (int mx = 0; mx < n; ++mx) {
            if (!qrcodegen_getModule(qr, mirror ? n - 1 - mx : mx, my))
                continue;
            for (int dy = 0; dy < scale; ++dy)
                for (int dx = 0; dx < scale; ++dx) {
                    int x = ox + mx * scale + dx, y = oy + my * scale + dy;
                    if (x >= 0 && x < W && y >= 0 && y < H)
                        img[y * W + x] = (uint8_t)(30 + (noisy ? rnd() % 20 : 0));
                }
        }
}

static void hook_start(void);
static void hook_stop(void);
static int starts, stops;
static void hook_start(void) { ++starts; }
static void hook_stop(void) { ++stops; }

int main(void)
{
    static const char *contact = "meshcore://contact/add?name=Pierre%20C6L&public_key="
                                 "a1b2c3d4e5f60718293a4b5c6d7e8f90a1b2c3d4e5f60718293a4b5c6d7e8f90&type=1";
    static const char *channel = "meshcore://channel/add?name=Marmande&secret=0123456789abcdef0123456789abcdef";
    meshcore_qr_reader_t r;
    CHECK(!meshcore_qr_reader_init(&r, 0, 10) && !meshcore_qr_reader_init(NULL, 10, 10));
    CHECK(meshcore_qr_reader_init(&r, W, H));
    char text[256];
    uint8_t *img;
    /* Straight, large. */
    CHECK((img = meshcore_qr_reader_picture(&r)) != NULL);
    draw(img, contact, 40, 40, 6, false, false);
    CHECK(meshcore_qr_reader_decode(&r, text, sizeof(text)) && strcmp(text, contact) == 0);
    /* What it saw, for the log: one code, black and white apart. */
    CHECK(r.look.located == 1 && r.look.error == 0 && r.look.low < 40 && r.look.high > 200);
    CHECK(r.look.mean > r.look.low && r.look.mean < r.look.high && meshcore_qr_error_name(0)[0] == '\0');
    /* Located but not read: a stripe across the data (corners intact). */
    img = meshcore_qr_reader_picture(&r);
    draw(img, contact, 40, 40, 6, false, false);
    for (int y = 40 + 6 * 9; y < 40 + 6 * 34; ++y) /* more than the error correction covers */
        memset(img + (size_t)y * W + 40 + 6 * 9, 255, 6 * 25);
    CHECK(!meshcore_qr_reader_decode(&r, text, sizeof(text)) && r.look.located >= 1 && r.look.error != 0);
    CHECK(meshcore_qr_error_name(r.look.error)[0] != '\0');
    /* Mirrored and noisy: the front camera's preview. */
    img = meshcore_qr_reader_picture(&r);
    draw(img, channel, 60, 80, 7, true, true);
    CHECK(meshcore_qr_reader_decode(&r, text, sizeof(text)) && strcmp(text, channel) == 0);
    /* Small in the picture (3 px a module). */
    img = meshcore_qr_reader_picture(&r);
    draw(img, channel, 200, 150, 3, false, true);
    CHECK(meshcore_qr_reader_decode(&r, text, sizeof(text)) && strcmp(text, channel) == 0);
    /* Text longer than the caller's room: refused, not cut. */
    img = meshcore_qr_reader_picture(&r);
    draw(img, contact, 40, 40, 6, false, false);
    CHECK(!meshcore_qr_reader_decode(&r, text, 32) && text[0] == '\0' && r.look.rejected == 1);
    /* A control character in the payload: refused. */
    img = meshcore_qr_reader_picture(&r);
    draw(img, "meshcore://x\x01y", 60, 60, 8, false, false);
    CHECK(!meshcore_qr_reader_decode(&r, text, sizeof(text)) && r.look.rejected == 1);
    /* Blank picture: nothing. */
    img = meshcore_qr_reader_picture(&r);
    memset(img, 220, W * H);
    CHECK(!meshcore_qr_reader_decode(&r, text, sizeof(text)));
    CHECK(r.look.located == 0 && r.look.error == 0 && r.look.rejected == 0 && r.look.low == 220 && r.look.mean == 220 && r.look.high == 220);
    /* What the decoder sees, as a BMP (0.8.0). */
    static uint8_t bmp[14 + 40 + 1024 + 8 * 3];
    const uint8_t pic[6 * 3] = {0, 50, 100, 150, 200, 250, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
    CHECK(meshcore_qr_bmp_size(6, 3) == sizeof(bmp) && meshcore_qr_bmp_size(0, 3) == 0);
    CHECK(meshcore_qr_grey_bmp(pic, 6, 3, bmp, sizeof(bmp) - 1) == 0); /* does not fit */
    CHECK(meshcore_qr_grey_bmp(pic, 6, 3, bmp, sizeof(bmp)) == sizeof(bmp));
    CHECK(bmp[0] == 'B' && bmp[1] == 'M' && bmp[18] == 6 && bmp[22] == 3 && bmp[28] == 8);
    CHECK(bmp[54 + 4 * 200] == 200 && bmp[54 + 4 * 200 + 2] == 200);
    const uint8_t *last = bmp + 1078; /* bottom row first: the picture's last row */
    CHECK(last[0] == 7 && last[5] == 12 && last[6] == 0 && last[16] == 0 && last[17] == 50);
    /* RGB565 to grey: white, black, pure green, subsampled block. */
    static uint16_t rgb[8 * 4];
    for (int i = 0; i < 8 * 4; ++i)
        rgb[i] = i % 3 == 0 ? 0xFFFF : i % 3 == 1 ? 0x0000 : 0x07E0;
    uint8_t grey[8];
    meshcore_qr_rgb565_to_grey(rgb, 8, 0, 0, 3, 1, 1, grey);
    CHECK(grey[0] == 255 && grey[1] == 0 && grey[2] >= 148 && grey[2] <= 151);
    meshcore_qr_rgb565_to_grey(rgb, 8, 0, 0, 8, 4, 2, grey); /* 4 x 2 out */
    /* every other pixel of rows 0 and 2: white, green, black, white / black, white, green, black */
    CHECK(grey[0] == 255 && grey[1] >= 148 && grey[1] <= 151 && grey[2] == 0 && grey[3] == 255);
    CHECK(grey[4] == 0 && grey[5] == 255 && grey[6] == grey[1] && grey[7] == 0);
    meshcore_qr_reader_free(&r);
    meshcore_qr_reader_free(&r); /* twice: harmless */

    /* Scanner: the camera runs only while aiming on screen; frames show. */
    lv_init();
    lv_display_t *display = lv_display_create(1280, 720);
    CHECK(display);
    lv_display_delete_refr_timer(display);
    lv_obj_t *ws = lv_obj_create(lv_display_get_screen_active(display));
    lv_obj_t *scanner = meshcore_scanner_create(ws, false);
    CHECK(scanner);
    meshcore_scanner_set_camera(hook_start, hook_stop);
    CHECK(starts == 0 && stops == 0 && !meshcore_scanner_show_frame(NULL));
    meshcore_scanner_open(scanner);
    CHECK(starts == 1 && stops == 0);
    /* A touch beside the card (a finger near the camera, above the screen)
     * does not close it. */
    lv_obj_send_event(scanner, LV_EVENT_CLICKED, NULL); /* the handle is the scrim */
    CHECK(meshcore_scanner_active() == scanner && stops == 0);
    static uint16_t px[232 * 232];
    for (size_t i = 0; i < sizeof(px) / sizeof(px[0]); ++i)
        px[i] = (uint16_t)(i * 7);
    lv_image_dsc_t frame = {.header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_RGB565, .w = 232,
                                       .h = 232, .stride = 232 * 2},
                            .data_size = sizeof(px), .data = (const uint8_t *)px};
    CHECK(meshcore_scanner_show_frame(&frame) && meshcore_scanner_show_frame(&frame));
    lv_obj_update_layout(ws);
    lv_refr_now(display);
    CHECK(meshcore_scanner_feed(scanner, channel)); /* code found: camera stops */
    CHECK(stops == 1 && !meshcore_scanner_show_frame(&frame));
    meshcore_scanner_snapshot_t snap;
    CHECK(meshcore_scanner_snapshot(scanner, &snap) && snap.phase == MESHCORE_SCANNER_FOUND);
    lv_obj_send_event(snap.cancel, LV_EVENT_CLICKED, NULL); /* ANNULER: aims again */
    CHECK(starts == 2);
    meshcore_scanner_close(scanner);
    CHECK(stops == 2);
    meshcore_scanner_open(scanner);
    CHECK(starts == 3);
    lv_obj_delete(ws); /* deleted while aiming: stopped */
    CHECK(stops == 3);
    meshcore_scanner_set_camera(NULL, NULL);
    lv_display_delete(display);
    CHECK(lv_mem_test() == LV_RESULT_OK);
    puts("QR reader: straight, mirrored, small, too long, control, blank, grey; scanner camera hooks and frames passed");
    return EXIT_SUCCESS;
}
