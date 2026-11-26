# LiberNTOFW

An Open Firmware boot program for PowerPC systems, inspired by the architecture of [arcfw](https://github.com/Wack0/maciNTosh), intended to boot the PowerPC version of [LiberNT](https://github.com/LiberNT/LiberNT).

It runs as an Open Firmware (IEEE 1275) client ELF, provides an ARC-compatible firmware environment for NT-family loaders, and includes USB HID boot input support (keyboard and mouse) so LiberNT can be installed and booted on systems without ADB keyboards.

## Status

This is a source-complete foundation/implementation scaffold with the core boot and USB input paths implemented. It is designed to be built with a `powerpc-eabi` cross toolchain (devkitPPC or equivalent) and run on Open Firmware PowerPC machines.

**Not yet production-hardened:** real-hardware testing, platform-specific quirks, full ARC environment NVRAM persistence, and exhaustive NT loader compatibility validation are still required.

## What it provides

- **Open Firmware client interface** - OF client entry, property/memory/device helpers, boot argument capture.
- **ARC firmware vector** - `SYSTEM_PARAMETER_BLOCK`/vendor vectors, restart/power/halt stubs, memory descriptors, configuration tree, time, environment variables.
- **ARC I/O** - device path parsing for `multi(...)/disk(...)/partition(...)/file` style paths, raw partition/file access, console I/O.
- **Filesystem support** - FAT12/16/32 and ISO9660 read support for loading boot files from system partitions and install media.
- **PE/COFF loader** - loads PowerPC PE images (NT osloader/setupldr-style) into memory, applies relocations, and transfers control with ARC vectors.
- **USB input peripherals** - OHCI host controller initialization, USB enumeration, HID boot protocol keyboard and mouse support, integrated into ARC console input (`GetReadStatus`/`Read`/`GetKey`).
- **Boot menu** - simple ARC-style menu for selecting boot device/path, editing boot options, and dropping to OF.

## Target / assumptions

LiberNT PowerPC currently describes an "Open Firmware loader" in its release notes. This project targets the ARC boot contract commonly used by PowerPC NT loaders:

- LiberNT PowerPC boot applications are PowerPC PE/COFF OFW images (e.g. `bootmgr.exe`, `\reactos\system32\winload.exe`). `osloader.exe`/`rosload.exe` are not used by the PowerPC LiberNT boot flow.
- LiberNTOFW loads the PE image and starts it with LiberNT's OFW application handoff (`OFW_APPLICATION_PARAMETERS*`, magic `OFAP`), then falls back to an ARC-style `(argc, argv, envp)` handoff if the OFW app returns.
- Console-in can be satisfied by firmware keyboard services; this project provides USB HID keyboard input through that path.

If LiberNT's loader expects a different handoff, adapt `source/main.c` and `source/pe_loader.c`.

## Layout

```
LiberNTOFW/
  Makefile
  linker.ld
  include/
    arc.h          # ARC types, system parameter block, firmware vectors
    arc_device.h   # ARC device/file handle structures
    boot.h         # Boot/menu/config interfaces
    fs.h           # FAT/ISO9660 interfaces
    ofw.h          # Open Firmware client interface
    pe.h           # PE loader interfaces
    runtime.h      # MMIO/endian helpers, libc shims
    usb.h          # USB core/HID/OHCI interfaces
  source/
    crt0.S         # OF entry, stack, BSS, call C main
    runtime.c      # Minimal libc/runtime helpers
    ofw.c          # OF client wrappers
    arc.c          # ARC vector table and core services
    arc_memory.c   # Memory descriptors / allocation
    arc_config.c   # ARC component/config tree
    arc_env.c      # Environment variables
    arc_device.c   # ARC file handle/path helpers
    arc_io.c       # Open/Read/Write/Seek/Close
    arc_console.c  # Console display/input, USB keyboard integration
    arc_time.c     # Time services
    fs.c           # Filesystem dispatch
    fs_fat.c       # FAT reader
    fs_iso9660.c   # ISO9660 reader
    pe_loader.c    # PowerPC PE/COFF loader
    usb_core.c     # USB enumeration and control transfers
    usb_ohci.c     # OHCI host controller driver
    usb_hid.c      # HID boot keyboard/mouse
    main.c         # Boot menu and loader handoff
```

## Building

Prerequisites:

- `powerpc-eabi-gcc`, `binutils`, `make` (devkitPPC works).
- Optionally a little-endian libgcc/runtime as required by your toolchain configuration.

Build:

```sh
cd LiberNTOFW
make
```

Output:

- `libernt-ofw.elf` - Open Firmware-loadable ELF.

## Running

From Open Firmware:

```text
boot hd:,\libernt-ofw.elf
```

Or load via network/TFTP depending on your platform. The program presents a boot menu; default paths can be edited in `source/main.c` or supplied through OF boot arguments.

Typical LiberNT boot flow:

1. OF loads `libernt-ofw.elf`.
2. LiberNTOFW initializes ARC services and USB HID.
3. User selects boot partition/file (e.g. `multi(0)disk(0)rdisk(0)partition(1)\osloader.exe`).
4. LiberNTOFW loads the PE loader and jumps to it with ARC vectors.

## USB input notes

- Implements USB HID **boot protocol** keyboard and mouse.
- OHCI is the primary HCD. Many Apple PowerMac/NewWorld/OldWorld PCI systems expose OHCI.
- UHCI/EHCI are not implemented in this initial version; add HCD modules under `source/usb_*.c` implementing `usb_hcd_ops_t`.
- The firmware polls USB during ARC console read/status calls; this matches the polling model expected by early NT loaders.

## Compatibility notes

- **Endian model**: classic PowerPC NT4 used a little-endian execution mode (`MSR[LE]`) with firmware/loader conventions handled by arcfw. This implementation currently runs as a normal big-endian Open Firmware client and loads PE images as-is. If the LiberNT PowerPC loader/kernel expects NT4-style LE execution, add MSR_LE trampoline/exception-vector handling and LE-aware MMIO/structure annotations (see `arcfw/runtime.h` in maciNTosh for the established pattern).
- **ARC paths**: device path resolution is intentionally minimal. Real deployments should map ARC `multi()/disk()/rdisk()/partition()` paths to Open Firmware device aliases and partition maps from the device tree.
- **OHCI discovery**: OHCI is probed via a small set of OF paths; production code should scan the PCI device tree for class `0x0c0310`, map BARs via `assigned-addresses`, and handle cache/DMA coherency.
- **USB**: HID boot protocol only (keyboard/mouse). No UHCI/EHCI/XHCI, no USB hubs, no composite quirks beyond simple config parsing.
- **Filesystem**: FAT12/16/32 and basic ISO9660 read support; enough for boot files, not a full filesystem implementation.
- **LiberNT ABI**: verify the expected loader filename, argument/environment format, and firmware handoff against the exact LiberNT PowerPC build you are booting. The default menu path is `osloader.exe`, but LiberNT may provide a different loader name.

## Safety

- The program takes over the machine like any OF client bootloader. Test in emulators or disposable hardware first.

## License

This repository code is original work authored for this workspace unless otherwise noted. It is inspired by public descriptions/architecture of arcfw/maciNTosh, but does not copy maciNTosh source. If you integrate third-party code (e.g. lib9660, Petit FatFs, OpenBIOS USB fragments), preserve their licenses and attribution.