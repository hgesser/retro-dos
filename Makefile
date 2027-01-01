# Retro-DOS
# SPDX-License-Identifier: GPL-2.0-or-later
#
# make         build everything that has changed
# make run     start in QEMU
# make disk    copy the programs and autoexec.bat to the image
# make dist    build the image for an SD card or a USB stick, see dist/README.md
# make firmware  fetch the Raspberry Pi firmware that make dist needs
# make docs    turn the manual pages into Markdown for GitHub
# make po      take over new texts into the translations
# make clean   delete everything built (disk.img and sdcard.img stay)

CC      = aarch64-elf-gcc
CXX     = aarch64-elf-g++
LD      = aarch64-elf-ld
AR      = aarch64-elf-ar
OBJCOPY = aarch64-elf-objcopy

# For every .o file -MMD writes a .d file that lists the headers it uses.
# So changes there lead to a rebuild, too
CFLAGS = -ffreestanding $(FLOAT) -mstrict-align -O2 -Wall -Wextra \
         -fexec-charset=CP437 -Ikernel -Itools --embed-dir=. -MMD -MP

# The kernel does not touch the floating-point registers, programs may
FLOAT = -mgeneral-regs-only

# Compiler for helper programs that run on the Mac
HOST_CC = cc

KERNEL_OBJS = $(patsubst %.c,%.o,$(wildcard kernel/*.c)) \
              kernel/start.o kernel/vectors.o $(LWIP_OBJS)

# TCP/IP, comes from others except for port/, see kernel/lwip/README.md
LWIP_OBJS = $(patsubst %.c,%.o,$(wildcard kernel/lwip/src/core/*.c \
              kernel/lwip/src/core/ipv4/*.c kernel/lwip/src/netif/*.c \
              kernel/lwip/port/*.c))

# C library for the programs
LIBC_OBJS = $(patsubst %.c,%.o,$(wildcard libc/*.c libc/math/*.c libc/regex/*.c)) \
            libc/setjmp.o libc/new.o

# Every directory in tools/ with C or C++ files is a program of the same name:
# tools/sort/*.c becomes tools/sort/sort.com
TOOL_SOURCES = $(wildcard tools/*/*.c tools/*/*.cpp)
TOOLS        = $(sort $(notdir $(patsubst %/,%,$(dir $(TOOL_SOURCES)))))
TOOL_FILES   = $(foreach t,$(TOOLS),tools/$(t)/$(t).com)

# Every language has a file po/<language>.po. "make LANGUAGES=" does without
# them and does not need msgfmt
LANGUAGES = de
MO_FILES  = $(LANGUAGES:%=po/%.mo)

all: kernel8.img $(TOOL_FILES) ids/disk/pci.ids ids/disk/usb.ids $(MO_FILES)

# ---- Kernel ----

kernel8.img: kernel8.elf
	$(OBJCOPY) -O binary $< $@

kernel8.elf: $(KERNEL_OBJS) kernel/linker.ld
	$(LD) -T kernel/linker.ld $(KERNEL_OBJS) -o $@

# Files built in with #embed
kernel/exec.o: tools/command/command.com
kernel/console.o: fonts/spleen-8x16-cp437.raw

kernel/net.o kernel/lwip/%.o: CFLAGS += -Ikernel/lwip/port \
                                         -Ikernel/lwip/src/include

%.o: %.c Makefile
	$(CC) $(CFLAGS) -c $< -o $@

# C++ without exceptions and the C++ library, only for programs. "new" returns 0 if
# there is no memory
%.o: %.cpp Makefile
	$(CXX) $(CFLAGS) -std=gnu++17 -fno-exceptions -fno-rtti -fno-threadsafe-statics \
	    -fno-use-cxa-atexit -fcheck-new -c $< -o $@

%.o: %.S Makefile
	$(CC) -c $< -o $@

# ---- C library ----

# Only programs see stdio.h and the others, not the kernel.
# Ported programs recognize the system by __RETRODOS__
libc/%.o tools/%.o: CFLAGS += -Ilibc/include -D__RETRODOS__
# Round every operation separately, so that the result is the same everywhere
libc/%.o tools/%.o: FLOAT = -ffp-contract=off

# These files come from musl
libc/regex/%.o: CFLAGS += -Ilibc/regex -Dhidden= -DCHARCLASS_NAME_MAX=14 \
                  -DRE_DUP_MAX=255 -Wno-parentheses -Wno-unused-parameter \
                  -Wno-sign-compare -Wno-implicit-fallthrough
libc/math/%.o: CFLAGS += -Wno-parentheses -Wno-unknown-pragmas -Wno-unused-but-set-variable \
                  -Wno-maybe-uninitialized -Wno-sign-compare

libc/libc.a: $(LIBC_OBJS)
	rm -f $@
	$(AR) rcs $@ $^

# ---- Libraries ----

# zlib, bzip2, xz, magic and mbedtls come from others, see libs/README.md. pack and mtcp
# belong to Retro-DOS: a common interface to the compressors, and one for programs that
# were written for mTCP
LIBS = libs/magic/magic.a libs/pack/pack.a libs/zlib/zlib.a libs/bzip2/bzip2.a libs/xz/xz.a \
       libs/mbedtls/mbedtls.a libs/mtcp/mtcp.a

libs/%.o: CFLAGS += -Ilibc/include -D__RETRODOS__
libs/%.o: FLOAT = -ffp-contract=off
# Here it pays off to read 8 bytes from unaligned addresses, too
libs/%.o: CFLAGS += -mno-strict-align
libs/zlib/%.o: CFLAGS += -Wno-unused-parameter
libs/bzip2/%.o: CFLAGS += -std=gnu11 -DBZ_NO_STDIO -Wno-unused-parameter \
                          -Wno-unused-but-set-variable -Wno-implicit-fallthrough
XZ_DIRS = api common check lz lzma rangecoder simple delta
# Their signal.h comes before ours
libs/xz/%.o: CC += -Ilibs/xz
libs/magic/%.o: CC += -Ilibs/magic/retrodos
libs/xz/%.o: CFLAGS += -std=gnu11 -DHAVE_CONFIG_H -Ilibs/xz \
                       $(XZ_DIRS:%=-Ilibs/xz/%) -Wno-unused-parameter
libs/magic/%.o: CFLAGS += -DHAVE_CONFIG_H -Ilibs/magic/retrodos -Ilibs/magic \
                          -include libs/magic/retrodos/unix.h -Wno-old-style-definition \
                          -Wno-unused-but-set-parameter \
                          -Ilibs/zlib -Ilibs/bzip2 -Ilibs/xz/api -std=gnu23 \
                          -Wno-unused-parameter -Wno-sign-compare
# Mbed TLS, tls_config.h and crypto_config.h select the parts of it. Its files are in
# deeper directories, so the rule for the other libraries does not find them
TLS = libs/mbedtls
MBEDTLS_FLAGS = -DMBEDTLS_CONFIG_FILE='"tls_config.h"' \
                -DTF_PSA_CRYPTO_CONFIG_FILE='"crypto_config.h"' -I$(TLS) \
                $(addprefix -I$(TLS)/,include library $(addprefix tf-psa-crypto/, \
                  include core dispatch drivers/builtin/include drivers/builtin/src \
                  extras platform utilities))
MBEDTLS_OBJS = $(patsubst %.c,%.o,$(wildcard $(TLS)/library/*.c \
                 $(TLS)/tf-psa-crypto/*/*.c $(TLS)/tf-psa-crypto/drivers/builtin/src/*.c))
libs/mbedtls/%.o tools/wget/%.o: CFLAGS += $(MBEDTLS_FLAGS)
libs/mbedtls/mbedtls.a: $(MBEDTLS_OBJS)

libs/pack/%.o tools/%.o: CFLAGS += -Ilibs/pack -Ilibs/zlib -Ilibs/bzip2 \
                                   -Ilibs/xz/api -Ilibs/mtcp

# Otherwise every program would get this getopt() instead of the one from libc. Only file
# uses it, see tools/file/build.mk. The other two are in libc, too
NOT_IN_LIBS = libs/magic/getopt_long.o libs/magic/localtime_r.o libs/magic/gmtime_r.o

define LIB_RULE
$(1): $(filter-out $(NOT_IN_LIBS),$(patsubst %.c,%.o,$(wildcard $(dir $(1))*.c $(dir $(1))*/*.c))) \
      $(patsubst %.cpp,%.o,$(wildcard $(dir $(1))*.cpp))
	rm -f $$@
	$(AR) rcs $$@ $$^

