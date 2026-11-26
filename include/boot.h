#ifndef LIBERNT_OFW_BOOT_H
#define LIBERNT_OFW_BOOT_H

#include <stdint.h>
#include "arc.h"
#include "pe.h"

#define BOOT_MAX_PATH 256
#define BOOT_MAX_ARGS 16

typedef struct {
    char loader_path[BOOT_MAX_PATH];
    char load_options[BOOT_MAX_PATH];
    char system_partition[BOOT_MAX_PATH];
    char os_load_partition[BOOT_MAX_PATH];
    char os_load_filename[BOOT_MAX_PATH];
    int  verbose;
} boot_config_t;

void boot_default_config(boot_config_t *cfg);
int  boot_menu(boot_config_t *cfg);
int  boot_load_and_start(const boot_config_t *cfg);
void boot_print_banner(void);

#endif /* LIBERNT_OFW_BOOT_H */
