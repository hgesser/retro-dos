#!/usr/bin/env python3
# Retro-DOS
# SPDX-License-Identifier: GPL-2.0-or-later
#
# test.py: does Vim still work, for example after taking over a new version?
#
#     make && python3 libs/vim/test.py [name of a test]...
#
# Runs Retro-DOS in QEMU, types into Vim through the serial port and then compares the files
# on C: byte by byte. Needs QEMU and mtools, and disk.img, of which it uses a copy

import os, shutil, subprocess, sys, tempfile, time

os.environ['LC_ALL'] = 'C'             # with UTF-8 mcopy sometimes never ends on the Mac
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
ESC, UP, DOWN, RIGHT, LEFT = '\x1b', '\x1b[A', '\x1b[B', '\x1b[C', '\x1b[D'
HOME, END, PGUP, PGDN, INS, DEL = '\x1b[1~', '\x1b[4~', '\x1b[5~', '\x1b[6~', '\x1b[2~', '\x1b[3~'
CR, BS = '\r', '\x08'
OFF = None                          # switch the computer off and on again

def dos(*lines):
    return ''.join(l + '\r\n' for l in lines)

# In the files of a test there is CP437, except for this
def utf8(*lines, end='\n', bom=''):
    return (bom + ''.join(l + end for l in lines)).encode()

def in_file(text):
    return text if isinstance(text, bytes) else text.encode('cp437')

LONG = dos(*('line %d' % i for i in range(1, 20001)))

