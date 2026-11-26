section .text
use64

; FW 7.01 kernel entry points, as offsets from the kernel base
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

KERNEL_JUMP printf, 0xbc730
KERNEL_JUMP if_alloc, 0x3b040
KERNEL_JUMP if_initname, 0x402c0
KERNEL_JUMP if_attach, 0x3b8d0
KERNEL_JUMP m_pullup, 0x38afe0
KERNEL_JUMP m_freem, 0x389130
KERNEL_JUMP m_length, 0x38bf90
KERNEL_JUMP m_uiotombuf, 0x38c560
KERNEL_JUMP netisr_queue, 0x29b3b0

KERNEL_JUMP malloc, 0x301840
KERNEL_JUMP socreate, 0x3c4210
KERNEL_JUMP sosend, 0x3c5f40
KERNEL_JUMP soconnect2, 0x3c5560
KERNEL_JUMP if_detach, 0x3c040
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x3b890
KERNEL_JUMP soclose, 0x3c5000
KERNEL_JUMP free, 0x301a40
KERNEL_JUMP make_dev_p, 0x4221e0
KERNEL_JUMP devfs_get_cdevpriv, 0x467d10
KERNEL_JUMP soreceive, 0x3c7b70
KERNEL_JUMP devfs_set_cdevpriv, 0x467d50
KERNEL_JUMP uiomove, 0x20e1e0
KERNEL_JUMP if_down, 0x3db20

KERNEL_JUMP mtx_init, 0xbbb10
KERNEL_JUMP mtx_destroy, 0xbbb80
KERNEL_JUMP _mtx_lock_sleep, 0xbb100
KERNEL_JUMP _mtx_unlock_sleep, 0xbb430
KERNEL_JUMP soshutdown, 0x3c7b90
KERNEL_JUMP m_copydata, 0x38aa80
KERNEL_JUMP sopoll, 0x3c9b60
KERNEL_JUMP copyin, 0x2f230
KERNEL_JUMP m_dup, 0x38ab30
KERNEL_JUMP kern_setsockopt, 0x291880

KERNEL_ADDR get_M_TEMP, 0x1a7ae50

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

KERNEL_ADDR get_udp_usrreqs, 0x1a88348

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
