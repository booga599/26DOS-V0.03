[BITS 16]

global _start
global put_char
global get_key
global clear_screen
global cmos_read
global disk_read_chs
global disk_write_chs

extern kernel_main

_start:
    call dword kernel_main
.hang:
    cli
    hlt
    jmp .hang

put_char:
    push ebx
    push esi
    push edi
    push ebp
    push ds
    push es
    mov al, [esp + 24]     ; 4 saved 32-bit regs (16) + ds (2) + es (2) + ret (4) = 24
    mov ah, 0x0E
    mov bx, 0x0007         ; page 0, light gray attribute
    int 0x10
    pop es
    pop ds
    pop ebp
    pop edi
    pop esi
    pop ebx
    o32 ret

get_key:
    push ebx
    push esi
    push edi
    push ebp
    push ds
    push es
    xor ah, ah
    int 0x16
    movzx eax, ax
    pop es
    pop ds
    pop ebp
    pop edi
    pop esi
    pop ebx
    o32 ret

clear_screen:
    push ebx
    push esi
    push edi
    push ebp
    push ds
    push es
    mov ax, 0x0003
    int 0x10
    pop es
    pop ds
    pop ebp
    pop edi
    pop esi
    pop ebx
    o32 ret

cmos_read:
    mov al, [esp + 4]
    out 0x70, al
    in al, 0x71
    movzx eax, al
    o32 ret

disk_read_chs:
    push ebx
    push esi
    push edi
    push ebp
    push ds
    push es
    xor ax, ax
    mov es, ax
    mov ch, [esp + 24]     ; cyl
    mov dh, [esp + 28]     ; head
    mov cl, [esp + 32]     ; sect (1..18)
    mov al, [esp + 36]     ; count
    mov bx, [esp + 40]     ; buf offset (ES:BX = 0x0000:buf)
    xor dl, dl             ; drive A: (0x00)
    mov ah, 0x02
    int 0x13
    jc .err
    xor eax, eax
    jmp .done
.err:
    movzx eax, ah
.done:
    pop es
    pop ds
    pop ebp
    pop edi
    pop esi
    pop ebx
    o32 ret

disk_write_chs:
    push ebx
    push esi
    push edi
    push ebp
    push ds
    push es
    xor ax, ax
    mov es, ax
    mov ch, [esp + 24]     ; cyl
    mov dh, [esp + 28]     ; head
    mov cl, [esp + 32]     ; sect (1..18)
    mov al, [esp + 36]     ; count
    mov bx, [esp + 40]     ; buf offset (ES:BX = 0x0000:buf)
    xor dl, dl             ; drive A: (0x00)
    mov ah, 0x03
    int 0x13
    jc .err
    xor eax, eax
    jmp .done
.err:
    movzx eax, ah
.done:
    pop es
    pop ds
    pop ebp
    pop edi
    pop esi
    pop ebx
    o32 ret
