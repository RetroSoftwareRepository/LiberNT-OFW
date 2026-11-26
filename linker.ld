/* LiberNTOFW OF client ELF linker script */
OUTPUT_FORMAT("elf32-powerpc")
OUTPUT_ARCH(powerpc)
ENTRY(_start)

SECTIONS
{
  /* Load address chosen to be below common OF load regions but above vectors. */
  . = 0x00400000;

  .text : ALIGN(0x1000) {
    *(.text.start)
    *(.text .text.*)
  }

  .rodata : ALIGN(0x1000) {
    *(.rodata .rodata.*)
    *(.srodata .srodata.*)
  }

  .data : ALIGN(0x1000) {
    *(.data .data.*)
    *(.sdata .sdata.*)
    *(.got .got.*)
  }

  .bss : ALIGN(0x1000) {
    __bss_start = .;
    *(.sbss .sbss.*)
    *(.bss .bss.*)
    *(COMMON)
    __bss_end = .;
  }

  . = ALIGN(0x1000);
  __end = .;

  /DISCARD/ : {
    *(.comment)
    *(.note*)
    *(.eh_frame*)
  }
}
