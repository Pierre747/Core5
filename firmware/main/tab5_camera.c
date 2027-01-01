#include "tab5_camera.h"
#include "tab5_display.h"
#include "tab5_board.h"
#include "app/meshcore_i18n.h"
#include "app/meshcore_qr_reader.h"
#include "app/meshcore_storage.h"
#include "esp_cache.h"
#include "esp_cam_sensor_xclk.h"
#include "esp_vfs.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_video_device.h"
#include "esp_video_init.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "linux/videodev2.h"
#include "lvgl/lvgl.h"
#include "ui/meshcore_scanner.h"
#include <fcntl.h>
#include <stdatomic.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

static const char *TAG = "camera";

#define CAM_W 1280
#define CAM_H 720
#define CROP 720                    /* centre square of the frame */
#define CROP_X ((CAM_W - CROP) / 2)
#define PREVIEW 225                 /* viewfinder side (CROP x 5/16) */
#define QR_STEP 2                   /* the decoder takes one pixel in two */
#define QR_SIDE (CROP / QR_STEP)    /* 360 */
/* Every other decode, the centre of the square at full resolution (x2
 * zoom, same 360 px picture): a small or far code gets twice the pixels
 * per module (0.7.1; on simulated frames, more small codes read). */
#define ZOOM_X (CROP_X + (CROP - QR_SIDE) / 2)
#define ZOOM_Y ((CAM_H - QR_SIDE) / 2)
#define STATS_US 5000000            /* frame count in the log, while streaming */
#define FRAMES 2                    /* V4L2 buffers */
#define ALIGN 128                   /* cache line of the PSRAM, PPA/DMA friendly */
#define XCLK_GPIO 36
#define XCLK_HZ 24000000
#define POLL_MS 40U                 /* LVGL side: previews and codes */
/* After this long without a code, one picture of what the decoder sees
 * (the whole square, grey) goes to the microSD (0.8.0): to tell blur, glare
 * or a code too small apart. Only on the user's card, overwritten each
 * time. 0.8.2: not the picture of that moment (0.8.0 caught the table
 * before the code was aimed at) but the best one since the opening: one
 * where a code was located, else the most contrasted; and once more later
 * if a code is located after that first save. */
#define SNAPSHOT_US 8000000
#define SNAPSHOT_DIR "/sdcard/core5/logs"
#define SNAPSHOT_FILE SNAPSHOT_DIR "/qr_vue.bmp"

static const char *const NOTE_READY = N_("Aim at the QR code: it is read by itself.");
static const char *const NOTE_STARTING = N_("Starting the camera…");
static const char *const NOTE_FAILED = N_("Camera unavailable (see the serial log).");

static struct {
    TaskHandle_t task;
    atomic_bool wanted;             /* a scanner is aiming */
    atomic_int status;              /* 0 not started, 1 starting, 2 ready, -1 failed */
    int fd;
    uint8_t *frame[FRAMES];
    size_t frame_size[FRAMES];
    meshcore_qr_reader_t reader;
    uint16_t *preview[2];           /* double buffer for the viewfinder */
    atomic_int ready;               /* index of a preview waiting for LVGL, -1 none */
    int shown;                      /* index LVGL shows (camera writes the other) */
    lv_image_dsc_t dsc[2];
    portMUX_TYPE lock;
    char code[256];                 /* last text decoded, for LVGL */
    bool code_waiting;
    uint8_t *snapshot;              /* grey picture for the microSD (PSRAM) */
    uint8_t *candidate, *best;      /* this picture before decoding, the best so far (PSRAM) */
    atomic_bool snapshot_ready;     /* taken by the camera task, written by LVGL */
    meshcore_qr_look_t snapshot_look;
    const char *note_shown;
} cam = {.fd = -1, .lock = portMUX_INITIALIZER_UNLOCKED, .shown = 1};

static void *psram(size_t size)
{
    size = (size + ALIGN - 1) / ALIGN * ALIGN;
    return heap_caps_aligned_calloc(ALIGN, 1, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_DMA);
}

/* Sensor clock: 24 MHz on GPIO 36 from the P4's clock router (480 MHz SPLL
 * divided by 20). Not LEDC: its timers share one clock source on the P4 and
 * the backlight's already holds it (0.6.1: "timer clock conflict"). Started
 * once and left running while the Tab5 is on. */
