#include "arc.h"
#include "ofw.h"
#include "runtime.h"

#define MAX_ARC_MEM_DESC 64

static ARC_MEMORY_DESCRIPTOR g_desc[MAX_ARC_MEM_DESC];
static int g_desc_count = 0;

static void add_desc(ARC_MEMORY_TYPE type, uint32_t base_page, uint32_t page_count) {
    if (g_desc_count >= MAX_ARC_MEM_DESC || page_count == 0) return;
    g_desc[g_desc_count].Type = type;
    g_desc[g_desc_count].BasePage = base_page;
    g_desc[g_desc_count].PageCount = page_count;
    g_desc_count++;
}

void arc_memory_init(void) {
    g_desc_count = 0;
    /* Query OF memory. Use /memory "available" and "reg" properties. */
    ofw_phandle_t mem = ofw_finddevice("/memory");
    uint32_t avail[64];
    int len = ofw_getprop(mem, "available", avail, sizeof(avail));
    if (len > 0) {
        int cells = len / (int)sizeof(uint32_t);
        /* Pairs: (base, size) in 32-bit cells on 32-bit PPC OF */
        for (int i = 0; i + 1 < cells; i += 2) {
            uint32_t base = avail[i];
            uint32_t size = avail[i + 1];
            add_desc(ArcFreeMemory, base >> 12, size >> 12);
        }
    } else {
        /* Fallback: report a conservative range */
        add_desc(ArcFreeMemory, 0x01000, 0x1F000); /* 16MB-... placeholder */
    }

    /* Mark our own loaded image as LoadedProgram - approximate */
    extern char __end[];
    uint32_t end_page = (ALIGN_UP((uint32_t)(uintptr_t)__end, 0x1000)) >> 12;
    add_desc(ArcLoadedProgram, 0x00400, end_page - 0x00400);

    /* Firmware permanent: low memory/reserved */
    add_desc(ArcFirmwarePermanent, 0x00000, 0x00400);
}

ARC_MEMORY_DESCRIPTOR *arc_get_memory_descriptor(ARC_MEMORY_DESCRIPTOR *desc) {
    if (desc == NULL) {
        return g_desc_count > 0 ? &g_desc[0] : NULL;
    }
    int idx = (int)(desc - g_desc);
    if (idx < 0 || idx >= g_desc_count - 1) return NULL;
    return &g_desc[idx + 1];
}
