section .text
use64

; FW 4.06 kernel entry points, as offsets from the kernel base
; (LSTAR - 0x30eb40), located in the kernel binary. Not tested on a console.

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
sub rax, 0x30eb40
mov [rel kernel_base], rax
jmp main

global kernel_base
kernel_base:
dq 0

KERNEL_JUMP printf, 0x347590
KERNEL_JUMP if_alloc, 0x5ddf0
KERNEL_JUMP if_initname, 0x63130
KERNEL_JUMP if_attach, 0x5e670
KERNEL_JUMP m_pullup, 0x75f20
KERNEL_JUMP m_freem, 0x74160
KERNEL_JUMP m_length, 0x76f30
KERNEL_JUMP m_uiotombuf, 0x774c0
KERNEL_JUMP netisr_queue, 0xf1150

KERNEL_JUMP malloc, 0x1d1700
KERNEL_JUMP socreate, 0x1c22e0
KERNEL_JUMP sosend, 0x1c3f80
KERNEL_JUMP soconnect2, 0x1c3580
KERNEL_JUMP if_detach, 0x5eda0
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x5e630
KERNEL_JUMP soclose, 0x1c3040
KERNEL_JUMP free, 0x1d18d0
KERNEL_JUMP make_dev_p, 0x1f56b0
KERNEL_JUMP devfs_get_cdevpriv, 0x383ef0
KERNEL_JUMP soreceive, 0x1c5d20
KERNEL_JUMP devfs_set_cdevpriv, 0x383f30
KERNEL_JUMP uiomove, 0x35f370
KERNEL_JUMP if_down, 0x60890

KERNEL_JUMP mtx_init, 0x36ec80
KERNEL_JUMP mtx_destroy, 0x36ecf0
KERNEL_JUMP _mtx_lock_sleep, 0x36e2e0
KERNEL_JUMP _mtx_unlock_sleep, 0x36e5f0
KERNEL_JUMP soshutdown, 0x1c5d40
KERNEL_JUMP m_copydata, 0x75a00
KERNEL_JUMP sopoll, 0x1c7a90
KERNEL_JUMP copyin, 0x286df0
KERNEL_JUMP m_dup, 0x75a90
KERNEL_JUMP kern_setsockopt, 0x123ac0

KERNEL_ADDR get_M_TEMP, 0x134b730

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

KERNEL_ADDR get_udp_usrreqs, 0x1335688

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
