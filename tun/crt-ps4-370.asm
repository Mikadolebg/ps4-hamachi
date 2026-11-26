section .text
use64

; FW 3.70 kernel entry points, as offsets from the kernel base
; (LSTAR - 0x3a2000), located in the kernel binary. Not tested on a console.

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
sub rax, 0x3a2000
mov [rel kernel_base], rax
jmp main

global kernel_base
kernel_base:
dq 0

KERNEL_JUMP printf, 0x1df620
KERNEL_JUMP if_alloc, 0x24ee00
KERNEL_JUMP if_initname, 0x254100
KERNEL_JUMP if_attach, 0x24f680
KERNEL_JUMP m_pullup, 0x200d30
KERNEL_JUMP m_freem, 0x1fef80
KERNEL_JUMP m_length, 0x201d20
KERNEL_JUMP m_uiotombuf, 0x2022b0
KERNEL_JUMP netisr_queue, 0x25be10

KERNEL_JUMP malloc, 0x19a0b0
KERNEL_JUMP socreate, 0x2078e0
KERNEL_JUMP sosend, 0x2095e0
KERNEL_JUMP soconnect2, 0x208be0
KERNEL_JUMP if_detach, 0x24fdb0
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x24f640
KERNEL_JUMP soclose, 0x2086a0
KERNEL_JUMP free, 0x19a280
KERNEL_JUMP make_dev_p, 0x167480
KERNEL_JUMP devfs_get_cdevpriv, 0x1284a0
KERNEL_JUMP soreceive, 0x20b2c0
KERNEL_JUMP devfs_set_cdevpriv, 0x1284e0
KERNEL_JUMP uiomove, 0x1eb550
KERNEL_JUMP if_down, 0x251890

KERNEL_JUMP mtx_init, 0x19e030
KERNEL_JUMP mtx_destroy, 0x19e0a0
KERNEL_JUMP _mtx_lock_sleep, 0x19d6a0
KERNEL_JUMP _mtx_unlock_sleep, 0x19d9b0
KERNEL_JUMP soshutdown, 0x20b2e0
KERNEL_JUMP m_copydata, 0x200810
KERNEL_JUMP sopoll, 0x20d030
KERNEL_JUMP copyin, 0x3b97d0
KERNEL_JUMP m_dup, 0x2008a0
KERNEL_JUMP kern_setsockopt, 0x210ff0

KERNEL_ADDR get_M_TEMP, 0x182f670

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

; udp_usrreqs: no kernel code locates it before 4.00; tun/main.c reads it
; from a UDP socket at load time.

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
