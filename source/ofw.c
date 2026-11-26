#include "ofw.h"
#include "runtime.h"

extern ofw_entry_t ofw_entry_ptr;

static ofw_ihandle_t g_stdin = 0;
static ofw_ihandle_t g_stdout = 0;
static ofw_phandle_t g_chosen = 0;

ofw_entry_t ofw_get_entry(void) { return ofw_entry_ptr; }

int ofw_call(const char *service, int nargs, int nret, ofw_cell_t *cells) {
    ofw_args_t args;
    memset(&args, 0, sizeof(args));
    args.service = service;
    args.nargs = (ofw_cell_t)nargs;
    args.nret = (ofw_cell_t)nret;
    for (int i = 0; i < nargs + nret && i < 12; i++) args.cells[i] = cells ? cells[i] : 0;
    int rc = ofw_entry_ptr(&args);
    if (cells) {
        for (int i = 0; i < nargs + nret && i < 12; i++) cells[i] = args.cells[i];
    }
    if (rc != 0) return -1;
    if (nret > 0 && cells && (int32_t)cells[nargs] == -1) return -1;
    return 0;
}

void ofw_init(ofw_entry_t entry) {
    (void)entry;
    g_chosen = ofw_finddevice("/chosen");
    ofw_cell_t buf[2] = {0};
    if (g_chosen && ofw_getprop(g_chosen, "stdin", buf, sizeof(buf)) > 0) g_stdin = (ofw_ihandle_t)buf[0];
    if (g_chosen && ofw_getprop(g_chosen, "stdout", buf, sizeof(buf)) > 0) g_stdout = (ofw_ihandle_t)buf[0];
}

ofw_phandle_t ofw_finddevice(const char *name) {
    ofw_cell_t c[3] = {0};
    c[0] = (ofw_cell_t)(uintptr_t)name;
    if (ofw_call("finddevice", 1, 1, c) < 0) return 0;
    return (ofw_phandle_t)c[1];
}

ofw_ihandle_t ofw_open(const char *name) {
    ofw_cell_t c[3] = {0};
    c[0] = (ofw_cell_t)(uintptr_t)name;
    if (ofw_call("open", 1, 1, c) < 0) return 0;
    return (ofw_ihandle_t)c[1];
}

void ofw_close(ofw_ihandle_t ih) {
    if (!ih) return;
    ofw_cell_t c[1] = { ih };
    ofw_call("close", 1, 0, c);
}

int ofw_read(ofw_ihandle_t ih, void *buf, size_t len) {
    ofw_cell_t c[4] = {0};
    c[0] = ih; c[1] = (ofw_cell_t)(uintptr_t)buf; c[2] = (ofw_cell_t)len;
    if (ofw_call("read", 3, 1, c) < 0) return -1;
    return (int)(int32_t)c[3];
}

int ofw_write(ofw_ihandle_t ih, const void *buf, size_t len) {
    ofw_cell_t c[4] = {0};
    c[0] = ih; c[1] = (ofw_cell_t)(uintptr_t)buf; c[2] = (ofw_cell_t)len;
    if (ofw_call("write", 3, 1, c) < 0) return -1;
    return (int)(int32_t)c[3];
}

int ofw_seek(ofw_ihandle_t ih, uint64_t pos) {
    ofw_cell_t c[4] = {0};
    c[0] = ih; c[1] = (ofw_cell_t)(pos >> 32); c[2] = (ofw_cell_t)(pos & 0xffffffffu);
    if (ofw_call("seek", 3, 1, c) < 0) return -1;
    return (int)c[3];
}

int ofw_getprop(ofw_phandle_t ph, const char *name, void *buf, size_t len) {
    ofw_cell_t c[5] = {0};
    c[0] = ph; c[1] = (ofw_cell_t)(uintptr_t)name; c[2] = (ofw_cell_t)(uintptr_t)buf; c[3] = (ofw_cell_t)len;
    if (ofw_call("getprop", 4, 1, c) < 0) return -1;
    return (int)(int32_t)c[4];
}

int ofw_getproplen(ofw_phandle_t ph, const char *name) {
    ofw_cell_t c[3] = {0};
    c[0] = ph; c[1] = (ofw_cell_t)(uintptr_t)name;
    if (ofw_call("getproplen", 2, 1, c) < 0) return -1;
    return (int)(int32_t)c[2];
}

int ofw_package_to_path(ofw_phandle_t ph, char *buf, size_t len) {
    ofw_cell_t c[4] = {0};
    c[0] = ph; c[1] = (ofw_cell_t)(uintptr_t)buf; c[2] = (ofw_cell_t)len;
    if (ofw_call("package-to-path", 3, 1, c) < 0) return -1;
    return (int)(int32_t)c[3];
}

ofw_phandle_t ofw_instance_to_package(ofw_ihandle_t ih) {
    ofw_cell_t c[2] = { ih, 0 };
    if (ofw_call("instance-to-package", 1, 1, c) < 0) return 0;
    return (ofw_phandle_t)c[1];
}

void *ofw_claim(void *virt, size_t size, unsigned align) {
    ofw_cell_t c[4] = {0};
    c[0] = (ofw_cell_t)(uintptr_t)virt;
    c[1] = (ofw_cell_t)size;
    c[2] = (ofw_cell_t)align;
    if (ofw_call("claim", 3, 1, c) < 0) return NULL;
    return (void *)(uintptr_t)c[3];
}

void ofw_release(void *virt, size_t size) {
    ofw_cell_t c[2] = { (ofw_cell_t)(uintptr_t)virt, (ofw_cell_t)size };
    ofw_call("release", 2, 0, c);
}

int ofw_interpret(const char *cmd) {
    ofw_cell_t c[2] = {0};
    c[0] = (ofw_cell_t)(uintptr_t)cmd;
    if (ofw_call("interpret", 1, 1, c) < 0) return -1;
    return (int)(int32_t)c[1];
}

ofw_ihandle_t ofw_stdin(void) { return g_stdin; }
ofw_ihandle_t ofw_stdout(void) { return g_stdout; }
ofw_phandle_t ofw_chosen(void) { return g_chosen; }

void ofw_exit(void) {
    ofw_call("exit", 0, 0, NULL);
}

uint32_t ofw_milliseconds(void) {
    ofw_cell_t c[1] = {0};
    if (ofw_call("milliseconds", 0, 1, c) < 0) return 0;
    return c[0];
}
