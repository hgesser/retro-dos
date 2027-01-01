#!/usr/bin/perl
# Retro-DOS
# SPDX-License-Identifier: GPL-2.0-or-later
# format.pl: turns the manual pages in man/<language>/*.1 (mdoc, read by mandoc)
# into the files for the program man and into Markdown for GitHub
#
# format.pl page en/sort.1           page for man: CP437, 78 columns. "x\bx" is
#                                    bold and "_\bx" underlined, as in catman
# format.pl index en/*.1             list of all pages for man
# format.pl markdown en/sort.1       the same page for GitHub
# format.pl markdown-index en/*.1    list of all pages for GitHub
#
# A file with only the line ".so md.1" is another name for the page md.1.
#
# Called by tools/man/build.mk. The result goes to the output
use strict;
use warnings;
use utf8;
use Encode qw(decode encode);
use File::Basename;

my $WIDTH = 78;
my %TITLE = (en => 'Retro-DOS Manual', de => 'Retro-DOS-Handbuch');
my %OTHER = (en => 'English', de => 'Deutsch');
my %HINT  = (en => 'Show a page: man name', de => 'Eine Seite zeigen: man name');
my %HEAD  = (en => 'PROGRAMS AND COMMANDS', de => 'PROGRAMME UND BEFEHLE');
my %MONTHS = (de => { January => 'Januar', February => 'Februar', March => 'März',
    May => 'Mai', June => 'Juni', July => 'Juli', October => 'Oktober',
    December => 'Dezember' });

my ($mode, @files) = @ARGV;
die "Usage: format.pl page|index|markdown|markdown-index file...\n" unless @files;
my $lang = basename(dirname($files[0]));
my $title = $TITLE{$lang} or die "format.pl: unknown language $lang\n";

sub source {
    my ($file) = @_;
    open(my $f, '<:encoding(UTF-8)', $file) or die "$file: $!\n";
    my @lines = <$f>;
    return @lines;
}

# The file with the text, for another name of a page that is not the file itself
sub target {
    my ($file) = @_;
    my ($first) = source($file);
    return $first =~ /^\.so (\S+)/ ? dirname($file) . "/$1" : $file;
}

