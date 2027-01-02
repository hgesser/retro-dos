#!/usr/bin/env python3
# Retro-DOS
# SPDX-License-Identifier: GPL-2.0-or-later
#
# doc.py: take over the help of Vim. Called by import.sh:
#
#     python3 -I doc.py <runtime/doc of Vim> <our disk/doc> <new directory>
#
# Leaves out what is about other systems and missing parts of Vim, changes the texts from
# UTF-8 to CP437, and writes the file "tags", in which :help looks for its subjects

import fnmatch, os, sys, unicodedata

LEAVE_OUT = '''version[4-8].txt todo.txt develop.txt testing.txt debug.txt debugger.txt
    os_[!dm]*.txt os_mac.txt os_mint.txt gui*.txt if_*.txt netbeans.txt workshop.txt wayland.txt
    channel.txt terminal.txt remote.txt print.txt
    arabic.txt farsi.txt hebrew.txt russian.txt vietnamese.txt hangulin.txt rileft.txt
    ft_*.txt pi_[!p]*.txt'''.split()

SIMILAR = {'“': '"', '”': '"', '„': '"', '‘': "'", '’': "'", '–': '-', '—': '-', '…': '.',
           '×': 'x', '→': '>', '←': '<', '✓': '√', '\xad': '-'}

def cp437(text):
    def one(c):
        # The symbols below 32 are control characters in a file
        for c in c, SIMILAR.get(c, ''), unicodedata.normalize('NFD', c)[:1]:
            try:
                if c: return c.encode('cp437')
            except UnicodeEncodeError: pass
        return b'?'                     # one for one, so that tables stay in order
    return b''.join(map(one, text))

source, ours, target = sys.argv[1:]
os.makedirs(target, exist_ok=True)
names = [n for n in sorted(os.listdir(source)) if n.endswith('.txt')
         and not any(fnmatch.fnmatch(n, p) for p in LEAVE_OUT)]
for n in names:
    with open(os.path.join(source, n), encoding='utf-8', newline='') as f: text = f.read()
    with open(os.path.join(target, n), 'wb') as f: f.write(cp437(text))

# A line of tags: subject, file, how to find it
with open(os.path.join(source, 'tags'), encoding='ascii') as f:
    tags = [l for l in f if l.split('\t')[1] in names]
for n in sorted(os.listdir(ours)):
    with open(os.path.join(ours, n), encoding='cp437') as f:
        for word in f.read().split():
            if len(word) > 2 and word[0] == word[-1] == '*':
                tags.append('%s\t%s\t/%s\n' % (word[1:-1], n, word))
with open(os.path.join(target, 'tags'), 'w', encoding='ascii', newline='') as f:
    f.writelines(sorted(tags))
