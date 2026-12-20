#include "tab5_rtc.h"
#include "tab5_board.h"
#include "driver/i2c_master.h"
#include "esp_check.h"
#include "esp_log.h"

static const char *TAG = "tab5-rtc";

#define RTC_ADDR 0x32
#define RTC_TIMEOUT_MS 50

static i2c_master_dev_handle_t rtc;

static esp_err_t read_regs(uint8_t reg, uint8_t *data, size_t n)
{
    return i2c_master_transmit_receive(rtc, &reg, 1, data, n, RTC_TIMEOUT_MS);
}

static esp_err_t write_regs(uint8_t reg, const uint8_t *data, size_t n)
{
    uint8_t buf[1 + MESHCORE_RTC_TIME_SIZE];
    if (n > MESHCORE_RTC_TIME_SIZE)
        return ESP_ERR_INVALID_SIZE;
    buf[0] = reg;
    for (size_t i = 0; i < n; ++i)
        buf[1 + i] = data[i];
    return i2c_master_transmit(rtc, buf, 1 + n, RTC_TIMEOUT_MS);
}

esp_err_t tab5_rtc_start(void)
{
    if (rtc != NULL)
        return ESP_OK;
    i2c_master_bus_handle_t bus = tab5_board_i2c();
    if (bus == NULL)
        return ESP_ERR_INVALID_STATE;
    ESP_RETURN_ON_ERROR(i2c_master_probe(bus, RTC_ADDR, RTC_TIMEOUT_MS), TAG, "no RX8130CE at 0x32");
    const i2c_device_config_t dev = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = RTC_ADDR,
        .scl_speed_hz = 100000,
    };
    return i2c_master_bus_add_device(bus, &dev, &rtc);
}

bool tab5_rtc_present(void) { return rtc != NULL; }

esp_err_t tab5_rtc_read(int64_t *epoch, meshcore_rtc_source_t *source)
{
    if (rtc == NULL)
        return ESP_ERR_INVALID_STATE;
    uint8_t regs[MESHCORE_RTC_TIME_SIZE], flags = 0, ram[MESHCORE_RTC_RAM_SIZE];
    ESP_RETURN_ON_ERROR(read_regs(MESHCORE_RTC_TIME_REG, regs, sizeof(regs)), TAG, "time registers");
    ESP_RETURN_ON_ERROR(read_regs(MESHCORE_RTC_FLAG_REG, &flags, 1), TAG, "flag register");
    ESP_RETURN_ON_ERROR(read_regs(MESHCORE_RTC_RAM_REG, ram, sizeof(ram)), TAG, "user RAM");
    if (source != NULL)
        *source = meshcore_rtc_source(ram);
    return meshcore_rtc_decode(regs, flags, epoch) ? ESP_OK : ESP_ERR_INVALID_STATE;
}

esp_err_t tab5_rtc_keep(int64_t epoch, meshcore_rtc_source_t source, bool *written)
{
    if (written != NULL)
        *written = false;
    if (rtc == NULL)
        return ESP_ERR_INVALID_STATE;
    int64_t held = 0;
    meshcore_rtc_source_t held_source = MESHCORE_RTC_SOURCE_UNKNOWN;
    bool valid = tab5_rtc_read(&held, &held_source) == ESP_OK;
    if (!meshcore_rtc_needs_write(valid, held, held_source, epoch, source))
        return ESP_OK;
    uint8_t regs[MESHCORE_RTC_TIME_SIZE], ram[MESHCORE_RTC_RAM_SIZE], ctrl0 = 0, flags = 0;
    if (!meshcore_rtc_encode(epoch, regs))
        return ESP_ERR_INVALID_ARG;
    meshcore_rtc_mark(source, ram);
    /* As the manual asks: stop the count, write the time, clear VLF (the
     * other flags as they were), start again. Nothing else is touched. */
    ESP_RETURN_ON_ERROR(read_regs(MESHCORE_RTC_CTRL0_REG, &ctrl0, 1), TAG, "control register");
    uint8_t stop = (uint8_t)(ctrl0 | MESHCORE_RTC_CTRL0_STOP), run = (uint8_t)(ctrl0 & ~MESHCORE_RTC_CTRL0_STOP);
    esp_err_t err = write_regs(MESHCORE_RTC_CTRL0_REG, &stop, 1);
    if (err == ESP_OK)
        err = write_regs(MESHCORE_RTC_TIME_REG, regs, sizeof(regs));
    if (err == ESP_OK)
        err = read_regs(MESHCORE_RTC_FLAG_REG, &flags, 1);
    if (err == ESP_OK) {
        flags = (uint8_t)(flags & ~MESHCORE_RTC_FLAG_VLF);
        err = write_regs(MESHCORE_RTC_FLAG_REG, &flags, 1);
    }
    if (err == ESP_OK)
        err = write_regs(MESHCORE_RTC_RAM_REG, ram, sizeof(ram));
    esp_err_t restart = write_regs(MESHCORE_RTC_CTRL0_REG, &run, 1); /* always, even after a failure */
    if (err == ESP_OK)
        err = restart;
    if (err == ESP_OK && written != NULL)
        *written = true;
    return err;
}
