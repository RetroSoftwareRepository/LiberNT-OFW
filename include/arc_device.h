#ifndef LIBERNT_OFW_ARC_DEVICE_H
#define LIBERNT_OFW_ARC_DEVICE_H

#include <stdint.h>
#include "arc.h"

#define ARC_MAX_DEVICES 32
#define ARC_MAX_FILE_NAME 256

typedef struct {
    int in_use;
    uint32_t id;
    ARC_DEVICE_CLASS type;
    char path[ARC_MAX_FILE_NAME];
    /* disk/partition backing */
    uint32_t disk_id; /* raw disk file id, or self */
    uint64_t offset;
    uint64_t length;
    uint64_t position;
    /* filesystem handle */
    void *fs_vol;
    void *fs_file;
    int is_fs_file;
    int is_console_in;
    int is_console_out;
} arc_file_t;

arc_file_t *arc_file_alloc(void);
arc_file_t *arc_file_get(uint32_t id);
void arc_file_free(arc_file_t *f);

int arc_parse_device_path(const char *path, char *dev_out, size_t dev_out_len,
                          char *file_out, size_t file_out_len);

#endif /* LIBERNT_OFW_ARC_DEVICE_H */
