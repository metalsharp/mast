# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# The HTTP/2 side of tests/net/server.py, by RFC 9113 and 7541: ordinary answers, unusual ones and wrong ones.
# /usr/bin/curl --http2 gets the ordinary ones too.
import os, re, select, ssl, struct, threading, time

DATA, HEADERS, PRIORITY, RST_STREAM, SETTINGS, PUSH_PROMISE, PING, GOAWAY, WINDOW_UPDATE, CONTINUATION = range(10)
with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../bridges/net/hpack.cpp')) as f:
    source = f.read()       # its tables are held against the specification by vectors.cpp
FIXED = re.findall(r'"([^"]*)"', re.search(r'FIXED\[\] = \{(.*?)\};', source, re.S).group(1))
FIXED = list(zip(FIXED[::2], FIXED[1::2]))
BITS = [int(x) for x in re.search(r'BITS\[257\] = \{(.*?)\};', source, re.S).group(1).split(',') if x.strip()]
CODES, code, before = {}, 0, 0
for n, symbol in sorted((n, i) for i, n in enumerate(BITS)):
    code <<= n - before
    before = n
    CODES[n, code] = symbol
    code += 1


class Table:
    def __init__(self):
        self.all, self.room = [], 4096

    def add(self, k, v):
        self.all.insert(0, (k, v))
        self.fit()

    def fit(self):
        while sum(len(k) + len(v) + 32 for k, v in self.all) > self.room:
            self.all.pop()

    def at(self, i):
        return FIXED[i - 1] if i <= 61 else self.all[i - 62]


def number(t, i, bits):
    v = t[i] & (1 << bits) - 1
    i += 1
    if v == (1 << bits) - 1:
        shift = 0
        while True:
            v += (t[i] & 127) << shift
            shift += 7
            i += 1
            if not t[i - 1] & 128:
                break
    return v, i


def text(t, i):
    packed = t[i] & 128
    n, i = number(t, i, 7)
    raw = t[i:i + n]
    if not packed:
        return raw.decode('latin-1'), i + n
    out, c, bits = '', 0, 0
    for b in raw:
        for k in range(7, -1, -1):
            c, bits = c << 1 | b >> k & 1, bits + 1
            if (bits, c) in CODES:
                out += chr(CODES[bits, c])
                c = bits = 0
    assert bits < 8 and c == (1 << bits) - 1
    return out, i + n


def decode(table, t):
    out, i = [], 0
    while i < len(t):
        b = t[i]
        if b & 128:
            n, i = number(t, i, 7)
            out.append(table.at(n))
        elif b & 0xe0 == 0x20:
            table.room, i = number(t, i, 5)
            table.fit()
        else:
            n, i = number(t, i, 6 if b & 64 else 4)
            if n:
                k = table.at(n)[0]
            else:
                k, i = text(t, i)
            v, i = text(t, i)
            if b & 64:
                table.add(k, v)
            out.append((k, v))
    return out


def packed(v, bits, flags):
    most = (1 << bits) - 1
    if v < most:
        return bytes([flags | v])
    out, v = bytes([flags | most]), v - most
    while v > 127:
        out, v = out + bytes([v & 127 | 128]), v >> 7
    return out + bytes([v])


def encode(table, fields):
    # Everything goes into the table, and comes out of it the next time.
    out = b''
    for k, v in fields:
        k, v = str(k), str(v)
        if (k, v) in table.all:
            out += packed(table.all.index((k, v)) + 62, 7, 128)
            continue
        out += b'\x40' + packed(len(k), 7, 0) + k.encode('latin-1') + packed(len(v), 7, 0) + v.encode('latin-1')
        table.add(k, v)
    return out


class Gone(Exception):
    pass


