#!/bin/bash
# Retro-DOS
# SPDX-License-Identifier: GPL-2.0-or-later
#
# import.sh: take over the Unix commands of BusyBox from its source archive:
#
#     bash libs/busybox/import.sh directory
#
# The directory has busybox-1.36.1.tar.bz2 from https://busybox.net/downloads/. Which commands
# there are is in the file options. For a new version change the lines below, see
# libs/README.md. Everything of our own is in options, retrodos/ and patches/, so src/ can
# always be replaced

set -eo pipefail
export LC_ALL=C
VERSION=1.36.1
SHA256=b8cc24c9574d809e7279c3be349795c5d5ceb6fdf19ca709f80cde50e47de314

# For commands that are not here: the network, terminals, logins and processes
unused='bb_askpass|bb_getsockname|change_identity|find_pid_by_name|find_root_device|get_console|\
get_shell_name|get_volsize|getpty|herror_msg|inet_common|kernel_version|lineedit|login|\
missing_syscalls|pidfile|procps|progress|read_key|run_shell|securetty|\
setup_environment|speed_table|ubi|xconnect|xgethostbyname'
unused=${unused//[^a-z_|0-9]/}

fail() { echo "$1" >&2; exit 1; }
[ -d "$1" ] || fail "usage: $0 directory"
archive=$(cd "$1" && pwd)/busybox-$VERSION.tar.bz2
cd "$(dirname "$0")"
echo "$SHA256  $archive" | shasum -a 256 -c - > /dev/null ||
    fail "busybox-$VERSION.tar.bz2 is another file, see SHA256 in $0"

work=$(mktemp -d)
trap 'rm -r "$work"' EXIT
tar xjf "$archive" -C "$work"
from=$work/busybox-$VERSION

# What cannot be done without changes. A patch that does not fit any more stops everything
# here, and src/ stays as it was
for p in patches/*.patch; do
    [ -f "$p" ] || continue
    patch -s -p1 -F2 --no-backup-if-mismatch -d "$from" < "$p" ||
        fail "$p does not fit BusyBox $VERSION, adapt it"
done

# Turn on what is in options, and nothing else
(cd "$from"; make allnoconfig; cp .config "$work/all") > "$work/log" 2>&1 ||
    { cat "$work/log"; exit 1; }
perl -e '
    open my $f, $ARGV[0] or die;
    while (<$f>) { s/#.*//; /(\w+)=(\w+)/ ? $value{$1} = $2 : $on{$_}++ for split }
    open $f, $ARGV[1] or die;
    while (<$f>) {
        $_ = "CONFIG_$1=$value{$1}\n" if /^CONFIG_(\w+)=/ && $value{$1};
        $_ = "# CONFIG_$1 is not set\n" if /^CONFIG_(\w+)=y/;
        print unless /^# CONFIG_(\w+) is not set/ && $on{$1};
    }
    print "CONFIG_$_=y\n" for sort keys %on' options "$work/all" > "$from/.config"
(cd "$from"; set +o pipefail; yes n | make oldconfig; make prepare) > "$work/log" 2>&1 ||
    { cat "$work/log"; exit 1; }
perl -e '
    open my $f, $ARGV[0] or die;
    while (<$f>) { s/#.*//; $on{$_} = 1 for split }
    open $f, $ARGV[1] or die;
    while (<$f>) { delete $on{"$1=$2"} if /^CONFIG_(\w+)=(\w+)/; delete $on{$1} if /^CONFIG_(\w+)=y/ }
    die "not possible in options: ", join(" ", sort keys %on), "\n" if %on' options "$from/.config"

# Some files are made by programs, which run on the Mac
(cd "$from"
 cc -w -Iinclude applets/applet_tables.c -o applets/applet_tables
 applets/applet_tables include/applet_tables.h include/NUM_APPLETS.h
 cc -w -Iinclude applets/usage.c -o applets/usage
 sh applets/usage_compressed include/usage_compressed.h applets)
cat > "$from/include/common_bufsiz.h" <<'END'
enum { COMMON_BUFSIZE = 1024 };
extern char bb_common_bufsiz1[];
#define setup_common_bufsiz() ((void)0)
END
echo '#define NUM_SCRIPTS 0' > "$from/include/embedded_scripts.h"
# The time and the name of the computer are in here, and nobody needs them
perl -pi -e 's/^#define AUTOCONF_TIMESTAMP.*/#define AUTOCONF_TIMESTAMP ""/' "$from/include/autoconf.h"

# Only what becomes part of the program: the files that Kbuild lists for these options
new=$work/new
mkdir -p "$new"
(cd "$from"
 perl -e '
    open my $f, ".config"; while (<$f>) { $on{$1} = 1 if /^CONFIG_(\w+)=y/ }
    for my $k (glob("*/Kbuild */*/Kbuild")) {
        (my $dir = $k) =~ s/Kbuild$//;
        open $f, $k;
        while (<$f>) {
            next unless /^lib-(?:y|\$\(CONFIG_(\w+)\))\s*\+=\s*(.*)/ && (!$1 || $on{$1});
            for (split " ", $2) { s/\.o$/.c/; print "$dir$_\n" if -f "$dir$_" }
        }
    }' | sort -u) | grep -v -E "libbb/($unused)\.c" > "$work/files"
while read -r f; do
    mkdir -p "$new/$(dirname "$f")"
    cp "$from/$f" "$new/$f"
done < "$work/files"
# and what these read with #include
cp "$from/coreutils/od_bloaty.c" "$new/coreutils/"
cp "$from/libbb/xatonum_template.c" "$new/libbb/"
mkdir -p "$new/include"
cp "$from"/include/*.h "$new/include/"
rm -f "$new/include/usage.h" "$new"/include/*.src.h
for d in $(cd "$new" && find . -type d ! -name include); do
    ls "$from/$d"/*.h > /dev/null 2>&1 && cp "$from/$d"/*.h "$new/$d/"
done

# The names of the commands, for the links in A:\dos\unix
perl -ne 'print "$1\n" if /^"([^"]+)" "\\0"/' "$from/include/applet_tables.h" |
    grep -v -x -e '\[' -e busybox > "$work/commands"
[ -s "$work/commands" ] || fail "no commands in applet_tables.h"

rm -rf src
mv "$new" src
mv "$work/commands" commands.txt
cp "$from/LICENSE" LICENSE
echo "BusyBox $VERSION with $(wc -l < commands.txt | tr -d ' ') commands is in libs/busybox/src"
