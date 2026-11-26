#ifndef LIBERNT_OFW_FS_H
#define LIBERNT_OFW_FS_H

#include <stdint.h>
#include <stddef.h>
#include "arc.h"

typedef struct {
    uint32_t deviceId; /* underlying ARC file id for raw partition/device */
    uint64_t part_offset; /* bytes */
    uint64_t part_size;
    uint8_t  type; /* 1=fat, 2=iso9660 */
    void *ctx;
} FS_VOLUME;

typedef struct {
    FS_VOLUME *vol;
    uint64_t size;
    uint64_t pos;
    uint32_t first_cluster; /* FAT */
    uint32_t cur_cluster;
    uint32_t cluster_offset;
    uint32_t extent_lba; /* ISO */
    uint32_t extent_len;
    uint8_t is_dir;
    void *fs_priv;
} FS_FILE;

int fs_mount(uint32_t deviceId, uint64_t part_offset, uint64_t part_size, FS_VOLUME *vol);
int fs_open(FS_VOLUME *vol, const char *path, FS_FILE *file);
int fs_read(FS_FILE *file, void *buf, uint32_t len, uint32_t *count);
int fs_seek(FS_FILE *file, uint64_t pos);
void fs_close(FS_FILE *file);
void fs_umount(FS_VOLUME *vol);

#endif /* LIBERNT_OFW_FS_H */
