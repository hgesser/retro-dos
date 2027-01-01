#!/bin/bash
# Retro-DOS
# SPDX-License-Identifier: GPL-2.0-or-later
# image.sh: builds the image for an SD card or a USB stick, called by "make dist"
#
# The image has one partition with the files the Raspberry Pi needs. One of them
# is disk.img, drive A: with all programs. Both are created from scratch, so
# nothing from disk.img of the project gets in. The same commit always leads to
# the same image.
#
# TOOL_FILES, DISK_FILES, ETC_FILES and SSL_FILES come from the Makefile
set -e
set -o pipefail
# With another language mtools creates the directory "de", but does not find it again.
# The image should not depend on the language anyway
export LC_ALL=C
cd "$(dirname "$0")/.."
root=$PWD

IMAGE=dist/retro-dos.img            # stays for writing it directly, not in git
ZIP=$IMAGE.zip
FIRMWARE="start4.elf fixup4.dat bcm2711-rpi-400.dtb bcm2711-rpi-4-b.dtb"

for tool in mformat mcopy mmd zip shasum; do
    command -v $tool > /dev/null || { echo "$tool is missing (brew install mtools)"; exit 1; }
done
(cd pi4_firmware && shasum -a 256 -c ../dist/firmware.sha256 > /dev/null) || {
    echo "The Raspberry Pi firmware is missing or has another version: make firmware"
    exit 1
}

(cd pi4_firmware/wlan && shasum -a 256 -c ../../dist/wlan.sha256 > /dev/null) || {
    echo "The firmware of the WLAN chip is missing or has another version: make firmware"
    exit 1
}

# Passwords of a WLAN must not get into an image for everybody
if grep -qE '^[[:space:]]*(psk|sae_password|wep_key[0-9]|password)[[:space:]]*=' etc/wpa_supplicant.conf; then
    echo "There is a password in etc/wpa_supplicant.conf. It belongs on another drive"
    exit 1
fi

# The version includes the commit, so that everybody can find the source code. The
# finished image does not count as a change
commit=$(git rev-parse HEAD)
short=$(git rev-parse --short HEAD)
day=$(git show -s --format=%cd --date=format:%Y-%m-%d HEAD)
number=$(sed -n 's/^#define OS_VERSION "\(.*\)"$/\1/p' kernel/version.h)
version="$number, $day ($short)"
if ! git diff --quiet HEAD -- . ":!$ZIP"; then
    version="$version, with changes"
    commit="$commit, with changes"
    echo "Warning: there are changes without a commit. Do not publish this image,"
    echo "nobody could find its source code"
fi

# One time stamp for all files, that of the commit
export TZ=UTC
SOURCE_DATE_EPOCH=$(git show -s --format=%ct HEAD)
export SOURCE_DATE_EPOCH
stamp=$(git show -s --format=%cd --date=format-local:%Y%m%d%H%M.%S HEAD)

work=$(mktemp -d "${TMPDIR:-/tmp}/retro-dos.XXXXXX")
trap 'rm -rf "$work"' EXIT

# Fill in the version, with line ends for DOS and Windows
text() {
    sed -e "s/@VERSION@/$version/" -e "s/@COMMIT@/$commit/" -e $'s/$/\r/' "$1" > "$2"
}

# new_image FILE MIB CLUSTER NAME DIRECTORY: a medium with one FAT32 partition from
# 1 MiB on that contains what is in the directory
new_image() {
    local file=$1 sectors=$(($2 * 2048 - 2048)) size
    rm -f "$file"
    dd if=/dev/zero of="$file" bs=1048576 count=0 seek="$2" 2> /dev/null
    # Table of partitions: type 0C = FAT32, start 2048, number of sectors
    size=$(printf '\\x%02x\\x%02x\\x%02x\\x%02x' $((sectors & 255)) \
           $((sectors >> 8 & 255)) $((sectors >> 16 & 255)) $((sectors >> 24 & 255)))
    printf "\\x00\\xfe\\xff\\xff\\x0c\\xfe\\xff\\xff\\x00\\x08\\x00\\x00$size" |
        dd of="$file" bs=1 seek=446 conv=notrunc 2> /dev/null
    printf '\x55\xaa' | dd of="$file" bs=1 seek=510 conv=notrunc 2> /dev/null
    mformat -i "$file@@1M" -F -T $sectors -h 255 -s 63 -H 2048 -c "$3" \
            -N 52444F53 -v "$4" ::
    # mformat writes the name twice, the second time as a long file name. Checking
    # programs complain about that, so mark this first entry (32 bytes) as deleted
    size=$(od -An -tu4 -j $((1048576 + 36)) -N 4 "$file")
    printf '\xe5' | dd of="$file" bs=1 seek=$((1048576 + (32 + 2 * size) * 512)) \
                       conv=notrunc 2> /dev/null
    # One directory after the other, sorted by name
    find "$5" -exec touch -t "$stamp" {} +
    (cd "$5" && find . -type d | LC_ALL=C sort) | while read -r dir; do
        [ "$dir" = . ] || mmd -i "$file@@1M" "::$dir"
        (cd "$5/$dir" && find . -type f -maxdepth 1 | LC_ALL=C sort | tr '\n' '\0' |
            xargs -0 -J % mcopy -i "$file@@1M" -m -Q % "::$dir/")
    done
}

