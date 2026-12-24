# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/setups/server.py FILE [FOLDER]: what program.c's part `engine` downloads, on 127.0.0.1 alone: small cabinets of our own,
# good ones and bad ones, and those that are in FOLDER. Writes its port to FILE. `server.py cabinet FILE` writes a cabinet to sign.
import http.server, os, struct, sys, time


def checksum(b, seed=0):
    n = len(b) & ~3
    for (v,) in struct.iter_unpack('<I', b[:n]):
        seed ^= v
    return seed ^ int.from_bytes(b[n:], 'big')


def cabinet(name, data):
    """One file as it is, not packed."""
    name = name.encode() + b'\0'
    blocks = b''.join(struct.pack('<IHH', checksum(z) ^ (len(z) | len(z) << 16), len(z), len(z)) + z for z in (data[i:i + 32768] for i in range(0, len(data), 32768)))
    files = struct.pack('<IIHHHH', len(data), 0, 0, (2026 - 1980) << 9 | 12 << 5 | 24, 12 << 11, 0x20) + name
    at = 36 + 8 + len(files)
    return (b'MSCF' + struct.pack('<IIIIIBBHHHHH', 0, at + len(blocks), 0, 44, 0, 3, 1, 1, 1, 0, 0x1234, 0)
            + struct.pack('<IHH', at, (len(data) + 32767) // 32768, 0) + files + blocks)


BIG = cabinet('big.txt', bytes((i * 7 + i // 251) & 255 for i in range(300000)))
FILES = {'one.cab': cabinet('one.txt', b'one'), 'two.cab': cabinet('two.txt', b'two'), 'big.cab': BIG, 'short.cab': BIG, 'slow.cab': BIG,
         'broken.cab': BIG[:-5] + bytes([BIG[-5] ^ 1]) + BIG[-4:], 'page.cab': b'<html>Nothing here.</html>'}
if len(sys.argv) > 2 and sys.argv[1] != 'cabinet':
    for n in os.listdir(sys.argv[2]):
        FILES[n] = open(os.path.join(sys.argv[2], n), 'rb').read()


class Handler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        name = self.path.rsplit('/', 1)[-1]
        body = FILES.get(name) if self.path.startswith('/base/') else None
        self.send_response(404 if body is None else 200)
        body = body or b''
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        if name == 'short.cab':
            self.wfile.write(body[:100000])
            self.close_connection = True
        elif name == 'slow.cab':
            self.wfile.write(body[:100000])
            self.wfile.flush()
            time.sleep(8)
        else:
            self.wfile.write(body)

    def log_message(self, *a):
        pass


if __name__ == '__main__':
    if sys.argv[1] == 'cabinet':
        open(sys.argv[2], 'wb').write(cabinet('signed.txt', b'signed' * 100))
        sys.exit()
    s = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler)
    open(sys.argv[1], 'w').write(str(s.server_port))
    s.serve_forever()
