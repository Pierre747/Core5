#include "meshcore_boot_guard.h"

meshcore_boot_guard_action_t meshcore_boot_guard_decide(uint32_t failed, bool previous, bool rolled_back)
{
    if (failed == MESHCORE_BOOT_GUARD_SETTINGS_AFTER)
        return MESHCORE_BOOT_GUARD_RESTORE_SETTINGS;
    if (failed >= MESHCORE_BOOT_GUARD_VERSION_AFTER && previous && !rolled_back)
        return MESHCORE_BOOT_GUARD_PREVIOUS_VERSION;
    return MESHCORE_BOOT_GUARD_NOTHING;
}