# name: files before, what is typed, files after. A wait is a number. Everything starts at the prompt C:\>
TESTS = {
    'insert': ({'a.txt': dos('one', 'two')},
        ['vim a.txt\r', 'ohello' + ESC, 'GAäöüß' + ESC, ':wq\r'],
        {'a.txt': dos('one', 'hello', 'twoäöüß')}),
    'new': ({},
        ['vi new.txt\r', 'ifirst\rsecond' + ESC, 'ZZ'],
        {'new.txt': dos('first', 'second')}),
    'keys': ({'a.txt': dos('abcdef', 'ghijkl', 'mnopqr')},
        ['vim a.txt\r', DOWN + RIGHT + 'i1' + END + '2' + HOME + '3' + UP + DEL + INS + 'x'
         + INS + DOWN + DOWN + LEFT + BS + ESC, ':wq\r'],
        {'a.txt': dos('axdef', '3g1hijkl2', 'nopqr')}),
    'undo': ({'a.txt': dos('one', 'two', 'three')},
        ['vim a.txt\r', 'dd' + 'dd' + 'u' + 'u' + '\x12', 'x:wq\r'],
        {'a.txt': dos('wo', 'three')}),
    'search': ({'a.txt': dos('Haus', 'Äpfel', 'Ölbaum', 'Straße')},
        ['vim a.txt\r', ':set ignorecase\r', '/äPFEL\r', 'x', '/öLB\r', 'x', '/ße\r', 'x:wq\r'],
        {'a.txt': dos('Haus', 'pfel', 'lbaum', 'Strae')}),
    'replace': ({'a.txt': dos('a1b22', 'c333d')},
        ['vim a.txt\r', r':%s/\([a-z]\)\(\d\+\)/\2-\1/g' + CR, ':wq\r'],
        {'a.txt': dos('1-a22-b', '333-cd')}),
    'words': ({'a.txt': dos('über große Übungen', 'größe', 'ÄÖÜ äöü')},
        ['vim a.txt\r', 'dw', 'jgUU', 'jg~~', ':wq\r'],
        {'a.txt': dos('große Übungen', 'GRÖßE', 'äöü ÄÖÜ')}),
    'unix': ({'a.txt': 'one\ntwo\n'},
        ['vim a.txt\r', 'othree' + ESC, ':wq\r'],
        {'a.txt': 'one\nthree\ntwo\n'}),
    'windows': ({'a.txt': dos('A'), 'b.txt': dos('B')},
        ['vim a.txt\r', ':split b.txt\r', 'yy\x17wp', ':vsplit\r', 'GoC' + ESC, ':wqa\r'],
        {'a.txt': dos('A', 'B', 'C'), 'b.txt': dos('B')}),
    'block': ({'a.txt': dos('abc', 'def', 'ghi')},
        ['vim a.txt\r', 'l\x16jjd', 'VGyP', ':wq\r'],
        {'a.txt': dos('ac', 'df', 'gi') * 2}),
    'wildcards': ({'one.x': dos('1'), 'two.x': dos('2'), 'sub/three.y': dos('3')},
        ['vim *.x\r', 'x:wnext\r', 'x:w\r', ':e su\t\\th\t\r', 'x:wq\r'],
        {'one.x': '\r\n', 'two.x': '\r\n', 'sub/three.y': '\r\n'}),
    'shell': ({'a.txt': dos('c', 'a', 'b')},
        ['vim a.txt\r', ':%!sort\r', 1, ':r !echo hello\r', 1, ':!echo made > made.txt\r', 1, '\r',
         ':wq\r'],
        {'a.txt': dos('a', 'hello', 'b', 'c'), 'made.txt': dos('made')}),
    'pipe': ({'a.txt': dos('one', 'two')},
        ['type a.txt | vim -\r', 1, 'dd:w b.txt\r', ':q\r'],
        {'b.txt': dos('two')}),
    'settings': ({'_vimrc': dos('" mine', 'set expandtab shiftwidth=3', 'map X dd', 'au BufRead a.txt set ft=basic'),
                  'a.txt': dos('one', 'two')},
        ['vim a.txt\r', 'X>>', 'A\tx' + ESC,
         ':call writefile([&syntax, g:syntax_on], "out.txt")\r', ':wq\r'],
        {'a.txt': dos('   two  x'), 'out.txt': 'basic\n1\n'}),
    'large': ({'a.txt': LONG},
        ['vim a.txt\r', 1, 'G', 'Aend' + ESC, 'gg', PGDN + PGUP, ':g/5/d\r', 2, '/line 10000\r',
         'x:wq\r', 2],
        {'a.txt': ''.join(l + '\r\n' for l in LONG.split('\r\n')[:-1] if '5' not in l)
                  .replace('line 10000', 'ine 10000').replace('line 20000', 'line 20000end')}),
    'swap': ({'a.txt': dos('one')},
        ['vim a.txt\r', 'x:sp b.txt\r', 'ix' + ESC, ':preserve\r', ':wqa\r'],
        {'a.txt': dos('ne'), 'b.txt': dos('x'), '.a.txt.swp': None, '.b.txt.swp': None}),
    'recover': ({'a.txt': dos('one', 'two')},
        ['vim a.txt\r', 'onew' + ESC, ':preserve\r', OFF, 'vim -r a.txt\r', 1, '\r', ':w!\r',
         ':q\r'],
        {'a.txt': dos('one', 'new', 'two')}),
    'escape': ({'a.txt': dos('one', 'two')},            # other keys at once after ESC
        ['vim a.txt\r', 'ix' + ESC + ':s/o/0/\r', 'ay' + ESC + 'jiz' + ESC + '0iw' + ESC + ':wq\r'],
        {'a.txt': dos('xy0ne', 'wtzwo')}),
    'drives': ({'a.txt': dos('one'), 'sub/b.txt': dos('two')},
        ['vim a.txt\r', ':cd sub\r', ':e b.txt\r', 'x:w\r', ':cd a:/dos\r', ':w c:\\c.txt\r',
         ':cd c:\\\r', ':w sub\\d.txt\r', ':cd a:/dos\r', ':q\r',
         'echo here > e.txt\r'],
        {'e.txt': dos('here'), 'sub/b.txt': dos('wo'), 'c.txt': dos('wo'), 'sub/d.txt': dos('wo')}),
    # What kind of text is where? Written by a script, which also tests the scripts
    'colors': ({'a.c': dos('// one', 'int main(void) { return 1; }'),
                'a.bas': dos('10 REM one', '20 PRINT "two"'),
                'a.bat': dos('rem one', 'if exist x goto end'),
                'makefile': '# one\nall:\n\techo two\n',
                'kind.vim': dos('function! Kind(line, column)',
                    '  let id = synIDtrans(synID(a:line, a:column, 1))',
                    "  call writefile([&ft .. ' ' .. synIDattr(id, 'name')], 'out.txt', 'a')",
                    'endfunction')},
        ['vim a.c\r', ':so kind.vim\r', ':call Kind(1,4)\r', ':call Kind(2,1)\r',
         ':call Kind(2,18)\r', ':e a.bas\r', ':call Kind(1,9)\r', ':call Kind(2,11)\r',
         ':e a.bat\r', ':call Kind(1,5)\r', ':call Kind(2,1)\r',
         ':e makefile\r', ':call Kind(1,3)\r', ':q\r'],
        {'out.txt': 'c Comment\nc Type\nc Statement\nbasic Comment\nbasic Constant\n'
                    'dosbatch Comment\ndosbatch Statement\nmake Comment\n'}),
    'indent': ({'a.c': dos('int main(void)', '{', '}')},
        ['vim a.c\r', 'jo' + 'if (x) {\rx = 1;\r}' + ESC, ':wq\r'],
        {'a.c': dos('int main(void)', '{', '\tif (x) {', '\t\tx = 1;', '\t}', '}')}),
    'system': ({},
        ['vim\r', ":call writefile(split(system('echo one two')), 'out.txt')\r", ':q\r'],
        {'out.txt': 'one\ntwo\n'}),
    'again': ({'a.txt': dos('one', 'two', 'three')},    # _viminfo: back to the same line
        ['vim a.txt\r', 'jj:q\r', 'vim a.txt\r', 'x:wq\r'],
        {'a.txt': dos('one', 'two', 'hree')}),
    'help': ({},
        ['vim\r', ':help dd\r', ":call writefile([expand('%:t'), getline('.')], 'out.txt')\r",
         ':help retrodos\r', ":call writefile([expand('%:t')], 'out.txt', 'a')\r",
         ':help version9\r', ":call writefile([expand('%:t')], 'out.txt', 'a')\r",
         ':helpgrep Uganda\r', 2, ':let v:errmsg = ""\r', ':e a:/dos/vim/vimrc\r', 1,
         ":call writefile([len(getqflist()) > 5, &ft, v:errmsg], 'out.txt', 'a')\r", ':qa\r'],
        {'out.txt': '\t\t\t\t\t\t\t*dd*\n'.join(['change.txt\n', 'retrodos.txt\nversion9.txt\n1\nvim\n\n'])}),
    # UTF-8 stays UTF-8, also what the screen cannot show
    'utf8': ({'a.txt': utf8('Grüße „schön“ – 5 € 😀', 'ñandú e\u0301', 'ŁÄRM')},
        ['vim a.txt\r', 'A ä' + ESC, 'j0ix' + ESC, 'jguu', '/5 \r', 'llrö', ':wq\r'],
        {'a.txt': utf8('Grüße „schön“ – 5 ö 😀 ä', 'xñandú e\u0301', 'łärm')}),
    'bom': ({'a.txt': utf8('ä', end='\r\n', bom='\ufeff')},
        ['vim a.txt\r', 'Aö' + ESC, ':wq\r'],
        {'a.txt': utf8('äö', end='\r\n', bom='\ufeff')}),
    'convert': ({'a.txt': dos('größer', '░▒▓│ ≈½'), 'b.txt': utf8('größer', '≈½')},
        ['vim a.txt\r', 'x:set fenc=utf-8\r', ':w\r', ':e b.txt\r', 'x:set fenc=cp437 ff=dos\r',
         ':wq\r'],
        {'a.txt': utf8('rößer', '░▒▓│ ≈½', end='\r\n'), 'b.txt': dos('rößer', '≈½')}),
    'cp1252': ({'a.txt': '5 € für „ß“\r\n'.encode('cp1252')},
        ['vim a.txt\r', ':e ++enc=cp1252\r', 'x:w\r', ':set fenc=utf-8\r', ':w b.txt\r', ':q!\r'],
        {'a.txt': ' € für „ß“\r\n'.encode('cp1252'), 'b.txt': utf8(' € für „ß“', end='\r\n')}),
    # A text of DOS cannot get the euro. Then the file must stay as it was
    'euro': ({'a.txt': dos('größer'), 'b.txt': utf8('€')},
        ['vim a.txt\r', ':r b.txt\r', ':w\r', 1, '\r', ':w! c.txt\r', 1, '\r', ':set fenc=utf-8\r',
         ':w d.txt\r', ':q!\r'],
        {'a.txt': dos('größer'), 'd.txt': utf8('größer', '€', end='\r\n')}),
    'prefer': ({'_vimrc': 'set fileencoding=utf-8\n', 'a.txt': dos('one'), 'b.txt': dos('ä')},
        ['vim a.txt\r', 'Aö' + ESC, ':w\r', ':e b.txt\r', 'Aö' + ESC, ':w\r', ':e c.txt\r',
         'iü' + ESC, ':wq\r'],
        {'a.txt': utf8('oneö', end='\r\n'), 'b.txt': dos('äö'), 'c.txt': utf8('ü', end='\r\n')}),
    'names': ({'Größe.txt': dos('one'), 'Übung/ärgerlich.txt': dos('two')},
        ['vim größe.txt\r', 'x:w\r', ':e Üb\t\\ä\t\r', 'x:w\r', ':w ö.txt\r', ':cd Übung\r',
         ':w ü.txt\r', ":call writefile([getcwd(), expand('%:p'), join(glob('*', 0, 1))], 'c:/out.txt')\r",
         ':e ärgerlich.txt\r', 'x:wq\r'],
        {'Größe.txt': dos('ne'), 'Übung/ärgerlich.txt': dos('o'), 'ö.txt': dos('wo'), 'Übung/ü.txt': dos('wo'),
         'out.txt': utf8('C:\\Übung', 'C:\\Übung\\ärgerlich.txt', 'ärgerlich.txt ü.txt')}),
    # Scripts and what programs write, in both character sets
    'scripts': ({'_vimrc': 'iab eins Größe\n', 'b.vim': utf8('iab zwei Łódź'), 'a.txt': utf8('ß')},
        ['vim a.txt\r', ':so b.vim\r', 'oeins zwei ' + ESC, ':r !echo ä\r', 1,
         ":call append('$', [trim(system('echo ö')), trim(systemlist('echo ü')[0])])\r", 1, ':wq\r'],
        {'a.txt': utf8('ß', 'Größe Łódź ', 'ä', 'ö', 'ü')}),
    'umlauts': ({'a.txt': dos('zä', 'bö')},
        ['type a.txt | vim -\r', 1, ':%!sort\r', 1, 'x:w b.txt\r', ':q\r'],
        {'b.txt': dos('ö', 'zä')}),
    'break': ({'a.txt': dos('one')},
        ['vim a.txt\r', 'itwo', '\x03',  ':wq\r'],
        {'a.txt': dos('twoone')}),
}

