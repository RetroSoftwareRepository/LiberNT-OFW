#include "fs.h"
#include "ofw.h"
#include "runtime.h"

/* Minimal ISO9660 reader (Rock Ridge not required, plain ISO level 1/2). */

static int disk_read(uint32_t disk_id, uint64_t off, void *buf, uint32_t len) {
    ofw_ihandle_t ih = (ofw_ihandle_t)(uintptr_t)disk_id;
    if (ofw_seek(ih, off) < 0) return -1;
    int r = ofw_read(ih, buf, len);
    return r == (int)len ? 0 : -1;
}

int iso_mount(uint32_t disk_id, uint64_t part_off, uint64_t part_size, FS_VOLUME *vol) {
    (void)part_size;
    uint8_t vd[2048];
    /* Primary Volume Descriptor at LBA 16 */
    if (disk_read(disk_id, part_off + 16ULL * 2048, vd, 2048) != 0) return -1;
    if (memcmp(vd + 1, "CD001", 5) != 0) return -1;
    if (vd[0] != 1) return -1; /* PVD */
    /* Root directory record at offset 156 in PVD */
    uint8_t *rr = vd + 156;
    uint32_t extent = *(uint32_t *)(rr + 2);
    uint32_t size = *(uint32_t *)(rr + 10);
    vol->type = 2;
    vol->deviceId = disk_id;
    vol->part_offset = part_off;
    vol->part_size = part_size;
    /* stash root extent in ctx as a small alloc */
    uint32_t *ctx = (uint32_t *)ofw_claim(NULL, 8, 4);
    if (!ctx) { static uint32_t sctx[2]; ctx = sctx; }
    ctx[0] = extent; ctx[1] = size;
    vol->ctx = ctx;
    return 0;
}

static int iso_name_eq(const char *name, uint8_t namelen, const char *comp, size_t comp_len) {
    /* ISO names may have ";1" version */
    size_t nlen = namelen;
    for (size_t i = 0; i < namelen; i++) if (name[i] == ';') { nlen = i; break; }
    if (nlen > 0 && name[nlen - 1] == '.') nlen--;
    if (nlen != comp_len) return 0;
    for (size_t i = 0; i < comp_len; i++) {
        char a = name[i]; char b = comp[i];
        if (a >= 'A' && a <= 'Z') a += 32;
        if (b >= 'A' && b <= 'Z') b += 32;
        if (a != b) return 0;
    }
    return 1;
}

static int iso_find_in_dir(FS_VOLUME *vol, uint32_t extent, uint32_t size, const char *comp, size_t comp_len,
                           uint32_t *out_extent, uint32_t *out_size, int *out_dir) {
    uint8_t buf[2048];
    uint32_t pos = 0;
    while (pos < size) {
        uint32_t lba = extent + (pos / 2048);
        if (disk_read(vol->deviceId, vol->part_offset + (uint64_t)lba * 2048, buf, 2048) != 0) return -1;
        uint32_t off = pos % 2048;
        while (off < 2048 && pos < size) {
            uint8_t reclen = buf[off];
            if (reclen == 0) { pos = (pos / 2048 + 1) * 2048; break; }
            uint8_t *r = buf + off;
            uint8_t namelen = r[32];
            uint32_t rext = *(uint32_t *)(r + 2);
            uint32_t rsz = *(uint32_t *)(r + 10);
            uint8_t flags = r[25];
            if (namelen > 1 || (namelen == 1 && r[33] > 1)) {
                if (iso_name_eq((char *)(r + 33), namelen, comp, comp_len)) {
                    *out_extent = rext; *out_size = rsz; *out_dir = (flags & 2) != 0; return 0;
                }
            }
            off += reclen; pos += reclen;
        }
    }
    return -1;
}

int iso_open(FS_VOLUME *vol, const char *path, FS_FILE *file) {
    uint32_t *ctx = (uint32_t *)vol->ctx;
    uint32_t dir_extent = ctx[0], dir_size = ctx[1];
    const char *p = path;
    while (*p == '/' || *p == '\\') p++;
    while (*p) {
        const char *slash = p;
        while (*slash && *slash != '/' && *slash != '\\') slash++;
        size_t clen = (size_t)(slash - p);
        uint32_t e = 0, sz = 0; int is_dir = 0;
        if (iso_find_in_dir(vol, dir_extent, dir_size, p, clen, &e, &sz, &is_dir) != 0) return -1;
        while (*slash == '/' || *slash == '\\') slash++;
        if (!*slash) {
            file->vol = vol; file->size = sz; file->pos = 0;
            file->extent_lba = e; file->extent_len = sz; file->is_dir = (uint8_t)is_dir;
            return 0;
        }
        if (!is_dir) return -1;
        dir_extent = e; dir_size = sz; p = slash;
    }
    return -1;
}

int iso_read(FS_FILE *file, void *buf, uint32_t len, uint32_t *count) {
    FS_VOLUME *vol = file->vol;
    uint8_t *out = buf; uint32_t total = 0;
    if (file->pos >= file->size) { *count = 0; return 0; }
    if (file->pos + len > file->size) len = (uint32_t)(file->size - file->pos);
    uint8_t sec[2048];
    while (len > 0) {
        uint32_t lba = file->extent_lba + (uint32_t)(file->pos / 2048);
        uint32_t insec = (uint32_t)(file->pos % 2048);
        uint32_t can = 2048 - insec; if (can > len) can = len;
        if (disk_read(vol->deviceId, vol->part_offset + (uint64_t)lba * 2048, sec, 2048) != 0) break;
        memcpy(out, sec + insec, can);
        out += can; file->pos += can; total += can; len -= can;
    }
    *count = total;
    return 0;
}

int iso_seek(FS_FILE *file, uint64_t pos) {
    if (pos > file->size) pos = file->size;
    file->pos = pos;
    return 0;
}
