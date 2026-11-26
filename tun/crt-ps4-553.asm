section .text
use64

; FW 5.53 kernel entry points, as offsets from the kernel base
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

KERNEL_JUMP printf, 0x11ade0
KERNEL_JUMP if_alloc, 0x11cec0
KERNEL_JUMP if_initname, 0x1221c0
KERNEL_JUMP if_attach, 0x11d730
KERNEL_JUMP m_pullup, 0x387bf0
KERNEL_JUMP m_freem, 0x385ca0
KERNEL_JUMP m_length, 0x388ba0
KERNEL_JUMP m_uiotombuf, 0x3891c0
KERNEL_JUMP netisr_queue, 0x3f7b0

KERNEL_JUMP malloc, 0x4669e0
KERNEL_JUMP socreate, 0x144820
KERNEL_JUMP sosend, 0x146450
KERNEL_JUMP soconnect2, 0x145aa0
KERNEL_JUMP if_detach, 0x11deb0
; if_free calls if_free_type with type 0; if_free_type does not read the type.
KERNEL_JUMP if_free, 0x11d6f0
KERNEL_JUMP soclose, 0x145550
KERNEL_JUMP free, 0x466be0
KERNEL_JUMP make_dev_p, 0x206f40
KERNEL_JUMP devfs_get_cdevpriv, 0x1092c0
KERNEL_JUMP soreceive, 0x148170
KERNEL_JUMP devfs_set_cdevpriv, 0x109300
KERNEL_JUMP uiomove, 0x26d530
KERNEL_JUMP if_down, 0x11f9b0

KERNEL_JUMP mtx_init, 0x1238d0
KERNEL_JUMP mtx_destroy, 0x123940
KERNEL_JUMP _mtx_lock_sleep, 0x122ec0
KERNEL_JUMP _mtx_unlock_sleep, 0x1231f0
KERNEL_JUMP soshutdown, 0x148190
KERNEL_JUMP m_copydata, 0x387660
KERNEL_JUMP sopoll, 0x14a0f0
KERNEL_JUMP copyin, 0x405ab0
KERNEL_JUMP m_dup, 0x387710
KERNEL_JUMP kern_setsockopt, 0x154cd0

KERNEL_ADDR get_M_TEMP, 0x1a8eff0

global get_curthread
get_curthread:
mov rax, [fs:0]
ret

KERNEL_ADDR get_udp_usrreqs, 0x1a7fc28

; No executable stack: without this note, ld assumes the object needs one.
section .note.GNU-stack noalloc noexec nowrite progbits
