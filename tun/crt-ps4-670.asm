section .text
use64

; FW 6.70 kernel entry points, as offsets from the kernel base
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

KERNEL_JUMP printf, 0x123280
KERNEL_JUMP if_alloc, 0x3a64f0
KERNEL_JUMP if_initname, 0x3ab7d0
KERNEL_JUMP if_attach, 0x3a6d80
KERNEL_JUMP m_pullup, 0x2ac7b0
KERNEL_JUMP m_freem, 0x2aa8a0
KERNEL_JUMP m_length, 0x2ad750
KERNEL_JUMP m_uiotombuf, 0x2add20
KERNEL_JUMP netisr_queue, 0x4887c0

KERNEL_JUMP malloc, 0xd7a0
KERNEL_JUMP socreate, 0x3cfa70
KERNEL_JUMP sosend, 0x3d1770
KERNEL_JUMP soconnect2, 0x3d0da0
KERNEL_JUMP if_detach, 0x3a7500
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x3a6d40
KERNEL_JUMP soclose, 0x3d0850
KERNEL_JUMP free, 0xd9a0
KERNEL_JUMP make_dev_p, 0x3bd770
KERNEL_JUMP devfs_get_cdevpriv, 0x252120
KERNEL_JUMP soreceive, 0x3d33f0
KERNEL_JUMP devfs_set_cdevpriv, 0x252160
KERNEL_JUMP uiomove, 0x2d2a70
KERNEL_JUMP if_down, 0x3a9020

KERNEL_JUMP mtx_init, 0x496fe0
KERNEL_JUMP mtx_destroy, 0x497050
KERNEL_JUMP _mtx_lock_sleep, 0x4965e0
KERNEL_JUMP _mtx_unlock_sleep, 0x496910
KERNEL_JUMP soshutdown, 0x3d3410
KERNEL_JUMP m_copydata, 0x2ac250
KERNEL_JUMP sopoll, 0x3d5380
KERNEL_JUMP copyin, 0x3c17a0
KERNEL_JUMP m_dup, 0x2ac300
KERNEL_JUMP kern_setsockopt, 0x1c7b10

KERNEL_ADDR get_M_TEMP, 0x1540eb0

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

KERNEL_ADDR get_udp_usrreqs, 0x1a5dfa8

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
