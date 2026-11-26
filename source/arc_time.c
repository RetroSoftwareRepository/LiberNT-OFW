#include "arc.h"
#include "ofw.h"
#include "runtime.h"

static ARC_TIME_INFO g_time = { 2026, 1, 1, 0, 0, 0, 0 };

ARC_STATUS arc_get_time(ARC_TIME_INFO *time) {
    if (!time) return ArcBadArguments;
    /* Try OF "rtc" or interpret; fallback to static. */
    ofw_phandle_t rtc = ofw_finddevice("/rtc");
    if (rtc) {
        /* Apple RTCs vary; keep simple fallback. */
    }
    /* Advance seconds roughly from milliseconds for monotonic-ish behavior */
    uint32_t ms = ofw_milliseconds();
    g_time.Milliseconds = (uint16_t)(ms % 1000);
    g_time.Second = (uint16_t)((ms / 1000) % 60);
    *time = g_time;
    return ArcSuccess;
}
