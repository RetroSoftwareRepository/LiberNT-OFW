#include "fs.h"
#include "ofw.h"
#include "runtime.h"

/* Minimal FAT12/16/32 read-only implementation for boot loading. */

typedef struct {
    uint32_t bytes_per_sector;
    uint32_t sectors_per_cluster;
    uint32_t reserved_sectors;
    uint32_t num_fats;
    uint32_t root_entry_count;
    uint32_t total_sectors;
    uint32_t fat_size;
    uint32_t root_dir_sectors;
    uint32_t first_data_sector;
    uint32_t root_cluster; /* FAT32 */
    uint32_t type; /* 12/16/32 */
    uint8_t  fat_buf[512];
    uint32_t fat_buf_sector;
} fat_vol_t;

typedef struct {
    fat_vol_t *fv;
    uint32_t first_cluster;
    uint32_t size;
} fat_file_t;

static int disk_read(uint32_t disk_id, uint64_t off, void *buf, uint32_t len) {
    ofw_ihandle_t ih = (ofw_ihandle_t)(uintptr_t)disk_id;
    if (ofw_seek(ih, off) < 0) return -1;
    int r = ofw_read(ih, buf, len);
    return r == (int)len ? 0 : -1;
}

static uint32_t fat_read_entry(fat_vol_t *fv, uint32_t disk_id, uint64_t part_off, uint32_t cluster) {
    uint32_t fat_offset = cluster * (fv->type == 32 ? 4 : (fv->type == 16 ? 2 : 3/2));
    uint32_t sec = fv->reserved_sectors + (fat_offset / fv->bytes_per_sector);
    uint32_t off = fat_offset % fv->bytes_per_sector;
    if (fv->fat_buf_sector != sec) {
        if (disk_read(disk_id, part_off + (uint64_t)sec * fv->bytes_per_sector, fv->fat_buf, 512) != 0) return 0x0FFFFFFF;
        fv->fat_buf_sector = sec;
    }
    if (fv->type == 32) return (*(uint32_t *)(fv->fat_buf + off)) & 0x0FFFFFFF;
    if (fv->type == 16) return *(uint16_t *)(fv->fat_buf + off);
    uint16_t v = *(uint16_t *)(fv->fat_buf + off);
    return (cluster & 1) ? (v >> 4) : (v & 0x0FFF);
}

static uint64_t cluster_to_off(fat_vol_t *fv, uint64_t part_off, uint32_t cluster) {
    uint32_t sec = fv->first_data_sector + (cluster - 2) * fv->sectors_per_cluster;
    return part_off + (uint64_t)sec * fv->bytes_per_sector;
}

int fat_mount(uint32_t disk_id, uint64_t part_off, uint64_t part_size, FS_VOLUME *vol) {
    uint8_t bs[512];
    if (disk_read(disk_id, part_off, bs, 512) != 0) return -1;
    if (bs[510] != 0x55 || bs[511] != 0xAA) return -1;
    fat_vol_t *fv = (fat_vol_t *)ofw_claim(NULL, sizeof(fat_vol_t), 8);
    if (!fv) { static fat_vol_t sfv; fv = &sfv; }
    memset(fv, 0, sizeof(*fv));
    fv->bytes_per_sector = *(uint16_t *)(bs + 11);
    fv->sectors_per_cluster = bs[13];
    fv->reserved_sectors = *(uint16_t *)(bs + 14);
    fv->num_fats = bs[16];
    fv->root_entry_count = *(uint16_t *)(bs + 17);
    fv->total_sectors = *(uint16_t *)(bs + 19);
    if (!fv->total_sectors) fv->total_sectors = *(uint32_t *)(bs + 32);
    fv->fat_size = *(uint16_t *)(bs + 22);
    fv->root_cluster = 0;
    if (!fv->fat_size) { fv->fat_size = *(uint32_t *)(bs + 36); fv->root_cluster = *(uint32_t *)(bs + 44); fv->type = 32; }
    fv->root_dir_sectors = ((fv->root_entry_count * 32) + (fv->bytes_per_sector - 1)) / fv->bytes_per_sector;
    fv->first_data_sector = fv->reserved_sectors + fv->num_fats * fv->fat_size + fv->root_dir_sectors;
    uint32_t data_sec = fv->total_sectors - fv->first_data_sector;
    uint32_t clusters = data_sec / fv->sectors_per_cluster;
    if (fv->type != 32) fv->type = clusters < 65525 ? 16 : 32;
    fv->fat_buf_sector = 0xFFFFFFFF;
    vol->type = 1; vol->ctx = fv; vol->deviceId = disk_id; vol->part_offset = part_off; vol->part_size = part_size;
    return 0;
}

static char tolower_i_local(char c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }

static int name_eq_83(const char *name83, const char *comp, size_t comp_len) {
    char n[13]; int ni = 0;
    for (int i = 0; i < 8 && name83[i] != ' '; i++) n[ni++] = (char)tolower_i_local(name83[i]);
    if (name83[8] != ' ') {
        n[ni++] = '.';
        for (int i = 8; i < 11 && name83[i] != ' '; i++) n[ni++] = (char)tolower_i_local(name83[i]);
    }
    n[ni] = 0;
    if (strlen(n) != comp_len) return 0;
    for (size_t i = 0; i < comp_len; i++) if (n[i] != (char)tolower_i_local(comp[i])) return 0;
    return 1;
}

