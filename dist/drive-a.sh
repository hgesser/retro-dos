# Retro-DOS
# SPDX-License-Identifier: GPL-2.0-or-later
# drive-a.sh: which files belong on drive A:, for disk.sh and image.sh
#
# TOOL_FILES, DISK_FILES and the others come from the Makefile

# drive_a DIRECTORY: put them there, in an empty directory
drive_a() {
    local a=$1 d
    mkdir -p "$a/dos/etc/ssl" "$a/dos/netsurf" "$a/dos/man" "$a/dos/firmware" "$a/dos/devel" \
        "$a/dos/vim" "$a/dos/unix"
    cp -X $TOOL_FILES $DISK_FILES "$a/dos/"
    [ -z "$UNIX_FILES" ] || cp -X $UNIX_FILES "$a/dos/unix/"
    for link in $UNIX_LINKS; do
        printf '#!link %s.com\r\n' "${link#*=}" > "$a/dos/unix/${link%%=*}.com"
    done
    cp -X $ETC_FILES "$a/dos/etc/"
    cp -X $SSL_FILES "$a/dos/etc/ssl/"
    cp -RX $NETSURF_RES/ "$a/dos/netsurf/"
    for d in $VIM_DIRS; do cp -RX "$d/" "$a/dos/vim/"; done
    cp -RX $MAN_DIR/ "$a/dos/man/"
    cp -RX $DEVEL_DIR/ "$a/dos/devel/"
    rm "$a/dos/devel/done"
    cp -X autoexec.bat "$a/"
    [ -z "$WLAN_FILES" ] || cp -X $WLAN_FILES "$a/dos/firmware/"
}
