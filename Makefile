all:
	aarch64-elf-gcc -c start.S -o start.o
	aarch64-elf-ld -Ttext=0x80000 start.o -o kernel8.elf
	aarch64-elf-objcopy -O binary kernel8.elf kernel8.img

run: all
	qemu-system-aarch64 -M raspi4b -kernel kernel8.img -serial stdio -display none

.PHONY: all run

