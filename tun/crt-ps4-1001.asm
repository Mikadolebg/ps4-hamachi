section .text
use64

; FW 10.01 kernel entry points, as offsets from the kernel base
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

KERNEL_JUMP printf, 0xc50f0
KERNEL_JUMP if_alloc, 0x277c70
KERNEL_JUMP if_initname, 0x27cec0
KERNEL_JUMP if_attach, 0x2784f0
KERNEL_JUMP m_pullup, 0x264fe0
KERNEL_JUMP m_freem, 0x2631b0
KERNEL_JUMP m_length, 0x265f40
KERNEL_JUMP m_uiotombuf, 0x2664e0
KERNEL_JUMP netisr_queue, 0x5ce40

KERNEL_JUMP malloc, 0x109a60
KERNEL_JUMP socreate, 0x22d0e0
KERNEL_JUMP sosend, 0x22ee10
KERNEL_JUMP soconnect2, 0x22e440
KERNEL_JUMP if_detach, 0x278c50
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x2784b0
KERNEL_JUMP soclose, 0x22ded0
KERNEL_JUMP free, 0x109c20
KERNEL_JUMP make_dev_p, 0x3cafb0
KERNEL_JUMP devfs_get_cdevpriv, 0x39bdd0
KERNEL_JUMP soreceive, 0x230a00
KERNEL_JUMP devfs_set_cdevpriv, 0x39be10
KERNEL_JUMP uiomove, 0x234650
KERNEL_JUMP if_down, 0x27a720

KERNEL_JUMP mtx_init, 0x1e05c0
KERNEL_JUMP mtx_destroy, 0x1e0630
KERNEL_JUMP _mtx_lock_sleep, 0x1dfbe0
KERNEL_JUMP _mtx_unlock_sleep, 0x1dff00
KERNEL_JUMP soshutdown, 0x230a20
KERNEL_JUMP m_copydata, 0x264ac0
KERNEL_JUMP sopoll, 0x2329a0
KERNEL_JUMP copyin, 0x472f10
KERNEL_JUMP m_dup, 0x264b70
KERNEL_JUMP kern_setsockopt, 0x1a4d50

KERNEL_ADDR get_M_TEMP, 0x1532c00

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

KERNEL_ADDR get_udp_usrreqs, 0x1a63ed8

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