def run(name):
    before, typed, after = TESTS[name]
    with tempfile.TemporaryDirectory() as work:
        def tool(command, *args, **more):
            return subprocess.run([command, '-i', image + '@@512', *args], **more)
        # C: with the files of the test. A: with Vim is in the memory
        image = work + '/c.img'
        shutil.copy(BLANK, image)
        for file, text in before.items():
            if '/' in file: tool('mmd', '::/' + os.path.dirname(file), check=True)
            with open(work + '/file', 'wb') as f: f.write(in_file(text))
            tool('mcopy', '-o', work + '/file', '::/' + file, check=True)
        log_name = work + '/log'
        def switch_on():
            with open(log_name, 'wb') as log:
                return subprocess.Popen(
                    ['qemu-system-aarch64', '-M', 'raspi4b', '-kernel', ROOT + '/kernel8.img',
                     '-display', 'none', '-serial', 'stdio', '-monitor', 'none',
                     '-drive', 'file=%s,if=sd,format=raw' % image,
                     '-device', 'loader,file=%s,addr=0x08000000,force-raw=on' % DRIVE_A],
                    stdin=subprocess.PIPE, stdout=log, stderr=subprocess.DEVNULL)
        def wait_for(text, seconds):
            end = time.time() + seconds
            while time.time() < end:
                with open(log_name, 'rb') as f:
                    if text in f.read(): return True
                time.sleep(0.1)
            return False
        def send(text):
            data = text.encode()
            for i in range(0, len(data), 8):            # the serial port has a small buffer
                qemu.stdin.write(data[i:i + 8])
                qemu.stdin.flush()
                time.sleep(0.02)
        def size():
            return os.path.getsize(log_name)
        # Wait until something more was written, and then nothing for a while: what is typed
        # while Vim is busy can get lost
        def settle(old, text=b''):
            end, last, since = time.time() + 10, -1, 0
            while time.time() < end:
                now = size()
                if now != last: last, since = now, time.time()
                if now > old and time.time() - since > 0.4:
                    with open(log_name, 'rb') as f:
                        f.seek(old)
                        if text in f.read(): return
                time.sleep(0.05)
        qemu = switch_on()
        try:
            ok = wait_for(b'A:\\>', 20)
            send('c:\r')
            for t in typed:
                if t is OFF:
                    qemu.kill()
                    qemu.wait()
                    qemu = switch_on()
                    ok = ok and wait_for(b'A:\\>', 20)
                    send('c:\r')
                elif isinstance(t, (int, float)):
                    time.sleep(t)
                else:
                    old = size()
                    send(t)
                    # Vim has started when it shows the cursor in its own screen
                    settle(old, b'\x1b[?25h' if t.startswith(('vi', 'type')) else b'')
            send('echo THE-%END%\r')
            ok = ok and wait_for(b'\nTHE-', 20)
            time.sleep(0.3)
        finally:
            qemu.kill()
            qemu.wait()
        problems = [] if ok else ['did not come back to the prompt']
        for file, text in after.items():
            got = tool('mtype', '::/' + file, capture_output=True)
            got = got.stdout if got.returncode == 0 else None
            if got != (None if text is None else in_file(text)):
                problems.append('%s is %r' % (file, got[:300] if got else got))
        if problems:
            shutil.copy(log_name, '%s/%s.log' % (tempfile.gettempdir(), 'vim-' + name))
        return name, problems

