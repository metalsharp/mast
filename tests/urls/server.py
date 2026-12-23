# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/urls/server.py FILE: what tests/urls/program.c fetches, on 127.0.0.1 alone. Writes its port to FILE.
import http.server, sys

BIG = bytes((i * 7 + i // 251) & 255 for i in range(300000))


class Handler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        body = {'/small': b'seven of nine', '/big': BIG, '/empty': b''}.get(self.path)
        if self.path == '/moved':
            self.send_response(302)
            self.send_header('Location', '/small')
            body = b''
        else:
            self.send_response(404 if body is None else 200)
        if self.path == '/fails':
            body = None
        body = body or b''
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *a):
        pass


s = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler)
open(sys.argv[1], 'w').write(str(s.server_port))
s.serve_forever()