static esp_err_t xclk_start(void)
{
    static esp_cam_sensor_xclk_handle_t xclk;
    if (xclk != NULL)
        return ESP_OK;
    esp_cam_sensor_xclk_handle_t h = NULL;
    esp_err_t err = esp_cam_sensor_xclk_allocate(ESP_CAM_SENSOR_XCLK_ESP_CLOCK_ROUTER, &h);
    if (err != ESP_OK)
        return err;
    const esp_cam_sensor_xclk_config_t config = {
        .esp_clock_router_cfg = {.xclk_pin = XCLK_GPIO, .xclk_freq_hz = XCLK_HZ},
    };
    err = esp_cam_sensor_xclk_start(h, &config);
    if (err != ESP_OK) {
        esp_cam_sensor_xclk_free(h);
        return err;
    }
    xclk = h;
    return ESP_OK;
}

static bool video_setup(void)
{
    static esp_video_init_csi_config_t csi = {
        .sccb_config = {.init_sccb = false, .freq = 400000},
        .reset_pin = -1, /* on the expander: tab5_board_camera_enable() */
        .pwdn_pin = -1,
    };
    csi.sccb_config.i2c_handle = tab5_board_i2c();
    const esp_video_init_config_t config = {.csi = &csi};
    esp_err_t err = esp_video_init(&config);
    if (err != ESP_OK) {
        /* 1.0.5: ESP_ERR_NO_MEM with the sensor found was no free VFS slot
         * for video0 (CONFIG_VFS_MAX_COUNT), not the sensor. */
        ESP_LOGE(TAG, "esp_video_init: %s (%s)", esp_err_to_name(err),
                 err == ESP_ERR_NO_MEM ? "no memory, or no free file-system slot for video0" : "sensor not found?");
        if (err == ESP_ERR_NO_MEM)
            esp_vfs_dump_registered_paths(stdout); /* which file systems hold the slots */
        return false;
    }
    cam.fd = open(ESP_VIDEO_MIPI_CSI_DEVICE_NAME, O_RDONLY);
    if (cam.fd < 0) {
        ESP_LOGE(TAG, "open %s failed", ESP_VIDEO_MIPI_CSI_DEVICE_NAME);
        return false;
    }
    struct v4l2_capability capability;
    if (ioctl(cam.fd, VIDIOC_QUERYCAP, &capability) == 0)
        ESP_LOGI(TAG, "%s (%s), driver %s", (const char *)capability.card, (const char *)capability.bus_info,
                 (const char *)capability.driver);
    struct v4l2_format format = {.type = V4L2_BUF_TYPE_VIDEO_CAPTURE};
    if (ioctl(cam.fd, VIDIOC_G_FMT, &format) != 0) {
        ESP_LOGE(TAG, "VIDIOC_G_FMT failed");
        return false;
    }
    if (format.fmt.pix.width != CAM_W || format.fmt.pix.height != CAM_H) {
        ESP_LOGE(TAG, "sensor gives %lux%lu, %dx%d expected", (unsigned long)format.fmt.pix.width,
                 (unsigned long)format.fmt.pix.height, CAM_W, CAM_H);
        return false;
    }
    if (format.fmt.pix.pixelformat != V4L2_PIX_FMT_RGB565) {
        format.fmt.pix.pixelformat = V4L2_PIX_FMT_RGB565;
        if (ioctl(cam.fd, VIDIOC_S_FMT, &format) != 0) {
            ESP_LOGE(TAG, "RGB565 refused by the ISP");
            return false;
        }
    }
    struct v4l2_requestbuffers req = {.count = FRAMES, .type = V4L2_BUF_TYPE_VIDEO_CAPTURE,
                                      .memory = V4L2_MEMORY_MMAP};
    if (ioctl(cam.fd, VIDIOC_REQBUFS, &req) != 0) {
        ESP_LOGE(TAG, "VIDIOC_REQBUFS failed");
        return false;
    }
    for (int i = 0; i < FRAMES; ++i) {
        struct v4l2_buffer buf = {.type = V4L2_BUF_TYPE_VIDEO_CAPTURE, .memory = V4L2_MEMORY_MMAP, .index = (uint32_t)i};
        if (ioctl(cam.fd, VIDIOC_QUERYBUF, &buf) != 0) {
            ESP_LOGE(TAG, "VIDIOC_QUERYBUF failed");
            return false;
        }
        cam.frame[i] = mmap(NULL, buf.length, PROT_READ | PROT_WRITE, MAP_SHARED, cam.fd, buf.m.offset);
        cam.frame_size[i] = buf.length;
        if (cam.frame[i] == NULL || cam.frame[i] == MAP_FAILED || ioctl(cam.fd, VIDIOC_QBUF, &buf) != 0) {
            ESP_LOGE(TAG, "frame buffer %d not mapped", i);
            return false;
        }
    }
    return true;
}

