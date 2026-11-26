#include "arc.h"
#include "arc_device.h"
#include "ofw.h"
#include "runtime.h"

ARC_SYSTEM_PARAMETER_BLOCK *ArcSystemBlock = NULL;
ARC_FIRMWARE_VECTOR ArcFwVector;
static ARC_SYSTEM_PARAMETER_BLOCK g_spb;
static ARC_IO_VECTOR g_io;
static ARC_BOOT_VECTOR g_boot;
static ARC_CONFIG_VECTOR g_cfg;

void arc_console_init(void);
void arc_memory_init(void);
void arc_config_init(void);
ARC_STATUS arc_console_read(uint32_t fileId, void *buf, uint32_t len, uint32_t *count);
ARC_STATUS arc_console_write(uint32_t fileId, const void *buf, uint32_t len, uint32_t *count);
ARC_STATUS arc_get_time(ARC_TIME_INFO *time);

static void arc_restart(void) { ofw_exit(); /* if returns, try reboot */ ofw_interpret("reset-all"); for(;;){} }
static void arc_halt(void) { kprintf("System halted. Return to OF.\n"); ofw_exit(); for(;;){} }
static void arc_powerdown(void) { ofw_interpret("power-off"); arc_halt(); }

static ARC_STATUS arc_get_read_status_wrap(uint32_t fileId) { return arc_get_read_status(fileId); }

void arc_init(void) {
    memset(&g_spb, 0, sizeof(g_spb));
    memset(&ArcFwVector, 0, sizeof(ArcFwVector));
    memset(&g_io, 0, sizeof(g_io));
    memset(&g_boot, 0, sizeof(g_boot));
    memset(&g_cfg, 0, sizeof(g_cfg));

    g_io.Open = arc_open;
    g_io.Close = arc_close;
    g_io.Read = arc_read;
    g_io.GetReadStatus = arc_get_read_status_wrap;
    g_io.Write = arc_write;
    g_io.Seek = arc_seek;
    g_io.GetFileInformation = arc_get_file_information;

    g_boot.Restart = arc_restart;
    g_boot.Halt = arc_halt;
    g_boot.PowerDown = arc_powerdown;
    g_boot.Reboot = arc_restart;

    g_cfg.GetChild = arc_get_child;
    g_cfg.GetPeer = arc_get_peer;
    g_cfg.GetParent = arc_get_parent;
    g_cfg.GetComponent = arc_get_component;

    ArcFwVector.Signature = 0x41524300; /* 'ARC\0' */
    ArcFwVector.Length = sizeof(ARC_FIRMWARE_VECTOR);
    ArcFwVector.VersionMajor = 1;
    ArcFwVector.VersionMinor = 2;
    ArcFwVector.Io = &g_io;
    ArcFwVector.Boot = &g_boot;
    ArcFwVector.Config = &g_cfg;
    ArcFwVector.Time = (void *)arc_get_time;
    ArcFwVector.Cache = (void *)arc_set_environment; /* placeholder; should be flush */

    g_spb.Signature = 0x53424500; /* 'SBE\0' common placeholder; some loaders check loosely */
    g_spb.Length = sizeof(g_spb);
    g_spb.VersionMajor = 1;
    g_spb.VersionMinor = 2;
    g_spb.FirmwareVector = &ArcFwVector;

    ArcSystemBlock = &g_spb;

    arc_console_init();
    arc_memory_init();
    arc_config_init();
    arc_set_default_environment();
}
