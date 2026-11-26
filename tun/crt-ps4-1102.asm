section .text
use64

; FW 11.02 kernel entry points, as offsets from the kernel base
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

KERNEL_JUMP printf, 0x1dfb00
KERNEL_JUMP if_alloc, 0x1459d0
KERNEL_JUMP if_initname, 0x14ac20
KERNEL_JUMP if_attach, 0x146250
KERNEL_JUMP m_pullup, 0x26cdc0
KERNEL_JUMP m_freem, 0x26af90
KERNEL_JUMP m_length, 0x26dd20
KERNEL_JUMP m_uiotombuf, 0x26e2c0
KERNEL_JUMP netisr_queue, 0x282ab0

KERNEL_JUMP malloc, 0x1a4240
KERNEL_JUMP socreate, 0x2638b0
KERNEL_JUMP sosend, 0x2655e0
KERNEL_JUMP soconnect2, 0x264c10
KERNEL_JUMP if_detach, 0x1469b0
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x146210
KERNEL_JUMP soclose, 0x2646a0
KERNEL_JUMP free, 0x1a4400
KERNEL_JUMP make_dev_p, 0x2f7630
KERNEL_JUMP devfs_get_cdevpriv, 0x4225b0
KERNEL_JUMP soreceive, 0x2671d0
KERNEL_JUMP devfs_set_cdevpriv, 0x4225f0
KERNEL_JUMP uiomove, 0x2c3350
KERNEL_JUMP if_down, 0x148480

KERNEL_JUMP mtx_init, 0x10f130
KERNEL_JUMP mtx_destroy, 0x10f1a0
KERNEL_JUMP _mtx_lock_sleep, 0x10e750
KERNEL_JUMP _mtx_unlock_sleep, 0x10ea70
KERNEL_JUMP soshutdown, 0x2671f0
KERNEL_JUMP m_copydata, 0x26c8a0
KERNEL_JUMP sopoll, 0x269170
KERNEL_JUMP copyin, 0x2de000
KERNEL_JUMP m_dup, 0x26c950
KERNEL_JUMP kern_setsockopt, 0x24ad0

KERNEL_ADDR get_M_TEMP, 0x15415b0

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

KERNEL_ADDR get_udp_usrreqs, 0x1528a28

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
