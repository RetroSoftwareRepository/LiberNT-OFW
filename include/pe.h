#ifndef LIBERNT_OFW_PE_H
#define LIBERNT_OFW_PE_H

#include <stdint.h>
#include "arc.h"

typedef struct {
    uint32_t entry_point;
    uint32_t image_base;
    uint32_t image_size;
} PE_LOAD_INFO;

int pe_load(uint32_t fileId, PE_LOAD_INFO *info);
int pe_load_from_path(const char *arc_path, PE_LOAD_INFO *info);

/* Entry point for PowerPC NT loaders: void Entry(int argc, char **argv, char **envp) */
typedef void (*pe_entry_t)(int argc, char **argv, char **envp);

#endif /* LIBERNT_OFW_PE_H */
