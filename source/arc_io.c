#include "arc.h"
#include "arc_device.h"
#include "fs.h"
#include "ofw.h"
#include "runtime.h"

ARC_STATUS arc_console_read(uint32_t fileId, void *buf, uint32_t len, uint32_t *count);
ARC_STATUS arc_console_write(uint32_t fileId, const void *buf, uint32_t len, uint32_t *count);
int arc_console_status(void);

static FS_VOLUME g_volumes[8];
static int g_volume_count = 0;

static int strtol_simple(const char *s) {
    int v = 0;
    while (*s >= '0' && *s <= '9') { v = v * 10 + (*s - '0'); s++; }
    return v;
}
static void snprintf_simple(char *out, size_t n, const char *fmt, const char *s) {
    size_t i = 0;
    while (*fmt && i + 1 < n) {
        if (*fmt == '%' && fmt[1] == 's') { fmt += 2; while (*s && i + 1 < n) out[i++] = *s++; }
        else out[i++] = *fmt++;
    }
    out[i] = 0;
}

static int is_console_in(const char *path) {
    return strcasecmp(path, "multi(0)keyboard(0)") == 0 ||
           strcasecmp(path, "keyboard(0)") == 0 ||
           strcasecmp(path, "CONIN$") == 0;
}
static int is_console_out(const char *path) {
    return strcasecmp(path, "multi(0)video(0)monitor(0)") == 0 ||
           strcasecmp(path, "console(0)") == 0 ||
           strcasecmp(path, "CONOUT$") == 0;
}

/* Very simple partition/device resolver. For real systems this should map ARC
 * paths to OF device paths using the OF device tree. Here we support:
 * - explicit OF paths passed as "of:/..."
 * - multi(0)disk(0)rdisk(0)partition(n) via OF aliases like hd:, cd:, etc. */
static int resolve_disk(const char *dev, char *of_path, size_t of_len, uint64_t *part_off, uint64_t *part_size) {
    *part_off = 0; *part_size = 0;
    if (!dev || !*dev) return -1;
    if (strncmp(dev, "of:", 3) == 0) {
        strncpy(of_path, dev + 3, of_len - 1); of_path[of_len - 1] = 0;
        return 0;
    }
    int part = 0;
    const char *p = strstr(dev, "partition(");
    if (p) part = strtol_simple(p + 10);

    const char *alias = "hd";
    if (strstr(dev, "cdrom") || strstr(dev, "fdisk")) alias = "cd";
    snprintf_simple(of_path, of_len, "%s:0", alias);
    (void)part;
    return 0;
}

static ARC_STATUS raw_open(const char *dev, arc_file_t *f) {
    char of_path[128];
    uint64_t poff = 0, psz = 0;
    if (resolve_disk(dev, of_path, sizeof(of_path), &poff, &psz) < 0) return ArcNotFound;

    /* Try opening OF device */
    ofw_ihandle_t ih = ofw_open(of_path);
    if (!ih) {
        /* try common aliases */
        ih = ofw_open("hd:0");
        if (!ih) ih = ofw_open("cd:0");
    }
    if (!ih) return ArcNotFound;

    f->disk_id = (uint32_t)(uintptr_t)ih; /* stash OF ihandle */
    f->offset = poff;
    f->length = psz;
    f->position = 0;
    f->type = ArcDiskDevice;
    return ArcSuccess;
}

ARC_STATUS arc_open(const char *path, ARC_OPEN_MODE mode, uint32_t *fileId) {
    (void)mode;
    if (!path || !fileId) return ArcBadArguments;

    arc_file_t *f = arc_file_alloc();
    if (!f) return ArcNoMemory;
    strncpy(f->path, path, sizeof(f->path) - 1);

    if (is_console_in(path)) {
        f->is_console_in = 1; f->type = ArcConsoleInDevice; *fileId = f->id; return ArcSuccess;
    }
    if (is_console_out(path)) {
        f->is_console_out = 1; f->type = ArcConsoleOutDevice; *fileId = f->id; return ArcSuccess;
    }

    char dev[256], file[256];
    arc_parse_device_path(path, dev, sizeof(dev), file, sizeof(file));

    ARC_STATUS st = raw_open(dev, f);
    if (st != ArcSuccess) { arc_file_free(f); return st; }

    if (file[0]) {
        /* Mount FS and open file */
        FS_VOLUME *vol = NULL;
        if (g_volume_count < (int)ARRAY_SIZE(g_volumes)) vol = &g_volumes[g_volume_count];
        if (vol && fs_mount(f->disk_id, f->offset, f->length, vol) == 0) {
            FS_FILE *ff = (FS_FILE *)ofw_claim(NULL, sizeof(FS_FILE), 8); /* simple alloc */
            if (!ff) { /* fallback static */ static FS_FILE sff; ff = &sff; }
            memset(ff, 0, sizeof(*ff));
            if (fs_open(vol, file, ff) == 0) {
                f->fs_vol = vol;
                f->fs_file = ff;
                f->is_fs_file = 1;
                f->length = ff->size;
                f->position = 0;
                g_volume_count++;
                *fileId = f->id;
                return ArcSuccess;
            }
        }
        arc_file_free(f);
        return ArcNotFound;
    }

    *fileId = f->id;
    return ArcSuccess;
}

