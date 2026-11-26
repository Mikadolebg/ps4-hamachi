section .text
use64

; FW 11.00 kernel entry points, as offsets from the kernel base
; (LSTAR - 0x1c0), located in the kernel binary. Not tested on a console.

extern main

%macro KERNEL_JUMP 2
global %1
%1:
mov r11, [rel kernel_base]
lea r11, [r11+%2]
jmp r11
%endmacro

%macro KERNEL_ADDR 2
global %1
%1:
mov rax, [rel kernel_base]
add rax, %2
ret
%endmacro

global _start
_start:
mov rcx, 0xc0000082
rdmsr
shl rdx, 32
or rax, rdx
sub rax, 0x1c0
mov [rel kernel_base], rax
jmp main

global kernel_base
kernel_base:
dq 0

KERNEL_JUMP printf, 0x1dfae0
KERNEL_JUMP if_alloc, 0x1459b0
KERNEL_JUMP if_initname, 0x14ac00
KERNEL_JUMP if_attach, 0x146230
KERNEL_JUMP m_pullup, 0x26cda0
KERNEL_JUMP m_freem, 0x26af70
KERNEL_JUMP m_length, 0x26dd00
KERNEL_JUMP m_uiotombuf, 0x26e2a0
KERNEL_JUMP netisr_queue, 0x282a90

KERNEL_JUMP malloc, 0x1a4220
KERNEL_JUMP socreate, 0x263890
KERNEL_JUMP sosend, 0x2655c0
KERNEL_JUMP soconnect2, 0x264bf0
KERNEL_JUMP if_detach, 0x146990
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x1461f0
KERNEL_JUMP soclose, 0x264680
KERNEL_JUMP free, 0x1a43e0
KERNEL_JUMP make_dev_p, 0x2f7610
KERNEL_JUMP devfs_get_cdevpriv, 0x422590
KERNEL_JUMP soreceive, 0x2671b0
KERNEL_JUMP devfs_set_cdevpriv, 0x4225d0
KERNEL_JUMP uiomove, 0x2c3330
KERNEL_JUMP if_down, 0x148460

KERNEL_JUMP mtx_init, 0x10f110
KERNEL_JUMP mtx_destroy, 0x10f180
KERNEL_JUMP _mtx_lock_sleep, 0x10e730
KERNEL_JUMP _mtx_unlock_sleep, 0x10ea50
KERNEL_JUMP soshutdown, 0x2671d0
KERNEL_JUMP m_copydata, 0x26c880
KERNEL_JUMP sopoll, 0x269150
KERNEL_JUMP copyin, 0x2ddfe0
KERNEL_JUMP m_dup, 0x26c930
KERNEL_JUMP kern_setsockopt, 0x24ad0

KERNEL_ADDR get_M_TEMP, 0x15415b0

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

KERNEL_ADDR get_udp_usrreqs, 0x1528a28

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
