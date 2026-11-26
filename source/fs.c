#include "fs.h"
#include "runtime.h"

int fat_mount(uint32_t disk_id, uint64_t part_off, uint64_t part_size, FS_VOLUME *vol);
int fat_open(FS_VOLUME *vol, const char *path, FS_FILE *file);
int fat_read(FS_FILE *file, void *buf, uint32_t len, uint32_t *count);
int fat_seek(FS_FILE *file, uint64_t pos);

int iso_mount(uint32_t disk_id, uint64_t part_off, uint64_t part_size, FS_VOLUME *vol);
int iso_open(FS_VOLUME *vol, const char *path, FS_FILE *file);
int iso_read(FS_FILE *file, void *buf, uint32_t len, uint32_t *count);
int iso_seek(FS_FILE *file, uint64_t pos);

int fs_mount(uint32_t deviceId, uint64_t part_offset, uint64_t part_size, FS_VOLUME *vol) {
    memset(vol, 0, sizeof(*vol));
    if (fat_mount(deviceId, part_offset, part_size, vol) == 0) return 0;
    memset(vol, 0, sizeof(*vol));
    if (iso_mount(deviceId, part_offset, part_size, vol) == 0) return 0;
    return -1;
}

int fs_open(FS_VOLUME *vol, const char *path, FS_FILE *file) {
    memset(file, 0, sizeof(*file));
    if (!vol) return -1;
    if (vol->type == 1) return fat_open(vol, path, file);
    if (vol->type == 2) return iso_open(vol, path, file);
    return -1;
}

int fs_read(FS_FILE *file, void *buf, uint32_t len, uint32_t *count) {
    if (!file || !file->vol) return -1;
    if (file->vol->type == 1) return fat_read(file, buf, len, count);
    if (file->vol->type == 2) return iso_read(file, buf, len, count);
    return -1;
}

int fs_seek(FS_FILE *file, uint64_t pos) {
    if (!file || !file->vol) return -1;
    if (file->vol->type == 1) return fat_seek(file, pos);
    if (file->vol->type == 2) return iso_seek(file, pos);
    return -1;
}

void fs_close(FS_FILE *file) { (void)file; }
void fs_umount(FS_VOLUME *vol) { if (vol) vol->type = 0; }