static int fat_find(FS_VOLUME *vol, uint32_t dir_cluster, const char *comp, size_t comp_len, uint32_t *out_cluster, uint32_t *out_size, int *out_dir) {
    fat_vol_t *fv = (fat_vol_t *)vol->ctx;
    uint8_t secbuf[512];
    uint32_t cluster = dir_cluster;
    int is_root16 = (fv->type != 32 && dir_cluster == 0);
    uint32_t max_sec = is_root16 ? fv->root_dir_sectors : fv->sectors_per_cluster;
    for (;;) {
        uint64_t base = is_root16 ? (vol->part_offset + (uint64_t)(fv->reserved_sectors + fv->num_fats * fv->fat_size) * fv->bytes_per_sector)
                                  : cluster_to_off(fv, vol->part_offset, cluster);
        for (uint32_t s = 0; s < max_sec; s++) {
            if (disk_read(vol->deviceId, base + (uint64_t)s * fv->bytes_per_sector, secbuf, 512) != 0) return -1;
            for (int e = 0; e < 16; e++) {
                uint8_t *de = secbuf + e * 32;
                if (de[0] == 0x00) return -1;
                if (de[0] == 0xE5) continue;
                if (de[11] == 0x0F) continue; /* LFN */
                if (de[11] & 0x08) continue; /* volume */
                if (name_eq_83((char *)de, comp, comp_len)) {
                    *out_cluster = ((uint32_t)*(uint16_t *)(de + 20) << 16) | *(uint16_t *)(de + 26);
                    *out_size = *(uint32_t *)(de + 28);
                    *out_dir = (de[11] & 0x10) != 0;
                    return 0;
                }
            }
        }
        if (is_root16) break;
        cluster = fat_read_entry(fv, vol->deviceId, vol->part_offset, cluster);
        if (cluster >= 0x0FFFFFF8) break;
    }
    return -1;
}

int fat_open(FS_VOLUME *vol, const char *path, FS_FILE *file) {
    fat_vol_t *fv = (fat_vol_t *)vol->ctx;
    uint32_t dir_cluster = fv->type == 32 ? fv->root_cluster : 0;
    const char *p = path;
    while (*p == '/' || *p == '\\') p++;
    if (!*p) return -1;
    while (*p) {
        const char *slash = p;
        while (*slash && *slash != '/' && *slash != '\\') slash++;
        size_t clen = (size_t)(slash - p);
        uint32_t c = 0, sz = 0; int is_dir = 0;
        if (fat_find(vol, dir_cluster, p, clen, &c, &sz, &is_dir) != 0) return -1;
        while (*slash == '/' || *slash == '\\') slash++;
        if (*slash == 0) {
            fat_file_t *ff = (fat_file_t *)ofw_claim(NULL, sizeof(fat_file_t), 8);
            if (!ff) { static fat_file_t sff; ff = &sff; }
            ff->fv = fv; ff->first_cluster = c; ff->size = sz;
            file->vol = vol; file->size = sz; file->pos = 0; file->first_cluster = c;
            file->cur_cluster = c; file->cluster_offset = 0; file->is_dir = (uint8_t)is_dir; file->fs_priv = ff;
            return 0;
        }
        if (!is_dir) return -1;
        dir_cluster = c;
        p = slash;
    }
    return -1;
}

int fat_read(FS_FILE *file, void *buf, uint32_t len, uint32_t *count) {
    fat_vol_t *fv = (fat_vol_t *)((FS_VOLUME *)file->vol)->ctx;
    FS_VOLUME *vol = file->vol;
    uint8_t *out = buf;
    uint32_t total = 0;
    if (file->pos >= file->size) { *count = 0; return 0; }
    if (file->pos + len > file->size) len = (uint32_t)(file->size - file->pos);
    while (len > 0) {
        uint32_t clus_bytes = fv->sectors_per_cluster * fv->bytes_per_sector;
        uint32_t in_clus = (uint32_t)(file->pos % clus_bytes);
        uint32_t can = clus_bytes - in_clus;
        if (can > len) can = len;
        uint64_t off = cluster_to_off(fv, vol->part_offset, file->cur_cluster) + in_clus;
        if (disk_read(vol->deviceId, off, out, can) != 0) break;
        file->pos += can; out += can; total += can; len -= can;
        if (len > 0 && (file->pos % clus_bytes) == 0) {
            file->cur_cluster = fat_read_entry(fv, vol->deviceId, vol->part_offset, file->cur_cluster);
            if (file->cur_cluster >= 0x0FFFFFF8) break;
        }
    }
    *count = total;
    return 0;
}

int fat_seek(FS_FILE *file, uint64_t pos) {
    fat_vol_t *fv = (fat_vol_t *)((FS_VOLUME *)file->vol)->ctx;
    FS_VOLUME *vol = file->vol;
    if (pos > file->size) pos = file->size;
    uint32_t clus_bytes = fv->sectors_per_cluster * fv->bytes_per_sector;
    uint32_t target = (uint32_t)(pos / clus_bytes);
    uint32_t c = file->first_cluster;
    for (uint32_t i = 0; i < target; i++) {
        c = fat_read_entry(fv, vol->deviceId, vol->part_offset, c);
        if (c >= 0x0FFFFFF8) break;
    }
    file->cur_cluster = c;
    file->pos = pos;
    return 0;
}
