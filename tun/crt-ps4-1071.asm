section .text
use64

; FW 10.71 kernel entry points, as offsets from the kernel base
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

KERNEL_JUMP printf, 0x450e80
KERNEL_JUMP if_alloc, 0x3e5150
KERNEL_JUMP if_initname, 0x3ea3a0
KERNEL_JUMP if_attach, 0x3e59d0
KERNEL_JUMP m_pullup, 0x14ed10
KERNEL_JUMP m_freem, 0x14cee0
KERNEL_JUMP m_length, 0x14fc70
KERNEL_JUMP m_uiotombuf, 0x150210
KERNEL_JUMP netisr_queue, 0x229e80

KERNEL_JUMP malloc, 0x36e120
KERNEL_JUMP socreate, 0x3648a0
KERNEL_JUMP sosend, 0x3665d0
KERNEL_JUMP soconnect2, 0x365c00
KERNEL_JUMP if_detach, 0x3e6130

; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x3e5990
KERNEL_JUMP soclose, 0x365690
KERNEL_JUMP free, 0x36e2e0
KERNEL_JUMP make_dev_p, 0x387f50
KERNEL_JUMP devfs_get_cdevpriv, 0x2f6d80
KERNEL_JUMP soreceive, 0x3681c0
KERNEL_JUMP devfs_set_cdevpriv, 0x2f6dc0
KERNEL_JUMP uiomove, 0x30c230
KERNEL_JUMP if_down, 0x3e7c00

KERNEL_JUMP mtx_init, 0x293cb0
KERNEL_JUMP mtx_destroy, 0x293d20
KERNEL_JUMP _mtx_lock_sleep, 0x2932d0
KERNEL_JUMP _mtx_unlock_sleep, 0x2935f0
KERNEL_JUMP soshutdown, 0x3681e0
KERNEL_JUMP m_copydata, 0x14e7f0
KERNEL_JUMP sopoll, 0x36a160
KERNEL_JUMP copyin, 0xd7560
KERNEL_JUMP m_dup, 0x14e8a0
KERNEL_JUMP kern_setsockopt, 0x44daa0
KERNEL_ADDR get_M_TEMP, 0x1a5fe30

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

KERNEL_ADDR get_udp_usrreqs, 0x1a47ea8

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
