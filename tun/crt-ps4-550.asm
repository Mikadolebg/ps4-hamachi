section .text
use64

; FW 5.50 kernel entry points, as offsets from the kernel base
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

KERNEL_JUMP printf, 0x11ae10
KERNEL_JUMP if_alloc, 0x11cef0
KERNEL_JUMP if_initname, 0x1221f0
KERNEL_JUMP if_attach, 0x11d760
KERNEL_JUMP m_pullup, 0x387cf0
KERNEL_JUMP m_freem, 0x385da0
KERNEL_JUMP m_length, 0x388ca0
KERNEL_JUMP m_uiotombuf, 0x3892c0
KERNEL_JUMP netisr_queue, 0x3f7b0

KERNEL_JUMP malloc, 0x466ae0
KERNEL_JUMP socreate, 0x144850
KERNEL_JUMP sosend, 0x146480
KERNEL_JUMP soconnect2, 0x145ad0
KERNEL_JUMP if_detach, 0x11dee0
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x11d720
KERNEL_JUMP soclose, 0x145580
KERNEL_JUMP free, 0x466ce0
KERNEL_JUMP make_dev_p, 0x207040
KERNEL_JUMP devfs_get_cdevpriv, 0x1092f0
KERNEL_JUMP soreceive, 0x1481a0
KERNEL_JUMP devfs_set_cdevpriv, 0x109330
KERNEL_JUMP uiomove, 0x26d630
KERNEL_JUMP if_down, 0x11f9e0

KERNEL_JUMP mtx_init, 0x123900
KERNEL_JUMP mtx_destroy, 0x123970
KERNEL_JUMP _mtx_lock_sleep, 0x122ef0
KERNEL_JUMP _mtx_unlock_sleep, 0x123220
KERNEL_JUMP soshutdown, 0x1481c0
KERNEL_JUMP m_copydata, 0x387760
KERNEL_JUMP sopoll, 0x14a120
KERNEL_JUMP copyin, 0x405bb0
KERNEL_JUMP m_dup, 0x387810
KERNEL_JUMP kern_setsockopt, 0x154d00

KERNEL_ADDR get_M_TEMP, 0x1a8eff0

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

KERNEL_ADDR get_udp_usrreqs, 0x1a7fc28

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
