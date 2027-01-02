#!/bin/bash
# Retro-DOS
# SPDX-License-Identifier: GPL-2.0-or-later
# disk.sh: copies the programs and their files to drive A:, called by "make disk"
#
# Other files on the image stay. macOS could do this without mtools, but its driver for FAT
# sometimes fails with "Input/output error". The work is done on a copy, which only becomes
# disk.img when everything is there. So an error cannot leave half an image
set -e
set -o pipefail
export LC_ALL=C                     # see image.sh
export MTOOLS_SKIP_CHECK=1          # hdiutil writes a geometry that mtools does not like
cd "$(dirname "$0")/.."
. dist/drive-a.sh

IMAGE=${IMAGE:-disk.img}

fail() {
    echo "make disk: $1. $IMAGE is unchanged" >&2
    exit 1
}

command -v mcopy > /dev/null || fail "mcopy is missing (brew install mtools)"
[ -f "$IMAGE" ] || fail "there is no $IMAGE, see README.md"
# Whoever has it open would not see the new files, and could write to the old ones
path=$(cd "$(dirname "$IMAGE")" && pwd -P)/$(basename "$IMAGE")
open=
if command -v hdiutil > /dev/null; then open=$(hdiutil info | sed -n 's/^image-path *: //p'); fi
if grep -qxF "$path" <<< "$open"; then fail "the image is open on the Mac, eject it first"; fi

work=$(mktemp -d "${TMPDIR:-/tmp}/retro-dos.XXXXXX")
new=$IMAGE.new
trap 'rm -rf "$work" "$new"' EXIT

mkdir "$work/a"
drive_a "$work/a"                   # not with ||, then set -e would not work in it
find "$work/a" -name .DS_Store -delete
chmod -R u+w "$work/a"

# The first partition begins at this block
start=$(od -An -tu4 -j 454 -N 4 "$IMAGE" | tr -d ' ')
drive=$new@@$((start * 512))
old=()
while IFS= read -r file; do old+=("::/$file"); done < <(cd "$work/a" && find . -type f | sed 's,^\./,,')

# On the Mac mcopy 4.0.43 sometimes never ends, at least with UTF-8 in LC_ALL. So delete the old
# files first, and if it takes too long, try again with a new copy of the image
copy_files() {
    cp -p "$IMAGE" "$new"
    mdel -i "$drive" "${old[@]}" < /dev/null > /dev/null 2>&1 || true   # new ones are missing
    mcopy -s -o -m -Q -i "$drive" "$work/a/dos" "$work/a/autoexec.bat" ::/ < /dev/null &
    local pid=$! tenths=0
    while kill -0 $pid 2> /dev/null; do
        if [ $tenths -ge $((${DISK_SECONDS:-30} * 10)) ]; then
            kill $pid
            wait $pid 2> /dev/null || true
            return 2
        fi
        sleep 0.1
        tenths=$((tenths + 1))
    done
    wait $pid
}
for try in 1 2 3; do
    result=0
    copy_files || result=$?
    [ $result -eq 2 ] || break
    echo "mcopy does not end, starting again" >&2
done
[ $result -ne 2 ] || fail "mcopy did not end three times"
[ $result -eq 0 ] || fail "could not copy the files, maybe the image is full"

# Read everything again, mcopy does not report every error. Not with mcopy, on the Mac it
# changes some names
count=0
while IFS= read -r file; do
    mtype -i "$drive" "::/$file" < /dev/null | cmp -s - "$work/a/$file" ||
        fail "$file did not arrive"
    count=$((count + 1))
done < <(cd "$work/a" && find . -type f | sed 's,^\./,,')

mv "$new" "$IMAGE"
echo "$IMAGE: $count files copied and checked"
