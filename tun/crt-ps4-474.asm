section .text
use64

; FW 4.74 kernel entry points, as offsets from the kernel base
; (LSTAR - 0x30b7d0), located in the kernel binary. Not tested on a console.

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
sub rax, 0x30b7d0
mov [rel kernel_base], rax
jmp main

global kernel_base
kernel_base:
dq 0

KERNEL_JUMP printf, 0x17f30
KERNEL_JUMP if_alloc, 0x316f30
KERNEL_JUMP if_initname, 0x31bfe0
KERNEL_JUMP if_attach, 0x3177a0
KERNEL_JUMP m_pullup, 0x335a90
KERNEL_JUMP m_freem, 0x333c80
KERNEL_JUMP m_length, 0x336a50
KERNEL_JUMP m_uiotombuf, 0x336ff0
KERNEL_JUMP netisr_queue, 0x45e470

KERNEL_JUMP malloc, 0x3f85c0
KERNEL_JUMP socreate, 0x11f590
KERNEL_JUMP sosend, 0x1211f0
KERNEL_JUMP soconnect2, 0x120830
KERNEL_JUMP if_detach, 0x317ea0
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x317760
KERNEL_JUMP soclose, 0x1202f0
KERNEL_JUMP free, 0x3f87a0
KERNEL_JUMP make_dev_p, 0x36f3c0
KERNEL_JUMP devfs_get_cdevpriv, 0x288500
KERNEL_JUMP soreceive, 0x122ee0
KERNEL_JUMP devfs_set_cdevpriv, 0x288540
KERNEL_JUMP uiomove, 0x3f540
KERNEL_JUMP if_down, 0x319950

KERNEL_JUMP mtx_init, 0x3102c0
KERNEL_JUMP mtx_destroy, 0x310330
KERNEL_JUMP _mtx_lock_sleep, 0x30f910
KERNEL_JUMP _mtx_unlock_sleep, 0x30fc10
KERNEL_JUMP soshutdown, 0x122f00
KERNEL_JUMP m_copydata, 0x335570
KERNEL_JUMP sopoll, 0x124b80
KERNEL_JUMP copyin, 0x149f20
KERNEL_JUMP m_dup, 0x335600
KERNEL_JUMP kern_setsockopt, 0x3ee1a0

KERNEL_ADDR get_M_TEMP, 0x199bb80

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

KERNEL_ADDR get_udp_usrreqs, 0x1445948

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
