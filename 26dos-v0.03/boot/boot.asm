[BITS 16]
[ORG 0x7C00]

start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    sti

    mov ah, 0x02
    mov al, 36          ; 36 * 512 = 18,432 bytes (0x7E00..0xC5FF, below FAT_BUF at 0xC800)
    mov ch, 0x00
    mov cl, 0x02
    mov dh, 0x00
    mov bx, 0x7E00
    int 0x13


    jmp 0x7E00

times 510-($-$$) db 0
dw 0xAA55