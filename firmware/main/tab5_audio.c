/* Speaker of the Tab5: see tab5_audio.h. The ES8388 register sequence is
 * es8388_open/es8388_start of Espressif's esp_codec_dev (Apache-2.0,
 * Copyright Espressif Systems (Shanghai) CO LTD), DAC part only. */
#include "tab5_audio.h"
#include "tab5_board.h"
#include "driver/i2c_master.h"
#include "driver/i2s_std.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

static const char *TAG = "audio";

#define ES8388_ADDR   0x10
#define RATE_HZ       24000U
#define CHUNK_FRAMES  240U  /* 10 ms */
/* NS4150B on before the first sample. 0.9.7: 80 ms, not 20: an 18 ms
 * click right after switching on was lost in the amplifier's start (0.9.6:
 * the keyboard clicked, keys following each other with the amplifier
 * held on; a menu touched after a pause did not). The touch wakes it at
 * the press (tab5_audio_wake), so a click at the release finds it ready. */
#define AMP_READY_MS  80U
#define TAIL_MS       60U   /* silence before the amplifier goes off (no pop) */
/* The amplifier stays on this long after the last sound or touch: key
 * clicks while typing start at once. */
#define AMP_HOLD_MS   3000U
#define WAKE          MESHCORE_SOUND_COUNT /* request: amplifier on, no sound */

typedef struct {
    uint8_t sound, volume;
} request_t;

static i2c_master_dev_handle_t codec;
static i2s_chan_handle_t tx;
static QueueHandle_t queue;
static volatile bool chime_playing; /* a click never waits behind a chime */
static volatile uint32_t clicks_played, clicks_dropped, clicks_cold;

static esp_err_t reg(uint8_t r, uint8_t v)
{
    const uint8_t b[2] = {r, v};
    return i2c_master_transmit(codec, b, sizeof(b), 100);
}

/* esp_codec_dev es8388_open (DAC) then es8388_start (DAC): slave, 16-bit
 * I2S, MCLK = 256 fs, DACs to both mixers at 0 dB, LOUT1/2 ROUT1/2 on. */
static esp_err_t codec_start(void)
{
    static const uint8_t seq[][2] = {
        {0x19, 0x04}, /* DACCONTROL3: mute */
        {0x01, 0x50}, /* CONTROL2 */
        {0x02, 0x00}, /* CHIPPOWER: all up */
        {0x35, 0xA0}, {0x37, 0xD0}, {0x39, 0xD0}, /* internal DLL off (as the driver) */
        {0x08, 0x00}, /* MASTERMODE: slave */
        {0x04, 0xC0}, /* DACPOWER: DAC and outputs off while set up */
        {0x00, 0x12}, /* CONTROL1: play and record mode */
        {0x17, 0x18}, /* DACCONTROL1: 16-bit I2S */
        {0x18, 0x02}, /* DACCONTROL2: single speed, MCLK/LRCK 256 */
        {0x26, 0x00}, /* DACCONTROL16 */
        {0x27, 0x90}, /* DACCONTROL17: left DAC to left mixer, 0 dB */
        {0x2A, 0x90}, /* DACCONTROL20: right DAC to right mixer, 0 dB */
        {0x2B, 0x80}, /* DACCONTROL21: ADC and DAC share LRCK */
        {0x2D, 0x00}, /* DACCONTROL23 */
        {0x1A, 0x00}, {0x1B, 0x00}, /* DACCONTROL4/5: digital volume 0 dB */
        {0x2E, 0x1E}, {0x2F, 0x1E}, /* LOUT1/ROUT1 0 dB */
        {0x30, 0x00}, {0x31, 0x00}, /* LOUT2/ROUT2 */
        {0x03, 0xFF}, /* ADCPOWER: ADC off (no microphone here) */
        {0x04, 0x3C}, /* DACPOWER: DAC and LOUT1/ROUT1/LOUT2/ROUT2 on */
        {0x02, 0xF0}, {0x02, 0x00}, /* restart the state machine */
        {0x19, 0x00}, /* unmute */
    };
    for (size_t i = 0; i < sizeof(seq) / sizeof(seq[0]); ++i)
        ESP_RETURN_ON_ERROR(reg(seq[i][0], seq[i][1]), TAG, "ES8388 register 0x%02X", seq[i][0]);
    return ESP_OK;
}