ARC_STATUS arc_close(uint32_t fileId) {
    arc_file_t *f = arc_file_get(fileId);
    if (!f) return ArcBadArguments;
    if (f->is_fs_file && f->fs_file) fs_close((FS_FILE *)f->fs_file);
    if (f->disk_id && !f->is_console_in && !f->is_console_out) {
        ofw_close((ofw_ihandle_t)(uintptr_t)f->disk_id);
    }
    arc_file_free(f);
    return ArcSuccess;
}

ARC_STATUS arc_read(uint32_t fileId, void *buf, uint32_t len, uint32_t *count) {
    arc_file_t *f = arc_file_get(fileId);
    if (!f || !buf || !count) return ArcBadArguments;
    *count = 0;
    if (f->is_console_in) return arc_console_read(fileId, buf, len, count);
    if (f->is_fs_file && f->fs_file) {
        return fs_read((FS_FILE *)f->fs_file, buf, len, count) == 0 ? ArcSuccess : ArcIoError;
    }
    /* Raw disk read via OF */
    ofw_ihandle_t ih = (ofw_ihandle_t)(uintptr_t)f->disk_id;
    ofw_seek(ih, f->offset + f->position);
    int r = ofw_read(ih, buf, len);
    if (r < 0) return ArcIoError;
    *count = (uint32_t)r;
    f->position += *count;
    return ArcSuccess;
}

ARC_STATUS arc_write(uint32_t fileId, const void *buf, uint32_t len, uint32_t *count) {
    arc_file_t *f = arc_file_get(fileId);
    if (!f || !buf || !count) return ArcBadArguments;
    if (f->is_console_out) return arc_console_write(fileId, buf, len, count);
    ofw_ihandle_t ih = (ofw_ihandle_t)(uintptr_t)f->disk_id;
    ofw_seek(ih, f->offset + f->position);
    int r = ofw_write(ih, buf, len);
    if (r < 0) return ArcIoError;
    *count = (uint32_t)r;
    f->position += *count;
    return ArcSuccess;
}

ARC_STATUS arc_seek(uint32_t fileId, uint64_t *pos, uint32_t mode) {
    arc_file_t *f = arc_file_get(fileId);
    if (!f || !pos) return ArcBadArguments;
    uint64_t newpos = *pos;
    if (mode == 1) newpos = f->position + *pos; /* Current */
    else if (mode == 2) newpos = f->length + *pos; /* End */
    /* mode 0 = absolute */
    f->position = newpos;
    if (f->is_fs_file && f->fs_file) fs_seek((FS_FILE *)f->fs_file, newpos);
    *pos = newpos;
    return ArcSuccess;
}

ARC_STATUS arc_get_read_status(uint32_t fileId) {
    arc_file_t *f = arc_file_get(fileId);
    if (!f) return ArcBadArguments;
    if (f->is_console_in) return arc_console_status() ? ArcSuccess : ArcNotFound;
    if (f->is_fs_file && f->fs_file) {
        FS_FILE *ff = (FS_FILE *)f->fs_file;
        return ff->pos < ff->size ? ArcSuccess : ArcNotFound;
    }
    return f->position < f->length ? ArcSuccess : ArcNotFound;
}

ARC_STATUS arc_get_file_information(uint32_t fileId, ARC_FILE_INFORMATION *info) {
    arc_file_t *f = arc_file_get(fileId);
    if (!f || !info) return ArcBadArguments;
    memset(info, 0, sizeof(*info));
    info->StartingAddress = f->offset;
    info->EndingAddress = f->offset + f->length;
    info->CurrentPosition = f->position;
    info->Type = f->type;
    strncpy(info->FileName, f->path, sizeof(info->FileName) - 1);
    info->FileNameLength = (uint32_t)strlen(info->FileName);
    return ArcSuccess;
}
