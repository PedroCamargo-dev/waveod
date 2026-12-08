#!/usr/bin/env python3
"""
WaveOD Firmware Emulator & Tutorial Recorder (macOS standalone desktop app).
Loads build/host/libwaveod_live.dylib + QME-200_WaveOD_MOD.bin in real time (~60 FPS),
exposes a local HTTP frame/control server on 127.0.0.1, and opens a native pywebview window
with built-in HD Video (MP4/WebM) and PNG Screenshot recording into 'Capturas Tutorial/'.
"""
import base64
import ctypes
import datetime
import json
import os
import subprocess
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
WORKSPACE = os.path.dirname(REPO)
DYLIB = os.path.join(REPO, "build", "host", "libwaveod_live.dylib")
DEFAULT_FW = os.path.join(WORKSPACE, "QME-200_WaveOD_MOD.bin")
FALLBACK_FW = os.path.join(REPO, "blobs", "QME-200_FW_USB_V1.2.2.bin")
CAPTURES_DIR = os.path.join(WORKSPACE, "Capturas Tutorial")
UI_HTML = os.path.join(HERE, "ui.html")

FRAME_BYTES = 480 * 272 * 4


class LiveEngine:
    def __init__(self):
        if not os.path.exists(DYLIB):
            raise RuntimeError(f"Biblioteca não encontrada: {DYLIB}")
        self.lib = ctypes.CDLL(DYLIB)
        self.lib.wv_live_init.argtypes = [ctypes.c_char_p, ctypes.c_int]
        self.lib.wv_live_init.restype = ctypes.c_int
        self.lib.wv_live_step.argtypes = [ctypes.c_uint32]
        self.lib.wv_live_rgba.restype = ctypes.POINTER(ctypes.c_uint8)
        self.lib.wv_live_touch.argtypes = [ctypes.c_int, ctypes.c_int, ctypes.c_int]
        self.lib.wv_live_buttons.argtypes = [ctypes.c_uint32, ctypes.c_int]
        self.lib.wv_live_encoder.argtypes = [ctypes.c_int, ctypes.c_int]
        self.lib.wv_live_pot.argtypes = [ctypes.c_int, ctypes.c_int]
        self.lib.wv_live_tone.argtypes = [ctypes.c_double, ctypes.c_double]
        self.lib.wv_live_set_theme.argtypes = [ctypes.c_int]
        self.lib.wv_live_set_lang.argtypes = [ctypes.c_int]
        self.lib.wv_live_load_preset.argtypes = [ctypes.c_int]
        self.lib.wv_live_leds.argtypes = [ctypes.c_char_p, ctypes.c_uint]
        self.lib.wv_live_save_png.argtypes = [ctypes.c_char_p]
        self.lib.wv_live_save_png.restype = ctypes.c_int

        self.lock = threading.Lock()
        self.fw_path = DEFAULT_FW if os.path.exists(DEFAULT_FW) else FALLBACK_FW
        self.lang = 1  # pt-BR default
        self.running = True
        self.btn_mask = 0

        with self.lock:
            rc = self.lib.wv_live_init(self.fw_path.encode("utf-8"), self.lang)
            if rc != 0:
                raise RuntimeError(f"Falha ao carregar firmware: {self.fw_path}")
            # Skip boot by default on initial open so user lands ready on Preset screen
            self.lib.wv_live_step(2400)

        self.thread = threading.Thread(target=self._loop, daemon=True)
        self.thread.start()

    def _loop(self):
        last = time.perf_counter()
        while self.running:
            time.sleep(0.016)
            now = time.perf_counter()
            dt_ms = int((now - last) * 1000)
            if dt_ms < 10:
                continue
            if dt_ms > 80:
                dt_ms = 80
            last = now
            with self.lock:
                self.lib.wv_live_step(dt_ms)

    def frame_and_leds(self):
        led_buf = ctypes.create_string_buffer(160)
        with self.lock:
            ptr = self.lib.wv_live_rgba()
            raw = ctypes.string_at(ptr, FRAME_BYTES)
            self.lib.wv_live_leds(led_buf, 160)
        return raw, led_buf.value.decode("utf-8", "replace")

    def handle_event(self, ev: dict):
        kind = ev.get("type")
        with self.lock:
            if kind == "touch":
                self.lib.wv_live_touch(int(ev.get("down", 0)), int(ev.get("x", 0)), int(ev.get("y", 0)))
                self.lib.wv_live_step(10)
            elif kind == "btn_down":
                mask = int(ev.get("mask", 0))
                self.btn_mask |= mask
                self.lib.wv_live_buttons(self.btn_mask, 1)
                self.lib.wv_live_step(20)
            elif kind == "btn_up":
                mask = int(ev.get("mask", 0))
                self.btn_mask &= ~mask
                self.lib.wv_live_buttons(mask, 0)
                self.lib.wv_live_step(20)
            elif kind == "click":
                mask = int(ev.get("mask", 0))
                hold_ms = int(ev.get("hold_ms", 60))
                self.lib.wv_live_buttons(mask, 1)
                self.lib.wv_live_step(hold_ms)
                self.lib.wv_live_buttons(mask, 0)
                self.lib.wv_live_step(30)
            elif kind == "enc":
                self.lib.wv_live_encoder(int(ev.get("id", 0)), int(ev.get("delta", 0)))
                self.lib.wv_live_step(10)
            elif kind == "pot":
                self.lib.wv_live_pot(int(ev.get("id", 0)), int(ev.get("val", 2048)))
            elif kind == "tone":
                hz = float(ev.get("hz", 0.0))
                self.lib.wv_live_tone(hz, 0.12 if hz > 0 else 0.0)
            elif kind == "theme":
                self.lib.wv_live_set_theme(int(ev.get("theme", 0)))
                self.lib.wv_live_step(20)
            elif kind == "lang":
                self.lang = int(ev.get("lang", 1))
                self.lib.wv_live_set_lang(self.lang)
                self.lib.wv_live_step(20)
            elif kind == "preset":
                self.lib.wv_live_load_preset(int(ev.get("index", 0)))
                self.lib.wv_live_step(20)
            elif kind == "reboot":
                skip = bool(ev.get("skip_boot", False))
                self.btn_mask = 0
                self.lib.wv_live_init(self.fw_path.encode("utf-8"), self.lang)
                if skip:
                    self.lib.wv_live_step(2400)
            elif kind == "skip_boot":
                self.lib.wv_live_step(2400)