# mandoc silently swallows a single backslash, and paths are full of them. So only
# what we need is allowed: \e = backslash, \& = nothing, \(xx = character, \" = comment
sub check {
    my ($file) = @_;
    my ($n, $bad) = (0, 0);
    my $dir = dirname($file);
    for (source($file)) {
        $n++;
        if (/^\.Xr (\S+)/ && !-e "$dir/$1.1") {
            print STDERR "$file:$n: there is no page about $1\n";
            $bad = 1;
        }
        s/\\(?:[e&"]|\(\w\w)//g;
        next unless /\\/;
        print STDERR "$file:$n: write a backslash as \\e\n";
        $bad = 1;
    }
    my $messages = `mandoc -K utf-8 -T lint -W warning "$file" 2>&1`;
    print STDERR $messages;
    exit 1 if $bad || $messages ne '';
}

sub mandoc {
    my ($file, $options) = @_;
    # The Markdown of mandoc breaks umlauts and lists after .Ql, but not after .Li
    my $change = $options =~ /markdown/ ? 's/^\.Ql /.Li /;s/^\.It Ql /.It Li /' : '';
    my $text = `sed '$change' "$file" | mandoc -K utf-8 $options`;
    die "format.pl: mandoc failed for $file\n" if $? != 0;
    return split /\n/, decode('UTF-8', $text);
}

# Names and description from the section NAME, the first one is that of the file
sub about {
    my ($file) = @_;
    my ($text, @names);
    for (source($file)) {
        push @names, $1 if !defined $text && /^\.Nm (\S+)/;
        $text = $1 if !defined $text && /^\.Nd (.+)/;
    }
    die "$file: .Nm or .Nd is missing\n" unless @names && defined $text;
    die "$file: .Nm is $names[0]\n" if $names[0] ne basename($file, '.1');
    return ($names[0], $text, @names);
}

sub date {
    my ($line) = @_;
    return $line if $lang eq 'en';
    $line =~ s{([A-Z][a-z]+) (\d+), (\d{4})}
              {"$2. " . ($MONTHS{$lang}{$1} || $1) . " $3"}e;
    return $line;
}

# Left, middle and right part of a line
sub three {
    my ($left, $middle, $right) = @_;
    my $before = int(($WIDTH - length $middle) / 2) - length $left;
    my $line = $left . ' ' x $before . $middle;
    return $line . ' ' x ($WIDTH - length($line) - length $right) . $right;
}

sub bold {
    return join '', map { $_ eq ' ' ? $_ : "$_\b$_" } split //, $_[0];
}

# Print lines for DOS
sub dos {
    binmode STDOUT;
    for (@_) {
        my $line = $_;
        $line =~ tr/“”„‘’‐–—−•\x{A0}/"""''\-\-\-\-\x{B7} /;
        $line =~ s/…/.../g;
        $line =~ s/\s+$//;
        print encode('cp437', $line, Encode::FB_CROAK), "\r\n";
    }
}

sub page {
    my ($file) = @_;
    my $name = uc((about($file))[0]) . '(1)';
    my @lines = mandoc($file, "-T utf8 -O width=$WIDTH");
    $lines[0] = three($name, $title, $name);
    my ($date) = date($lines[-1]) =~ /^Retro-DOS\s+(.*?)\s+Retro-DOS$/
        or die "$file: .Os Retro-DOS is missing\n";
    $lines[-1] = three('Retro-DOS', $date, $name);
    dos(@lines);
}

sub list {
    my ($width, @entries) = (0);
    for my $file (@files) {
        my (undef, $text, @names) = about($file);
        my $name = join ', ', @names;
        push @entries, [$name, $text];
        $width = length $name if length $name > $width;
    }
    my @lines = (three('MAN(1)', $title, 'MAN(1)'), '', bold($HEAD{$lang}));
    for (sort { $a->[0] cmp $b->[0] } @entries) {
        my $line = ' ' x 5 . bold($_->[0]) . ' ' x ($width + 3 - length $_->[0]) . $_->[1];
        die "The description of $_->[0] is too long\n"
            if 5 + $width + 3 + length $_->[1] > $WIDTH;
        push @lines, $line;
    }
    dos(@lines, '', ' ' x 5 . $HINT{$lang});
}

# Links to the same page in the other languages
sub languages {
    my ($file) = @_;
    return map { " | [$OTHER{$_}](../$_/$file)" } grep { $_ ne $lang } sort keys %OTHER;
}

my $GENERATED = "<!-- Generated from man/$lang by \"make docs\", do not edit -->\n\n";

sub markdown {
    my ($file) = @_;
    my ($name) = about($file);
    my $dir = dirname($file);
    my @lines = mandoc($file, '-T markdown');
    shift @lines;
    my $last = date(pop @lines);
    print $GENERATED, "[$title](README.md)", languages("$name.md"), "\n";
    for (@lines) {
        s/&#(\d+);/$1 == 160 ? ' ' : $1 > 160 ? chr $1 : "&#$1;"/ge;
        # In code < and > stand for themselves
        s/&lt;/</g, s/&gt;/>/g, s/&amp;/&/g if /^\t/ || /^(?:> )?`.*`/;
        # Names of other pages become links, but not in examples
        # An underscore comes as \\_
        s{\b([a-z0-9]+(?:(?:-|\\_)[a-z0-9]+)*)\(1\)}{
            (my $page = $1) =~ tr/\\//d;
            -e "$dir/$page.1" ? "[$1]($page.md)" : $1
        }gex unless /^\t/;
        print "$_\n";
    }
    print "$last\n";
}

sub markdown_index {
    my %column = (en => ['Name', 'Purpose'], de => ['Name', 'Aufgabe']);
    print $GENERATED, "# $title\n\n", substr(join('', languages('README.md')), 3), "\n\n",
          "| $column{$lang}[0] | $column{$lang}[1] |\n|---|---|\n";
    for (sort { basename($a) cmp basename($b) } @files) {
        my ($name, $text, @names) = about($_);
        print '| [', join(', ', map { "`$_`" } @names), "]($name.md) | $text |\n";
    }
}

binmode STDOUT, ':encoding(UTF-8)';
if ($mode =~ /index/) {
    @files = grep { target($_) eq $_ } @files;
} else {
    my $name = basename($files[0], '.1');
    $files[0] = target($files[0]);
    my (undef, undef, @names) = about($files[0]);
    die "$files[0]: .Nm $name is missing\n" unless grep { $_ eq $name } @names;
}
check($_) for $mode =~ /index/ ? () : @files;
if    ($mode eq 'page')           { page($files[0]) }
elsif ($mode eq 'index')          { list() }
elsif ($mode eq 'markdown')       { markdown($files[0]) }
elsif ($mode eq 'markdown-index') { markdown_index() }
else                              { die "format.pl: unknown mode $mode\n" }