# ---- Drive A: ----

a=$work/a
mkdir -p "$a/dos/etc/ssl" "$a/dos/netsurf" "$a/dos/man" "$a/dos/firmware" "$a/dos/devel" \
    "$a/dos/vim"
cp -X $TOOL_FILES $DISK_FILES "$a/dos/"
cp -X $ETC_FILES "$a/dos/etc/"
cp -X $SSL_FILES "$a/dos/etc/ssl/"
cp -RX $NETSURF_RES/ "$a/dos/netsurf/"
for d in $VIM_DIRS; do cp -RX "$d/" "$a/dos/vim/"; done
cp -RX $MAN_DIR/ "$a/dos/man/"
cp -RX $DEVEL_DIR/ "$a/dos/devel/"
rm "$a/dos/devel/done"
cp -X autoexec.bat "$a/"
for f in $(awk '{ print $2 }' dist/wlan.sha256); do
    cp -X "pi4_firmware/wlan/$f" "$a/dos/firmware/"
done

# ---- The medium ----

m=$work/m
l=$m/licenses
mkdir -p "$l"
cp -X kernel8.img pi4_firmware/config.txt "$m/"
for f in $FIRMWARE; do cp -X "pi4_firmware/$f" "$m/"; done
text dist/readme.txt "$m/readme.txt"

# The texts are collected from the directories of the parts, so they always match.
# In dist/licenses is only what has no other place in the project
cp -X  LICENSE                  "$l/gpl-2.0.txt"
cp -X  tools/netcat/LICENSE     "$l/gpl-3.0.txt"
cp -X  tools/nc/LICENSE         "$l/mpl-2.0.txt"
cp -X  tools/edit/contrib.txt   "$l/edit-authors.txt"
cp -X  tools/gwbasic/LICENSE    "$l/gwbasic.txt"
cp -X  kernel/lwip/COPYING      "$l/lwip.txt"
cp -X  libc/math/COPYRIGHT      "$l/musl.txt"
cp -X  libs/mbedtls/LICENSE     "$l/mbedtls.txt"
cp -X  libs/zlib/LICENSE        "$l/zlib.txt"
cp -X  libs/netsurf/netsurf/COPYING "$l/netsurf.txt"
for f in libcss libdom libhubbub libnsbmp libnsfb libnsgif libnsutils libparserutils \
         libsvgtiny libwapcaplet; do
    printf '%s\n\n' "$f"
    cat libs/netsurf/$f/COPYING
    printf '\n\n'
done > "$l/netsurf-libraries.txt"
cp -X  libs/netsurf/res/fonts/license.txt "$l/dejavu.txt"
cp -X  libs/dropbear/LICENSE    "$l/dropbear.txt"
cat libs/dropbear/libtomcrypt/LICENSE libs/dropbear/libtommath/LICENSE > "$l/libtom.txt"
cp -X  libs/vim/LICENSE         "$l/vim.txt"
cp -X  libs/png/LICENSE         "$l/libpng.txt"
cat libs/jpeg/LICENSE.md libs/jpeg/README.ijg > "$l/libjpeg.txt"
cat libs/webp/COPYING libs/webp/PATENTS > "$l/libwebp.txt"
cp -X  libs/tinycc/COPYING     "$l/lgpl-2.1.txt"
cp -X  libs/bzip2/LICENSE       "$l/bzip2.txt"
cp -X  libs/xz/COPYING.0BSD     "$l/xz.txt"
cp -X  libs/magic/COPYING       "$l/libmagic.txt"
cp -X  fonts/LICENSE.spleen     "$l/spleen.txt"
cp -X  fonts/README.font8x8     "$l/font8x8.txt"
cp -X  dist/licenses/linux.txt dist/licenses/raspberry-pi-firmware.txt \
       dist/licenses/bwfm.txt dist/licenses/cypress.txt dist/licenses/synaptics.txt "$l/"
cp -RX dist/licenses/dtb-source "$l/"
text dist/licenses/readme.txt "$l/readme.txt"
find "$work" -name .DS_Store -delete
chmod -R u+w "$work"

new_image "$work/disk.img" 64 1 RETRODOS "$a"
mv "$work/disk.img" "$m/"
new_image "$root/$IMAGE" 256 4 RETRO-DOS "$m"

touch -t "$stamp" "$IMAGE"
rm -f "$ZIP"
(cd dist && zip -q -9 -X retro-dos.img.zip retro-dos.img)
echo "$ZIP, version $version"
