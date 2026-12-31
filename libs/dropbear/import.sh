#!/bin/bash
# Retro-DOS
# SPDX-License-Identifier: GPL-2.0-or-later
#
# import.sh: take over Dropbear, an SSH client and server, from the unpacked source archive:
#
#     bash libs/dropbear/import.sh DIRECTORY/dropbear-2026.95
#
# Copies what we need, unchanged. Everything of our own is in retrodos/

set -eo pipefail
from=$(cd "$1" && pwd)
cd "$(dirname "$0")"
CC=${CC:-aarch64-elf-gcc}
NM=${NM:-aarch64-elf-nm}

rm -rf src libtomcrypt libtommath
mkdir -p src
cp "$from/LICENSE" LICENSE
mkdir -p libtomcrypt libtommath
cp "$from/libtomcrypt/LICENSE" libtomcrypt/
cp "$from/libtommath/LICENSE" libtommath/

# ---- Dropbear ----

# The lists COMMONOBJS, CLISVROBJS and CLIOBJS in its Makefile, then what ssh-keygen and
# scp need, and SVROBJS without what needs processes and passwords
sources="dbutil buffer dbhelpers dss bignum signkey rsa dbrandom queue atomicio compat
    fake-rfc2553 ltc_prng ecc ecdsa sk-ecdsa crypto_desc curve25519 ed25519 sk-ed25519
    dbmalloc dbctype
    common-session packet common-algo common-kex common-channel common-chansession
    termcodes loginrec tcp-accept listener process-packet dh_groups common-runopts
    circbuffer list netio chachapoly gcm kex-x25519 kex-dh kex-ecdh kex-pqhybrid
    sntrup761 mlkem768
    cli-main cli-auth cli-authpasswd cli-kex cli-session cli-runopts cli-chansession
    cli-authpubkey cli-tcpfwd cli-channel cli-authinteract cli-agentfwd cli-readconf
    keyimport signkey_ossh gened25519 genrsa scp scpmisc progressmeter
    svr-auth svr-authpubkey svr-authpubkeyoptions svr-forward svr-kex svr-runopts
    svr-service svr-session"
for s in $sources; do cp "$from/src/$s.c" src/; done
cp "$from"/src/*.h src/
rm -f src/config.h src/localoptions.h src/default_options_guard.h
# Its Makefile does this, too: every option can be set before
sh "$from/src/ifndef_wrapper.sh" < "$from/src/default_options.h" > src/default_options_guard.h

# ---- LibTomCrypt and LibTomMath ----

# Most files are empty with our options. Take the others, and what they include. The
# tables (...tab.c) of LibTomCrypt are only read by others
work=$(mktemp -d)
trap 'rm -r "$work"' EXIT
export CC NM from work
export flags="-w -ffreestanding -std=gnu11 -DLOCALOPTIONS_H_EXISTS -DLTC_SOURCE -Iretrodos -Isrc
       -I../../libc/include -I../../kernel -I$from/libtomcrypt/src/headers -I$from/libtommath"
cat > "$work/needed.sh" <<'END'
name=${1#$from/}
o=$work/${name//\//-}
$CC $flags -MMD -MF "$o.d" -c "$1" -o "$o.o" || exit 255
if [ -n "$($NM -g --defined-only "$o.o")" ]; then
    tr ' \\' '\n\n' < "$o.d" | grep "^$from/libtom" > "$o.list"
fi
END
find "$from/libtomcrypt/src" "$from/libtommath" -name '*.c' ! -path '*/src/*tab.c' -print0 |
    xargs -0 -n 1 -P 8 bash "$work/needed.sh"
cat "$work"/*.list | sort -u | while read -r file; do
    name=${file#$from/}
    mkdir -p "$(dirname "$name")"
    cp "$file" "$name"
done
