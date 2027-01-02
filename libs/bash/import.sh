#!/bin/bash
# Retro-DOS
# SPDX-License-Identifier: GPL-2.0-or-later
#
# import.sh: take over the shell Bash from its source archive and the official patches:
#
#     bash libs/bash/import.sh directory
#
# The directory has bash-5.3.tar.gz and the patches bash53-001 to bash53-020 from
# https://ftp.gnu.org/gnu/bash/. For a new version change the lines below, see
# libs/README.md. Everything of our own is in retrodos/ and patches/, so src/ can always be
# replaced

set -eo pipefail
VERSION=5.3
PATCHES=20
SHA256=0d5cd86965f869a26cf64f4b71be7b96f90a3ba8b3d74e27e8e9d9d5550f31ba
# of all patches one after the other
PATCHES_SHA256=67aa3c11559c91dde818a8466a6a0b312de5f42b0c3f6b90cdd61ec4b7c8fd4d

fail() { echo "$1" >&2; exit 1; }
[ -d "$1" ] || fail "usage: $0 directory"
archives=$(cd "$1" && pwd)
cd "$(dirname "$0")"
list=$(seq -f "$archives/bash${VERSION/./}-%03g" 1 $PATCHES)
echo "$SHA256  $archives/bash-$VERSION.tar.gz" | shasum -a 256 -c - > /dev/null ||
    fail "bash-$VERSION.tar.gz is another file, see SHA256 in $0"
[ "$(cat $list | shasum -a 256)" = "$PATCHES_SHA256  -" ] || fail "the patches are others"

work=$(mktemp -d)
trap 'rm -r "$work"' EXIT
tar xzf "$archives/bash-$VERSION.tar.gz" -C "$work"
from=$work/bash-$VERSION
for p in $list; do patch -s -p0 -d "$from" < "$p"; done

# What cannot be done without changes. A patch that does not fit any more stops everything
# here, and src/ stays as it was
for p in patches/*.patch; do
    [ -f "$p" ] || continue
    patch -s -p1 -F2 --no-backup-if-mismatch -d "$from" < "$p" ||
        fail "$p does not fit Bash $VERSION, adapt it"
done

# Only what becomes part of the program. What configure would leave out is not here, either
new=$work/new
mkdir -p "$new/builtins" "$new/include" "$new/lib/sh" "$new/lib/glob" "$new/lib/tilde" \
         "$new/lib/readline" \
         "$new/support"
cp "$from"/*.[chy] "$new/"
cp "$from"/builtins/*.def "$from"/builtins/*.[ch] "$new/builtins/"
cp "$from"/include/*.h "$new/include/"
for d in sh glob tilde readline; do cp "$from/lib/$d"/*.[ch] "$new/lib/$d/"; done
cp "$from"/support/*signames.c "$new/support/"
cp "$from/COPYING" "$work/COPYING"
(cd "$new" && rm -f jobs.c array2.c builtins/psize.c lib/tilde/shell.c lib/sh/strftime.c \
    lib/sh/getenv.c lib/sh/netopen.c lib/sh/netconn.c lib/sh/inet_aton.c)
# Bash has its own ones of these
for f in shell.c tilde.c xmalloc.c xfree.c; do rm "$new/lib/readline/"$f; done
# and these are in our C library
for f in memset mktime strcasestr strdup strlcpy strstr; do rm "$new/lib/sh/$f.c"; done

# Some files are made by programs, which run on the Mac
host=$work/host
mkdir "$host"; touch "$host/buildconf.h"
cp retrodos/config.h "$host/"
flags="-w -DHAVE_CONFIG_H -DSHELL -I$host -I$new -I$new/include -I$new/lib"
cc $flags "$new/mksyntax.c" -o "$host/mksyntax"
cc $flags "$new/builtins/mkbuiltins.c" -o "$host/mkbuiltins"
"$host/mksyntax" -o "$new/syntax.c"
(cd "$new/builtins"
 for f in *.def; do "$host/mkbuiltins" -D . "$f"; done
 "$host/mkbuiltins" -externfile builtext.h -structfile builtins.c -noproduction -D . *.def)
rm -f .build                   # otherwise mkversion.sh counts on from there
bash "$from/support/mkversion.sh" -b -S "$from" -s release -d $VERSION -o "$new/version.h"
rm -f .build "$new/.build" "$new/mksyntax.c" "$new/builtins/mkbuiltins.c" "$new/builtins/gen-helpfiles.c"

rm -rf src
mv "$new" src
mv "$work/COPYING" COPYING
echo "Bash $VERSION.$PATCHES is in libs/bash/src"
