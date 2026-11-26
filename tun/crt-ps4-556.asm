section .text
use64

; FW 5.56 kernel entry points, as offsets from the kernel base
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

KERNEL_JUMP printf, 0x307df0
KERNEL_JUMP if_alloc, 0xa6260
KERNEL_JUMP if_initname, 0xab560
KERNEL_JUMP if_attach, 0xa6ac0
KERNEL_JUMP m_pullup, 0x43cf00
KERNEL_JUMP m_freem, 0x43b060
KERNEL_JUMP m_length, 0x43de90
KERNEL_JUMP m_uiotombuf, 0x43e480
KERNEL_JUMP netisr_queue, 0x1ef680

KERNEL_JUMP malloc, 0x1d9060
KERNEL_JUMP socreate, 0x3b6370
KERNEL_JUMP sosend, 0x3b8070
KERNEL_JUMP soconnect2, 0x3b76a0
KERNEL_JUMP if_detach, 0xa7240
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0xa6a80
KERNEL_JUMP soclose, 0x3b7150
KERNEL_JUMP free, 0x1d9260
KERNEL_JUMP make_dev_p, 0x2071f0
KERNEL_JUMP devfs_get_cdevpriv, 0x1eb620
KERNEL_JUMP soreceive, 0x3b9db0
KERNEL_JUMP devfs_set_cdevpriv, 0x1eb660
KERNEL_JUMP uiomove, 0x395d10
KERNEL_JUMP if_down, 0xa8d40

KERNEL_JUMP mtx_init, 0x7f30
KERNEL_JUMP mtx_destroy, 0x7fa0
KERNEL_JUMP _mtx_lock_sleep, 0x7510
KERNEL_JUMP _mtx_unlock_sleep, 0x7840
KERNEL_JUMP soshutdown, 0x3b9dd0
KERNEL_JUMP m_copydata, 0x43c9a0
KERNEL_JUMP sopoll, 0x3bbd30
KERNEL_JUMP copyin, 0x1148f0
KERNEL_JUMP m_dup, 0x43ca50
KERNEL_JUMP kern_setsockopt, 0x301ff0

KERNEL_ADDR get_M_TEMP, 0x1559070

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

KERNEL_ADDR get_udp_usrreqs, 0x1a77c58

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
