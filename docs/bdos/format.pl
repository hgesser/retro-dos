#!/usr/bin/perl
# Retro-DOS
# SPDX-License-Identifier: GPL-2.0-or-later
#
# format.pl: turn functions.txt into the pages for GitHub, and compare it with the kernel.
# "make docs" calls it in the main directory

use strict;
use warnings;
use open qw(:std :encoding(UTF-8));
use FindBin;
use lib $FindBin::Bin;
use Functions;

my $DIR    = 'docs/bdos';
my $SOURCE = "$DIR/functions.txt";
my $KERNEL = 'kernel/bdos.c';

my ($functions, $count) = read_functions($SOURCE);
my @functions = @$functions;
my %count = %$count;

# ---- Compare with the kernel ----

my ($body) = slurp($KERNEL) =~ /^void bdos\(struct frame \*f\)\n(.*?)^}/ms
    or die "$KERNEL: bdos() not found\n";
my %kernel = map { hex($_) => 1 } $body =~ /^        case (0x[0-9A-Fa-f]+):/mg;
my $errors = 0;
for (sort { $a <=> $b } keys %{{ %kernel, %{$count{retro}} }}) {
    next if $kernel{$_} && $count{retro}{$_};
    printf STDERR $kernel{$_} ? "$SOURCE: function 0x%02X of the kernel is missing\n"
                              : "$SOURCE: the kernel has no function 0x%02X\n", $_;
    $errors = 1;
}
exit 1 if $errors;

# ---- Write the pages ----

my %HEAD = (
    en => "| Number | Name | Retro-DOS | MS-DOS 6.22 | CP/M | Purpose | Differences from MS-DOS |",
    de => "| Nummer | Kurzname | Retro-DOS | MS-DOS 6.22 | CP/M | Zweck | Abweichungen von MS-DOS |");

for my $l (qw(en de)) {
    my $table = "$HEAD{$l}\n|---|---|:-:|:-:|:-:|---|---|";
    for (@functions) {
        my @cells = (sprintf('0x%02X', $_->{number}), $_->{name},
                     (map { $_ eq 'X' ? 'X' : "\x{2013}" } @$_{qw(retro dos cpm)}),
                     $_->{$l}, $_->{"note $l"} // '');
        s/\|/\\|/g for @cells;
        $table .= "\n| " . join(' | ', @cells) . ' |';
    }
    my $calls = $l eq 'en' ? '| Number | Name | `x0`, `x1`, `x2` | Result in `x0` |'
                           : '| Nummer | Kurzname | `x0`, `x1`, `x2` | Ergebnis in `x0` |';
    $calls .= "\n|---|---|---|---|";
    for (grep { $_->{retro} eq 'X' } @functions) {
        $calls .= sprintf "\n| 0x%02X | %s | %s | %s |", $_->{number}, $_->{name},
                          $_->{parameters} ? "`$_->{parameters}`" : '', $_->{result};
    }
    my $page = slurp("$DIR/intro.$l.md");
    $page =~ s/\{table\}/$table/;
    $page =~ s/\{calls\}/$calls/;
    $page =~ s/\{(retro|dos|cpm)\}/scalar keys %{$count{$1}}/ge;
    my $name = $l eq 'en' ? "$DIR/README.md" : "$DIR/README.$l.md";
    open my $out, '>', $name or die "$name: $!\n";
    print $out "<!-- Generated from functions.txt and intro.$l.md by \"make docs\", do not edit -->\n\n$page";
    close $out or die "$name: $!\n";
}
