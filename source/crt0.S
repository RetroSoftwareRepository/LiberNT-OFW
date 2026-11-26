/* LiberNTOFW Open Firmware entry point */
    .section .text.start, "ax"
    .globl _start
    .extern libernt_main
    .extern __bss_start
    .extern __bss_end

_start:
    /* Save OF client interface entry (r5 on OF entry, sometimes r5/r3 varies;
     * IEEE 1275: r5 = client interface handler). */
    lis     %r9, ofw_entry_ptr@ha
    stw     %r5, ofw_entry_ptr@l(%r9)

    /* Set up stack in our own .bss-adjacent area. */
    lis     %r1, boot_stack_top@ha
    addi    %r1, %r1, boot_stack_top@l
    clrrwi  %r1, %r1, 4      /* 16-byte align */
    li      %r0, 0
    stwu    %r0, -16(%r1)    /* initial back chain */

    /* Clear BSS */
    lis     %r3, __bss_start@ha
    addi    %r3, %r3, __bss_start@l
    lis     %r4, __bss_end@ha
    addi    %r4, %r4, __bss_end@l
    li      %r5, 0
1:
    cmplw   %r3, %r4
    bge     2f
    stw     %r5, 0(%r3)
    addi    %r3, %r3, 4
    b       1b
2:
    bl      libernt_main

    /* If main returns, return to OF. */
    lwz     %r0, 20(%r1)
    addi    %r1, %r1, 16
    blr

    .section .bss
    .align 4
    .globl ofw_entry_ptr
ofw_entry_ptr:
    .space 4

    .align 16
    .globl boot_stack
boot_stack:
    .space 65536
boot_stack_top:
