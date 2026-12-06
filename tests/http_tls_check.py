#!/usr/bin/env python3
"""Runs test_http_openssl against local HTTPS servers made here: a test CA,
a certificate for localhost and one for another name (wrong host).
Usage: http_tls_check.py <test_http_openssl binary>"""
import http.server, os, socketserver, ssl, subprocess, sys, tempfile, threading, time

def sh(*args, cwd):
    subprocess.run(args, cwd=cwd, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

class Handler(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    def log_message(self, *a):  # quiet, and never prints a path holding a key
        pass
    def do_GET(self):
        p = self.path.split("?")[0]
        if p == "/ok.png":
            body = b"\x89PNG" + b"\x00" * 4091 + b"\x5a"
            self.send_response(200); self.send_header("Content-Type", "image/png")
            self.send_header("Cache-Control", "public, max-age=3600"); self.send_header("Content-Length", str(len(body)))
            self.end_headers(); self.wfile.write(body)
        elif p == "/chunked.png":
            self.send_response(200); self.send_header("Transfer-Encoding", "chunked"); self.end_headers()
            for _ in range(3):
                self.wfile.write(b"3e8\r\n" + b"a" * 1000 + b"\r\n")
            self.wfile.write(b"0\r\n\r\n")
        elif p.startswith("/status/"):
            code = int(p.rsplit("/", 1)[1])
            self.send_response(code)
            if code == 429:
                self.send_header("Retry-After", "30")
            self.send_header("Content-Length", "0"); self.end_headers()
        elif p == "/slow":
            time.sleep(3)
            self.send_response(200); self.send_header("Content-Length", "0"); self.end_headers()
        elif p == "/truncated":
            self.send_response(200); self.send_header("Content-Length", "1000"); self.end_headers()
            self.wfile.write(b"0123456789"); self.wfile.flush()
            self.close_connection = True
        else:
            self.send_response(404); self.send_header("Content-Length", "0"); self.end_headers()

class Server(socketserver.ThreadingMixIn, http.server.HTTPServer):
    daemon_threads = True

def serve(cert, key):
    s = Server(("127.0.0.1", 0), Handler)
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER); ctx.load_cert_chain(cert, key)
    s.socket = ctx.wrap_socket(s.socket, server_side=True)
    threading.Thread(target=s.serve_forever, daemon=True).start()
    return s.server_address[1]

def main():
    binary = os.path.abspath(sys.argv[1])
    with tempfile.TemporaryDirectory() as d:
        sh("openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-keyout", "ca.key", "-out", "ca.pem",
           "-days", "2", "-subj", "/CN=CORE5 test CA", cwd=d)
        for name, cn in (("good", "localhost"), ("other", "other.example")):
            with open(os.path.join(d, name + ".ext"), "w") as f:
                f.write(f"subjectAltName=DNS:{cn}\n")
            sh("openssl", "req", "-newkey", "rsa:2048", "-nodes", "-keyout", name + ".key", "-out", name + ".csr",
               "-subj", f"/CN={cn}", cwd=d)
            sh("openssl", "x509", "-req", "-in", name + ".csr", "-CA", "ca.pem", "-CAkey", "ca.key", "-CAcreateserial",
               "-out", name + ".pem", "-days", "2", "-extfile", name + ".ext", cwd=d)
        good = serve(os.path.join(d, "good.pem"), os.path.join(d, "good.key"))
        other = serve(os.path.join(d, "other.pem"), os.path.join(d, "other.key"))
        env = dict(os.environ, MESHCORE_CA_FILE=os.path.join(d, "ca.pem"))
        a = subprocess.run([binary, "trusted", str(good), str(other)], env=env, timeout=60)
        env.pop("MESHCORE_CA_FILE")
        b = subprocess.run([binary, "untrusted", str(good), str(other)], env=env, timeout=60)
        sys.exit(a.returncode or b.returncode)

if __name__ == "__main__":
    main()
