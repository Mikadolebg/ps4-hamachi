section .text
use64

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

KERNEL_JUMP printf, 0x26f740
KERNEL_JUMP if_alloc, 0x2ad790
KERNEL_JUMP if_initname, 0x2b2a60
KERNEL_JUMP if_attach, 0x2ae020
KERNEL_JUMP m_pullup, 0xb4730
KERNEL_JUMP m_freem, 0xb28b0
KERNEL_JUMP m_length, 0xb5670
KERNEL_JUMP netisr_queue, 0x4777d0
KERNEL_JUMP m_devget, 0xb4ec0
KERNEL_JUMP m_uiotombuf, 0xb5c30
KERNEL_JUMP malloc, 0x1d6680
KERNEL_JUMP socreate, 0x3b950
KERNEL_JUMP sosend, 0x3d6a0
KERNEL_JUMP soconnect2, 0x3ccc0
KERNEL_JUMP if_detach, 0x2ae780

; actually if_free_type, second arg ignored
KERNEL_JUMP if_free, 0x2adfe0
KERNEL_JUMP soclose, 0x3c750
KERNEL_JUMP free, 0x1d6870
KERNEL_JUMP make_dev_p, 0x9f150
KERNEL_JUMP devfs_get_cdevpriv, 0x2bb1f0
KERNEL_JUMP soreceive, 0x3f2d0
KERNEL_JUMP devfs_set_cdevpriv, 0x2bb230
KERNEL_JUMP uiomove, 0x388690
KERNEL_JUMP if_down, 0x2b0250
KERNEL_JUMP mtx_init, 0x3105b0
KERNEL_JUMP mtx_destroy, 0x310620
KERNEL_JUMP _mtx_lock_sleep, 0x30fbb0
KERNEL_JUMP _mtx_unlock_sleep, 0x30fed0
KERNEL_JUMP soshutdown, 0x3f2f0
KERNEL_JUMP m_copydata, 0xb4210
KERNEL_JUMP sopoll, 0x412a0
KERNEL_JUMP copyin, 0x28f9f0
KERNEL_JUMP m_dup, 0xb42c0
KERNEL_JUMP kern_setsockopt, 0xd7990
KERNEL_ADDR get_M_TEMP, 0x1556da0

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

KERNEL_ADDR get_udp_usrreqs, 0x159aa48

; ...

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