static void player(void *arg)
{
    (void)arg;
    static int16_t mono[CHUNK_FRAMES], stereo[CHUNK_FRAMES * 2U];
    request_t rq;
    bool amp = false;
    int volume = -1;
    int64_t amp_on_at = 0;
    for (;;) {
        if (xQueueReceive(queue, &rq, amp ? pdMS_TO_TICKS(AMP_HOLD_MS) : portMAX_DELAY) != pdTRUE) {
            if (amp) { /* quiet for a while: auto_clear has played zeros, the amplifier goes off */
                tab5_board_speaker(false);
                amp = false;
            }
            continue;
        }
        if (rq.sound == WAKE) { /* a finger down: the amplifier gets ready */
            if (!amp) {
                tab5_board_speaker(true);
                amp_on_at = esp_timer_get_time();
                amp = true;
            }
            continue;
        }
        bool click = rq.sound == MESHCORE_SOUND_CLICK;
        if ((int)rq.volume != volume) {
            if (reg(0x1A, meshcore_sound_dac_volume(rq.volume)) != ESP_OK ||
                reg(0x1B, meshcore_sound_dac_volume(rq.volume)) != ESP_OK)
                ESP_LOGW(TAG, "volume not set");
            volume = rq.volume;
        }
        if (!amp) {
            tab5_board_speaker(true);
            amp_on_at = esp_timer_get_time();
            amp = true;
        }
        int64_t warm_ms = (esp_timer_get_time() - amp_on_at) / 1000;
        if (warm_ms < (int64_t)AMP_READY_MS) { /* still starting: wait, late rather than lost */
            if (click)
                ++clicks_cold;
            vTaskDelay(pdMS_TO_TICKS(AMP_READY_MS - (uint32_t)warm_ms));
        }
        chime_playing = !click;
        size_t offset = 0, n;
        int64_t t0 = esp_timer_get_time();
        while ((n = meshcore_sound_render((meshcore_sound_t)rq.sound, RATE_HZ, offset, mono, CHUNK_FRAMES)) > 0) {
            for (size_t i = 0; i < n; ++i)
                stereo[2 * i] = stereo[2 * i + 1] = mono[i];
            size_t written = 0;
            if (i2s_channel_write(tx, stereo, n * 4U, &written, 200) != ESP_OK)
                break;
            offset += n;
        }
        chime_playing = false;
        if (click) { /* no line per key: counted, told every 50 */
            if (++clicks_played % 50U == 0U)
                ESP_LOGI(TAG, "%u touch clicks played (%u waited for the amplifier, %u dropped behind a chime)",
                         (unsigned)clicks_played, (unsigned)clicks_cold, (unsigned)clicks_dropped);
            continue;
        }
        ESP_LOGI(TAG, "sound %u played at %u %% (%u ms)", rq.sound, rq.volume,
                 (unsigned)((esp_timer_get_time() - t0) / 1000));
        /* Silence after a chime (auto_clear plays zeros); the amplifier goes
         * off AMP_HOLD_MS later if nothing follows. */
        vTaskDelay(pdMS_TO_TICKS(TAIL_MS + 1000U * CHUNK_FRAMES * 3U / RATE_HZ));
    }
}

esp_err_t tab5_audio_init(void)
{
    if (queue != NULL)
        return ESP_OK;
    i2c_master_bus_handle_t bus = tab5_board_i2c();
    ESP_RETURN_ON_FALSE(bus != NULL, ESP_ERR_INVALID_STATE, TAG, "no I2C bus");
    const i2c_device_config_t dev = {.dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = ES8388_ADDR,
                                     .scl_speed_hz = 100000};
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(bus, &dev, &codec), TAG, "ES8388 on I2C");
    esp_err_t err = i2c_master_probe(bus, ES8388_ADDR, 100);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "ES8388 not answering at 0x%02X: no sound", ES8388_ADDR);
        goto fail;
    }
    /* I2S first: the codec wants MCLK running. Small DMA (3 x 10 ms): the
     * internal RAM is scarce. */
    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
    chan.dma_desc_num = 3;
    chan.dma_frame_num = CHUNK_FRAMES;
    chan.auto_clear = true;
    if ((err = i2s_new_channel(&chan, &tx, NULL)) != ESP_OK)
        goto fail;
    i2s_std_config_t std = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(RATE_HZ),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {.mclk = GPIO_NUM_30, .bclk = GPIO_NUM_27, .ws = GPIO_NUM_29, .dout = GPIO_NUM_26,
                     .din = I2S_GPIO_UNUSED},
    };
    std.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;
    if ((err = i2s_channel_init_std_mode(tx, &std)) != ESP_OK || (err = i2s_channel_enable(tx)) != ESP_OK)
        goto fail;
    if ((err = codec_start()) != ESP_OK)
        goto fail;
    tab5_board_speaker(false);
    queue = xQueueCreate(4, sizeof(request_t));
    /* Its stack in PSRAM: it only renders samples and waits. */
    if (queue == NULL || xTaskCreatePinnedToCoreWithCaps(player, "audio", 4096, NULL, 4, NULL, 1,
                                                         MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        err = ESP_ERR_NO_MEM;
        if (queue != NULL)
            vQueueDelete(queue);
        queue = NULL;
        goto fail;
    }
    ESP_LOGI(TAG, "speaker ready: ES8388 at 0x%02X, I2S %u Hz 16-bit, amplifier off until a sound", ES8388_ADDR,
             RATE_HZ);
    return ESP_OK;
fail:
    ESP_LOGW(TAG, "speaker not ready: %s", esp_err_to_name(err));
    if (tx != NULL) {
        i2s_channel_disable(tx);
        i2s_del_channel(tx);
        tx = NULL;
    }
    if (codec != NULL) {
        i2c_master_bus_rm_device(codec);
        codec = NULL;
    }
    return err;
}

bool tab5_audio_play(meshcore_sound_t sound, unsigned int volume)
{
    if (queue == NULL || sound >= MESHCORE_SOUND_COUNT)
        return false;
    request_t rq = {(uint8_t)sound, (uint8_t)(volume > 100U ? 100U : volume)};
    if (sound == MESHCORE_SOUND_CLICK && (chime_playing || uxQueueMessagesWaiting(queue) > 1)) {
        ++clicks_dropped; /* late, a click is worse than none */
        return false;
    }
    return xQueueSend(queue, &rq, 0) == pdTRUE;
}

void tab5_audio_wake(void)
{
    if (queue == NULL)
        return;
    request_t rq = {WAKE, 0};
    (void)xQueueSend(queue, &rq, 0); /* full: something plays, the amplifier is on */
}