ENGINE = None


class Handler(BaseHTTPRequestHandler):
    def log_message(self, fmt, *args):
        pass

    def do_GET(self):
        if self.path == "/" or self.path.startswith("/index"):
            data = open(UI_HTML, "rb").read()
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(data)))
            self.end_headers()
            self.wfile.write(data)
            return

        if self.path.startswith("/frame"):
            raw, leds = ENGINE.frame_and_leds()
            self.send_response(200)
            self.send_header("Content-Type", "application/octet-stream")
            self.send_header("Content-Length", str(len(raw)))
            self.send_header("Cache-Control", "no-store")
            self.send_header("X-LEDs", leds)
            self.end_headers()
            self.wfile.write(raw)
            return

        self.send_response(404)
        self.end_headers()

    def do_POST(self):
        n = int(self.headers.get("Content-Length", "0"))
        body = self.rfile.read(n) if n > 0 else b""

        if self.path == "/ev":
            ev = json.loads(body.decode("utf-8"))
            ENGINE.handle_event(ev)
            self._json({"ok": True})
            return

        if self.path == "/save_capture":
            os.makedirs(CAPTURES_DIR, exist_ok=True)
            meta = json.loads(body.decode("utf-8"))
            kind = meta.get("kind", "png")
            ext = meta.get("ext", "png").lstrip(".")
            b64 = meta.get("data", "")
            stamp = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
            prefix = "WaveOD_Tela" if kind == "screen_png" else ("WaveOD_Pedal" if kind == "png" else "WaveOD_Video")
            fname = f"{prefix}_{stamp}.{ext}"
            fpath = os.path.join(CAPTURES_DIR, fname)
            if kind == "native_png":
                with ENGINE.lock:
                    ENGINE.lib.wv_live_save_png(fpath.encode("utf-8"))
            else:
                if "," in b64:
                    b64 = b64.split(",", 1)[1]
                with open(fpath, "wb") as f:
                    f.write(base64.b64decode(b64))
            self._json({"ok": True, "file": fname, "path": fpath, "dir": CAPTURES_DIR})
            return

        if self.path == "/save_video":
            os.makedirs(CAPTURES_DIR, exist_ok=True)
            ext = (self.headers.get("X-Ext") or "mp4").lstrip(".")
            stamp = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
            fname = f"WaveOD_Tutorial_{stamp}.{ext}"
            fpath = os.path.join(CAPTURES_DIR, fname)
            with open(fpath, "wb") as f:
                f.write(body)
            self._json({"ok": True, "file": fname, "path": fpath, "dir": CAPTURES_DIR})
            return

        if self.path == "/open_captures":
            os.makedirs(CAPTURES_DIR, exist_ok=True)
            subprocess.Popen(["open", CAPTURES_DIR])
            self._json({"ok": True, "dir": CAPTURES_DIR})
            return

        self.send_response(404)
        self.end_headers()

    def _json(self, obj):
        raw = json.dumps(obj).encode("utf-8")
        self.send_response(200)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(raw)))
        self.end_headers()
        self.wfile.write(raw)


def main():
    global ENGINE
    ENGINE = LiveEngine()
    srv = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    port = srv.server_address[1]
    t = threading.Thread(target=srv.serve_forever, daemon=True)
    t.start()
    url = f"http://127.0.0.1:{port}/"

    if "--headless-test" in sys.argv:
        print(f"READY {url}")
        time.sleep(0.5)
        ENGINE.running = False
        srv.shutdown()
        return

    import webview
    win = webview.create_window(
        "WaveOD Firmware Emulator — Estúdio de Gravação & Tutoriais (MOD v1.0)",
        url,
        width=1260,
        height=820,
        min_size=(1020, 700),
        background_color="#090b10",
    )
    webview.start()
    ENGINE.running = False
    srv.shutdown()


if __name__ == "__main__":
    main()
