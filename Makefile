# Retro-DOS
#
# make         alles übersetzen, was sich geändert hat
# make run     in QEMU starten
# make disk    Programme und autoexec.bat ins Image kopieren
# make clean   alles Übersetzte löschen (disk.img und sdcard.img bleiben)

CC      = aarch64-elf-gcc
LD      = aarch64-elf-ld
AR      = aarch64-elf-ar
OBJCOPY = aarch64-elf-objcopy

# -MMD schreibt zu jeder .o-Datei eine .d-Datei, in der steht, welche
# Header sie benutzt. So wird auch nach Änderungen dort neu übersetzt
CFLAGS = -ffreestanding $(FLOAT) -mstrict-align -O2 -Wall -Wextra \
         -fexec-charset=CP437 -I. -Itools -MMD -MP

# Der Kernel rührt die Gleitkomma-Register nicht an, Programme dürfen
FLOAT = -mgeneral-regs-only

# Übersetzer für Hilfsprogramme, die auf dem Mac laufen
HOST_CC = cc

KERNEL_OBJS = start.o vectors.o main.o bios_pi4.o bdos.o exec.o fat.o path.o \
              file.o clock.o console.o sd.o pcie.o pci.o ids.o partition.o \
              drives.o timer.o \
              xhci.o usb.o usbdisk.o usbkbd.o cp437.o line.o complete.o \
              lib.o

# C-Bibliothek für die Programme
LIBC_OBJS = $(patsubst %.c,%.o,$(wildcard libc/*.c libc/math/*.c)) \
            libc/setjmp.o

# Jeder Ordner in tools/ mit C-Dateien ist ein Programm und heißt auch so:
# tools/sort/*.c ergibt tools/sort/sort.com
TOOL_SOURCES = $(wildcard tools/*/*.c)
TOOLS        = $(sort $(notdir $(patsubst %/,%,$(dir $(TOOL_SOURCES)))))
TOOL_FILES   = $(foreach t,$(TOOLS),tools/$(t)/$(t).com)

all: kernel8.img $(TOOL_FILES) ids/disk/pci.ids ids/disk/usb.ids

# ---- Kernel ----

kernel8.img: kernel8.elf
	$(OBJCOPY) -O binary $< $@

kernel8.elf: $(KERNEL_OBJS) linker.ld
	$(LD) -T linker.ld $(KERNEL_OBJS) -o $@

# Mit #embed eingebaute Dateien
exec.o: tools/command/command.com
console.o: fonts/spleen-8x16-cp437.raw

%.o: %.c Makefile
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.S Makefile
	$(CC) -c $< -o $@

# ---- C-Bibliothek ----

# stdio.h und die anderen sehen nur Programme, nicht der Kernel.
# An __RETRODOS__ erkennen portierte Programme das System
libc/%.o tools/%.o: CFLAGS += -Ilibc/include -D__RETRODOS__
# Jede Rechnung einzeln runden, damit überall dasselbe herauskommt
libc/%.o tools/%.o: FLOAT = -ffp-contract=off

# Diese Dateien stammen aus musl
libc/math/%.o: CFLAGS += -Wno-parentheses -Wno-unknown-pragmas -Wno-unused-but-set-variable \
                  -Wno-maybe-uninitialized -Wno-sign-compare

libc/libc.a: $(LIBC_OBJS)
	rm -f $@
	$(AR) rcs $@ $^

# ---- Programme ----

# Gemeinsame Funktionen. Aus einer Bibliothek nimmt der Linker nur, was
# ein Programm wirklich braucht
tools/tools.a: tools/util.o lib.o
	rm -f $@
	$(AR) rcs $@ $^

# Regel für ein Programm, $(1) ist sein Name
define TOOL_RULE
tools/$(1)/$(1).elf: $(patsubst %.c,%.o,$(wildcard tools/$(1)/*.c)) \
                     tools/crt0.o libc/libc.a tools/tools.a tools/program.ld
	$(LD) -pie --no-dynamic-linker -T tools/program.ld $$(filter %.o %.a,$$^) -o $$@

tools/$(1)/$(1).com: tools/$(1)/$(1).elf
	$(OBJCOPY) -O binary $$< $$@

endef
$(eval $(foreach t,$(TOOLS),$(call TOOL_RULE,$(t))))

# Was ein Programm sonst noch braucht, steht in seinem Ordner in build.mk.
# DISK_FILES sind weitere Dateien für \dos, CLEAN_FILES löscht make clean
-include $(wildcard tools/*/build.mk)

# Namen der PCI- und USB-Geräte, der Kernel liest sie beim Start. Zeilen mit
# zwei Tabs (Varianten eines Geräts) und Kommentare braucht er nicht
DISK_FILES += ids/disk/pci.ids ids/disk/usb.ids

ids/disk/%.ids: ids/%.ids Makefile
	mkdir -p ids/disk
	LC_ALL=C awk '!/^(\t\t|#|$$)/' $< > $@

# ---- Starten und Kopieren ----

# Strg-C und Strg-Z gehören Retro-DOS. Solange QEMU läuft, beendet es
# Strg-Q, und Strg-_ hält es an. Danach bekommt das Terminal seine alten
# Einstellungen zurück
run: all sdcard.img
	@if [ -t 0 ]; then \
	    old=$$(stty -g); trap 'stty "$$old"' EXIT INT TERM; \
	    stty intr '^Q' susp '^_'; \
	fi; \
	qemu-system-aarch64 -M raspi4b -kernel kernel8.img -serial stdio \
	    -device loader,file=disk.img,addr=0x08000000,force-raw=on \
	    -drive file=sdcard.img,if=sd,format=raw

# SD-Karte für QEMU, Laufwerk C:. Wird nur angelegt, wenn sie fehlt. Ihre
# Größe muss eine Zweierpotenz sein
sdcard.img:
	hdiutil create -size 128m -layout MBRSPUD -fs "MS-DOS FAT32" \
	    -volname SDCARD -o sdcard.dmg
	mv sdcard.dmg $@

# Programme nach \dos und autoexec.bat ins Image kopieren (Image vorher im Finder auswerfen)
disk: all
	mkdir -p mnt
	hdiutil attach disk.img -nobrowse -mountpoint mnt
	mkdir -p mnt/dos && cp -X $(TOOL_FILES) $(DISK_FILES) mnt/dos/ && cp -X autoexec.bat mnt/ ; hdiutil detach mnt
	rmdir mnt

clean:
	rm -f *.o *.d *.elf kernel8.img tools/*.o tools/*.d tools/*.a
	rm -f libc/*.o libc/*.d libc/*.a libc/math/*.o libc/math/*.d
	rm -f $(CLEAN_FILES) ids/disk/*.ids
	rm -f tools/*/*.o tools/*/*.d tools/*/*.elf tools/*/*.com

.PHONY: all run disk clean

-include $(wildcard *.d libc/*.d libc/math/*.d tools/*.d tools/*/*.d)
