section .text
use64

; FW 4.50 kernel entry points, as offsets from the kernel base
; (LSTAR - 0x3095d0), located in the kernel binary. Not tested on a console.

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
sub rax, 0x3095d0
mov [rel kernel_base], rax
jmp main

global kernel_base
kernel_base:
dq 0

KERNEL_JUMP printf, 0x17f30
KERNEL_JUMP if_alloc, 0x314d30
KERNEL_JUMP if_initname, 0x319de0
KERNEL_JUMP if_attach, 0x3155a0
KERNEL_JUMP m_pullup, 0x333860
KERNEL_JUMP m_freem, 0x331a50
KERNEL_JUMP m_length, 0x334820
KERNEL_JUMP m_uiotombuf, 0x334dc0
KERNEL_JUMP netisr_queue, 0x45d620

KERNEL_JUMP malloc, 0x3f7750
KERNEL_JUMP socreate, 0x11ff00
KERNEL_JUMP sosend, 0x121b60
KERNEL_JUMP soconnect2, 0x1211a0
KERNEL_JUMP if_detach, 0x315ca0
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x315560
KERNEL_JUMP soclose, 0x120c60
KERNEL_JUMP free, 0x3f7930
KERNEL_JUMP make_dev_p, 0x36e5a0
KERNEL_JUMP devfs_get_cdevpriv, 0x286350
KERNEL_JUMP soreceive, 0x123850
KERNEL_JUMP devfs_set_cdevpriv, 0x286390
KERNEL_JUMP uiomove, 0x3ff60
KERNEL_JUMP if_down, 0x317750

KERNEL_JUMP mtx_init, 0x30e0c0
KERNEL_JUMP mtx_destroy, 0x30e130
KERNEL_JUMP _mtx_lock_sleep, 0x30d710
KERNEL_JUMP _mtx_unlock_sleep, 0x30da10
KERNEL_JUMP soshutdown, 0x123870
KERNEL_JUMP m_copydata, 0x333340
KERNEL_JUMP sopoll, 0x1254f0
KERNEL_JUMP copyin, 0x14a890
KERNEL_JUMP m_dup, 0x3333d0
KERNEL_JUMP kern_setsockopt, 0x3ed330

KERNEL_ADDR get_M_TEMP, 0x1993b30

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

KERNEL_ADDR get_udp_usrreqs, 0x143d948

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
