.code16gcc
.section .text.start,"ax"
.global _start
.extern main, __bss_start, __bss_end, psp
_start:
    movw %ds,%ax
    movw %cs,%dx
    movw %dx,%ds
    movw %dx,%es
    movl $0xfffc,%esp
    cld
    pushw %ax
    xorw %ax,%ax
    movw $__bss_start,%di
    movw $__bss_end,%cx
    subw %di,%cx
    rep stosb
    popw %ax
    movw %ax,psp
    call main
    movb $0x4c,%ah
    int $0x21
