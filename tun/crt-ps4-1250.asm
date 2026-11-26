section .text
use64

; FW 12.50 kernel entry points, as offsets from the kernel base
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

KERNEL_JUMP printf, 0x2e0420
KERNEL_JUMP if_alloc, 0x18db20
KERNEL_JUMP if_initname, 0x192d70
KERNEL_JUMP if_attach, 0x18e3a0
KERNEL_JUMP m_pullup, 0x4025a0
KERNEL_JUMP m_freem, 0x400770
KERNEL_JUMP m_length, 0x403500
KERNEL_JUMP m_uiotombuf, 0x403aa0
KERNEL_JUMP netisr_queue, 0x1e3f0

KERNEL_JUMP malloc, 0x9520
KERNEL_JUMP socreate, 0xff000
KERNEL_JUMP sosend, 0x100d30
KERNEL_JUMP soconnect2, 0x100360
KERNEL_JUMP if_detach, 0x18eb00
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x18e360
KERNEL_JUMP soclose, 0xffdf0
KERNEL_JUMP free, 0x96e0
KERNEL_JUMP make_dev_p, 0x38a950
KERNEL_JUMP devfs_get_cdevpriv, 0x4683e0
KERNEL_JUMP soreceive, 0x102920
KERNEL_JUMP devfs_set_cdevpriv, 0x468420
KERNEL_JUMP uiomove, 0x36c6e0
KERNEL_JUMP if_down, 0x1905d0

KERNEL_JUMP mtx_init, 0x378d70
KERNEL_JUMP mtx_destroy, 0x378de0
KERNEL_JUMP _mtx_lock_sleep, 0x378390
KERNEL_JUMP _mtx_unlock_sleep, 0x3786b0
KERNEL_JUMP soshutdown, 0x102940
KERNEL_JUMP m_copydata, 0x402080
KERNEL_JUMP sopoll, 0x1048c0
KERNEL_JUMP copyin, 0x2bd6b0
KERNEL_JUMP m_dup, 0x402130
KERNEL_JUMP kern_setsockopt, 0x166df0

KERNEL_ADDR get_M_TEMP, 0x1520d00

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

KERNEL_ADDR get_udp_usrreqs, 0x1a6dbc8

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
