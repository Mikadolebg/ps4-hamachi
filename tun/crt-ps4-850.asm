section .text
use64

; FW 8.50 kernel entry points, as offsets from the kernel base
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

KERNEL_JUMP printf, 0x15d570
KERNEL_JUMP if_alloc, 0x419e00
KERNEL_JUMP if_initname, 0x41f000
KERNEL_JUMP if_attach, 0x41a680
KERNEL_JUMP m_pullup, 0x3f5120
KERNEL_JUMP m_freem, 0x3f32f0
KERNEL_JUMP m_length, 0x3f6080
KERNEL_JUMP m_uiotombuf, 0x3f6620
KERNEL_JUMP netisr_queue, 0x1e1640

KERNEL_JUMP malloc, 0xb5a40
KERNEL_JUMP socreate, 0x42bb40
KERNEL_JUMP sosend, 0x42d870
KERNEL_JUMP soconnect2, 0x42cea0
KERNEL_JUMP if_detach, 0x41ade0
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x41a640
KERNEL_JUMP soclose, 0x42c930
KERNEL_JUMP free, 0xb5c00
KERNEL_JUMP make_dev_p, 0x281a60
KERNEL_JUMP devfs_get_cdevpriv, 0x3b8f00
KERNEL_JUMP soreceive, 0x42f460
KERNEL_JUMP devfs_set_cdevpriv, 0x3b8f40
KERNEL_JUMP uiomove, 0x4872d0
KERNEL_JUMP if_down, 0x41c860

KERNEL_JUMP mtx_init, 0x26fb80
KERNEL_JUMP mtx_destroy, 0x26fbf0
KERNEL_JUMP _mtx_lock_sleep, 0x26f170
KERNEL_JUMP _mtx_unlock_sleep, 0x26f490
KERNEL_JUMP soshutdown, 0x42f480
KERNEL_JUMP m_copydata, 0x3f4c00
KERNEL_JUMP sopoll, 0x431400
KERNEL_JUMP copyin, 0x3a42e0
KERNEL_JUMP m_dup, 0x3f4cb0
KERNEL_JUMP kern_setsockopt, 0x2b4080

KERNEL_ADDR get_M_TEMP, 0x1528ff0

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

KERNEL_ADDR get_udp_usrreqs, 0x15638e8

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
