section .text
use64

; FW 2.51 kernel entry points, as offsets from the kernel base
; (LSTAR - 0x344820), located in the kernel binary. Not tested on a console.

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
sub rax, 0x344820
mov [rel kernel_base], rax
jmp main

global kernel_base
kernel_base:
dq 0

KERNEL_JUMP printf, 0x1831a0
KERNEL_JUMP if_alloc, 0x1f77b0
KERNEL_JUMP if_initname, 0x1fd890
KERNEL_JUMP if_attach, 0x1f8270
KERNEL_JUMP m_pullup, 0x1a48c0
KERNEL_JUMP m_freem, 0x1a2b50
KERNEL_JUMP m_length, 0x1a5830
KERNEL_JUMP m_uiotombuf, 0x1a5de0
KERNEL_JUMP netisr_queue, 0x2054f0

KERNEL_JUMP malloc, 0x134600
KERNEL_JUMP socreate, 0x1ab9e0
KERNEL_JUMP sosend, 0x1ad7b0
KERNEL_JUMP soconnect2, 0x1acb50
KERNEL_JUMP if_detach, 0x1f8900
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x1f8230
KERNEL_JUMP soclose, 0x1ac6a0
KERNEL_JUMP free, 0x1347d0
KERNEL_JUMP make_dev_p, 0xfe8a0
KERNEL_JUMP devfs_get_cdevpriv, 0xbf290
KERNEL_JUMP soreceive, 0x1af6e0
KERNEL_JUMP devfs_set_cdevpriv, 0xbf2d0
KERNEL_JUMP uiomove, 0x18e290
KERNEL_JUMP if_down, 0x1facf0

KERNEL_JUMP mtx_init, 0x138a00
KERNEL_JUMP mtx_destroy, 0x138a70
KERNEL_JUMP _mtx_lock_sleep, 0x138120
KERNEL_JUMP _mtx_unlock_sleep, 0x1383e0
KERNEL_JUMP soshutdown, 0x1af700
KERNEL_JUMP m_copydata, 0x1a43d0
KERNEL_JUMP sopoll, 0x1b1870
KERNEL_JUMP copyin, 0x35ac70
KERNEL_JUMP m_dup, 0x1a4460
KERNEL_JUMP kern_setsockopt, 0x1b5dc0

KERNEL_ADDR get_M_TEMP, 0xf414d0

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

; udp_usrreqs: no kernel code locates it before 4.00; tun/main.c reads it
; from a UDP socket at load time.

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
