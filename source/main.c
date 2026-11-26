#include "ofw.h"
#include "arc.h"
#include "boot.h"
#include "usb.h"
#include "pe.h"
#include "runtime.h"

void boot_print_banner(void) {
    kprintf("\n");
    kprintf("  LiberNTOFW - Open Firmware ARC Boot for LiberNT PowerPC\n");
    kprintf("  USB HID keyboard/mouse enabled\n");
    kprintf("\n");
}

void boot_default_config(boot_config_t *cfg) {
    memset(cfg, 0, sizeof(*cfg));
    /* LiberNT PowerPC uses bootmgr.exe (OFW application) / winload.exe as OS loader.
     * osloader.exe/rosload.exe are not used by the PowerPC LiberNT boot flow. */
    strncpy(cfg->loader_path, "multi(0)disk(0)rdisk(0)partition(1)\\bootmgr.exe", sizeof(cfg->loader_path)-1);
    strncpy(cfg->system_partition, "multi(0)disk(0)rdisk(0)partition(1)", sizeof(cfg->system_partition)-1);
    strncpy(cfg->os_load_partition, "multi(0)disk(0)rdisk(0)partition(1)", sizeof(cfg->os_load_partition)-1);
    strncpy(cfg->os_load_filename, "\\LiberNT", sizeof(cfg->os_load_filename)-1);
    strncpy(cfg->load_options, "", sizeof(cfg->load_options)-1);
    cfg->verbose = 1;
}

static void snprintf_simple_env(char *out, size_t n, const char *fmt, const char *val);

static int read_line(char *buf, int max) {
    int len = 0;
    while (len < max - 1) {
        int ch = -1;
        while (ch < 0) { usb_poll(); ch = usb_hid_getchar(); if (ch < 0) {
            /* also try OF stdin */
            ofw_ihandle_t in = ofw_stdin();
            unsigned char c; int r = ofw_read(in, &c, 1); if (r == 1) ch = c;
        } }
        if (ch == '\r' || ch == '\n') { kprintf("\n"); break; }
        if (ch == '\b' || ch == 127) { if (len > 0) { len--; kprintf("\b \b"); } continue; }
        if (ch >= 32 && ch < 127) { buf[len++] = (char)ch; char c=(char)ch; ofw_write(ofw_stdout(), &c, 1); }
    }
    buf[len] = 0;
    return len;
}

int boot_menu(boot_config_t *cfg) {
    char line[256];
    for (;;) {
        kprintf("\nLiberNTOFW Boot Menu\n");
        kprintf("  1. Boot LiberNT (%s)\n", cfg->loader_path);
        kprintf("  2. Edit loader path\n");
        kprintf("  3. Edit load options\n");
        kprintf("  4. Boot from OF path (of:/...)\n");
        kprintf("  5. Exit to Open Firmware\n");
        kprintf("> ");

        read_line(line, sizeof(line));
        if (line[0] == '1' || line[0] == 0) return 1;
        if (line[0] == '2') { kprintf("Loader path: "); read_line(cfg->loader_path, sizeof(cfg->loader_path)); }
        else if (line[0] == '3') { kprintf("Load options: "); read_line(cfg->load_options, sizeof(cfg->load_options)); }
        else if (line[0] == '4') { kprintf("OF/ARC path: "); read_line(cfg->loader_path, sizeof(cfg->loader_path)); return 1; }
        else if (line[0] == '5') return 0;
    }
}

/* LiberNT OFW application handoff structures (compatible with LiberNT bootloader/ofw.h). */
#define OFW_APP_MAGIC   0x5050414FUL /* 'OFAP' */
#define OFW_APP_VERSION 1
#define PPC_STAGE0_MAGIC_VALUE 0x30475453UL

typedef struct {
    uint32_t Magic;
    uint32_t Version;
    uint32_t OfEntry;
    uint32_t BeGate;
    uint32_t Stage0Base;
    uint32_t Stage0Size;
    uint32_t ImageBase;
    uint32_t ImageSize;
    uint32_t InitrdBase;
    uint32_t InitrdSize;
    uint32_t MachineId;
    uint32_t Reserved[5];
} PPC_STAGE0_INFO_COMPAT;

typedef struct { uint32_t Base; uint32_t Size; } OFW_ALLOC_COMPAT;
typedef struct {
    uint32_t AllocationCount;
    OFW_ALLOC_COMPAT Allocations[1024];
    void *Heap;
} OFW_SHARED_STATE_COMPAT;

typedef struct {
    uint32_t Magic;
    uint32_t Version;
    PPC_STAGE0_INFO_COMPAT *Stage0;
    OFW_SHARED_STATE_COMPAT *Shared;
    void *ImageBase;
    uint32_t ImageSize;
    uint32_t BootDisk;
    uint32_t BootPartition;
    uint16_t *LoadOptions;
    uint16_t ImagePath[260];
} OFW_APP_PARAMS_COMPAT;

static void ascii_to_wide(uint16_t *dst, size_t dst_chars, const char *src) {
    size_t i = 0;
    if (!dst || dst_chars == 0) return;
    while (src && src[i] && i + 1 < dst_chars) { dst[i] = (uint8_t)src[i]; i++; }
    dst[i] = 0;
}

