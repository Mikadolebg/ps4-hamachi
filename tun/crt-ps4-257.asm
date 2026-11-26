section .text
use64

; FW 2.57 kernel entry points, as offsets from the kernel base
; (LSTAR - 0x345160), located in the kernel binary. Not tested on a console.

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
sub rax, 0x345160
mov [rel kernel_base], rax
jmp main

global kernel_base
kernel_base:
dq 0

KERNEL_JUMP printf, 0x183730
KERNEL_JUMP if_alloc, 0x1f7d40
KERNEL_JUMP if_initname, 0x1fde20
KERNEL_JUMP if_attach, 0x1f8800
KERNEL_JUMP m_pullup, 0x1a4e50
KERNEL_JUMP m_freem, 0x1a30e0
KERNEL_JUMP m_length, 0x1a5dc0
KERNEL_JUMP m_uiotombuf, 0x1a6370
KERNEL_JUMP netisr_queue, 0x205a80

KERNEL_JUMP malloc, 0x134b70
KERNEL_JUMP socreate, 0x1abf70
KERNEL_JUMP sosend, 0x1add40
KERNEL_JUMP soconnect2, 0x1ad0e0
KERNEL_JUMP if_detach, 0x1f8e90
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x1f87c0
KERNEL_JUMP soclose, 0x1acc30
KERNEL_JUMP free, 0x134d40
KERNEL_JUMP make_dev_p, 0xfee10
KERNEL_JUMP devfs_get_cdevpriv, 0xbf800
KERNEL_JUMP soreceive, 0x1afc70
KERNEL_JUMP devfs_set_cdevpriv, 0xbf840
KERNEL_JUMP uiomove, 0x18e820
KERNEL_JUMP if_down, 0x1fb280

KERNEL_JUMP mtx_init, 0x138f70
KERNEL_JUMP mtx_destroy, 0x138fe0
KERNEL_JUMP _mtx_lock_sleep, 0x138690
KERNEL_JUMP _mtx_unlock_sleep, 0x138950
KERNEL_JUMP soshutdown, 0x1afc90
KERNEL_JUMP m_copydata, 0x1a4960
KERNEL_JUMP sopoll, 0x1b1e00
KERNEL_JUMP copyin, 0x35b650
KERNEL_JUMP m_dup, 0x1a49f0
KERNEL_JUMP kern_setsockopt, 0x1b6350

KERNEL_ADDR get_M_TEMP, 0xf45530

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

; udp_usrreqs: no kernel code locates it before 4.00; tun/main.c reads it
; from a UDP socket at load time.

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
