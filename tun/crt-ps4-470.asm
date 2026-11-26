section .text
use64

; FW 4.70 kernel entry points, as offsets from the kernel base
; (LSTAR - 0x30b840), located in the kernel binary. Not tested on a console.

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
sub rax, 0x30b840
mov [rel kernel_base], rax
jmp main

global kernel_base
kernel_base:
dq 0

KERNEL_JUMP printf, 0x17f30
KERNEL_JUMP if_alloc, 0x316fa0
KERNEL_JUMP if_initname, 0x31c050
KERNEL_JUMP if_attach, 0x317810
KERNEL_JUMP m_pullup, 0x335b00
KERNEL_JUMP m_freem, 0x333cf0
KERNEL_JUMP m_length, 0x336ac0
KERNEL_JUMP m_uiotombuf, 0x337060
KERNEL_JUMP netisr_queue, 0x45e4e0

KERNEL_JUMP malloc, 0x3f8630
KERNEL_JUMP socreate, 0x11f590
KERNEL_JUMP sosend, 0x1211f0
KERNEL_JUMP soconnect2, 0x120830
KERNEL_JUMP if_detach, 0x317f10
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x3177d0
KERNEL_JUMP soclose, 0x1202f0
KERNEL_JUMP free, 0x3f8810
KERNEL_JUMP make_dev_p, 0x36f430
KERNEL_JUMP devfs_get_cdevpriv, 0x288570
KERNEL_JUMP soreceive, 0x122ee0
KERNEL_JUMP devfs_set_cdevpriv, 0x2885b0
KERNEL_JUMP uiomove, 0x3f540
KERNEL_JUMP if_down, 0x3199c0

KERNEL_JUMP mtx_init, 0x310330
KERNEL_JUMP mtx_destroy, 0x3103a0
KERNEL_JUMP _mtx_lock_sleep, 0x30f980
KERNEL_JUMP _mtx_unlock_sleep, 0x30fc80
KERNEL_JUMP soshutdown, 0x122f00
KERNEL_JUMP m_copydata, 0x3355e0
KERNEL_JUMP sopoll, 0x124b80
KERNEL_JUMP copyin, 0x149f20
KERNEL_JUMP m_dup, 0x335670
KERNEL_JUMP kern_setsockopt, 0x3ee210

KERNEL_ADDR get_M_TEMP, 0x199bb80

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

KERNEL_ADDR get_udp_usrreqs, 0x1445948

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
