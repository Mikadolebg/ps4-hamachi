section .text
use64

; FW 5.00 kernel entry points, as offsets from the kernel base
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

KERNEL_JUMP printf, 0x435c70
KERNEL_JUMP if_alloc, 0x206040
KERNEL_JUMP if_initname, 0x20b2d0
KERNEL_JUMP if_attach, 0x2068b0
KERNEL_JUMP m_pullup, 0xca180
KERNEL_JUMP m_freem, 0xc8300
KERNEL_JUMP m_length, 0xcb130
KERNEL_JUMP m_uiotombuf, 0xcb6e0
KERNEL_JUMP netisr_queue, 0x9ea20

KERNEL_JUMP malloc, 0x10e140
KERNEL_JUMP socreate, 0x162730
KERNEL_JUMP sosend, 0x164380
KERNEL_JUMP soconnect2, 0x1639b0
KERNEL_JUMP if_detach, 0x206fc0
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x206870
KERNEL_JUMP soclose, 0x163460
KERNEL_JUMP free, 0x10e350
KERNEL_JUMP make_dev_p, 0x1b9700
KERNEL_JUMP devfs_get_cdevpriv, 0xb0610
KERNEL_JUMP soreceive, 0x165fe0
KERNEL_JUMP devfs_set_cdevpriv, 0xb0650
KERNEL_JUMP uiomove, 0x2a7a50
KERNEL_JUMP if_down, 0x208ad0

KERNEL_JUMP mtx_init, 0x4023b0
KERNEL_JUMP mtx_destroy, 0x402420
KERNEL_JUMP _mtx_lock_sleep, 0x4019a0
KERNEL_JUMP _mtx_unlock_sleep, 0x401cd0
KERNEL_JUMP soshutdown, 0x166000
KERNEL_JUMP m_copydata, 0xc9c50
KERNEL_JUMP sopoll, 0x167fc0
KERNEL_JUMP copyin, 0x1ea600
KERNEL_JUMP m_dup, 0xc9cd0
KERNEL_JUMP kern_setsockopt, 0x31b3b0

KERNEL_ADDR get_M_TEMP, 0x14b4110

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

KERNEL_ADDR get_udp_usrreqs, 0x19c2798

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
