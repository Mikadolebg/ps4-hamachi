section .text
use64

; FW 9.03 kernel entry points, as offsets from the kernel base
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

KERNEL_JUMP printf, 0xb79e0
KERNEL_JUMP if_alloc, 0x20ef40
KERNEL_JUMP if_initname, 0x214140
KERNEL_JUMP if_attach, 0x20f7c0
KERNEL_JUMP m_pullup, 0x25fda0
KERNEL_JUMP m_freem, 0x25df70
KERNEL_JUMP m_length, 0x260d00
KERNEL_JUMP m_uiotombuf, 0x2612a0
KERNEL_JUMP netisr_queue, 0x1b0fc0

KERNEL_JUMP malloc, 0x3017b0
KERNEL_JUMP socreate, 0x3efbd0
KERNEL_JUMP sosend, 0x3f1900
KERNEL_JUMP soconnect2, 0x3f0f30
KERNEL_JUMP if_detach, 0x20ff20
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x20f780
KERNEL_JUMP soclose, 0x3f09c0
KERNEL_JUMP free, 0x301970
KERNEL_JUMP make_dev_p, 0x1ef540
KERNEL_JUMP devfs_get_cdevpriv, 0x161060
KERNEL_JUMP soreceive, 0x3f34f0
KERNEL_JUMP devfs_set_cdevpriv, 0x1610a0
KERNEL_JUMP uiomove, 0x44c100
KERNEL_JUMP if_down, 0x2119a0

KERNEL_JUMP mtx_init, 0x2ef5e0
KERNEL_JUMP mtx_destroy, 0x2ef650
KERNEL_JUMP _mtx_lock_sleep, 0x2eebd0
KERNEL_JUMP _mtx_unlock_sleep, 0x2eeef0
KERNEL_JUMP soshutdown, 0x3f3510
KERNEL_JUMP m_copydata, 0x25f880
KERNEL_JUMP sopoll, 0x3f5490
KERNEL_JUMP copyin, 0x271320
KERNEL_JUMP m_dup, 0x25f930
KERNEL_JUMP kern_setsockopt, 0x447d70

KERNEL_ADDR get_M_TEMP, 0x155e1e0

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

KERNEL_ADDR get_udp_usrreqs, 0x1a79be8

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
