OUTPUT_FORMAT(elf32-i386)
ENTRY(_start)
SECTIONS {
 . = 0;
 .text : { *(.text.start) *(.text*) }
 .rodata : { *(.rodata*) }
 .data : { *(.data*) }
 . = ALIGN(4);
 __bss_start = .;
 .bss : { *(.bss*) *(COMMON) }
 __bss_end = .;
 /DISCARD/ : { *(.eh_frame*) *(.note*) *(.comment*) }
 /* Preserve at least 7 KiB for stack and interrupt handlers. */
 ASSERT(__bss_end < 0xe400, "Not enough stack space")
}
