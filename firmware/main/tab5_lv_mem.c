/* LVGL's memory on the Tab5: in PSRAM.
 *
 * With the C library allocator, every LVGL object, style and label (almost
 * all under 4 KB) went to internal RAM (CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL):
 * the CORE5 pages took 340 KB of it, leaving 41 KB for the system, DMA and
 * the future Wi-Fi link (0.3.5 log). LVGL now allocates from the 32 MB PSRAM,
 * internal RAM only if the PSRAM is full. Selected by
 * LV_USE_STDLIB_MALLOC == LV_STDLIB_CUSTOM (firmware/lv_conf_tab5.h). */
#include "lvgl/lvgl.h"

#if LV_USE_STDLIB_MALLOC == LV_STDLIB_CUSTOM

#include "esp_heap_caps.h"

#define PSRAM (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)
#define ANY (MALLOC_CAP_DEFAULT | MALLOC_CAP_8BIT)

void lv_mem_init(void)
{
}

void lv_mem_deinit(void)
{
}

lv_mem_pool_t lv_mem_add_pool(void *mem, size_t bytes)
{
    LV_UNUSED(mem);
    LV_UNUSED(bytes);
    return NULL; /* not supported: the PSRAM heap grows as needed */
}

void lv_mem_remove_pool(lv_mem_pool_t pool)
{
    LV_UNUSED(pool);
}

void *lv_malloc_core(size_t size)
{
    void *p = heap_caps_malloc(size, PSRAM);
    return p != NULL ? p : heap_caps_malloc(size, ANY);
}

void *lv_realloc_core(void *p, size_t new_size)
{
    void *q = heap_caps_realloc(p, new_size, PSRAM);
    return q != NULL ? q : heap_caps_realloc(p, new_size, ANY);
}

void lv_free_core(void *p)
{
    heap_caps_free(p);
}

void lv_mem_monitor_core(lv_mem_monitor_t *mon_p)
{
    multi_heap_info_t info;
    heap_caps_get_info(&info, PSRAM);
    mon_p->total_size = info.total_free_bytes + info.total_allocated_bytes;
    mon_p->free_size = info.total_free_bytes;
    mon_p->free_biggest_size = info.largest_free_block;
    mon_p->free_cnt = info.free_blocks;
    mon_p->max_used = info.total_free_bytes + info.total_allocated_bytes - info.minimum_free_bytes;
    mon_p->used_pct =
        mon_p->total_size ? (uint8_t)(100U * info.total_allocated_bytes / mon_p->total_size) : 0;
    mon_p->frag_pct = info.total_free_bytes
                          ? (uint8_t)(100U - 100U * info.largest_free_block / info.total_free_bytes)
                          : 0;
}

lv_result_t lv_mem_test_core(void)
{
    return heap_caps_check_integrity(PSRAM, false) ? LV_RESULT_OK : LV_RESULT_INVALID;
}

#endif
