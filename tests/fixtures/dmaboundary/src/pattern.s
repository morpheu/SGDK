/*
 * A numbered pattern that covers more than 128 KiB of ROM, so that it always
 * contains a DMA bank boundary. Every word is non-zero and differs from its
 * 16383 neighbours, which shows both misplaced and reordered words.
 */
    .section .rodata_binf
    .align 2
    .globl boundaryPattern
boundaryPattern:
    .set index, 0
    .rept 0x10040
    .word (index & 0x3FFF) | 0x4000
    .set index, index + 1
    .endr
