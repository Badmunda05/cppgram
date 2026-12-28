# SPDX-License-Identifier: MIT
"""Linux only. Uses an ephemeral loopback port, no Telegram credentials."""
import os
import socket
import subprocess
import sys
import tempfile
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

released = threading.Event()
waiting = threading.Event()
connections = 0
stress = "--stress" in sys.argv

class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def setup(self):
        global connections
        super().setup()
        self.connection.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        connections += 1

    def log_message(self, *args):
        pass

    def respond(self, body):
        self.send_response(200)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if stress and self.path == "/truncated":
            self.send_response(200)
            self.send_header("Content-Length", "15")
            self.end_headers()
            self.wfile.write(b"short")
            self.close_connection = True
            return
        if self.path != "/file":
            return self.send_error(400)
        self.respond(b"xyz")

    def do_POST(self):
        data = self.rfile.read(int(self.headers["Content-Length"]))
        if stress and self.path == "/echo":
            return self.respond(data)
        if self.path == "/upload":
            boundary = b"--" + self.headers.get_boundary().encode()
            parts = [p.split(b"\r\n\r\n", 1)[1][:-2] for p in data.split(boundary)[1:-1]]
            if parts != [b"test", b"xxx\0" + b"x" * (16 * 1024 * 1024 - 4), b"abc"]:
                return self.send_error(400)
        elif data != b"{}":
            return self.send_error(400)
        elif self.path == "/wait":
            waiting.set()
            if not released.wait(3):
                return self.send_error(500)
        elif self.path == "/release":
            if not waiting.wait(3):
                return self.send_error(500)
            released.set()
        elif self.path != "/json":
            return self.send_error(400)
        self.respond(b"ok")

with ThreadingHTTPServer(("127.0.0.1", 0), Handler) as server, tempfile.TemporaryDirectory() as work:
    threading.Thread(target=server.serve_forever, daemon=True).start()
    subprocess.run([os.path.abspath(sys.argv[1]), str(server.server_port)], cwd=work, check=True,
                   env=dict(os.environ, NO_PROXY="*", no_proxy="*"), timeout=120 if stress else 30)
    server.shutdown()
    print("tcp_connections_total=", connections)
    if not stress and "--baseline" not in sys.argv and not 2 <= connections <= 4:
        raise SystemExit("expected reuse and independent overlapping requests")
