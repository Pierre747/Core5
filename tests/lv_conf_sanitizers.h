/* Native tests only: expose individual LVGL allocations to ASan/LSan.
 * Keep the simulator/firmware configuration untouched. */
#include "../lv_conf.h"
#undef LV_USE_STDLIB_MALLOC
#define LV_USE_STDLIB_MALLOC LV_STDLIB_CLIB
