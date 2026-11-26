section .text
use64

; FW 5.03 kernel entry points, as offsets from the kernel base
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

KERNEL_JUMP printf, 0x436000
KERNEL_JUMP if_alloc, 0x206150
KERNEL_JUMP if_initname, 0x20b3e0
KERNEL_JUMP if_attach, 0x2069c0
KERNEL_JUMP m_pullup, 0xca100
KERNEL_JUMP m_freem, 0xc8280
KERNEL_JUMP m_length, 0xcb0b0
KERNEL_JUMP m_uiotombuf, 0xcb660
KERNEL_JUMP netisr_queue, 0x9e9a0

KERNEL_JUMP malloc, 0x10e250
KERNEL_JUMP socreate, 0x162840
KERNEL_JUMP sosend, 0x164490
KERNEL_JUMP soconnect2, 0x163ac0
KERNEL_JUMP if_detach, 0x2070d0
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x206980
KERNEL_JUMP soclose, 0x163570
KERNEL_JUMP free, 0x10e460
KERNEL_JUMP make_dev_p, 0x1b9810
KERNEL_JUMP devfs_get_cdevpriv, 0xb0590
KERNEL_JUMP soreceive, 0x1660f0
KERNEL_JUMP devfs_set_cdevpriv, 0xb05d0
KERNEL_JUMP uiomove, 0x2a7d20
KERNEL_JUMP if_down, 0x208be0

KERNEL_JUMP mtx_init, 0x402740
KERNEL_JUMP mtx_destroy, 0x4027b0
KERNEL_JUMP _mtx_lock_sleep, 0x401d30
KERNEL_JUMP _mtx_unlock_sleep, 0x402060
KERNEL_JUMP soshutdown, 0x166110
KERNEL_JUMP m_copydata, 0xc9bd0
KERNEL_JUMP sopoll, 0x1680d0
KERNEL_JUMP copyin, 0x1ea710
KERNEL_JUMP m_dup, 0xc9c50
KERNEL_JUMP kern_setsockopt, 0x31b740

KERNEL_ADDR get_M_TEMP, 0x14b4110

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

KERNEL_ADDR get_udp_usrreqs, 0x19c2798

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