static bool setup(void)
{
    if (tab5_board_camera_enable(true) != ESP_OK) {
        ESP_LOGE(TAG, "camera reset line (expander 0x43, P6) not released");
        return false;
    }
    esp_err_t clk = xclk_start();
    if (clk != ESP_OK) /* tried anyway: the sensor search says whether it answers */
        ESP_LOGW(TAG, "24 MHz clock on GPIO %d not started (%s)", XCLK_GPIO, esp_err_to_name(clk));
    else
        ESP_LOGI(TAG, "24 MHz clock on GPIO %d (clock router)", XCLK_GPIO);
    vTaskDelay(pdMS_TO_TICKS(20)); /* the sensor wakes up on its clock */
    cam.preview[0] = psram((size_t)PREVIEW * PREVIEW * 2U);
    cam.preview[1] = psram((size_t)PREVIEW * PREVIEW * 2U);
    cam.snapshot = psram((size_t)QR_SIDE * QR_SIDE); /* none: no snapshot, the scanner works anyway */
    cam.candidate = cam.snapshot ? psram((size_t)QR_SIDE * QR_SIDE) : NULL;
    cam.best = cam.candidate ? psram((size_t)QR_SIDE * QR_SIDE) : NULL;
    if (cam.preview[0] == NULL || cam.preview[1] == NULL || !meshcore_qr_reader_init(&cam.reader, QR_SIDE, QR_SIDE)) {
        ESP_LOGE(TAG, "no memory for the scanner (PSRAM)");
        return false;
    }
    if (!video_setup())
        return false;
    for (int i = 0; i < 2; ++i)
        cam.dsc[i] = (lv_image_dsc_t){
            .header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_RGB565, .w = PREVIEW, .h = PREVIEW,
                       .stride = PREVIEW * 2},
            .data_size = PREVIEW * PREVIEW * 2,
            .data = (const uint8_t *)cam.preview[i],
        };
    ESP_LOGI(TAG, "ready: %dx%d RGB565, preview %d px, QR pictures %d px, whole square and centre x2 in turn (CPU, no PPA)", CAM_W, CAM_H, PREVIEW,
             QR_SIDE);
    return true;
}

/* The viewfinder: the centre square of the frame, mirrored like a selfie,
 * by the CPU (nearest pixel; 50 k pixels). Not the PPA: in 0.6.2 the
 * screen's PPA rotation hung for good 0.7 s after the camera started using
 * it too. */
static void preview_cut(const uint16_t *frame, uint16_t *out)
{
    for (int y = 0; y < PREVIEW; ++y) {
        const uint16_t *line = frame + (size_t)(y * CROP / PREVIEW) * CAM_W + CROP_X;
        uint16_t *row = out + (size_t)y * PREVIEW;
        for (int x = 0; x < PREVIEW; ++x)
            row[x] = line[(PREVIEW - 1 - x) * CROP / PREVIEW];
    }
}