class Connection:
    number, once, met, lock = 0, set(), {}, threading.Condition()

    def __init__(self, s, count, options):
        self.s, self.count, self.options = s, count, options
        s.setblocking(False)        # one thread at a time may be in TLS, so nobody waits there
        self.write, self.moved = threading.RLock(), threading.Condition()
        self.windows, self.first, self.streams = {0: 65535}, 65535, {}
        self.mine, self.theirs = Table(), Table()
        with Connection.lock:
            Connection.number += 1
            self.number = Connection.number

    def frame(self, kind, flags, stream, body=b''):
        with self.write:
            data = struct.pack('>I', len(body))[1:] + bytes([kind, flags]) + struct.pack('>I', stream) + body
            while data:
                try:
                    data = data[self.s.send(data):]
                except (ssl.SSLWantWriteError, ssl.SSLWantReadError):
                    select.select([], [self.s], [], 20)

    def headers(self, stream, fields, end=False, status=200):
        with self.write:
            self.frame(HEADERS, 4 | end, stream, encode(self.mine, [(':status', status)] + fields))

    def body(self, stream, data, end=True):
        at = 0
        while at < len(data) or (end and not data):
            with self.moved:
                while data and min(self.windows[0], self.windows.get(stream, 0)) <= 0:
                    if stream not in self.streams or not self.moved.wait(20):
                        raise Gone()
                k = min(len(data) - at, 16384, self.windows[0], self.windows.get(stream, 0)) if data else 0
                self.windows[0] -= k
                if stream in self.windows:
                    self.windows[stream] -= k
            self.frame(DATA, int(end and at + k == len(data)), stream, data[at:at + k])
            at += k
            if not data:
                break

    def reply(self, stream, body, fields=(), status=200):
        self.headers(stream, [('content-length', len(body))] + list(fields), status=status)
        self.body(stream, body)

    def answer(self, stream, fields, body):
        try:
            self.route(stream, dict(fields), fields, body)
        except (OSError, Gone, KeyError):
            pass

    def once_only(self, what):
        with Connection.lock:
            new = what not in Connection.once
            Connection.once.add(what)
            return new

    def route(self, stream, h, fields, body):
        path, _, args = h[':path'].partition('?')
        name = path.rpartition('/')[2]
        if path == '/plain':
            self.reply(stream, b'hello, world', [('content-type', 'text/plain'), ('x-one', 1), ('set-cookie', 'two=2'), ('x-one', 11)])
        elif path == '/echo':
            self.reply(stream, ''.join('%s: %s\n' % f for f in fields).encode() + b'\n' + body)
        elif path == '/status':
            self.headers(stream, [], True, int(args))
        elif path == '/to':
            self.reply(stream, b'moved', [('location', args)], 302)
        elif path == '/count':
            good = all(body[i] == (i * 7 + i // 251) & 255 for i in range(0, len(body), 977))
            self.reply(stream, b'%d %d' % (len(body), good))
        elif path == '/big':
            n = int(args)
            piece = bytes((i * 7 + i // 251) & 255 for i in range(256 * 251))
            self.headers(stream, [])
            self.body(stream, (piece * (n // len(piece) + 1))[:n])
        elif path == '/number':
            self.reply(stream, b'%d' % self.number)
        elif path.startswith('/meet/'):
            # Nobody is answered before all are there, and the last to come is the first.
            place, all_of_them = int(args), 3
            with Connection.lock:
                Connection.met.setdefault(name, set()).add(stream)
                Connection.lock.notify_all()
                there = Connection.lock.wait_for(lambda: len(Connection.met[name]) >= all_of_them, 5)
            time.sleep(0.05 * (all_of_them - place))
            self.reply(stream, b'%d of %d' % (place, all_of_them) if there else b'alone')
        elif path == '/slowly':
            time.sleep(int(args) / 1000)
            self.reply(stream, b'%d' % self.number)
        elif path == '/frames':
            with self.write:
                self.frame(HEADERS, 4, stream, encode(self.mine, [(':status', 103), ('link', '</a>')]))
                self.frame(PING, 0, 0, b'are you?')
                self.frame(0xaa, 0xff, stream, b'a kind of frame that nobody knows')
                block = encode(self.mine, [(':status', 200), ('x-long', 'l' * 40000), ('x-end', 'yes')])
                self.frame(HEADERS, 0x28, stream, b'\5' + struct.pack('>IB', 0, 9) + block[:100] + bytes(5))
                for i in range(100, len(block), 16384):
                    self.frame(CONTINUATION, 4 if i + 16384 >= len(block) else 0, stream, block[i:i + 16384])
                self.frame(PRIORITY, 0, stream, struct.pack('>IB', 0, 200))
                self.frame(DATA, 8, stream, b'\3one ' + bytes(3))
                self.frame(DATA, 0, stream)
                self.frame(DATA, 0, stream, b'two')
                self.frame(HEADERS, 5, stream, encode(self.mine, [('x-trailer', 'late')]))
        elif path == '/later':
            self.headers(stream, [('content-length', 4)])
            self.body(stream, b'done', False)
            time.sleep(0.1)
            self.frame(DATA, 1, stream)
        elif path == '/longer':
            self.headers(stream, [('content-length', 4)])
            self.body(stream, b'done, and more')
        elif path == '/early':
            self.reply(stream, b'enough')
        elif path == '/reset':
            self.frame(RST_STREAM, 0, stream, struct.pack('>I', int(args)))
        elif path == '/half':
            self.headers(stream, [])
            self.body(stream, b'half', False)
            time.sleep(0.05)
            self.frame(RST_STREAM, 0, stream, struct.pack('>I', 2))
        elif path == '/older':
            self.frame(RST_STREAM, 0, stream, struct.pack('>I', 13))
        elif path == '/refused':
            if self.once_only(path + args):
                self.frame(RST_STREAM, 0, stream, struct.pack('>I', 7))
            else:
                self.reply(stream, b'at last ' + body)
        elif path == '/goaway':
            if self.once_only(path + args):
                self.frame(GOAWAY, 0, 0, struct.pack('>II', stream - 2 if stream > 1 else 0, 0))
            else:
                self.reply(stream, b'elsewhere')
        elif path.startswith('/ntlm'):
            self.reply(stream, b'out', [('www-authenticate', 'NTLM')], 401)
        elif path.startswith('/wrong/'):
            literal = lambda k, v: b'\0' + bytes([len(k)]) + k + bytes([len(v)]) + v
            with self.write:
                if name == 'early':
                    self.frame(DATA, 1, stream, b'x')
                elif name == 'size':
                    self.frame(DATA, 0, stream, bytes(16385))
                elif name == 'push':
                    self.frame(PUSH_PROMISE, 4, stream, struct.pack('>I', 2) + b'\x88')
                elif name == 'idle':
                    self.frame(HEADERS, 5, stream + 1000, b'\x88')
                elif name == 'between':
                    self.frame(HEADERS, 0, stream, b'\x88')
                    self.frame(PING, 0, 0, bytes(8))
                else:
                    block = {
                        'case': b'\x88' + literal(b'X-Big', b'1'),
                        'lines': b'\x88' + literal(b'x-two', b'1\r\nset-cookie: a=b'),
                        'name': b'\x88' + literal(b'x\r\ny', b'1'),
                        'nothing': literal(b'x-a', b'1'),
                        'late': literal(b'x-a', b'1') + b'\x88',
                        'pseudo': b'\x88' + literal(b':path', b'/'),
                        'table': b'\x88\xff\x7f',
                        'huffman': b'\x88\0\x84\xff\xff\xff\xff\0'}[name]
                    self.frame(HEADERS, 5, stream, block)
        else:
            self.reply(stream, b'no such page', status=404)

    def read(self, n):
        out = b''
        while len(out) < n:
            try:
                with self.write:
                    b = self.s.recv(min(n - len(out), 65536))
            except (ssl.SSLWantReadError, ssl.SSLWantWriteError):
                select.select([self.s], [], [], 1)
                continue
            if not b:
                raise EOFError
            out += b
        return out

    def serve(self):
        assert self.read(24) == b'PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n'
        window = self.options.get('window', 30000)
        self.frame(SETTINGS, 0, 0, struct.pack('>HIHIHI', 1, 0, 3, self.options.get('most', 100), 4, window))
        block, told = None, False
        while True:
            head = self.read(9)
            n, kind, flags, stream = struct.unpack('>I', b'\0' + head[:3])[0], head[3], head[4], struct.unpack('>I', head[5:])[0]
            assert n <= 16384
            body = self.read(n)
            self.count('h2 frames %d' % kind)
            if kind == SETTINGS and flags & 1:
                told = True
            elif kind == SETTINGS:
                for i in range(0, n, 6):
                    k, v = struct.unpack('>HI', body[i:i + 6])
                    if k == 2:
                        assert v == 0
                    if k == 4:
                        with self.moved:
                            for one in self.streams:
                                self.windows[one] += v - self.first
                            self.first = v
                self.frame(SETTINGS, 1, 0)
            elif kind == WINDOW_UPDATE:
                with self.moved:
                    if stream in self.windows:
                        self.windows[stream] += struct.unpack('>I', body)[0]
                        assert 0 < self.windows[stream] < 1 << 31
                    self.moved.notify_all()
            elif kind == PING and not flags & 1:
                self.frame(PING, 1, 0, body)
            elif kind in (HEADERS, CONTINUATION):
                block = body if kind == HEADERS else block + body
                ends = flags & 1 if kind == HEADERS else ends
                if flags & 4:
                    # The table of the server is 0, which the client has to have said before.
                    fields = decode(self.theirs, block)
                    names = [k for k, _ in fields]
                    assert all(k == k.lower() for k in names) and not set(names) & {'connection', 'host', 'transfer-encoding', 'keep-alive'}
                    assert sorted(names[:4]) == [':authority', ':method', ':path', ':scheme'] and stream & 1
                    with self.moved:
                        self.streams[stream] = [fields, b'']
                        self.windows[stream] = self.first
                    if len(self.streams) > self.options.get('most', 100):
                        self.count('h2 too many')
                    if ends or fields and dict(fields)[':path'] == '/early':
                        self.go(stream)
            elif kind == DATA:
                self.count('h2 bytes', n)
                if told and n > window:         # before that, it may send what the specification's window lets it
                    self.count('h2 too much')
                if stream in self.streams and self.streams[stream][1] is not None:
                    self.streams[stream][1] += body
                    if n:
                        self.frame(WINDOW_UPDATE, 0, 0, struct.pack('>I', n))
                        self.frame(WINDOW_UPDATE, 0, stream, struct.pack('>I', n))
                    if flags & 1:
                        self.go(stream)
            elif kind == RST_STREAM:
                self.count('h2 reset %d' % struct.unpack('>I', body)[0])
                with self.moved:
                    self.streams.pop(stream, None)
                    self.windows.pop(stream, None)
                    self.moved.notify_all()
            elif kind == GOAWAY:
                self.count('h2 goaway %d' % struct.unpack('>I', body[4:8])[0])

    def go(self, stream):
        fields, body = self.streams[stream]
        self.streams[stream][1] = None

        def run():
            self.answer(stream, fields, body)
            with self.moved:
                self.streams.pop(stream, None)
        threading.Thread(target=run, daemon=True).start()


def serve(s, count, **options):
    Connection(s, count, options).serve()
