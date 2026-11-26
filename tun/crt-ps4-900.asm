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

KERNEL_JUMP printf, 0xb7a30
KERNEL_JUMP if_alloc, 0x20f210
KERNEL_JUMP if_initname, 0x214410
KERNEL_JUMP if_attach, 0x20fa90
KERNEL_JUMP m_pullup, 0x260130
KERNEL_JUMP m_freem, 0x25e300
KERNEL_JUMP m_length, 0x261090
KERNEL_JUMP netisr_queue, 0x1b1010
KERNEL_JUMP m_devget, 0x2608c0
KERNEL_JUMP m_uiotombuf, 0x261630
KERNEL_JUMP malloc, 0x301b20
KERNEL_JUMP socreate, 0x3f19d0
KERNEL_JUMP sosend, 0x3f3700
KERNEL_JUMP soconnect2, 0x3f2d30
KERNEL_JUMP if_detach, 0x2101f0

; actually if_free_type, second arg ignored
KERNEL_JUMP if_free, 0x20f8e0
KERNEL_JUMP soclose, 0x3f27c0
KERNEL_JUMP free, 0x301ce0
KERNEL_JUMP make_dev_p, 0x1ef590
KERNEL_JUMP devfs_get_cdevpriv, 0x1610b0
KERNEL_JUMP soreceive, 0x3f52f0
KERNEL_JUMP devfs_set_cdevpriv, 0x1610f0
KERNEL_JUMP uiomove, 0x44e200
KERNEL_JUMP if_down, 0x211c70
KERNEL_JUMP mtx_init, 0x2ef960
KERNEL_JUMP mtx_destroy, 0x2ef9d0
KERNEL_JUMP _mtx_lock_sleep, 0x2eef50
KERNEL_JUMP _mtx_unlock_sleep, 0x2ef270
KERNEL_JUMP soshutdown, 0x3f5310
KERNEL_JUMP m_copydata, 0x25fc10
KERNEL_JUMP sopoll, 0x3f7290
KERNEL_JUMP copyin, 0x2716a0
KERNEL_JUMP m_dup, 0x25fcc0
KERNEL_JUMP kern_setsockopt, 0x449e70
KERNEL_ADDR get_M_TEMP, 0x15621e0

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

KERNEL_ADDR get_udp_usrreqs, 0x1a7dbe8

; ...

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
