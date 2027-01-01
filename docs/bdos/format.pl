#!/usr/bin/perl
# Retro-DOS
# SPDX-License-Identifier: GPL-2.0-or-later
#
# format.pl: turn functions.txt into the pages for GitHub, and compare it with the kernel.
# "make docs" calls it in the main directory

use strict;
use warnings;
use open qw(:std :encoding(UTF-8));

my $DIR    = 'docs/bdos';
my $SOURCE = "$DIR/functions.txt";
my $KERNEL = 'kernel/bdos.c';

sub slurp {
    my ($name) = @_;
    open my $in, '<', $name or die "$name: $!\n";
    local $/;
    return <$in>;
}

# ---- Read the functions ----

my (@functions, $f);
my $line = 0;
for (split /\n/, slurp($SOURCE)) {
    $line++;
    next if /^#/ || /^\s*$/;
    if (/^0x([0-9A-F]+) \| (.+) \| ([X-]) ([X-]) ([X-])$/) {
        $f = { number => hex $1, name => $2, retro => $3, dos => $4, cpm => $5, line => $line };
        push @functions, $f;
    } elsif ($f && /^((?:note )?(?:en|de)): (.+)$/ && !$f->{$1}) {
        $f->{$1} = $2;
    } else {
        die "$SOURCE:$line: cannot understand this line\n";
    }
}

my ($last, %retro, %count) = (0);
for (@functions) {
    my $where = "$SOURCE:$_->{line}";
    die "$where: number is not in order\n" if $_->{number} < $last;
    $last = $_->{number};
    die "$where: en or de is missing\n" unless $_->{en} && $_->{de};
    die "$where: note only in one language\n" if !$_->{'note en'} != !$_->{'note de'};
    die "$where: no system has this function\n" unless "$_->{retro}$_->{dos}$_->{cpm}" =~ /X/;
    for my $system (qw(retro dos cpm)) {
        next unless $_->{$system} eq 'X';
        die "$where: $system has this number twice\n" if $count{$system}{$_->{number}}++;
    }
}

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
    my $page = slurp("$DIR/intro.$l.md");
    $page =~ s/\{table\}/$table/;
    $page =~ s/\{(retro|dos|cpm)\}/scalar keys %{$count{$1}}/ge;
    my $name = $l eq 'en' ? "$DIR/README.md" : "$DIR/README.$l.md";
    open my $out, '>', $name or die "$name: $!\n";
    print $out "<!-- Generated from functions.txt and intro.$l.md by \"make docs\", do not edit -->\n\n$page";
    close $out or die "$name: $!\n";
}
