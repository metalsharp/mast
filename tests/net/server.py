# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/net/server.py FOLDER: what tests/net/program.cpp talks to, on 127.0.0.1 alone: HTTP with exact bytes, TLS with
# the folder's certificates, an HTTP and a SOCKS proxy, and WebSockets. Writes the ports to FOLDER/ports when it is up.
import base64, gzip, hashlib, os, socket, ssl, struct, sys, threading, time, zlib
sys.dont_write_bytecode = True
import ftp, http2, ntlm

folder = sys.argv[1]
lock = threading.Lock()
counts = {}


def count(name, by=1):
    with lock:
        counts[name] = counts.get(name, 0) + by
        return counts[name]


class Reader:
    def __init__(self, s):
        self.s, self.b = s, b''

    def more(self):
        d = self.s.recv(65536)
        if not d:
            raise EOFError
        self.b += d

    def until(self, mark):
        while mark not in self.b:
            self.more()
        r, self.b = self.b.split(mark, 1)
        return r

    def take(self, n):
        while len(self.b) < n:
            self.more()
        r, self.b = self.b[:n], self.b[n:]
        return r


def pattern(start, n):
    # Byte i of a big body is (i * 7 + i // 251) & 255.
    return bytes((i * 7 + i // 251) & 255 for i in range(start, start + n))


block = pattern(0, 251 * 256)       # the pattern repeats after this


def piece(start, n):
    at = start % len(block)
    return (block[at:] + block * (n // len(block) + 1))[:n]


def reply(s, status, headers, body=b'', reason=None):
    names = {200: 'OK', 206: 'Partial Content', 301: 'Moved', 302: 'Found', 303: 'See Other', 307: 'Temporary Redirect', 401: 'Unauthorized', 404: 'Not Found', 407: 'Proxy Auth'}
    head = 'HTTP/1.1 %d %s\r\n' % (status, reason or names.get(status, 'Status'))
    if not any(h.lower().startswith(('content-length:', 'transfer-encoding:')) for h in headers):
        headers = headers + ['Content-Length: %d' % len(body)]
    s.sendall((head + '\r\n'.join(headers) + '\r\n\r\n').encode('latin-1') + body)


def digest_ok(value, method):
    v = {}
    for part in value[7:].split(','):
        k, _, x = part.strip().partition('=')
        v[k.lower()] = x.strip('"')
    h = lambda t: hashlib.md5(t.encode()).hexdigest()
    a = h('user:realm:secret')
    b = h(method + ':' + v.get('uri', ''))
    return v.get('response') == h(':'.join([a, v.get('nonce', ''), v.get('nc', ''), v.get('cnonce', ''), 'auth', b])) and v.get('nonce') == 'n0nce'


# What /ws/wrong/NAME sends, none of which a server may.
WRONG = {
    'masked': b'\x81\x81abcd\x00', 'bits': b'\xc1\x01x', 'kind': b'\x83\x01x', 'long-ping': b'\x89\x7e\x00\x80' + b'x' * 128, 'part-of-ping': b'\x09\x00',
    'more': b'\x80\x01x', 'again': b'\x01\x01x\x81\x01y', 'text': b'\x81\x02\xc3\x28', 'half': b'\x81\x01\xc3', 'surrogate': b'\x81\x03\xed\xa0\x80',
    'status': b'\x88\x02\x03\xed', 'one-byte': b'\x88\x01x',
}
closings = {}                               # what the clients of /ws/wrong closed with


def websocket(s, r, key, path, protocol):
    if path == '/ws/unaccepted':
        key = 'another'
    accept = base64.b64encode(hashlib.sha1((key + '258EAFA5-E914-47DA-95CA-C5AB0DC85B11').encode()).digest()).decode()
    s.sendall(('HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: %s\r\n%s\r\n' % (accept, 'Sec-WebSocket-Protocol: %s\r\n' % protocol.split(',')[0].strip() if protocol else '')).encode())

    def frame(op, data, fin=True):
        n = len(data)
        s.sendall(bytes([(0x80 if fin else 0) | op]) + (bytes([n]) if n < 126 else b'\x7e' + struct.pack('>H', n) if n < 65536 else b'\x7f' + struct.pack('>Q', n)) + data)

    if path == '/ws/bye':
        frame(8, struct.pack('>H', 4001) + b'so long')
    if path == '/ws/drop':
        return
    if path == '/ws/quiet':                 # closes without a word on why
        frame(8, b'')
    if path.startswith('/ws/wrong/'):
        s.sendall(WRONG[path[10:]])
    whole, kind = b'', 0
    while True:
        a, b = r.take(2)
        n = b & 127
        if n == 126:
            n = struct.unpack('>H', r.take(2))[0]
        elif n == 127:
            n = struct.unpack('>Q', r.take(8))[0]
        mask = r.take(4)
        data = bytes(x ^ mask[i & 3] for i, x in enumerate(r.take(n)))
        op = a & 15
        if not b & 128:
            raise ValueError('a client masks')
        if op == 8 and path == '/ws/hang':
            continue
        if op == 8 and path.startswith('/ws/wrong/'):
            with lock:
                closings[path[10:]] = struct.unpack('>H', data[:2])[0]
        if op == 8 and path == '/ws/more':      # has something to say yet
            frame(1, b'one more')
            frame(2, b'and another')
        if op == 8:
            if path not in ('/ws/bye', '/ws/quiet'):
                frame(8, struct.pack('>H', struct.unpack('>H', data[:2])[0] if len(data) >= 2 else 1000) + b'done')
            return
        if op == 9:
            frame(10, data)
        if op == 10:
            frame(1, b'pong ' + data)
        if op in (0, 1, 2):
            count('frames')
            kind = op or kind
            whole += data
            if a & 0x80:
                if whole == b'fragments':
                    frame(1, b'first ', False)
                    frame(9, b'')               # may come between
                    frame(0, b'', False)
                    frame(0, b'second')
                elif whole == b'ping':
                    frame(9, b'me')
                elif whole == b'slowly':        # a frame in parts
                    s.sendall(b'\x82\x7e\x01')
                    for part in (b'\x00' + b'a' * 100, b'b' * 100, b'c' * 56):
                        time.sleep(.05)
                        s.sendall(part)
                elif whole == b'nothing':
                    pass
                else:
                    frame(kind, whole)
                whole = b''


def ntlm_ok(s, state, path, h, name, asks, header, service, certificate=None):
    # The login of a connection: True once it is in, else what was missing is answered.
    if state.get('user'):
        return True
    value = h.get(header, '')
    if not value:
        state.pop('login', None)
    offers = {'/ntlm/only': ['NTLM'], '/ntlm/old': ['NTLM'], '/ntlm/negotiate': ['Negotiate']}.get(path, ['Negotiate', 'NTLM'])
    scheme, _, token = value.partition(' ')
    status = 407 if asks.startswith('Proxy') else 401
    if scheme in offers and not (path == '/ntlm/kerberos' and scheme == 'Negotiate'):
        login = state.setdefault('login', ntlm.Login(certificate, path != '/ntlm/old', service))
        answer = login.step(scheme, base64.b64decode(token))
        if answer:
            reply(s, status, ['%s: %s %s' % (asks, scheme, base64.b64encode(answer).decode())], b'go on')
            return False
        if login.user:
            state['user'] = login.user
            count(name)
            return True
        state.pop('login')
        reply(s, status, ['%s: %s' % (asks, o) for o in offers], b'out: ' + login.why.encode())
        return False
    reply(s, status, ['%s: %s' % (asks, o) for o in offers] + (['Connection: close'] if path == '/ntlm/close' and not value else []), b'out')
    if path == '/ntlm/close' and not value:
        raise EOFError
    return False


def serve(s, secure=False, proxied=False):
    r = Reader(s)
    state = {}
    number = count('connections')
    served = 0
    r.more()
    if r.b[0] == 22 and not secure:         # TLS where there is none
        reply(s, 400, [], b'plain HTTP only')
        return
    while True:
        head = r.until(b'\r\n\r\n').decode('latin-1')
        lines = head.split('\r\n')
        method, target, version = lines[0].split(' ')
        h = {}
        for l in lines[1:]:
            k, _, v = l.partition(':')
            h.setdefault(k.lower(), v.strip())
        served += 1
        if h.get('expect', '').lower() == '100-continue':
            s.sendall(b'HTTP/1.1 100 Continue\r\n\r\n')
        host = h.get('host', '')
        if target.startswith('http://'):
            host, _, target = target[7:].partition('/')
            target = '/' + target
        path, _, args = target.partition('?')
        if path == '/refuse-body':          # answers without looking at the body
            reply(s, 401, ['WWW-Authenticate: Basic realm="r"'])
            s.close()
            return
        body = b''
        if h.get('transfer-encoding', '').lower() == 'chunked':
            while True:
                n = int(r.until(b'\r\n').split(b';')[0], 16)
                body += r.take(n)
                r.take(2)
                if not n:
                    break
        elif 'content-length' in h:
            n = int(h['content-length'])
            if path == '/count':
                good = 1
                at = 0
                while at < n:
                    d = r.take(min(65536, n - at))
                    good &= d == piece(at, len(d))
                    at += len(d)
                body = b'%d %d' % (n, good)
            else:
                body = r.take(n)
        if 'sec-websocket-key' in h and path.startswith('/ws'):
            websocket(s, r, h['sec-websocket-key'], path, h.get('sec-websocket-protocol'))
            return
        if path == '/plain':
            reply(s, 200, ['content-TYPE: text/plain', 'X-One: 1', 'Set-Cookie: a=1', 'x-two: two', 'X-One: 11', 'Set-Cookie: b=2; path=/', 'Last-Modified: Sun, 06 Nov 1994 08:49:37 GMT', 'X-Number: 77', 'Content-Length: 12'], b'hello, world', 'All Right')
        elif path == '/echo':
            reply(s, 200, ['Content-Type: text/plain'], (head + '\r\n\r\n').encode('latin-1') + body)
        elif path == '/who':
            c = s.getpeercert() if secure else None
            reply(s, 200, [], (dict(x[0] for x in c['subject'])['commonName'] if c else 'nobody').encode() + b' ' + s.version().encode())
        elif path == '/count':
            reply(s, 200, [], body)
        elif path == '/connection':
            reply(s, 200, [], b'%d %d' % (number, served))
        elif path.startswith('/redirect/'):
            n = int(path[10:])
            reply(s, 302, ['Location: ' + ('/redirect/%d' % (n - 1) if n > 1 else '/echo'), 'X-Hop: %d' % n], b'moved')
        elif path == '/to':                 # /to?STATUS,LOCATION
            status, _, to = args.partition(',')
            reply(s, int(status), ['Location: ' + to], b'moved')
        elif path.startswith('/status/'):
            reply(s, int(path[8:]), [], b'status')
        elif path == '/chunked':
            s.sendall(b'HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhello\r\n')
            time.sleep(.05)
            s.sendall(b'7;x=y\r\n, world\r\n0\r\nX-After: 1\r\n\r\n')
        elif path == '/bad-chunk':
            s.sendall(b'HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\nzz\r\nhello\r\n')
            return
        elif path == '/open':
            s.sendall(b'HTTP/1.0 200 OK\r\nContent-Type: a/b\r\n\r\nuntil the end')
            return
        elif path == '/short':              # ends before its length
            s.sendall(b'HTTP/1.1 200 OK\r\nContent-Length: 100\r\n\r\nshort')
            return
        elif path == '/nothing':            # ends without an answer
            return
        elif path == '/garbage':
            s.sendall(b'this is not HTTP at all\r\n\r\n')
            return
        elif path == '/long-head':
            reply(s, 200, ['X-Long: ' + 'x' * 100000], b'long')
        elif path == '/gzip':
            reply(s, 200, ['Content-Encoding: gzip', 'X-Asked: ' + h.get('accept-encoding', 'none')], gzip.compress(b'squeezed ' * 1000))
        elif path == '/deflate':
            reply(s, 200, ['Content-Encoding: deflate'], zlib.compress(b'squeezed ' * 1000))
        elif path == '/not-gzip':
            reply(s, 200, ['Content-Encoding: gzip'], b'this is no gzip')
        elif path == '/big':
            n = int(args.split('&')[0])
            start, last, status, extra = 0, n - 1, 200, []
            if 'range' in h and 'norange' not in args:
                start = int(h['range'][6:].split('-')[0])
                status, extra = 206, ['Content-Range: bytes %d-%d/%d' % (start, last, n)]
                count('ranges')
            s.sendall(('HTTP/1.1 %d OK\r\nContent-Length: %d\r\n%s\r\n' % (status, n - start, ''.join(x + '\r\n' for x in extra))).encode())
            if method != 'HEAD':
                at = start
                while at < n:
                    m = min(262144, n - at)
                    s.sendall(piece(at, m))
                    at += m
                    count('sent', m)
        elif path == '/sent':
            with lock:
                n = counts.pop('sent', 0)
            reply(s, 200, [], b'%d' % n)
        elif path.startswith('/closing/'):
            reply(s, 200, [], b'%d' % closings.get(path[9:], 0))
        elif path == '/counted':
            with lock:
                n = counts.pop(args.replace('+', ' '), 0)
            reply(s, 200, [], b'%d' % n)
        elif path == '/proxied':
            reply(s, 200, [], b'%d' % counts.get('proxied', 0))
        elif path == '/ranges':
            reply(s, 200, [], b'%d' % counts.get('ranges', 0))
        elif path == '/slow':               # /slow?MILLISECONDS
            time.sleep(int(args) / 1000)
            reply(s, 200, [], b'slow')
        elif path == '/slow-body':
            s.sendall(b'HTTP/1.1 200 OK\r\nContent-Length: 10\r\n\r\nfirst')
            time.sleep(int(args) / 1000)
            s.sendall(b'final')
        elif path == '/basic':
            ok = h.get('authorization') == 'Basic ' + base64.b64encode(b'user:secret').decode()
            reply(s, 200 if ok else 401, [] if ok else ['WWW-Authenticate: Basic realm="here"'], b'in' if ok else b'out')
        elif path == '/digest':
            ok = h.get('authorization', '').startswith('Digest ') and digest_ok(h['authorization'], method)
            reply(s, 200 if ok else 401, [] if ok else ['WWW-Authenticate: Digest realm="realm", qop="auth", nonce="n0nce", opaque="o"'], b'in' if ok else b'out')
        elif path.startswith('/ntlm'):
            if ntlm_ok(s, state, path, h, 'logins', 'WWW-Authenticate', 'authorization', None if 'any' in args else 'HTTP/' + host.rpartition(':')[0], s.getpeercert_own if secure else None):
                if path == '/ntlm/away':
                    reply(s, 302, ['Location: /echo'])
                else:
                    reply(s, 200, [], state['user'].encode() + b' %d %d ' % (number, len(body)) + body[:100])
        elif path == '/cookies/set':
            reply(s, 200, ['Set-Cookie: session=s1; path=/', 'Set-Cookie: hidden=h1; path=/; HttpOnly', 'Set-Cookie: safe=z; path=/; Secure', 'Set-Cookie: deep=d; path=/cookies/deep', 'Set-Cookie: other=o; domain=example.com', 'Set-Cookie: lasting=l; path=/; Max-Age=3600'])
        elif path in ('/cookies', '/cookies/deep/x'):
            reply(s, 200, [], h.get('cookie', 'none').encode())
        elif path == '/proxy.pac':
            reply(s, 200, ['Content-Type: application/x-ns-proxy-autoconfig'], b'function FindProxyForURL(url, host) { return host == "by-proxy.test" ? "PROXY proxy.test:8080" : "DIRECT"; }')
        elif path == '/early':              # an informational answer before the real one
            s.sendall(b'HTTP/1.1 103 Early Hints\r\nLink: x\r\n\r\n')
            reply(s, 200, [], b'late')
        else:
            reply(s, 404, [], b'nothing here')
        if version == 'HTTP/1.0' or h.get('connection', '').lower() == 'close':
            return


def pump(a, b):
    try:
        while True:
            d = a.recv(65536)
            if not d:
                break
            b.sendall(d)
    except OSError:
        pass
    try:
        b.shutdown(socket.SHUT_WR)
    except OSError:
        pass


def join(s, r, port):
    # All names lead to this server: the names of the tests' URLs don't exist.
    t = socket.create_connection(('127.0.0.1', port))
    if r.b:
        t.sendall(r.b)
    threading.Thread(target=pump, args=(t, s), daemon=True).start()
    pump(s, t)
    t.close()


def http_proxy(s, login=False, strong=False):
    r = Reader(s)
    state = {}
    while True:
        head = r.until(b'\r\n\r\n').decode('latin-1')
        first = head.split('\r\n')[0]
        wanted = 'proxy-authorization: basic ' + base64.b64encode(b'puser:psecret').decode().lower()
        if login and wanted not in head.lower():
            reply(s, 407, ['Proxy-Authenticate: Basic realm="proxy"'], b'who?')
            continue
        method, target, _ = first.split(' ')
        if strong:
            h = dict((k.lower(), v.strip()) for k, _, v in (l.partition(':') for l in head.split('\r\n')[1:]))
            r.take(int(h.get('content-length', 0)))
            if not ntlm_ok(s, state, '', h, 'proxy logins', 'Proxy-Authenticate', 'proxy-authorization', 'HTTP/127.0.0.1'):
                continue
        count('proxied')
        if method == 'CONNECT':
            name, _, port = target.rpartition(':')
            if name == 'refused.test':
                reply(s, 403, [], b'no')
                return
            s.sendall(b'HTTP/1.1 200 Connection established\r\n\r\n')
            join(s, r, int(port))
            return
        # An absolute URI: answered here, with what the proxy saw.
        reply(s, 200, ['Via: test'], (head + '\r\n\r\n').encode('latin-1'))


def socks(s):
    r = Reader(s)
    _, n = r.take(2)
    r.take(n)
    s.sendall(b'\x05\x00')
    _, _, _, kind = r.take(4)
    if kind == 1:
        r.take(4)
    elif kind == 3:
        r.take(r.take(1)[0])
    else:
        r.take(16)
    port = struct.unpack('>H', r.take(2))[0]
    count('socks')
    s.sendall(b'\x05\x00\x00\x01\x7f\x00\x00\x01' + struct.pack('>H', port))
    join(s, r, port)


def either(s):
    if s.selected_alpn_protocol() == 'h2':
        http2.serve(s, count)
    else:
        serve(s, True)


def listen(name, what, cert=None, asks=None, protocols=None):
    l = socket.socket()
    l.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    l.bind(('127.0.0.1', 0))
    l.listen(256)
    context = None
    if cert:
        with open(os.path.join(folder, cert + '.pem')) as f:
            der = ssl.PEM_cert_to_DER_cert(f.read().split('-----END CERTIFICATE-----')[0] + '-----END CERTIFICATE-----\n')
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.load_cert_chain(os.path.join(folder, cert + '.pem'), os.path.join(folder, cert + '.key'))
        if protocols:
            context.set_alpn_protocols(protocols)
        if asks:
            context.load_verify_locations(os.path.join(folder, 'ca.pem'))
            context.verify_mode = asks

    def one(s):
        try:
            s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            if context:
                s = context.wrap_socket(s, server_side=True)
                s.getpeercert_own = der
            what(s)
        except (OSError, EOFError, ValueError):
            pass
        finally:
            try:
                s.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
            s.close()

    def accept():
        while True:
            s, _ = l.accept()
            threading.Thread(target=one, args=(s,), daemon=True).start()

    threading.Thread(target=accept, daemon=True).start()
    return name, l.getsockname()[1]


ports = [
    listen('http', serve),
    listen('good', lambda s: serve(s, True), 'good'),
    listen('other', lambda s: serve(s, True), 'other'),
    listen('expired', lambda s: serve(s, True), 'expired'),
    listen('demands', lambda s: serve(s, True), 'good', ssl.CERT_REQUIRED),
    listen('asks', lambda s: serve(s, True), 'good', ssl.CERT_OPTIONAL),
    listen('two', either, 'good', None, ['h2', 'http/1.1']),
    listen('few', lambda s: http2.serve(s, count, most=1), 'good', None, ['h2']),
    listen('tight', lambda s: http2.serve(s, count, window=1000), 'good', ssl.CERT_OPTIONAL, ['h2']),
    listen('ftp', lambda s: ftp.serve(s, count)),
    listen('proxy', http_proxy),
    listen('login', lambda s: http_proxy(s, True)),
    listen('strong', lambda s: http_proxy(s, strong=True)),
    listen('socks', socks),
]
closed = socket.socket()                    # a port that nobody listens at: connections to it are refused
closed.bind(('127.0.0.1', 0))
ports.append(('closed', closed.getsockname()[1]))
closed.close()
silent = socket.socket()                    # accepts and says nothing
silent.bind(('127.0.0.1', 0))
silent.listen(64)
ports.append(('silent', silent.getsockname()[1]))
with open(os.path.join(folder, 'ports.new'), 'w') as f:
    f.write(''.join('%s %d\n' % p for p in ports))
os.rename(os.path.join(folder, 'ports.new'), os.path.join(folder, 'ports'))
threading.Event().wait()
