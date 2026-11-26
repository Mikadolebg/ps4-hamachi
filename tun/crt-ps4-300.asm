section .text
use64

; FW 3.00 kernel entry points, as offsets from the kernel base
; (LSTAR - 0x369a30), located in the kernel binary. Not tested on a console.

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
sub rax, 0x369a30
mov [rel kernel_base], rax
jmp main

global kernel_base
kernel_base:
dq 0

KERNEL_JUMP printf, 0x19fa10
KERNEL_JUMP if_alloc, 0x2148d0
KERNEL_JUMP if_initname, 0x21a9d0
KERNEL_JUMP if_attach, 0x215390
KERNEL_JUMP m_pullup, 0x1c1100
KERNEL_JUMP m_freem, 0x1bf360
KERNEL_JUMP m_length, 0x1c20b0
KERNEL_JUMP m_uiotombuf, 0x1c2670
KERNEL_JUMP netisr_queue, 0x222840

KERNEL_JUMP malloc, 0x14fdb0
KERNEL_JUMP socreate, 0x1c82f0
KERNEL_JUMP sosend, 0x1ca130
KERNEL_JUMP soconnect2, 0x1c9500
KERNEL_JUMP if_detach, 0x215a30
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x215350
KERNEL_JUMP soclose, 0x1c9050
KERNEL_JUMP free, 0x14ff80
KERNEL_JUMP make_dev_p, 0x119650
KERNEL_JUMP devfs_get_cdevpriv, 0xd9370
KERNEL_JUMP soreceive, 0x1cc0a0
KERNEL_JUMP devfs_set_cdevpriv, 0xd93b0
KERNEL_JUMP uiomove, 0x1aabf0
KERNEL_JUMP if_down, 0x217e30

KERNEL_JUMP mtx_init, 0x1541e0
KERNEL_JUMP mtx_destroy, 0x154250
KERNEL_JUMP _mtx_lock_sleep, 0x1538e0
KERNEL_JUMP _mtx_unlock_sleep, 0x153ba0
KERNEL_JUMP soshutdown, 0x1cc0c0
KERNEL_JUMP m_copydata, 0x1c0c10
KERNEL_JUMP sopoll, 0x1ce220
KERNEL_JUMP copyin, 0x3809f0
KERNEL_JUMP m_dup, 0x1c0ca0
KERNEL_JUMP kern_setsockopt, 0x1d2700

KERNEL_ADDR get_M_TEMP, 0x100f250

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

; udp_usrreqs: no kernel code locates it before 4.00; tun/main.c reads it
; from a UDP socket at load time.

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
