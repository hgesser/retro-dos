CFLAGS=-ffreestanding -mgeneral-regs-only -mstrict-align -O2 -Wall -Wextra -fexec-charset=CP437

# externe Programme, kommen nach \dos
PROGRAMS=hello touch more sort find

all:
	aarch64-elf-gcc -c crt0.S -o crt0.o
	aarch64-elf-gcc $(CFLAGS) -c lib.c -o lib.o
	aarch64-elf-gcc $(CFLAGS) -c command.c -o command.o
	aarch64-elf-ld -T program.ld crt0.o command.o lib.o -o command.elf
	aarch64-elf-objcopy -O binary command.elf command.com
	aarch64-elf-gcc $(CFLAGS) -c util.c -o util.o
	for p in $(PROGRAMS); do \
	    aarch64-elf-gcc $(CFLAGS) -c $$p.c -o $$p.o && \
	    aarch64-elf-ld -T program.ld crt0.o $$p.o util.o lib.o -o $$p.elf && \
	    aarch64-elf-objcopy -O binary $$p.elf $$p.com || exit 1; \
	done
	aarch64-elf-gcc $(CFLAGS) -c exec.c -o exec.o
	aarch64-elf-gcc $(CFLAGS) -c fat.c -o fat.o
	aarch64-elf-gcc $(CFLAGS) -c path.c -o path.o
	aarch64-elf-gcc $(CFLAGS) -c file.c -o file.o
	aarch64-elf-gcc $(CFLAGS) -c clock.c -o clock.o
	aarch64-elf-gcc $(CFLAGS) -c main.c -o main.o
	aarch64-elf-gcc $(CFLAGS) -c bios_pi4.c -o bios_pi4.o
	aarch64-elf-gcc $(CFLAGS) -c bdos.c -o bdos.o
	aarch64-elf-gcc -c start.S -o start.o
	aarch64-elf-gcc -c vectors.S -o vectors.o
	aarch64-elf-ld -T linker.ld start.o vectors.o main.o bios_pi4.o bdos.o exec.o fat.o path.o file.o clock.o lib.o -o kernel8.elf
	aarch64-elf-objcopy -O binary kernel8.elf kernel8.img

# Strg-C und Strg-Z gehören Retro-DOS. Solange QEMU läuft, beendet es
# Strg-Q, und Strg-X hält es an. Danach bekommt das Terminal seine alten
# Einstellungen zurück
run: all
	@if [ -t 0 ]; then \
	    old=$$(stty -g); trap 'stty "$$old"' EXIT INT TERM; \
	    stty intr '^Q' susp '^X'; \
	fi; \
	qemu-system-aarch64 -M raspi4b -kernel kernel8.img -serial stdio \
	    -device loader,file=disk.img,addr=0x08000000,force-raw=on

# Programme nach \dos und autoexec.bat ins Image kopieren (Image vorher im Finder auswerfen)
disk: all
	mkdir -p mnt
	hdiutil attach disk.img -nobrowse -mountpoint mnt
	mkdir -p mnt/dos && cp -X command.com $(PROGRAMS:=.com) mnt/dos/ && cp -X autoexec.bat mnt/ ; hdiutil detach mnt
	rmdir mnt

.PHONY: all run disk

