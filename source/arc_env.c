#include "arc.h"
#include "runtime.h"

typedef struct {
    char name[32];
    char value[256];
} env_var_t;

static env_var_t g_env[32];
static int g_env_count = 0;

ARC_STATUS arc_get_environment(const char *name, char *value, uint32_t len) {
    if (!name || !value || len == 0) return ArcBadArguments;
    for (int i = 0; i < g_env_count; i++) {
        if (strcasecmp(g_env[i].name, name) == 0) {
            strncpy(value, g_env[i].value, len - 1);
            value[len - 1] = 0;
            return ArcSuccess;
        }
    }
    return ArcNotFound;
}

ARC_STATUS arc_set_environment(const char *name, const char *value) {
    if (!name) return ArcBadArguments;
    for (int i = 0; i < g_env_count; i++) {
        if (strcasecmp(g_env[i].name, name) == 0) {
            if (value) {
                strncpy(g_env[i].value, value, sizeof(g_env[i].value) - 1);
                g_env[i].value[sizeof(g_env[i].value) - 1] = 0;
            } else {
                /* delete by swap with last */
                g_env[i] = g_env[g_env_count - 1];
                g_env_count--;
            }
            return ArcSuccess;
        }
    }
    if (!value) return ArcNotFound;
    if (g_env_count >= (int)ARRAY_SIZE(g_env)) return ArcNoMemory;
    strncpy(g_env[g_env_count].name, name, sizeof(g_env[g_env_count].name) - 1);
    g_env[g_env_count].name[sizeof(g_env[g_env_count].name) - 1] = 0;
    strncpy(g_env[g_env_count].value, value, sizeof(g_env[g_env_count].value) - 1);
    g_env[g_env_count].value[sizeof(g_env[g_env_count].value) - 1] = 0;
    g_env_count++;
    return ArcSuccess;
}

void arc_set_default_environment(void) {
    arc_set_environment("FWSEARCHPATH", "");
    arc_set_environment("SYSTEMPARTITION", "multi(0)disk(0)rdisk(0)partition(1)");
    arc_set_environment("OSLOADER", "multi(0)disk(0)rdisk(0)partition(1)\\osloader.exe");
    arc_set_environment("OSLOADPARTITION", "multi(0)disk(0)rdisk(0)partition(1)");
    arc_set_environment("OSLOADFILENAME", "\\LiberNT");
    arc_set_environment("OSLOADOPTIONS", "");
    arc_set_environment("LOADIDENTIFIER", "LiberNT PowerPC");
    arc_set_environment("CONSOLEIN", "multi(0)keyboard(0)");
    arc_set_environment("CONSOLEOUT", "multi(0)video(0)monitor(0)");
    arc_set_environment("TIMEZONE", "UTC0");
}
