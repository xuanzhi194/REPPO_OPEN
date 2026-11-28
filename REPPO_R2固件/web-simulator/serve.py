#!/usr/bin/env python3
"""Serve compiled files on loopback; no ESP32, SDK or npm required for viewing."""
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import argparse

class Handler(SimpleHTTPRequestHandler):
    extensions_map = dict(SimpleHTTPRequestHandler.extensions_map, **{".wasm": "application/wasm"})
    def end_headers(self):
        self.send_header("Cache-Control", "no-cache")
        super().end_headers()

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", type=int, default=8766)
    args = parser.parse_args()
    dist = Path(__file__).resolve().parent / "dist"
    if not (dist / "reppo.wasm").exists():
        parser.error("Build first: python3 web-simulator/build.py")
    server = ThreadingHTTPServer(("127.0.0.1", args.port), partial(Handler, directory=str(dist)))
    print(f"REPPO simulator: http://127.0.0.1:{args.port}", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        server.server_close()