endef
$(eval $(foreach l,$(LIBS),$(call LIB_RULE,$(l))))

# ---- Programs ----

# Shared functions. From a library the linker only takes what a program
# really needs
tools/tools.a: tools/util.o tools/timezone.o tools/pager.o kernel/lib.o kernel/cp437.o
	rm -f $@
	$(AR) rcs $@ $^

# Rule for a program, $(1) is its name
define TOOL_RULE
tools/$(1)/$(1).elf: $(patsubst %.c,%.o,$(wildcard tools/$(1)/*.c)) \
                     $(patsubst %.cpp,%.o,$(wildcard tools/$(1)/*.cpp)) \
                     tools/crt0.o $(LIBS) libc/libc.a tools/tools.a tools/program.ld
	$(LD) -pie --no-dynamic-linker -T tools/program.ld $$(LINK_FLAGS) \
	    --start-group $$(filter %.o,$$^) $$(filter %.a,$$^) --end-group -o $$@

tools/$(1)/$(1).com: tools/$(1)/$(1).elf
	$(OBJCOPY) -O binary $$< $$@

endef
$(eval $(foreach t,$(TOOLS),$(call TOOL_RULE,$(t))))

# Whatever else a program needs is in build.mk in its directory. DISK_FILES
# are further files for \dos, make clean deletes CLEAN_FILES
-include $(wildcard tools/*/build.mk)

# Configuration of the network, goes to \dos\etc
ETC_FILES = $(filter-out etc/ssl,$(wildcard etc/*))
SSL_FILES = $(wildcard etc/ssl/*)

# Messages, style sheets and start page of the browser, go to \dos\netsurf
NETSURF_RES = libs/netsurf/res

# Names of the PCI and USB devices, read by the kernel at boot. It does not
# need comments and lines with two tabs (variants of a device)
DISK_FILES += ids/disk/pci.ids ids/disk/usb.ids

ids/disk/%.ids: ids/%.ids Makefile
	mkdir -p ids/disk
	LC_ALL=C awk '!/^(\t\t|#|$$)/' $< > $@

# ---- Translations ----

DISK_FILES += $(MO_FILES)

po/%.mo: po/%.po
	msgfmt --check-format -o $@ $<

# Take over new and changed texts from the source code into the .po files. After
# that the new ones still have to be translated there
PO_SOURCES = $(wildcard libc/*.c libs/pack/*.c libs/netsurf/retrodos/*.c \
                        libs/dropbear/retrodos/*.c tools/*.c) \
             $(filter-out tools/edit/% tools/gwbasic/% tools/make/% tools/nc/% tools/netcat/% \
                          tools/httpserv/% tools/ircjr/% tools/netsurf/%,$(TOOL_SOURCES))
po:
	xgettext --from-code=UTF-8 --language=C --keyword --keyword=_ --keyword=N_ \
	    --add-comments=TRANSLATORS --add-location=file --sort-by-file \
	    --package-name=Retro-DOS -o po/retrodos.pot $(PO_SOURCES)
	for l in $(LANGUAGES); do \
	    msgmerge --quiet --update --backup=none po/$$l.po po/retrodos.pot; \
	done
	rm -f po/retrodos.pot

# ---- Running and copying ----

# Retro-DOS can reach the Mac at 10.0.2.2 and the internet. The other way round only
# ports that are passed on: "make run FORWARD=8080:80" connects port 8080 of the Mac
# to port 80 of Retro-DOS, several with spaces between them and in quotes
FORWARD =
QEMU_NET = user,id=net$(subst $() ,,$(foreach f,$(FORWARD),$(comma)hostfwd=tcp:127.0.0.1:$(subst :,-:,$f)))
comma   = ,
# The first DNS server of the Mac with IPv4, see kernel/qemunet.c
HOST_DNS = $(shell awk '$$1 == "nameserver" && $$2 ~ /^[0-9.]+$$/ && $$2 !~ /^127/ \
                        { print $$2; exit }' /etc/resolv.conf)

# Ctrl-C and Ctrl-Z belong to Retro-DOS. While QEMU is running, Ctrl-Q quits
# it and Ctrl-_ suspends it. Afterwards the terminal gets its old settings
# back
run: all sdcard.img
	@if [ -t 0 ]; then \
	    old=$$(stty -g); trap 'stty "$$old"' EXIT INT TERM; \
	    stty intr '^Q' susp '^_'; \
	fi; \
	qemu-system-aarch64 -M raspi4b -kernel kernel8.img -serial stdio \
	    -device loader,file=disk.img,addr=0x08000000,force-raw=on \
	    -drive file=sdcard.img,if=sd,format=raw \
	    -netdev $(QEMU_NET) -device usb-hub,port=1 \
	    -device usb-net,netdev=net,port=1.1$(HOST_DNS:%=$(comma)serial=%) \
	    -device usb-kbd,port=1.2 -device usb-mouse,port=1.3

# SD card for QEMU, drive C:. Only created if it is missing. Its size must be
# a power of two
sdcard.img:
	hdiutil create -size 128m -layout MBRSPUD -fs "MS-DOS FAT32" \
	    -volname SDCARD -o sdcard.dmg
	mv sdcard.dmg $@

# Firmware of the WLAN chip, goes to \dos\firmware. Not in git, without it there is no WLAN
WLAN_FILES = $(wildcard pi4_firmware/wlan/brcmfmac*)

# Copy the programs to \dos, etc to \dos\etc, the files of NetSurf and Vim to \dos\netsurf
# and \dos\vim, and autoexec.bat to the image (eject the image in the Finder first)
disk: all
	mkdir -p mnt
	hdiutil attach disk.img -nobrowse -mountpoint mnt
	mkdir -p mnt/dos/etc/ssl && cp -X $(TOOL_FILES) $(DISK_FILES) mnt/dos/ && cp -X $(ETC_FILES) mnt/dos/etc/ && cp -X $(SSL_FILES) mnt/dos/etc/ssl/ && cp -X autoexec.bat mnt/ && mkdir -p mnt/dos/netsurf && cp -RX $(NETSURF_RES)/ mnt/dos/netsurf/ && mkdir -p mnt/dos/vim && cp -RX $(VIM_DIRS:%=%/) mnt/dos/vim/ && mkdir -p mnt/dos/man && cp -RX $(MAN_DIR)/ mnt/dos/man/ && mkdir -p mnt/dos/devel && cp -RX $(DEVEL_DIR)/ mnt/dos/devel/ && rm -f mnt/dos/devel/done && mkdir -p mnt/dos/firmware && { [ -z "$(WLAN_FILES)" ] || cp -X $(WLAN_FILES) mnt/dos/firmware/; } ; hdiutil detach mnt
	rmdir mnt

# ---- Distribution ----

# Image with everything a Raspberry Pi needs. It names the commit it was built
# from, so commit all changes before
dist: all
	@TOOL_FILES="$(TOOL_FILES)" DISK_FILES="$(DISK_FILES)" ETC_FILES="$(ETC_FILES)" \
	    SSL_FILES="$(SSL_FILES)" NETSURF_RES="$(NETSURF_RES)" VIM_DIRS="$(VIM_DIRS)" MAN_DIR="$(MAN_DIR)" \
	    DEVEL_DIR="$(DEVEL_DIR)" dist/image.sh

# Firmware for the Pi 4B and 400, always the same tested version. For a new one
# change the commit here and in dist/licenses/readme.txt, the checksums and the
# source code in dist/licenses/dtb-source
FIRMWARE_COMMIT = 9e4cd2592a1012a79b70e1abe6ed71953c4a0c37
FIRMWARE_URL    = https://raw.githubusercontent.com/raspberrypi/firmware/$(FIRMWARE_COMMIT)/boot
# The WLAN chips, the same way: 43455 in the Pi 4B, 5 and 500, 43456 in the Pi 400. The kernel looks for these names
WLAN_COMMIT = 323b1ec66b69c7b8f0f5cfa47e282d085b2e129e
WLAN_URL    = https://raw.githubusercontent.com/RPi-Distro/firmware-nonfree/$(WLAN_COMMIT)/debian/added-firmware
firmware:
	cd pi4_firmware && for f in $$(awk '{ print $$2 }' ../dist/firmware.sha256); do \
	    curl -fsSL -o $$f $(FIRMWARE_URL)/$$f || exit 1; \
	done && shasum -a 256 -c ../dist/firmware.sha256
	mkdir -p pi4_firmware/wlan && cd pi4_firmware/wlan && \
	    curl -fsSL -o brcmfmac43455-sdio.bin $(WLAN_URL)/cypress/cyfmac43455-sdio-minimal.bin && \
	    curl -fsSL -o brcmfmac43455-sdio.clm_blob $(WLAN_URL)/cypress/cyfmac43455-sdio.clm_blob && \
	    curl -fsSL -o brcmfmac43455-sdio.txt $(WLAN_URL)/brcm/brcmfmac43455-sdio.txt && \
	    for e in bin clm_blob txt; do \
	        curl -fsSL -o brcmfmac43456-sdio.$$e $(WLAN_URL)/brcm/brcmfmac43456-sdio.$$e || exit 1; \
	    done && \
	    shasum -a 256 -c ../../dist/wlan.sha256

clean:
	rm -f dist/*.img
	rm -f kernel8.elf kernel8.img kernel/*.o kernel/*.d tools/*.o tools/*.d tools/*.a
	rm -f $(LWIP_OBJS) $(LWIP_OBJS:.o=.d)
	rm -f libc/*.o libc/*.d libc/*.a libc/math/*.o libc/math/*.d \
	      libc/regex/*.o libc/regex/*.d
	rm -f libs/*/*.o libs/*/*.d libs/*/*.a libs/*/*/*.o libs/*/*/*.d
	rm -f $(MBEDTLS_OBJS) $(MBEDTLS_OBJS:.o=.d)
	rm -rf $(DEVEL_DIR)
	rm -f $(CLEAN_FILES) ids/disk/*.ids po/*.mo
	rm -f tools/*/*.o tools/*/*.d tools/*/*.elf tools/*/*.com

.PHONY: all run disk dist firmware po clean

-include $(wildcard $(MBEDTLS_OBJS:.o=.d) kernel/*.d kernel/lwip/*/*.d kernel/lwip/*/*/*.d kernel/lwip/*/*/*/*.d libc/*.d libc/math/*.d libc/regex/*.d tools/*.d tools/*/*.d libs/*/*.d libs/*/*/*.d)
