section .text
use64

; FW 14.00 kernel entry points, as offsets from the kernel base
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

KERNEL_JUMP printf, 0x2e07c0
KERNEL_JUMP if_alloc, 0x18de80
KERNEL_JUMP if_initname, 0x1930d0
KERNEL_JUMP if_attach, 0x18e700
KERNEL_JUMP m_pullup, 0x4030c0
KERNEL_JUMP m_freem, 0x401290
KERNEL_JUMP m_length, 0x404020
KERNEL_JUMP m_uiotombuf, 0x4045c0
KERNEL_JUMP netisr_queue, 0x1e3f0

KERNEL_JUMP malloc, 0x9520
KERNEL_JUMP socreate, 0xff040
KERNEL_JUMP sosend, 0x100d70
KERNEL_JUMP soconnect2, 0x1003a0
KERNEL_JUMP if_detach, 0x18ee60
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x18e6c0
KERNEL_JUMP soclose, 0xffe30
KERNEL_JUMP free, 0x96e0
KERNEL_JUMP make_dev_p, 0x38b3f0
KERNEL_JUMP devfs_get_cdevpriv, 0x468f00
KERNEL_JUMP soreceive, 0x1029c0
KERNEL_JUMP devfs_set_cdevpriv, 0x468f40
KERNEL_JUMP uiomove, 0x36d110
KERNEL_JUMP if_down, 0x190930

KERNEL_JUMP mtx_init, 0x3797a0
KERNEL_JUMP mtx_destroy, 0x379810
KERNEL_JUMP _mtx_lock_sleep, 0x378dc0
KERNEL_JUMP _mtx_unlock_sleep, 0x3790e0
KERNEL_JUMP soshutdown, 0x1029e0
KERNEL_JUMP m_copydata, 0x402ba0
KERNEL_JUMP sopoll, 0x104960
KERNEL_JUMP copyin, 0x2bda40
KERNEL_JUMP m_dup, 0x402c50
KERNEL_JUMP kern_setsockopt, 0x167150

KERNEL_ADDR get_M_TEMP, 0x1520d00

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

KERNEL_ADDR get_udp_usrreqs, 0x1a6dc18

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