static void stream(bool on)
{
    int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    /* esp_video empties its buffer queues on STREAMOFF (V4L2 does the same):
     * every buffer goes back in before the stream restarts, or DQBUF waits
     * forever (0.6.4: a black viewfinder from the second opening on). The
     * first time they are queued already: "busy" is expected then. */
    for (int i = 0; on && i < FRAMES; ++i) {
        struct v4l2_buffer buf = {.type = V4L2_BUF_TYPE_VIDEO_CAPTURE, .memory = V4L2_MEMORY_MMAP, .index = (uint32_t)i};
        (void)ioctl(cam.fd, VIDIOC_QBUF, &buf);
    }
    atomic_store(&cam.ready, -1); /* no preview from before */
    if (on)
        tab5_display_pause_ppa(true); /* before the first frame lands in PSRAM */
    if (ioctl(cam.fd, on ? VIDIOC_STREAMON : VIDIOC_STREAMOFF, &type) != 0)
        ESP_LOGW(TAG, "stream %s refused", on ? "on" : "off");
    else
        ESP_LOGI(TAG, "stream %s", on ? "on" : "off");
    if (!on)
        tab5_display_pause_ppa(false);
}

static void camera_task(void *arg)
{
    (void)arg;
    atomic_store(&cam.status, 1);
    if (!setup()) {
        atomic_store(&cam.status, -1);
        vTaskDelete(NULL);
        return;
    }
    atomic_store(&cam.status, 2);
    bool streaming = false;
    unsigned int n = 0, decoded = 0, stats_n = 0, stats_d = 0;
    unsigned int located = 0;          /* codes seen but not read, since the last stats line */
    int located_error = 0;             /* the last reason */
    meshcore_qr_look_t look = {0};     /* light of the last picture */
    int64_t stream_since = 0;          /* this opening of the scanner */
    bool snapped = false;              /* a code read, or nothing more to save */
    int best_score = -1;               /* of cam.best: located 1000 +, else contrast */
    meshcore_qr_look_t best_look = {0};
    unsigned int saves = 0;            /* pictures handed to the microSD, this opening */
    bool saved_located = false;
    int64_t decode_us = 0, stats_us = 0, stats_at = 0, waiting_since = 0;
    for (;;) {
        if (!atomic_load(&cam.wanted)) {
            if (streaming) {
                stream(false);
                streaming = false;
                ESP_LOGI(TAG, "%u frames, %u decodes (%lld ms each on average)", n, decoded,
                         (long long)(decoded ? decode_us / decoded / 1000 : 0));
            }
            ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
            continue;
        }
        if (!streaming) {
            stream(true);
            streaming = true;
            n = decoded = stats_n = stats_d = 0;
            decode_us = stats_us = 0;
            stream_since = esp_timer_get_time();
            snapped = false;
            best_score = -1;
            saves = 0;
            saved_located = false;
            waiting_since = 0;
            stats_at = esp_timer_get_time();
        }
        if (n == 0 && waiting_since == 0) {
            waiting_since = esp_timer_get_time();
            ESP_LOGI(TAG, "waiting for the first frame");
        }
        struct v4l2_buffer buf = {.type = V4L2_BUF_TYPE_VIDEO_CAPTURE, .memory = V4L2_MEMORY_MMAP};
        if (ioctl(cam.fd, VIDIOC_DQBUF, &buf) != 0 || buf.index >= FRAMES) {
            ESP_LOGW(TAG, "no frame");
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }
        const uint16_t *frame = (const uint16_t *)cam.frame[buf.index];
        /* Written by DMA: drop stale cache lines before the CPU reads it. */
        esp_cache_msync((void *)frame, cam.frame_size[buf.index], ESP_CACHE_MSYNC_FLAG_DIR_M2C);
        if (n++ == 0)
            ESP_LOGI(TAG, "first frame after %lld ms", (long long)((esp_timer_get_time() - waiting_since) / 1000));
        int64_t now = esp_timer_get_time();
        if (now - stats_at >= STATS_US) {
            ESP_LOGI(TAG, "%u frames, %u decodes in %lld s (%lld ms each)", n - stats_n, decoded - stats_d,
                     (long long)((now - stats_at) / 1000000),
                     (long long)(decoded > stats_d ? (decode_us - stats_us) / (decoded - stats_d) / 1000 : 0));
            /* What the decoder saw: located-but-unread codes say "too small,
             * blurred or glare"; none at all, "not in view or far too small".
             * Light: dark / mean / bright grey (0-255); a code needs both ends
             * apart, a blown-out screen has them together near 255. */
            ESP_LOGI(TAG, "QR: located but not read %u time(s)%s%s, light %u/%u/%u", located,
                     located_error ? ", last: " : "", meshcore_qr_error_name(located_error), look.low, look.mean,
                     look.high);
            located = 0;
            located_error = 0;
            stats_at = now;
            stats_n = n;
            stats_d = decoded;
            stats_us = decode_us;
        }
        /* Preview, when LVGL took the previous one. */
        if (atomic_load(&cam.ready) < 0) {
            int target = 1 - cam.shown;
            preview_cut(frame, cam.preview[target]);
            atomic_store(&cam.ready, target);
        }
        /* Every other frame: a grey picture for the decoder (not mirrored). */
        uint8_t *grey = (n & 1U) == 0 ? meshcore_qr_reader_picture(&cam.reader) : NULL;
        bool zoom = (decoded & 1U) != 0;
        if (grey != NULL && zoom)
            meshcore_qr_rgb565_to_grey(frame, CAM_W, ZOOM_X, ZOOM_Y, QR_SIDE, QR_SIDE, 1, grey);
        else if (grey != NULL)
            meshcore_qr_rgb565_to_grey(frame, CAM_W, CROP_X, 0, CROP, CROP, QR_STEP, grey);
        /* The decoder thresholds the picture in place: the whole picture is
         * copied before, kept after if it is the best so far. */
        bool more = saves == 0 || (saves == 1 && !saved_located); /* something left to save */
        bool kept = grey != NULL && !zoom && !snapped && more && cam.best != NULL;
        if (kept)
            memcpy(cam.candidate, grey, (size_t)QR_SIDE * QR_SIDE);
        ioctl(cam.fd, VIDIOC_QBUF, &buf); /* the sensor can fill it again */
        if (grey != NULL) {
            char text[sizeof(cam.code)];
            int64_t t0 = esp_timer_get_time();
            {
                bool found = meshcore_qr_reader_decode(&cam.reader, text, sizeof(text));
                decode_us += esp_timer_get_time() - t0;
                ++decoded;
                look = cam.reader.look;
                if (!found && look.located > 0) {
                    ++located;
                    located_error = look.error;
                }
                if (found) {
                    ESP_LOGI(TAG, "QR code decoded (%s picture)", zoom ? "zoomed x2" : "whole");
                    snapped = true; /* read: no snapshot needed */
                }
                int score = (look.located > 0 ? 1000 : 0) + (int)look.high - (int)look.low;
                if (kept && !found && score > best_score) {
                    memcpy(cam.best, cam.candidate, (size_t)QR_SIDE * QR_SIDE);
                    best_look = look;
                    best_score = score;
                }
                /* To the microSD: the best after SNAPSHOT_US, and once more if a
                 * code is located after a save without one. */
                if (!snapped && best_score >= 0 && !atomic_load(&cam.snapshot_ready) &&
                    ((saves == 0 && esp_timer_get_time() - stream_since >= SNAPSHOT_US) ||
                     (saves == 1 && !saved_located && best_look.located > 0))) {
                    memcpy(cam.snapshot, cam.best, (size_t)QR_SIDE * QR_SIDE);
                    cam.snapshot_look = best_look;
                    saved_located = best_look.located > 0;
                    ++saves;
                    atomic_store(&cam.snapshot_ready, true);
                }
                /* 1.0.5: a code read but refused goes to the scanner as "",
                 * which says "Invalid QR code" instead of nothing. */
                if (!found && look.rejected > 0)
                    text[0] = '\0';
                if (found || look.rejected > 0) {
                    portENTER_CRITICAL(&cam.lock);
                    memcpy(cam.code, text, sizeof(cam.code));
                    cam.code_waiting = true;
                    portEXIT_CRITICAL(&cam.lock);
                }
            }
        }
    }
}

