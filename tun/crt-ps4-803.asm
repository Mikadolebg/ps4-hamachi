section .text
use64

; FW 8.03 kernel entry points, as offsets from the kernel base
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

KERNEL_JUMP printf, 0x430ae0
KERNEL_JUMP if_alloc, 0x68190
KERNEL_JUMP if_initname, 0x6d390
KERNEL_JUMP if_attach, 0x68a10
KERNEL_JUMP m_pullup, 0x269f10
KERNEL_JUMP m_freem, 0x2680e0
KERNEL_JUMP m_length, 0x26ae70
KERNEL_JUMP m_uiotombuf, 0x26b410
KERNEL_JUMP netisr_queue, 0x2ed4b0

KERNEL_JUMP malloc, 0x46f7f0
KERNEL_JUMP socreate, 0x2348f0
KERNEL_JUMP sosend, 0x236620
KERNEL_JUMP soconnect2, 0x235c50
KERNEL_JUMP if_detach, 0x69170
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x689d0
KERNEL_JUMP soclose, 0x2356e0
KERNEL_JUMP free, 0x46f9b0
KERNEL_JUMP make_dev_p, 0x3d3440
KERNEL_JUMP devfs_get_cdevpriv, 0x3d9dd0
KERNEL_JUMP soreceive, 0x238210
KERNEL_JUMP devfs_set_cdevpriv, 0x3d9e10
KERNEL_JUMP uiomove, 0x12f420
KERNEL_JUMP if_down, 0x6abf0

KERNEL_JUMP mtx_init, 0x2984a0
KERNEL_JUMP mtx_destroy, 0x298510
KERNEL_JUMP _mtx_lock_sleep, 0x297a90
KERNEL_JUMP _mtx_unlock_sleep, 0x297db0
KERNEL_JUMP soshutdown, 0x238230
KERNEL_JUMP m_copydata, 0x2699f0
KERNEL_JUMP sopoll, 0x23a1e0
KERNEL_JUMP copyin, 0x25e3b0
KERNEL_JUMP m_dup, 0x269aa0
KERNEL_JUMP kern_setsockopt, 0x2cb210

KERNEL_ADDR get_M_TEMP, 0x1a77e10

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

KERNEL_ADDR get_udp_usrreqs, 0x151df58

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
