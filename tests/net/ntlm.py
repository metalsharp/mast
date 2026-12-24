# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# The server's side of NTLM and of its place in Negotiate, by [MS-NLMP] and RFC 4178, for tests/net/server.py. It knows one
# user, and is strict about what a client of today sends.
import hashlib, hmac, os, struct, time

USER, DOMAIN, PASSWORD = 'Jörg', 'TESTS', 'Pässword 1'


def md4(data):
    f = lambda x, y, z: (x & y) | (~x & z)
    g = lambda x, y, z: (x & y) | (x & z) | (y & z)
    h = lambda x, y, z: x ^ y ^ z
    turn = lambda v, n: ((v << n) | ((v & 0xffffffff) >> (32 - n))) & 0xffffffff
    s = [0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476]
    data += b'\x80' + bytes((55 - len(data)) % 64) + struct.pack('<Q', len(data) * 8)
    for at in range(0, len(data), 64):
        x = struct.unpack('<16I', data[at:at + 64])
        v = list(s)
        for function, add, order, turns in (
                (f, 0, range(16), (3, 7, 11, 19)),
                (g, 0x5a827999, [i + 4 * j for i in range(4) for j in range(4)], (3, 5, 9, 13)),
                (h, 0x6ed9eba1, (0, 8, 4, 12, 2, 10, 6, 14, 1, 9, 5, 13, 3, 11, 7, 15), (3, 9, 11, 15))):
            for i, k in enumerate(order):
                a = -i % 4
                b, c, d = v[(a + 1) % 4], v[(a + 2) % 4], v[(a + 3) % 4]
                v[a] = turn((v[a] + function(b, c, d) + x[k] + add) & 0xffffffff, turns[i % 4])
        s = [(p + q) & 0xffffffff for p, q in zip(s, v)]
    return struct.pack('<4I', *s)


def rc4(key, data):
    s, j, out = list(range(256)), 0, bytearray()
    for i in range(256):
        j = (j + s[i] + key[i % len(key)]) & 255
        s[i], s[j] = s[j], s[i]
    i = j = 0
    for b in data:
        i = (i + 1) & 255
        j = (j + s[i]) & 255
        s[i], s[j] = s[j], s[i]
        out.append(b ^ s[(s[i] + s[j]) & 255])
    return bytes(out)


mac = lambda key, data: hmac.new(key, data, 'md5').digest()
MECHANISMS = bytes.fromhex('300c060a2b06010401823702020a')


def der(tag, data):
    n = len(data)
    size = bytes([n]) if n < 128 else bytes([0x81, n]) if n < 256 else b'\x82' + struct.pack('>H', n)
    return bytes([tag]) + size + data


def parts(data):
    out, at = [], 0
    while at < len(data):
        tag, n = data[at], data[at + 1]
        at += 2
        if n & 128:
            k = n & 127
            n = int.from_bytes(data[at:at + k], 'big')
            at += k
        out.append((tag, data[at:at + n]))
        at += n
    return out