static void hook_start(void)
{
    atomic_store(&cam.wanted, true);
    if (cam.task == NULL) {
        /* PSRAM stack: the task does no flash writes and no ISR-safe work.
         * 1.0.5: 24 KB. quirc_decode() keeps a 9 KB datastream on the stack:
         * at 8 KB the first code read overflowed it (31/12, a QR code "OK":
         * "Stack protection fault" in task camera, then a restart). */
        if (xTaskCreatePinnedToCoreWithCaps(camera_task, "camera", 24576, NULL, 3, &cam.task, 1,
                                            MALLOC_CAP_SPIRAM) != pdPASS) {
            cam.task = NULL;
            atomic_store(&cam.status, -1);
            ESP_LOGE(TAG, "no memory for the camera task");
        }
        return;
    }
    xTaskNotifyGive(cam.task);
}

static void hook_stop(void)
{
    atomic_store(&cam.wanted, false);
    atomic_store(&cam.ready, -1);
    portENTER_CRITICAL(&cam.lock);
    cam.code_waiting = false;
    portEXIT_CRITICAL(&cam.lock);
}

/* LVGL thread: previews to the viewfinder, codes to the scanner, the note. */
static void camera_poll(lv_timer_t *t)
{
    (void)t;
    int status = atomic_load(&cam.status);
    const char *note = status == 2 ? _(NOTE_READY) : status < 0 ? _(NOTE_FAILED) : status == 1 ? _(NOTE_STARTING) : NULL;
    if (note != cam.note_shown) {
        cam.note_shown = note;
        meshcore_scanner_set_source_note(note); /* also on the scanner on screen */
    }
    if (!atomic_load(&cam.wanted))
        return;
    int ready = atomic_load(&cam.ready);
    if (ready >= 0) {
        cam.shown = ready;
        meshcore_scanner_show_frame(&cam.dsc[ready]);
        atomic_store(&cam.ready, -1);
    }
    if (atomic_load(&cam.snapshot_ready)) { /* written here, off the camera task */
        size_t size = meshcore_qr_bmp_size(QR_SIDE, QR_SIDE);
        uint8_t *bmp = heap_caps_malloc(size, MALLOC_CAP_SPIRAM);
        bool saved = bmp != NULL && meshcore_qr_grey_bmp(cam.snapshot, QR_SIDE, QR_SIDE, bmp, size) == size &&
                     meshcore_storage_is_dir("/sdcard/core5") && meshcore_storage_make_dirs(SNAPSHOT_DIR) &&
                     meshcore_storage_write_atomic(SNAPSHOT_FILE, bmp, size);
        heap_caps_free(bmp);
        atomic_store(&cam.snapshot_ready, false);
        ESP_LOGI(TAG, "QR: no code read yet; %s (%s, light %u/%u/%u)",
                 saved ? "best picture the decoder saw saved: core5/logs/qr_vue.bmp" : "picture not saved (microSD?)",
                 cam.snapshot_look.located > 0 ? "a code located in it" : "no code located, the most contrasted",
                 cam.snapshot_look.low, cam.snapshot_look.mean, cam.snapshot_look.high);
    }
    char text[sizeof(cam.code)];
    bool waiting;
    portENTER_CRITICAL(&cam.lock);
    waiting = cam.code_waiting;
    if (waiting)
        memcpy(text, cam.code, sizeof(text));
    cam.code_waiting = false;
    portEXIT_CRITICAL(&cam.lock);
    if (waiting && meshcore_scanner_active() != NULL) {
        (void)meshcore_scanner_feed(meshcore_scanner_active(), text);
        meshcore_share_link_t link;
        bool valid = meshcore_share_parse(text, &link);
        /* Never the content: a code can hold anything (1.0.5). The same code
         * comes back ten times a second while aimed at: said once, then
         * again after 5 s. */
        static char said[sizeof(cam.code)];
        static int64_t said_at;
        int64_t now = esp_timer_get_time();
        bool again = strcmp(said, text) == 0 && now - said_at < 5000000;
        snprintf(said, sizeof(said), "%s", text);
        if (!again) {
            said_at = now;
            if (text[0] == '\0')
                ESP_LOGI(TAG, "QR code read but refused (not text, control characters or too long): invalid");
            else
                ESP_LOGI(TAG, "QR code read (%u characters): %s", (unsigned)strlen(text),
                         valid ? (link.kind == MESHCORE_SHARE_CONTACT ? "MeshCore contact" : "MeshCore channel")
                               : "invalid, not a MeshCore contact or channel");
        }
    }
}

esp_err_t tab5_camera_attach(void)
{
    atomic_store(&cam.ready, -1);
    if (lv_timer_create(camera_poll, POLL_MS, NULL) == NULL)
        return ESP_ERR_NO_MEM;
    meshcore_scanner_set_camera(hook_start, hook_stop);
    return ESP_OK;
}
