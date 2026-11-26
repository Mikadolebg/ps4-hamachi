section .text
use64

; FW 2.00 kernel entry points, as offsets from the kernel base
; (LSTAR - 0x33dd70), located in the kernel binary. Not tested on a console.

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
sub rax, 0x33dd70
mov [rel kernel_base], rax
jmp main

global kernel_base
kernel_base:
dq 0

KERNEL_JUMP printf, 0x183ca0
KERNEL_JUMP if_alloc, 0x1f79e0
KERNEL_JUMP if_initname, 0x1fd9a0
KERNEL_JUMP if_attach, 0x1f8490
KERNEL_JUMP m_pullup, 0x1a4fc0
KERNEL_JUMP m_freem, 0x1a32b0
KERNEL_JUMP m_length, 0x1a5f10
KERNEL_JUMP m_uiotombuf, 0x1a64d0
KERNEL_JUMP netisr_queue, 0x205420

KERNEL_JUMP malloc, 0x136ef0
KERNEL_JUMP socreate, 0x1abea0
KERNEL_JUMP sosend, 0x1adbd0
KERNEL_JUMP soconnect2, 0x1ad010
KERNEL_JUMP if_detach, 0x1f8b10
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x1f8450
KERNEL_JUMP soclose, 0x1acb10
KERNEL_JUMP free, 0x1370c0
KERNEL_JUMP make_dev_p, 0x100c10
KERNEL_JUMP devfs_get_cdevpriv, 0xc23e0
KERNEL_JUMP soreceive, 0x1afab0
KERNEL_JUMP devfs_set_cdevpriv, 0xc2420
KERNEL_JUMP uiomove, 0x18ed20
KERNEL_JUMP if_down, 0x1faeb0

KERNEL_JUMP mtx_init, 0x13af60
KERNEL_JUMP mtx_destroy, 0x13afd0
KERNEL_JUMP _mtx_lock_sleep, 0x13a6b0
KERNEL_JUMP _mtx_unlock_sleep, 0x13a910
KERNEL_JUMP soshutdown, 0x1afad0
KERNEL_JUMP m_copydata, 0x1a4af0
KERNEL_JUMP sopoll, 0x1b1b90
KERNEL_JUMP copyin, 0x353900
KERNEL_JUMP m_dup, 0x1a4b80
KERNEL_JUMP kern_setsockopt, 0x1b60b0

KERNEL_ADDR get_M_TEMP, 0xfa1bf0

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

; udp_usrreqs: no kernel code locates it before 4.00; tun/main.c reads it
; from a UDP socket at load time.

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