int boot_load_and_start(const boot_config_t *cfg) {
    arc_set_environment("SYSTEMPARTITION", cfg->system_partition);
    arc_set_environment("OSLOADER", cfg->loader_path);
    arc_set_environment("OSLOADPARTITION", cfg->os_load_partition);
    arc_set_environment("OSLOADFILENAME", cfg->os_load_filename);
    arc_set_environment("OSLOADOPTIONS", cfg->load_options);

    PE_LOAD_INFO info;
    if (pe_load_from_path(cfg->loader_path, &info) != 0) {
        kprintf("Boot failed: could not load %s\n", cfg->loader_path);
        return -1;
    }

    /* Build LiberNT OFW application parameters. LiberNT PowerPC bootmgr.exe/winload.exe
     * are OFW applications (entry OfwEntry) that expect OFW_APPLICATION_PARAMETERS*. */
    static PPC_STAGE0_INFO_COMPAT stage0;
    static OFW_SHARED_STATE_COMPAT shared;
    static OFW_APP_PARAMS_COMPAT params;
    static uint16_t wLoadOptions[256];
    static uint16_t wImagePath[260];
    memset(&stage0, 0, sizeof(stage0));
    memset(&shared, 0, sizeof(shared));
    memset(&params, 0, sizeof(params));
    stage0.Magic = PPC_STAGE0_MAGIC_VALUE;
    stage0.Version = 1;
    stage0.OfEntry = (uint32_t)(uintptr_t)ofw_get_entry();

    ascii_to_wide(wLoadOptions, 256, cfg->load_options);
    ascii_to_wide(wImagePath, 260, cfg->loader_path);

    params.Magic = OFW_APP_MAGIC;
    params.Version = OFW_APP_VERSION;
    params.Stage0 = &stage0;
    params.Shared = &shared;
    params.ImageBase = (void *)(uintptr_t)info.image_base;
    params.ImageSize = info.image_size;
    params.BootDisk = 0;
    params.BootPartition = 1;
    params.LoadOptions = wLoadOptions[0] ? wLoadOptions : NULL;
    for (int i = 0; i < 260 && wImagePath[i]; i++) params.ImagePath[i] = wImagePath[i];

    kprintf("Transferring control to loader at 0x%x...\n", info.entry_point);
    __asm__ volatile("sync; isync" ::: "memory");

    /* Call as LiberNT OFW application: void OfwEntry(PVOID Argument). */
    void (*ofw_entry)(void *) = (void (*)(void *))(uintptr_t)info.entry_point;
    ofw_entry(&params);

    /* Fallback: if it returned, try ARC-style argc/argv/envp handoff. */
    kprintf("OFW app returned; trying ARC-style handoff...\n");
    static char *argv[8];
    static char *envp[16];
    static char arg0[256], arg1[256], arg2[256], arg3[256], arg4[256];
    strncpy(arg0, cfg->loader_path, sizeof(arg0)-1);
    snprintf_simple_env(arg1, sizeof(arg1), "OSLOADPARTITION=%s", cfg->os_load_partition);
    snprintf_simple_env(arg2, sizeof(arg2), "OSLOADFILENAME=%s", cfg->os_load_filename);
    snprintf_simple_env(arg3, sizeof(arg3), "OSLOADOPTIONS=%s", cfg->load_options);
    snprintf_simple_env(arg4, sizeof(arg4), "SYSTEMPARTITION=%s", cfg->system_partition);
    argv[0]=arg0; argv[1]=arg1; argv[2]=arg2; argv[3]=arg3; argv[4]=arg4; argv[5]=NULL;
    envp[0]=arg1; envp[1]=arg2; envp[2]=arg3; envp[3]=arg4; envp[4]=NULL;
    pe_entry_t entry = (pe_entry_t)(uintptr_t)info.entry_point;
    entry(5, argv, envp);
    return 0;
}

static void snprintf_simple_env(char *out, size_t n, const char *fmt, const char *val) {
    size_t i = 0;
    while (*fmt && i + 1 < n) {
        if (*fmt == '%' && fmt[1] == 's') { fmt += 2; while (*val && i + 1 < n) out[i++] = *val++; }
        else out[i++] = *fmt++;
    }
    out[i] = 0;
}

void libernt_main(void) {
    ofw_init(ofw_get_entry());
    boot_print_banner();

    arc_init();
    usb_init();

    boot_config_t cfg;
    boot_default_config(&cfg);

    /* Apply OF boot args if present */
    ofw_phandle_t chosen = ofw_chosen();
    char bootargs[256] = {0};
    if (chosen && ofw_getprop(chosen, "bootargs", bootargs, sizeof(bootargs)-1) > 0) {
        if (bootargs[0]) strncpy(cfg.loader_path, bootargs, sizeof(cfg.loader_path)-1);
    }

    while (boot_menu(&cfg)) {
        if (boot_load_and_start(&cfg) == 0) break;
        kprintf("Returning to menu...\n");
    }

    kprintf("Exiting to Open Firmware.\n");
    ofw_exit();
}
