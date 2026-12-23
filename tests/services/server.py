# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# server.py FILE: a small HTTP server on this Mac's own loopback for tests/services/bits.cpp, with ranges. It writes its port to
# FILE. slow.bin comes slowly, and locked.bin needs the user mast with the password open and the header X-Mast.
import base64, sys, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

sizes = {'/a.bin': 300000, '/b.bin': 5, '/slow.bin': 600000, '/locked.bin': 5}

class Handler(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'

    def do_GET(self):
        size = sizes.get(self.path)
        if size is None: return self.plain(404)
        if self.path == '/locked.bin':
            if self.headers.get('Authorization') != 'Basic ' + base64.b64encode(b'mast:open').decode(): return self.plain(401, ('WWW-Authenticate', 'Basic realm="mast"'))
            if self.headers.get('X-Mast') != 'yes': return self.plain(403)
        first, last, wanted = 0, size - 1, self.headers.get('Range')
        if wanted and self.headers.get('If-Range', '"mast"') == '"mast"':
            a, b = wanted.split('=')[1].split('-')
            first, last = int(a), int(b) if b else size - 1
        else: wanted = None
        self.send_response(206 if wanted else 200)
        self.send_header('Content-Length', str(last + 1 - first))
        self.send_header('ETag', '"mast"')
        if wanted: self.send_header('Content-Range', f'bytes {first}-{last}/{size}')
        self.end_headers()
        data = bytes((i * 7 + i // 256) & 255 for i in range(first, last + 1))
        step = 20000 if self.path == '/slow.bin' else len(data)
        try:
            for at in range(0, len(data), step):
                self.wfile.write(data[at:at + step])
                if step != len(data): time.sleep(0.1)
        except (BrokenPipeError, ConnectionResetError): pass

    def plain(self, status, *headers):
        self.send_response(status)
        self.send_header('Content-Length', '0')
        for name, value in headers: self.send_header(name, value)
        self.end_headers()

    def log_message(self, *a): print(self.command, self.path, self.headers.get('Range'), self.headers.get('User-Agent'), *a[1:], flush=True)

server = ThreadingHTTPServer(('127.0.0.1', 0), Handler)
open(sys.argv[1] + '.new', 'w').write(str(server.server_address[1]))
import os
os.rename(sys.argv[1] + '.new', sys.argv[1])
server.serve_forever()
