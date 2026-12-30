.section .data
.global ramdisk_start, ramdisk_end
ramdisk_start:
#ifndef USE_DISK
.incbin "build/ramdisk.img"
#endif
ramdisk_end:

.section .rodata
.globl logo
logo:
.incbin "resources/logo.txt"
.byte 0
