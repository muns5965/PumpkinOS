#!/usr/bin/env python3
# HTTPS server for the tests: server.py <certificate directory> <name> <port> [tls version]
import http.server, ssl, sys

class Page(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        body = ('<html><body><p>HTTPS OK</p><p>\ud55c\uae00 \ud398\uc774\uc9c0</p></body></html>').encode('utf-8')
        self.send_response(200)
        self.send_header('Content-Type', 'text/html; charset=utf-8')
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *a):
        pass

folder, name, port = sys.argv[1], sys.argv[2], int(sys.argv[3])
ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
ctx.load_cert_chain('%s/%s.pem' % (folder, name), '%s/%s.key' % (folder, name))
if len(sys.argv) > 4:
    v = getattr(ssl.TLSVersion, sys.argv[4])
    ctx.minimum_version = ctx.maximum_version = v
srv = http.server.ThreadingHTTPServer(('127.0.0.1', port), Page)
srv.socket = ctx.wrap_socket(srv.socket, server_side=True)
srv.serve_forever()
