#!/usr/bin/env python3
"""
Lightweight macOS native file Save/Open helper for WaveOD Studio MOD Global EQ presets (.json).
Runs alongside WaveOD Studio MOD.app on 127.0.0.1:47291 and exits automatically when the app closes.
"""
import json
import os
import subprocess
import sys
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

PORT = 47291


def mac_save_dialog(default_name: str) -> str:
    safe_name = default_name.replace('"', "").replace("\\", "")
    if not safe_name.lower().endswith(".json"):
        safe_name += ".json"
    script = (
        f'POSIX path of (choose file name with prompt "Exportar Preset de EQ Global (.json)" '
        f'default name "{safe_name}")'
    )
    r = subprocess.run(["osascript", "-e", script], capture_output=True, text=True)
    if r.returncode != 0:
        return ""
    path = r.stdout.strip()
    if path and not path.lower().endswith(".json"):
        path += ".json"
    return path


def mac_open_dialog() -> str:
    script = (
        'POSIX path of (choose file with prompt "Importar Preset de EQ Global (.json)" '
        'of type {"public.json", "json", "public.plain-text"})'
    )
    r = subprocess.run(["osascript", "-e", script], capture_output=True, text=True)
    if r.returncode != 0:
        return ""
    return r.stdout.strip()


class Handler(BaseHTTPRequestHandler):
    def log_message(self, fmt, *args):
        pass

    def _cors(self):
        self.send_header("Access-Control-Allow-Origin", "*")
        self.send_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS")
        self.send_header("Access-Control-Allow-Headers", "Content-Type")

    def _json(self, code: int, obj: dict):
        raw = json.dumps(obj).encode("utf-8")
        self.send_response(code)
        self._cors()
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(raw)))
        self.end_headers()
        self.wfile.write(raw)

    def do_OPTIONS(self):
        self.send_response(204)
        self._cors()
        self.end_headers()

    def do_GET(self):
        if self.path == "/ping":
            self._json(200, {"ok": True})
            return
        self.send_response(404)
        self.end_headers()

    def do_POST(self):
        n = int(self.headers.get("Content-Length", "0"))
        body = self.rfile.read(n) if n > 0 else b"{}"
        try:
            data = json.loads(body.decode("utf-8"))
        except Exception:
            data = {}

        if self.path == "/eq_export":
            filename = str(data.get("filename") or "EQ_1.json")
            content = str(data.get("json") or "")
            path = mac_save_dialog(filename)
            if not path:
                self._json(200, {"ok": True, "cancelled": True})
                return
            try:
                with open(path, "w", encoding="utf-8") as f:
                    f.write(content)
                self._json(200, {"ok": True, "cancelled": False, "file": os.path.basename(path), "path": path})
            except Exception as e:
                self._json(500, {"ok": False, "error": str(e)})
            return

        if self.path == "/eq_import":
            path = mac_open_dialog()
            if not path:
                self._json(200, {"ok": True, "cancelled": True})
                return
            try:
                with open(path, "r", encoding="utf-8") as f:
                    text = f.read()
                self._json(200, {"ok": True, "cancelled": False, "file": os.path.basename(path), "text": text})
            except Exception as e:
                self._json(500, {"ok": False, "error": str(e)})
            return

        self.send_response(404)
        self.end_headers()


def main():
    try:
        srv = ThreadingHTTPServer(("127.0.0.1", PORT), Handler)
    except OSError:
        # Already running (e.g. second window)
        sys.exit(0)
    srv.serve_forever()


if __name__ == "__main__":
    main()