class Login:
    """One connection's. `step` takes a client's token, and gives the server's, or None at the end; `user` is who it is."""

    def __init__(self, certificate=None, timed=True, service=None):
        self.user, self.why, self.first, self.second, self.service, self.timed = None, '', None, None, service, timed
        binding = b''
        if certificate:
            data = b'tls-server-end-point:' + hashlib.sha256(certificate).digest()
            binding = struct.pack('<5I', 0, 0, 0, 0, len(data)) + data
        self.binding = hashlib.md5(binding).digest() if binding else bytes(16)

    def challenge(self, first):
        self.first, self.nonce = first, os.urandom(8)
        text = lambda t: t.encode('utf-16le')
        info = b''
        pairs = [(2, text(DOMAIN)), (1, text('SERVER')), (4, text('tests.test')), (3, text('server.tests.test'))]
        if self.timed:
            pairs.append((7, struct.pack('<Q', int((time.time() + 11644473600) * 10000000))))
        for k, v in pairs + [(0, b'')]:
            info += struct.pack('<HH', k, len(v)) + v
        name = text(DOMAIN)
        flags = struct.unpack('<I', first[12:16])[0] & 0xe2088235 | 0x00810000
        self.second = b'NTLMSSP\0' + struct.pack('<IHHII', 2, len(name), len(name), 56, flags) + self.nonce + bytes(8) + struct.pack('<HHI', len(info), len(info), 56 + len(name)) + b'\x0a\0\x61\x4a\0\0\0\x0f' + name + info
        return self.second

    def authenticate(self, third):
        def field(at):
            n, _, start = struct.unpack('<HHI', third[at:at + 8])
            return third[start:start + n]
        lm, nt, domain, user, station, sent = (field(at) for at in (12, 20, 28, 36, 44, 52))
        flags = struct.unpack('<I', third[60:64])[0]
        name = user.decode('utf-16le')
        key = mac(md4(PASSWORD.encode('utf-16le')), name.upper().encode('utf-16le') + domain)
        proof, temp = nt[:16], nt[16:]
        if name.upper() not in (USER.upper(), (USER + '@tests.test').upper()) or mac(key, self.nonce + temp) != proof:
            return 'password'
        base = mac(key, proof)
        self.key = rc4(base, sent) if flags & 0x40000000 and sent else base
        given, at, info = {}, 0, temp[28:]
        while True:
            k, n = struct.unpack('<HH', info[at:at + 4])
            if not k:
                break
            given[k] = info[at + 4:at + 4 + n]
            at += 4 + n
        if station:
            return 'names the computer'
        if self.timed:
            if lm != bytes(24):
                return 'LM'
            if not struct.unpack('<I', given.get(6, bytes(4)))[0] & 2:
                return 'no MIC'
            if mac(self.key, self.first + self.second + third[:72] + bytes(16) + third[88:]) != third[72:88]:
                return 'MIC'
        elif mac(key, self.nonce + lm[16:]) != lm[:16]:
            return 'LM'
        if given.get(10) != self.binding:
            return 'binding'
        if self.service and given.get(9, b'').decode('utf-16le') != self.service:
            return 'target ' + given.get(9, b'').decode('utf-16le')
        self.user = (domain.decode('utf-16le') + '\\' if domain else '') + name
        return ''

    def ntlm(self, message):
        if message[8:12] == b'\1\0\0\0':
            return self.challenge(message)
        self.why = 'order' if not self.first else self.authenticate(message)
        self.first = None
        return None

    def step(self, scheme, token):
        if scheme.lower() == 'ntlm' or token.startswith(b'NTLMSSP\0'):
            return self.ntlm(token)
        tag, inner = parts(token)[0]
        if tag == 0x60:
            oid, (_, body) = parts(inner)
            fields = dict(parts(parts(body)[0][1]))
            assert oid == (6, bytes.fromhex('2b0601050502')) and fields[0xa0] == MECHANISMS
            message = parts(fields[0xa2])[0][1]
            answer = self.ntlm(message)
            return der(0xa1, der(0x30, der(0xa0, b'\x0a\x01\x01') + der(0xa1, MECHANISMS[2:]) + der(0xa2, der(4, answer))))
        fields = dict(parts(parts(inner)[0][1]))
        self.ntlm(parts(fields[0xa2])[0][1])
        if not self.user:
            return None
        # What was agreed on is signed.
        made = lambda what: hashlib.md5(self.key + b'session key to client-to-server ' + what + b' key magic constant\0').digest()
        sign = lambda: b'\1\0\0\0' + rc4(made(b'sealing'), mac(made(b'signing'), bytes(4) + MECHANISMS)[:8]) + bytes(4)
        if self.timed and (0xa3 not in fields or parts(fields[0xa3])[0][1] != sign()):
            self.user, self.why = None, 'mechListMIC'
        return None
