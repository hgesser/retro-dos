# Retro-DOS
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Functions.pm: reads and checks functions.txt, for format.pl and manuals/common/bdos2tex.pl

package Functions;
use strict;
use warnings;
use utf8;
use Exporter 'import';
our @EXPORT = qw(slurp read_functions @TOPICS);

# In this order, with the titles for both languages
our @TOPICS = (
    [console  => 'Input and output',          'Ein- und Ausgabe'],
    [files    => 'Files',                     'Dateien'],
    [drives   => 'Drives and directories',    'Laufwerke und Verzeichnisse'],
    [programs => 'Programs and memory',       'Programme und Speicher'],
    [clock    => 'Date and time',             'Datum und Uhrzeit'],
    [graphics => 'Screen, graphics and mouse', 'Bildschirm, Grafik und Maus'],
    [network  => 'Network',                   'Netzwerk'],
    [cores    => 'Second core and services',  'Zweiter Kern und Dienste'],
    [devices  => 'Devices',                   'Geräte'],
    [system   => 'System',                    'System'],
);

sub slurp {
    my ($name) = @_;
    open my $in, '<:encoding(UTF-8)', $name or die "$name: $!\n";
    local $/;
    return <$in>;
}

# Returns the functions, and how often each system has each number
sub read_functions {
    my ($source) = @_;
    my (@functions, $f);
    my $line = 0;
    for (split /\n/, slurp($source)) {
        $line++;
        next if /^#/ || /^\s*$/;
        if (/^0x([0-9A-F]+) \| (.+) \| ([X-]) ([X-]) ([X-])$/) {
            $f = { number => hex $1, name => $2, retro => $3, dos => $4, cpm => $5, line => $line };
            push @functions, $f;
        } elsif ($f && /^call: (\w+) \| (.+) \| (.+)$/ && !$f->{topic}) {
            @$f{qw(topic parameters result)} = ($1, map { $_ eq '-' ? '' : $_ } $2, $3);
        } elsif ($f && /^((?:note )?(?:en|de)): (.+)$/ && !$f->{$1}) {
            $f->{$1} = $2;
        } else {
            die "$source:$line: cannot understand this line\n";
        }
    }

    my %topics = map { $_->[0] => 1 } @TOPICS;
    my ($last, %count) = (0);
    for (@functions) {
        my $where = "$source:$_->{line}";
        die "$where: number is not in order\n" if $_->{number} < $last;
        $last = $_->{number};
        die "$where: en or de is missing\n" unless $_->{en} && $_->{de};
        die "$where: note only in one language\n" if !$_->{'note en'} != !$_->{'note de'};
        die "$where: no system has this function\n" unless "$_->{retro}$_->{dos}$_->{cpm}" =~ /X/;
        die "$where: call is missing, or there is no such topic\n"
            if $_->{retro} eq 'X' && !$topics{$_->{topic} // ''};
        die "$where: call is only for functions of Retro-DOS\n"
            if $_->{retro} ne 'X' && $_->{topic};
        for my $system (qw(retro dos cpm)) {
            next unless $_->{$system} eq 'X';
            die "$where: $system has this number twice\n" if $count{$system}{$_->{number}}++;
        }
    }
    return \@functions, \%count;
}

1;
