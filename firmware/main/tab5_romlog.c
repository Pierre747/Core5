#include "tab5_romlog.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "app/meshcore_logbook.h"

/* Messages printed with esp_rom_printf (ESP_DRAM_LOGx, ESP_EARLY_LOGx: the
 * display driver's "underrun" warning among them) go to UART0 only, not to
 * the USB port Pierre's logs come from. A second ROM output channel copies
 * them into this ring, written from any context (interrupts included),
 * drained into the normal log by tab5_romlog_drain(). */

static const char *TAG = "rom";

#define RING_SIZE 1024U /* power of two */

static DRAM_ATTR char ring[RING_SIZE];
static DRAM_ATTR atomic_uint head; /* next write */
static unsigned int tail;          /* next read (drain only) */
static DRAM_ATTR atomic_uint lost;

static void IRAM_ATTR putc_ring(char c)
{
    unsigned int h = atomic_load_explicit(&head, memory_order_relaxed);
    if (h - tail >= RING_SIZE) { /* full: keep what is there */
        atomic_fetch_add_explicit(&lost, 1U, memory_order_relaxed);
        return;
    }
    ring[h & (RING_SIZE - 1U)] = c;
    atomic_store_explicit(&head, h + 1U, memory_order_release);
}

/* 0.9.19: a test line at start. Without it, a log with no underrun could
 * mean either a clean screen or a capture that does not work (13/12: a cyan
 * flash in Options with nothing in the log). */
#define CHECK_LINE "CORE5 ROM capture check"
static bool checked;

void tab5_romlog_start(void)
{
    esp_rom_install_channel_putc(2, putc_ring);
    esp_rom_printf(CHECK_LINE "\n");
}

bool tab5_romlog_checked(void) { return checked; }

static char line[160];
static size_t line_len;
static unsigned int underruns, underruns_logged_period;

static void finish_line(void)
{
    line[line_len] = '\0';
    line_len = 0;
    if (line[0] == '\0')
        return;
    if (strstr(line, CHECK_LINE) != NULL) {
        if (!checked)
            ESP_LOGI(TAG, "ROM messages reach this log: display underruns are counted");
        checked = true;
        return;
    }
    if (strstr(line, "underrun") != NULL) {
        ++underruns; /* the screen could not read its frame buffer in time: it flashes blue */
        if (underruns_logged_period++ == 0) {
            ESP_LOGW(TAG, "display underrun (the screen flashes): %s", line);
            /* 1.1.7: in the logbook too, with the time. After SEND OVER USB,
             * nothing reads the USB log any more and Pierre sees cyan
             * flashes on the clock screensaver: this line stays on the
             * microSD (WRITE THE LOGS). */
            char text[96], at[16];
            time_t now = time(NULL);
            struct tm local;
            if (now > 1700000000 && localtime_r(&now, &local) != NULL)
                snprintf(at, sizeof(at), "%02d:%02d:%02d", local.tm_hour, local.tm_min, local.tm_sec);
            else
                snprintf(at, sizeof(at), "%s", "--:--:--");
            snprintf(text, sizeof(text), "display underrun (the screen flashed) at about %s", at);
            meshcore_logbook_add("display", text);
        }
        return;
    }
    ESP_LOGW(TAG, "%s", line);
}

void tab5_romlog_drain(void)
{
    unsigned int h = atomic_load_explicit(&head, memory_order_acquire);
    while (tail != h) {
        char c = ring[tail & (RING_SIZE - 1U)];
        ++tail;
        if (c == '\r')
            continue;
        if (c == '\n' || line_len + 1U >= sizeof(line))
            finish_line();
        if (c != '\n')
            line[line_len++] = c;
    }
}

unsigned int tab5_romlog_underruns(bool new_period)
{
    unsigned int n = underruns;
    if (new_period)
        underruns_logged_period = 0; /* one sample line per period, all counted */
    return n;
}

unsigned int tab5_romlog_lost(void) { return atomic_load_explicit(&lost, memory_order_relaxed); }