names = sys.argv[1:] or list(TESTS)
with tempfile.TemporaryDirectory() as shared:
    BLANK, DRIVE_A = shared + '/blank.img', shared + '/a.img'
    shutil.copy(ROOT + '/disk.img', DRIVE_A)
    with open(shared + '/autoexec.bat', 'w') as f: f.write('path a:\\dos\r\n')
    a = ['-i', DRIVE_A + '@@512']
    # All of it anew, without files from an older version
    subprocess.run(['mdeltree', *a, '::/dos/vim'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    subprocess.run(['mmd', *a, '::/dos/vim'], check=True)
    subprocess.run(['mcopy', '-o', *a, shared + '/autoexec.bat', '::/'], check=True)
    subprocess.run(['mcopy', '-o', *a, *(ROOT + '/tools/' + t for t in (
        'vim/vim.com', 'vi/vi.com', 'command/command.com', 'sort/sort.com')), '::/dos/'], check=True)
    for d in 'runtime', 'disk':
        d = ROOT + '/libs/vim/' + d
        subprocess.run(['mcopy', '-s', '-o', *a, *(d + '/' + f for f in os.listdir(d)),
                        '::/dos/vim/'], check=True)
    # C: gets the same partition, but empty
    shutil.copy(ROOT + '/disk.img', BLANK)
    with open(BLANK, 'rb') as f:
        f.seek(446 + 12)
        sectors = int.from_bytes(f.read(4), 'little')
    subprocess.run(['mformat', '-i', BLANK + '@@512', '-F', '-T', str(sectors), '-h', '255',
                    '-s', '63', '-H', '1', '::'], check=True)
    failed = 0
    with ThreadPoolExecutor(4) as pool:
        for name, problems in pool.map(run, names):
            print('%-10s %s' % (name, '; '.join(problems) or 'ok'), flush=True)
            failed += bool(problems)
sys.exit(1 if failed else 0)
