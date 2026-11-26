#include "arc_device.h"
#include "runtime.h"

static arc_file_t g_files[ARC_MAX_DEVICES];
static uint32_t g_next_id = 3; /* 0/1/2 reserved for console */

arc_file_t *arc_file_alloc(void) {
    for (int i = 0; i < ARC_MAX_DEVICES; i++) {
        if (!g_files[i].in_use) {
            memset(&g_files[i], 0, sizeof(g_files[i]));
            g_files[i].in_use = 1;
            g_files[i].id = g_next_id++;
            return &g_files[i];
        }
    }
    return NULL;
}

arc_file_t *arc_file_get(uint32_t id) {
    for (int i = 0; i < ARC_MAX_DEVICES; i++) {
        if (g_files[i].in_use && g_files[i].id == id) return &g_files[i];
    }
    return NULL;
}

void arc_file_free(arc_file_t *f) {
    if (f) memset(f, 0, sizeof(*f));
}

int arc_parse_device_path(const char *path, char *dev_out, size_t dev_out_len,
                          char *file_out, size_t file_out_len) {
    if (!path || !dev_out || !file_out) return -1;
    dev_out[0] = 0;
    file_out[0] = 0;

    /* Split at first ')' that starts a file path: ...partition(1)\foo or )foo */
    const char *p = path;
    const char *split = NULL;
    int paren = 0;
    for (const char *c = path; *c; c++) {
        if (*c == '(') paren++;
        else if (*c == ')') {
            if (paren > 0) paren--;
            if (paren == 0) {
                /* If next char is \ or / or alnum after partition, treat as file */
                const char *n = c + 1;
                if (*n == '\\' || *n == '/') { split = n; break; }
            }
        }
    }
    /* Also handle "device)file" with no separator - rare. */
    if (!split) {
        /* Try last ) */
        const char *last = NULL;
        for (const char *c = path; *c; c++) if (*c == ')') last = c;
        if (last && last[1] != 0) split = last + 1;
    }

    if (split) {
        size_t dlen = (size_t)(split - path);
        if (dlen >= dev_out_len) dlen = dev_out_len - 1;
        memcpy(dev_out, path, dlen);
        dev_out[dlen] = 0;
        strncpy(file_out, split, file_out_len - 1);
        file_out[file_out_len - 1] = 0;
    } else {
        strncpy(dev_out, path, dev_out_len - 1);
        dev_out[dev_out_len - 1] = 0;
        file_out[0] = 0;
    }

    /* Normalize file path backslashes to forward slashes for internal FS */
    for (char *f = file_out; *f; f++) if (*f == '\\') *f = '/';
    /* Trim leading slashes */
    while (file_out[0] == '/') memmove(file_out, file_out + 1, strlen(file_out));
    return 0;
}
