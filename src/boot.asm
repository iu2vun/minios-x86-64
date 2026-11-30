; boot.asm - Multiboot1 + salto 32 bit -> long mode 64 bit

MB_ALIGN    equ 1 << 0
MB_MEMINFO  equ 1 << 1
MB_FLAGS    equ MB_ALIGN | MB_MEMINFO
MB_MAGIC    equ 0x1BADB002
MB_CHECKSUM equ -(MB_MAGIC + MB_FLAGS)

section .multiboot
align 4
    dd MB_MAGIC
    dd MB_FLAGS
    dd MB_CHECKSUM

section .bss
align 16
stack_bottom:
    resb 16384
stack_top:

align 4096
pml4:   resb 4096
pdpt:   resb 4096
pd:     resb 4096

mb_magic: resd 1
mb_info:  resd 1

section .text
bits 32
global _start
extern kmain
extern __bss_start
extern __bss_end

_start:
    cld
    mov esi, eax

    ; azzera .bss
    mov edi, __bss_start
    mov ecx, __bss_end
    sub ecx, edi
    add ecx, 3
    shr ecx, 2
    xor eax, eax
    rep stosd

    mov [mb_magic], esi
    mov [mb_info], ebx
    mov esp, stack_top

    ; identity map primo 1 GiB con pagine da 2 MiB
    mov edi, pd
    mov eax, 0x83
    mov ecx, 512
.fill_pd:
    mov [edi], eax
    add edi, 8
    add eax, 0x200000
    loop .fill_pd

    mov dword [pml4], pdpt + 3
    mov dword [pdpt], pd + 3

    mov eax, pml4
    mov cr3, eax

    mov eax, cr4
    or eax, 1 << 5
    mov cr4, eax

    mov ecx, 0xC0000080
    rdmsr
    or eax, 1 << 8
    wrmsr

    mov eax, cr0
    or eax, 1 << 31
    mov cr0, eax

    lgdt [gdt64.pointer]
    jmp gdt64.code:long_mode_start

bits 64
long_mode_start:
    mov ax, gdt64.data
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    mov rdi, [mb_info]
    mov rsi, [mb_magic]
    call kmain

.hang:
    cli
    hlt
    jmp .hang

section .rodata
align 8
gdt64:
    dq 0
.code: equ $ - gdt64
    dq (1 << 43) | (1 << 44) | (1 << 47) | (1 << 53)
.data: equ $ - gdt64
    dq (1 << 41) | (1 << 44) | (1 << 47)
.pointer:
    dw $ - gdt64 - 1
    dq gdt64
