.RECIPEPREFIX = >

ASM = nasm
CC = gcc
LD = ld
QEMU = qemu-system-i386

IMG = bin/26dos.img
BOOT = bin/boot.bin
KERNEL_O = bin/kernel.o
KERNEL_BIN = bin/kernel.bin
MNT = mnt

all: $(IMG)

bin:
>mkdir -p bin

 	$(BOOT): boot/boot.asm | bin
>$(ASM) -f bin boot/boot.asm -o $(BOOT)

  	$(KERNEL_O): kernel/kernel.c | bin
>$(CC) -m16 -ffreestanding -fno-pic -nostdlib -Os -w -c kernel/kernel.c -o $(KERNEL_O)

bin/start.o: kernel/start.asm | bin
>$(ASM) -f elf32 kernel/start.asm -o bin/start.o

 	$(KERNEL_BIN): bin/start.o $(KERNEL_O)
>$(LD) -m elf_i386 -Ttext 0x7E00 --oformat binary -e _start -o $(KERNEL_BIN) bin/start.o $(KERNEL_O)

 	$(IMG): $(BOOT) $(KERNEL_BIN)
>dd if=/dev/zero of=$(IMG) bs=1024 count=1440
>mkfs.fat -F 12 $(IMG)
>dd if=$(BOOT) of=$(IMG) conv=notrunc
>dd if=$(KERNEL_BIN) of=$(IMG) seek=1 conv=notrunc

test: $(IMG)
>echo "This is real text inside a file on the 26dos disk!" > test.txt
>mcopy -i $(IMG) test.txt ::/TEST.TXT
>rm test.txt

run: $(IMG)
>$(QEMU) -drive format=raw,file=$(IMG),if=floppy

clean:
>rm -rf bin mnt