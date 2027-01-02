#!/bin/bash
# Retro-DOS
# SPDX-License-Identifier: GPL-2.0-or-later
#
# import.sh: take over the editor Vim from its source archive:
#
#     bash libs/vim/import.sh vim-v9.2.1653.tar.gz
#
# The archive comes from https://github.com/vim/vim/archive/refs/tags/v9.2.1653.tar.gz.
# For a new version of Vim change the two lines below, see libs/README.md. Everything of
# our own is in retrodos/ and patches/, so src/ can always be replaced

set -eo pipefail
VERSION=9.2.1653
SHA256=f811c45aebe044a55d212739a2f9d5e59e0627e3182e4f49807d6c8151c13d81

[ -f "$1" ] || { echo "usage: $0 vim-v$VERSION.tar.gz" >&2; exit 1; }
archive=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
echo "$SHA256  $archive" | shasum -a 256 -c - > /dev/null ||
    { echo "$1 is not Vim $VERSION, see SHA256 in $0" >&2; exit 1; }
cd "$(dirname "$0")"

work=$(mktemp -d)
trap 'rm -r "$work"' EXIT
tar xzf "$archive" -C "$work" "vim-$VERSION/LICENSE" "vim-$VERSION/src" \
    "vim-$VERSION/runtime"
from=$work/vim-$VERSION

# The list of its Makefile for all systems, without the files for Unix, for windows and for
# what needs processes or a network
skip=" os_unix.c auto/pathdef.c pty.c if_xcmdsrv.c image.c
       image_kitty.c image_sixel.c hardcopy_pango.c socketserver.c terminal.c "
skip=$(echo $skip)
sources=$(sed -n '/^BASIC_SRC = /,/[^\\]$/p' "$from/src/Makefile" | tr -d ' \\\t' |
          grep '\.c$')
mkdir -p "$work/new/proto" "$work/new/xdiff"
for s in $sources; do
    case " $skip " in *" $s "*) continue ;; esac
    cp "$from/src/$s" "$work/new/$s"
done
# These are read by others with #include
cp "$from/src/regexp_bt.c" "$from/src/regexp_nfa.c" "$work/new/"
cp "$from"/src/*.h "$work/new/"
cp "$from"/src/proto/*.pro "$work/new/proto/"
cp "$from"/src/xdiff/*.[ch] "$from/src/xdiff/COPYING" "$work/new/xdiff/"
(cd "$work/new" && rm -f gui_*.h os_[!d]*.h if_*.h wayland.h iscygpty.h dosinst.h \
    proto/gui*.pro proto/if_[!c]*.pro proto/os_*.pro proto/wayland.pro)
cp "$from/src/proto/gui_xim.pro" "$work/new/proto/"

# The files that go to \dos\vim, together with those in disk/
languages="c cpp basic freebasic dosbatch make conf vim help"     # the types of files with colors
files="defaults.vim filetype.vim ftplugin.vim indent.vim scripts.vim ftoff.vim ftplugof.vim
       indoff.vim autoload/dist/ft.vim autoload/dist/script.vim autoload/dist/vimindent.vim
       plugin/matchparen.vim indent/vb.vim
       syntax/syntax.vim syntax/synload.vim syntax/syncolor.vim syntax/nosyntax.vim
       syntax/manual.vim colors/default.vim colors/lists/default.vim"
for l in $languages; do
    files="$files syntax/$l.vim ftplugin/$l.vim indent/$l.vim"
done
mkdir "$work/runtime"
for f in $files; do
    [ -f "$from/runtime/$f" ] || continue           # not every language has all three
    mkdir -p "$work/runtime/$(dirname $f)"
    cp "$from/runtime/$f" "$work/runtime/$f"
done

python3 -I doc.py "$from/runtime/doc" disk/doc "$work/runtime/doc"

# What cannot be done without changes. A patch that does not fit any more stops everything
# here, and src/ stays as it was
for p in patches/*.patch; do
    [ -f "$p" ] || continue
    echo "$p"
    patch -s -p1 -F2 --no-backup-if-mismatch -d "$work/new" < "$p" ||
        { echo "$p does not fit Vim $VERSION, adapt it" >&2; exit 1; }
done

rm -rf src runtime
mv "$work/new" src
mv "$work/runtime" runtime
cp "$from/LICENSE" LICENSE
echo "Vim $VERSION is in libs/vim/src"
