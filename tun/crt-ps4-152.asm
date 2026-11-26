section .text
use64

; FW 1.52 kernel entry points, as offsets from the kernel base
; (LSTAR - 0x2edd50), located in the kernel binary. Not tested on a console.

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
sub rax, 0x2edd50
mov [rel kernel_base], rax
jmp main

global kernel_base
kernel_base:
dq 0

KERNEL_JUMP printf, 0x1647f0
KERNEL_JUMP if_alloc, 0x1d2d90
KERNEL_JUMP if_initname, 0x1d8be0
KERNEL_JUMP if_attach, 0x1d3820
KERNEL_JUMP m_pullup, 0x184bd0
KERNEL_JUMP m_freem, 0x182f50
KERNEL_JUMP m_length, 0x185b30
KERNEL_JUMP m_uiotombuf, 0x1860c0
KERNEL_JUMP netisr_queue, 0x1e0440

KERNEL_JUMP malloc, 0x119440
KERNEL_JUMP socreate, 0x18b8a0
KERNEL_JUMP sosend, 0x18d470
KERNEL_JUMP soconnect2, 0x18c9f0
KERNEL_JUMP if_detach, 0x1d3e40
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x1d37e0
KERNEL_JUMP soclose, 0x18c510
KERNEL_JUMP free, 0x119530
KERNEL_JUMP make_dev_p, 0xe5420
KERNEL_JUMP devfs_get_cdevpriv, 0xa9560
KERNEL_JUMP soreceive, 0x18f190
KERNEL_JUMP devfs_set_cdevpriv, 0xa95a0
KERNEL_JUMP uiomove, 0x16f3e0
KERNEL_JUMP if_down, 0x1d6150

KERNEL_JUMP mtx_init, 0x11cff0
KERNEL_JUMP mtx_destroy, 0x11d070
KERNEL_JUMP _mtx_lock_sleep, 0x11c770
KERNEL_JUMP _mtx_unlock_sleep, 0x11c9d0
KERNEL_JUMP soshutdown, 0x18f1b0
KERNEL_JUMP m_copydata, 0x184700
KERNEL_JUMP sopoll, 0x190fb0
KERNEL_JUMP copyin, 0x301e50
KERNEL_JUMP m_dup, 0x184780
KERNEL_JUMP kern_setsockopt, 0x195420

KERNEL_ADDR get_M_TEMP, 0xe25830

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

; udp_usrreqs: no kernel code locates it before 4.00; tun/main.c reads it
; from a UDP socket at load time.

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
