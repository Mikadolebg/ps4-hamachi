section .text
use64

; FW 3.11 kernel entry points, as offsets from the kernel base
; (LSTAR - 0x369b20), located in the kernel binary. Not tested on a console.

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
sub rax, 0x369b20
mov [rel kernel_base], rax
jmp main

global kernel_base
kernel_base:
dq 0

KERNEL_JUMP printf, 0x19fab0
KERNEL_JUMP if_alloc, 0x214970
KERNEL_JUMP if_initname, 0x21aa70
KERNEL_JUMP if_attach, 0x215430
KERNEL_JUMP m_pullup, 0x1c11a0
KERNEL_JUMP m_freem, 0x1bf400
KERNEL_JUMP m_length, 0x1c2150
KERNEL_JUMP m_uiotombuf, 0x1c2710
KERNEL_JUMP netisr_queue, 0x2228e0

KERNEL_JUMP malloc, 0x14fdf0
KERNEL_JUMP socreate, 0x1c8390
KERNEL_JUMP sosend, 0x1ca1d0
KERNEL_JUMP soconnect2, 0x1c95a0
KERNEL_JUMP if_detach, 0x215ad0
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x2153f0
KERNEL_JUMP soclose, 0x1c90f0
KERNEL_JUMP free, 0x14ffc0
KERNEL_JUMP make_dev_p, 0x119690
KERNEL_JUMP devfs_get_cdevpriv, 0xd93b0
KERNEL_JUMP soreceive, 0x1cc140
KERNEL_JUMP devfs_set_cdevpriv, 0xd93f0
KERNEL_JUMP uiomove, 0x1aac90
KERNEL_JUMP if_down, 0x217ed0

KERNEL_JUMP mtx_init, 0x154220
KERNEL_JUMP mtx_destroy, 0x154290
KERNEL_JUMP _mtx_lock_sleep, 0x153920
KERNEL_JUMP _mtx_unlock_sleep, 0x153be0
KERNEL_JUMP soshutdown, 0x1cc160
KERNEL_JUMP m_copydata, 0x1c0cb0
KERNEL_JUMP sopoll, 0x1ce2c0
KERNEL_JUMP copyin, 0x380ae0
KERNEL_JUMP m_dup, 0x1c0d40
KERNEL_JUMP kern_setsockopt, 0x1d27a0

KERNEL_ADDR get_M_TEMP, 0x100f250

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

; udp_usrreqs: no kernel code locates it before 4.00; tun/main.c reads it
; from a UDP socket at load time.

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
