section .text
use64

; FW 3.15 kernel entry points, as offsets from the kernel base
; (LSTAR - 0x369c40), located in the kernel binary. Not tested on a console.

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
sub rax, 0x369c40
mov [rel kernel_base], rax
jmp main

global kernel_base
kernel_base:
dq 0

KERNEL_JUMP printf, 0x19fa50
KERNEL_JUMP if_alloc, 0x214910
KERNEL_JUMP if_initname, 0x21aa10
KERNEL_JUMP if_attach, 0x2153d0
KERNEL_JUMP m_pullup, 0x1c1140
KERNEL_JUMP m_freem, 0x1bf3a0
KERNEL_JUMP m_length, 0x1c20f0
KERNEL_JUMP m_uiotombuf, 0x1c26b0
KERNEL_JUMP netisr_queue, 0x222880

KERNEL_JUMP malloc, 0x14fd80
KERNEL_JUMP socreate, 0x1c8330
KERNEL_JUMP sosend, 0x1ca170
KERNEL_JUMP soconnect2, 0x1c9540
KERNEL_JUMP if_detach, 0x215a70
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x215390
KERNEL_JUMP soclose, 0x1c9090
KERNEL_JUMP free, 0x14ff50
KERNEL_JUMP make_dev_p, 0x119620
KERNEL_JUMP devfs_get_cdevpriv, 0xd9340
KERNEL_JUMP soreceive, 0x1cc0e0
KERNEL_JUMP devfs_set_cdevpriv, 0xd9380
KERNEL_JUMP uiomove, 0x1aac30
KERNEL_JUMP if_down, 0x217e70

KERNEL_JUMP mtx_init, 0x1541b0
KERNEL_JUMP mtx_destroy, 0x154220
KERNEL_JUMP _mtx_lock_sleep, 0x1538b0
KERNEL_JUMP _mtx_unlock_sleep, 0x153b70
KERNEL_JUMP soshutdown, 0x1cc100
KERNEL_JUMP m_copydata, 0x1c0c50
KERNEL_JUMP sopoll, 0x1ce260
KERNEL_JUMP copyin, 0x380c30
KERNEL_JUMP m_dup, 0x1c0ce0
KERNEL_JUMP kern_setsockopt, 0x1d2740

KERNEL_ADDR get_M_TEMP, 0x100f250

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

; udp_usrreqs: no kernel code locates it before 4.00; tun/main.c reads it
; from a UDP socket at load time.

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
