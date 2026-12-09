#!/usr/bin/env python3
"""Development server for the UI harness (ui/dev/index.html).

Serves ui/ and runs the engine's web API as a real CGI, against demo fixtures.
The engine binary must be a DEV=1 build (authentication bypass for the harness).

usage: dev_server.py CDI_BINARY [port]
"""
import os, subprocess, sys, tempfile, shutil
from http.server import ThreadingHTTPServer, SimpleHTTPRequestHandler
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CDI = os.path.abspath(sys.argv[1])
PORT = int(sys.argv[2]) if len(sys.argv) > 2 else 8765
WORK = Path(tempfile.mkdtemp(prefix="cdi-dev-"))
ENV = dict(os.environ, CDI_VAR=str(WORK / "var"), CDI_RUN=str(WORK / "run"), CDI_DEV_NOAUTH="1")


class Handler(SimpleHTTPRequestHandler):
    def __init__(self, *a, **k):
        super().__init__(*a, directory=str(ROOT / "ui"), **k)

    def translate_path(self, path):
        clean = path.split("?")[0]
        if clean == "/":
            return str(ROOT / "ui" / "dev" / "index.html")
        if clean.startswith("/lang/"):
            return str(ROOT / "engine" / "gen" / clean.lstrip("/"))
        return super().translate_path(path)

    def cgi(self, body=b""):
        query = self.path.split("?", 1)[1] if "?" in self.path else ""
        env = dict(ENV, REQUEST_METHOD=self.command, QUERY_STRING=query, CONTENT_LENGTH=str(len(body)))
        out = subprocess.run([CDI, "cgi"], input=body, capture_output=True, env=env).stdout
        head, _, payload = out.partition(b"\r\n\r\n")
        self.send_response(int(head.split()[1]))
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(payload)))
        self.end_headers()
        self.wfile.write(payload)

    def do_GET(self):
        if self.path.startswith("/api.cgi"):
            return self.cgi()
        return super().do_GET()

    def do_POST(self):
        if self.path.startswith("/api.cgi"):
            return self.cgi(self.rfile.read(int(self.headers.get("Content-Length") or 0)))
        self.send_error(404)

    def log_message(self, *a):
        pass


def main():
    (WORK / "var").mkdir()
    fixtures = sys.argv[3] if len(sys.argv) > 3 else str(ROOT / "engine" / "tests" / "fixtures" / "demo")
    daemon = None
    if fixtures != "none" and not os.environ.get("CDI_DEV_NO_DAEMON"):
        daemon = subprocess.Popen([CDI, "daemon", "--var", str(WORK / "var"), "--fixtures", fixtures], env=ENV)
    try:
        print(f"http://localhost:{PORT}/  (data in {WORK})", flush=True)
        ThreadingHTTPServer(("0.0.0.0", PORT), Handler).serve_forever()
    finally:
        if daemon:
            daemon.terminate()
        shutil.rmtree(WORK, ignore_errors=True)


if __name__ == "__main__":
    main()
