section .text
use64

; FW 6.51 kernel entry points, as offsets from the kernel base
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

KERNEL_JUMP printf, 0x122ed0
KERNEL_JUMP if_alloc, 0x3a6140
KERNEL_JUMP if_initname, 0x3ab420
KERNEL_JUMP if_attach, 0x3a69d0
KERNEL_JUMP m_pullup, 0x2ac400
KERNEL_JUMP m_freem, 0x2aa4f0
KERNEL_JUMP m_length, 0x2ad3a0
KERNEL_JUMP m_uiotombuf, 0x2ad970
KERNEL_JUMP netisr_queue, 0x488410

KERNEL_JUMP malloc, 0xd7a0
KERNEL_JUMP socreate, 0x3cf6c0
KERNEL_JUMP sosend, 0x3d13c0
KERNEL_JUMP soconnect2, 0x3d09f0
KERNEL_JUMP if_detach, 0x3a7150
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x3a6990
KERNEL_JUMP soclose, 0x3d04a0
KERNEL_JUMP free, 0xd9a0
KERNEL_JUMP make_dev_p, 0x3bd3c0
KERNEL_JUMP devfs_get_cdevpriv, 0x251d70
KERNEL_JUMP soreceive, 0x3d3040
KERNEL_JUMP devfs_set_cdevpriv, 0x251db0
KERNEL_JUMP uiomove, 0x2d26c0
KERNEL_JUMP if_down, 0x3a8c70

KERNEL_JUMP mtx_init, 0x496c30
KERNEL_JUMP mtx_destroy, 0x496ca0
KERNEL_JUMP _mtx_lock_sleep, 0x496230
KERNEL_JUMP _mtx_unlock_sleep, 0x496560
KERNEL_JUMP soshutdown, 0x3d3060
KERNEL_JUMP m_copydata, 0x2abea0
KERNEL_JUMP sopoll, 0x3d4fd0
KERNEL_JUMP copyin, 0x3c13f0
KERNEL_JUMP m_dup, 0x2abf50
KERNEL_JUMP kern_setsockopt, 0x1c7760

KERNEL_ADDR get_M_TEMP, 0x1540eb0

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

KERNEL_ADDR get_udp_usrreqs, 0x1a5dfa8

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
