section .text
use64

; FW 1.76 kernel entry points, as offsets from the kernel base
; (LSTAR - 0x2ff260), located in the kernel binary. Not tested on a console.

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
sub rax, 0x2ff260
mov [rel kernel_base], rax
jmp main

global kernel_base
kernel_base:
dq 0

KERNEL_JUMP printf, 0x16e340
KERNEL_JUMP if_alloc, 0x1dd8b0
KERNEL_JUMP if_initname, 0x1e3770
KERNEL_JUMP if_attach, 0x1de340
KERNEL_JUMP m_pullup, 0x18ea20
KERNEL_JUMP m_freem, 0x18cd80
KERNEL_JUMP m_length, 0x18f990
KERNEL_JUMP m_uiotombuf, 0x18ff20
KERNEL_JUMP netisr_queue, 0x1eb0c0

KERNEL_JUMP malloc, 0x122660
KERNEL_JUMP socreate, 0x195990
KERNEL_JUMP sosend, 0x197590
KERNEL_JUMP soconnect2, 0x196ad0
KERNEL_JUMP if_detach, 0x1de9d0
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x1de300
KERNEL_JUMP soclose, 0x1965f0
KERNEL_JUMP free, 0x122820
KERNEL_JUMP make_dev_p, 0xee5f0
KERNEL_JUMP devfs_get_cdevpriv, 0xb26e0
KERNEL_JUMP soreceive, 0x199240
KERNEL_JUMP devfs_set_cdevpriv, 0xb2720
KERNEL_JUMP uiomove, 0x178fd0
KERNEL_JUMP if_down, 0x1e0ce0

KERNEL_JUMP mtx_init, 0x126600
KERNEL_JUMP mtx_destroy, 0x126670
KERNEL_JUMP _mtx_lock_sleep, 0x125d80
KERNEL_JUMP _mtx_unlock_sleep, 0x125ff0
KERNEL_JUMP soshutdown, 0x199260
KERNEL_JUMP m_copydata, 0x18e550
KERNEL_JUMP sopoll, 0x19b040
KERNEL_JUMP copyin, 0x313cc0
KERNEL_JUMP m_dup, 0x18e5d0
KERNEL_JUMP kern_setsockopt, 0x19f4e0

KERNEL_ADDR get_M_TEMP, 0xf396e0

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

; udp_usrreqs: no kernel code locates it before 4.00; tun/main.c reads it
; from a UDP socket at load time.

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
