section .text
use64

; FW 9.51 kernel entry points, as offsets from the kernel base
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

KERNEL_JUMP printf, 0x79a90
KERNEL_JUMP if_alloc, 0x327090
KERNEL_JUMP if_initname, 0x32c290
KERNEL_JUMP if_attach, 0x327910
KERNEL_JUMP m_pullup, 0x36df30
KERNEL_JUMP m_freem, 0x36c100
KERNEL_JUMP m_length, 0x36ee90
KERNEL_JUMP m_uiotombuf, 0x36f430
KERNEL_JUMP netisr_queue, 0x161bc0

KERNEL_JUMP malloc, 0x29d330
KERNEL_JUMP socreate, 0x142a70
KERNEL_JUMP sosend, 0x1447a0
KERNEL_JUMP soconnect2, 0x143dd0
KERNEL_JUMP if_detach, 0x328070
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x3278d0
KERNEL_JUMP soclose, 0x143860
KERNEL_JUMP free, 0x29d4f0
KERNEL_JUMP make_dev_p, 0x2e2db0
KERNEL_JUMP devfs_get_cdevpriv, 0x3649c0
KERNEL_JUMP soreceive, 0x146390
KERNEL_JUMP devfs_set_cdevpriv, 0x364a00
KERNEL_JUMP uiomove, 0x6dfd0
KERNEL_JUMP if_down, 0x329af0

KERNEL_JUMP mtx_init, 0x38c460
KERNEL_JUMP mtx_destroy, 0x38c4d0
KERNEL_JUMP _mtx_lock_sleep, 0x38ba80
KERNEL_JUMP _mtx_unlock_sleep, 0x38bda0
KERNEL_JUMP soshutdown, 0x1463b0
KERNEL_JUMP m_copydata, 0x36da10
KERNEL_JUMP sopoll, 0x148330
KERNEL_JUMP copyin, 0x201eb0
KERNEL_JUMP m_dup, 0x36dac0
KERNEL_JUMP kern_setsockopt, 0x155630

KERNEL_ADDR get_M_TEMP, 0x1a4ecb0

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

KERNEL_ADDR get_udp_usrreqs, 0x152ea38

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
