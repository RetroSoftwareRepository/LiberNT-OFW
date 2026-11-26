#ifndef LIBERNT_OFW_OFW_H
#define LIBERNT_OFW_OFW_H

#include <stdint.h>
#include <stddef.h>

typedef uint32_t ofw_cell_t;
typedef uint32_t ofw_phandle_t;
typedef uint32_t ofw_ihandle_t;

/* Open Firmware client services argument structure. */
typedef struct {
    const char *service;
    ofw_cell_t nargs;
    ofw_cell_t nret;
    ofw_cell_t cells[12];
} ofw_args_t;

typedef int (*ofw_entry_t)(void *args);

void ofw_init(ofw_entry_t entry);
ofw_entry_t ofw_get_entry(void);
int ofw_call(const char *service, int nargs, int nret, ofw_cell_t *cells);

ofw_phandle_t ofw_finddevice(const char *name);
ofw_ihandle_t ofw_open(const char *name);
void ofw_close(ofw_ihandle_t ih);
int ofw_read(ofw_ihandle_t ih, void *buf, size_t len);
int ofw_write(ofw_ihandle_t ih, const void *buf, size_t len);
int ofw_seek(ofw_ihandle_t ih, uint64_t pos);

int ofw_getprop(ofw_phandle_t ph, const char *name, void *buf, size_t len);
int ofw_getproplen(ofw_phandle_t ph, const char *name);
int ofw_package_to_path(ofw_phandle_t ph, char *buf, size_t len);
ofw_phandle_t ofw_instance_to_package(ofw_ihandle_t ih);

void *ofw_claim(void *virt, size_t size, unsigned align);
void ofw_release(void *virt, size_t size);
int ofw_interpret(const char *cmd);

ofw_ihandle_t ofw_stdin(void);
ofw_ihandle_t ofw_stdout(void);
ofw_phandle_t ofw_chosen(void);

void ofw_exit(void);
uint32_t ofw_milliseconds(void);

#endif /* LIBERNT_OFW_OFW_H */
