section .text
use64

; FW 1.74 kernel entry points, as offsets from the kernel base
; (LSTAR - 0x2fc740), located in the kernel binary. Not tested on a console.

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
sub rax, 0x2fc740
mov [rel kernel_base], rax
jmp main

global kernel_base
kernel_base:
dq 0

KERNEL_JUMP printf, 0x16c240
KERNEL_JUMP if_alloc, 0x1db760
KERNEL_JUMP if_initname, 0x1e1620
KERNEL_JUMP if_attach, 0x1dc1f0
KERNEL_JUMP m_pullup, 0x18c920
KERNEL_JUMP m_freem, 0x18ac80
KERNEL_JUMP m_length, 0x18d890
KERNEL_JUMP m_uiotombuf, 0x18de20
KERNEL_JUMP netisr_queue, 0x1e8f70

KERNEL_JUMP malloc, 0x1207f0
KERNEL_JUMP socreate, 0x193890
KERNEL_JUMP sosend, 0x195450
KERNEL_JUMP soconnect2, 0x1949d0
KERNEL_JUMP if_detach, 0x1dc880
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x1dc1b0
KERNEL_JUMP soclose, 0x1944f0
KERNEL_JUMP free, 0x1209a0
KERNEL_JUMP make_dev_p, 0xec790
KERNEL_JUMP devfs_get_cdevpriv, 0xb0ff0
KERNEL_JUMP soreceive, 0x197100
KERNEL_JUMP devfs_set_cdevpriv, 0xb1030
KERNEL_JUMP uiomove, 0x176ed0
KERNEL_JUMP if_down, 0x1deb90

KERNEL_JUMP mtx_init, 0x124630
KERNEL_JUMP mtx_destroy, 0x1246a0
KERNEL_JUMP _mtx_lock_sleep, 0x123db0
KERNEL_JUMP _mtx_unlock_sleep, 0x124020
KERNEL_JUMP soshutdown, 0x197120
KERNEL_JUMP m_copydata, 0x18c450
KERNEL_JUMP sopoll, 0x198f00
KERNEL_JUMP copyin, 0x3111a0
KERNEL_JUMP m_dup, 0x18c4d0
KERNEL_JUMP kern_setsockopt, 0x19d3a0

KERNEL_ADDR get_M_TEMP, 0xf2d570

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

; udp_usrreqs: no kernel code locates it before 4.00; tun/main.c reads it
; from a UDP socket at load time.

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
