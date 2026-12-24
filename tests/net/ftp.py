# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# The FTP server of tests/net/server.py, by RFC 959 and 2428. Its files are in memory, and each connection has its own.
import socket, threading, time

LISTING = {
    'unix': ['total 12', 'drwxr-xr-x   2 owner group     4096 Jan 31  2020 folder', '-rw-r--r--   1 owner group    %(small)d Feb  3  2021 small.txt',
             '-rw-r--r--   1 7 8 5000000000 Dec 31  1999 more than 4 GB', 'lrwxr-xr-x   1 owner group        9 Mar  4  2022 link -> small.txt',
             '-rw-r--r--   1 owner group      0 %(recent)s now.log', 'what is this'],
    'dos': ['01-31-20  12:05AM       <DIR>          folder', '02-03-2021  03:04PM                   %(small)d small.txt'],
}


def serve(s, count, port_is_wrong=True):
    files = {'/small.txt': b'one\r\ntwo\r\n', '/pub/deep/a b.bin': bytes(range(256)) * 4000}
    folders = {'/', '/pub', '/pub/deep'}
    cwd, user, waiting, renamed, style, binary, six = '/', None, None, None, 'unix', False, False
    reader = s.makefile('rb')

    def say(t):
        s.sendall(t.encode('utf-8') + b'\r\n')

    def path(t):
        parts = [] if t.startswith('/') else [p for p in cwd.split('/') if p]
        for p in t.split('/'):
            if p == '..':
                parts = parts[:-1]
            elif p and p != '.':
                parts.append(p)
        return '/' + '/'.join(parts)

    def data():
        waiting.settimeout(5)
        d, _ = waiting.accept()
        waiting.close()
        return d

    say('220-Hello\r\n 220 is not the end\r\n220 ready')
    while True:
        line = reader.readline()
        if not line:
            return
        line = line.decode('utf-8').rstrip('\r\n')
        verb, _, arg = line.partition(' ')
        verb = verb.upper()
        count('ftp ' + verb)
        if verb == 'USER':
            user = arg
            say('530 no such user' if arg == 'nobody' else '230 come in' if arg == 'open' else '331 password?')
        elif verb == 'PASS':
            good = {'anonymous': 'anonymous@', 'J\xf6rg': 'geheim: /@'}.get(user) == arg
            say('230-Welcome\r\n230 in' if good else '530 Login incorrect.')
        elif verb == 'QUIT':
            say('221 bye')
            return
        elif verb == 'TYPE':
            binary = arg == 'I'
            say('200 type ' + arg)
        elif verb == 'PWD':
            say('257 "%s" is where you are' % cwd.replace('"', '""'))
        elif verb == 'CWD':
            to = path(arg)
            if to in folders:
                cwd = to
            say('250 ok' if to in folders else '550 %s: No such directory' % arg)
        elif verb == 'MKD':
            folders.add(path(arg))
            say('257 "%s" made' % path(arg))
        elif verb == 'RMD':
            there = path(arg) in folders
            folders.discard(path(arg))
            say('250 gone' if there else '550 not there')
        elif verb == 'DELE':
            say('250 gone' if files.pop(path(arg), None) is not None else '550 %s: No such file' % arg)
        elif verb == 'RNFR':
            renamed = path(arg)
            say('350 to what?' if renamed in files else '550 not there')
        elif verb == 'RNTO':
            files[path(arg)] = files.pop(renamed)
            say('250 done')
        elif verb == 'SIZE':
            say('213 %d' % len(files[path(arg)]) if path(arg) in files and binary else '550 no')
        elif verb == 'SITE':
            if arg in LISTING:
                style = arg
            six = arg == 'epsv'
            say('200 ' + arg)
        elif verb in ('PASV', 'EPSV'):
            if verb == 'PASV' and six:
                say('502 no')
                continue
            waiting = socket.socket()
            waiting.bind(('127.0.0.1', 0))
            waiting.listen(1)
            p = waiting.getsockname()[1]
            # An address that nobody has to believe.
            say('227 Entering Passive Mode (10,9,8,7,%d,%d).' % (p >> 8, p & 255) if verb == 'PASV' else '229 Entering Extended Passive Mode (|||%d|)' % p)
        elif verb == 'LIST':
            to = path(arg)
            if to not in folders:
                say('550 no such folder')
                continue
            d = data()
            say('150 here it comes')
            rows = LISTING[style] if to == '/' else []
            d.sendall(('\r\n'.join(rows) % {'small': len(files.get('/small.txt', b'')), 'recent': time.strftime('%b %d %H:%M')} + '\r\n').encode())
            d.close()
            say('226 done')
        elif verb == 'RETR':
            what = files.get(path(arg))
            if what is None:
                say('550 %s: No such file or directory' % arg)
                continue
            d = data()
            say('150 opening')
            try:
                for i in range(0, len(what), 50000):
                    d.sendall(what[i:i + 50000])
                d.close()
                say('226 done')
            except OSError:
                count('ftp aborted')
                say('426 you closed it')
        elif verb == 'STOR':
            if 'forbidden' in arg:
                say('553 not here')
                continue
            d, all = data(), b''
            say('150 give it')
            while True:
                b = d.recv(65536)
                if not b:
                    break
                all += b
            d.close()
            if 'full' in arg:
                say('552 no room')
            else:
                files[path(arg)] = all
                say('226 got %d' % len(all))
        else:
            say('500 what?')
