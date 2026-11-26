section .text
use64

; FW 1.07 kernel entry points, as offsets from the kernel base
; (LSTAR - 0x2ea100), located in the kernel binary. Not tested on a console.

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
sub rax, 0x2ea100
mov [rel kernel_base], rax
jmp main

global kernel_base
kernel_base:
dq 0

KERNEL_JUMP printf, 0x1633d0
KERNEL_JUMP if_alloc, 0x1d0fd0
KERNEL_JUMP if_initname, 0x1d6df0
KERNEL_JUMP if_attach, 0x1d1a50
KERNEL_JUMP m_pullup, 0x1837b0
KERNEL_JUMP m_freem, 0x181b30
KERNEL_JUMP m_length, 0x184710
KERNEL_JUMP m_uiotombuf, 0x184ca0
KERNEL_JUMP netisr_queue, 0x1de6f0

KERNEL_JUMP malloc, 0x118260
KERNEL_JUMP socreate, 0x18a460
KERNEL_JUMP sosend, 0x18c020
KERNEL_JUMP soconnect2, 0x18b5a0
KERNEL_JUMP if_detach, 0x1d2070
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x1d1a10
KERNEL_JUMP soclose, 0x18b0c0
KERNEL_JUMP free, 0x118350
KERNEL_JUMP make_dev_p, 0xe4240
KERNEL_JUMP devfs_get_cdevpriv, 0xa8500
KERNEL_JUMP soreceive, 0x18dd40
KERNEL_JUMP devfs_set_cdevpriv, 0xa8540
KERNEL_JUMP uiomove, 0x16dfc0
KERNEL_JUMP if_down, 0x1d4380

KERNEL_JUMP mtx_init, 0x11be40
KERNEL_JUMP mtx_destroy, 0x11bec0
KERNEL_JUMP _mtx_lock_sleep, 0x11b5c0
KERNEL_JUMP _mtx_unlock_sleep, 0x11b820
KERNEL_JUMP soshutdown, 0x18dd60
KERNEL_JUMP m_copydata, 0x1832e0
KERNEL_JUMP sopoll, 0x18fa20
KERNEL_JUMP copyin, 0x2fdfd0
KERNEL_JUMP m_dup, 0x183360
KERNEL_JUMP kern_setsockopt, 0x193dd0

KERNEL_ADDR get_M_TEMP, 0xe097a0

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

; udp_usrreqs: no kernel code locates it before 4.00; tun/main.c reads it
; from a UDP socket at load time.

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
