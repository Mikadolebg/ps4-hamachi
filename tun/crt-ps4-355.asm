section .text
use64

; FW 3.55 kernel entry points, as offsets from the kernel base
; (LSTAR - 0x3a1f10), located in the kernel binary. Not tested on a console.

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
sub rax, 0x3a1f10
mov [rel kernel_base], rax
jmp main

global kernel_base
kernel_base:
dq 0

KERNEL_JUMP printf, 0x1df550
KERNEL_JUMP if_alloc, 0x24ed30
KERNEL_JUMP if_initname, 0x254030
KERNEL_JUMP if_attach, 0x24f5b0
KERNEL_JUMP m_pullup, 0x200c60
KERNEL_JUMP m_freem, 0x1feeb0
KERNEL_JUMP m_length, 0x201c50
KERNEL_JUMP m_uiotombuf, 0x2021e0
KERNEL_JUMP netisr_queue, 0x25bd40

KERNEL_JUMP malloc, 0x199fe0
KERNEL_JUMP socreate, 0x207810
KERNEL_JUMP sosend, 0x209510
KERNEL_JUMP soconnect2, 0x208b10
KERNEL_JUMP if_detach, 0x24fce0
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x24f570
KERNEL_JUMP soclose, 0x2085d0
KERNEL_JUMP free, 0x19a1b0
KERNEL_JUMP make_dev_p, 0x1673b0
KERNEL_JUMP devfs_get_cdevpriv, 0x1283d0
KERNEL_JUMP soreceive, 0x20b1f0
KERNEL_JUMP devfs_set_cdevpriv, 0x128410
KERNEL_JUMP uiomove, 0x1eb480
KERNEL_JUMP if_down, 0x2517c0

KERNEL_JUMP mtx_init, 0x19df60
KERNEL_JUMP mtx_destroy, 0x19dfd0
KERNEL_JUMP _mtx_lock_sleep, 0x19d5d0
KERNEL_JUMP _mtx_unlock_sleep, 0x19d8e0
KERNEL_JUMP soshutdown, 0x20b210
KERNEL_JUMP m_copydata, 0x200740
KERNEL_JUMP sopoll, 0x20cf60
KERNEL_JUMP copyin, 0x3b96e0
KERNEL_JUMP m_dup, 0x2007d0
KERNEL_JUMP kern_setsockopt, 0x210f20

KERNEL_ADDR get_M_TEMP, 0x1826160

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

; udp_usrreqs: no kernel code locates it before 4.00; tun/main.c reads it
; from a UDP socket at load time.

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
