section .text
use64

; FW 2.04 kernel entry points, as offsets from the kernel base
; (LSTAR - 0x33e100), located in the kernel binary. Not tested on a console.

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
sub rax, 0x33e100
mov [rel kernel_base], rax
jmp main

global kernel_base
kernel_base:
dq 0

KERNEL_JUMP printf, 0x183f30
KERNEL_JUMP if_alloc, 0x1f7c70
KERNEL_JUMP if_initname, 0x1fdc30
KERNEL_JUMP if_attach, 0x1f8720
KERNEL_JUMP m_pullup, 0x1a5250
KERNEL_JUMP m_freem, 0x1a3540
KERNEL_JUMP m_length, 0x1a61a0
KERNEL_JUMP m_uiotombuf, 0x1a6760
KERNEL_JUMP netisr_queue, 0x2056b0

KERNEL_JUMP malloc, 0x137130
KERNEL_JUMP socreate, 0x1ac130
KERNEL_JUMP sosend, 0x1ade60
KERNEL_JUMP soconnect2, 0x1ad2a0
KERNEL_JUMP if_detach, 0x1f8da0
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x1f86e0
KERNEL_JUMP soclose, 0x1acda0
KERNEL_JUMP free, 0x137300
KERNEL_JUMP make_dev_p, 0x100e50
KERNEL_JUMP devfs_get_cdevpriv, 0xc2620
KERNEL_JUMP soreceive, 0x1afd40
KERNEL_JUMP devfs_set_cdevpriv, 0xc2660
KERNEL_JUMP uiomove, 0x18efb0
KERNEL_JUMP if_down, 0x1fb140

KERNEL_JUMP mtx_init, 0x13b1a0
KERNEL_JUMP mtx_destroy, 0x13b210
KERNEL_JUMP _mtx_lock_sleep, 0x13a8f0
KERNEL_JUMP _mtx_unlock_sleep, 0x13ab50
KERNEL_JUMP soshutdown, 0x1afd60
KERNEL_JUMP m_copydata, 0x1a4d80
KERNEL_JUMP sopoll, 0x1b1e20
KERNEL_JUMP copyin, 0x353d00
KERNEL_JUMP m_dup, 0x1a4e10
KERNEL_JUMP kern_setsockopt, 0x1b6340

KERNEL_ADDR get_M_TEMP, 0xfa1bf0

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

; udp_usrreqs: no kernel code locates it before 4.00; tun/main.c reads it
; from a UDP socket at load time.

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
