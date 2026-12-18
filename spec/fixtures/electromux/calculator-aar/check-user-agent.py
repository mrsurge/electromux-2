"""Check calculator renderer and HTTP identities on an unlocked Pixel via adb/CDP."""
import argparse
from contextlib import closing
from http.server import BaseHTTPRequestHandler, HTTPServer
import json
from pathlib import Path
import re
import subprocess
from threading import Thread
import time
from urllib.request import urlopen

import websocket


class Receiver(BaseHTTPRequestHandler):
    def do_GET(self):
        self.server.header = self.headers.get("User-Agent")
        self.send_response(204)
        self.end_headers()

    def log_message(self, *args):
        pass


def evaluate(socket, expression):
    socket.send(json.dumps({"id": 1, "method": "Runtime.evaluate", "params": {
        "expression": expression, "returnByValue": True, "awaitPromise": True}}))
    while True:
        result = json.loads(socket.recv())
        if result.get("id") == 1:
            if "exceptionDetails" in result["result"]:
                raise RuntimeError(result["result"]["exceptionDetails"])
            return result["result"]["result"].get("value")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("serial")
    parser.add_argument("chromium_root", type=Path)
    args = parser.parse_args()
    version = dict(line.split("=") for line in
                   (args.chromium_root / "chrome/VERSION").read_text().splitlines())
    full = ".".join(version[k] for k in ("MAJOR", "MINOR", "BUILD", "PATCH"))

    def adb(*command):
        return subprocess.check_output(["adb", "-s", args.serial, *command], text=True).strip()

    pid = adb("shell", "pidof", "org.electromux.calculator")
    port = adb("forward", "tcp:0", "localabstract:webview_devtools_remote_" + pid)
    try:
        for _ in range(30):
            try:
                with urlopen(f"http://127.0.0.1:{port}/json/list", timeout=2) as response:
                    pages = json.load(response)
            except OSError:
                pages = []
            calculator = next((p for p in pages if p["title"] == "Electron Calculator"), None)
            if calculator:
                break
            time.sleep(0.25)
        if not calculator:
            raise RuntimeError("Calculator window did not open")
        with closing(websocket.create_connection(calculator["webSocketDebuggerUrl"],
                     suppress_origin=True, timeout=10)) as socket, HTTPServer(("127.0.0.1", 0), Receiver) as server:
            js = evaluate(socket, "navigator.userAgent")
            hints = evaluate(socket, "navigator.userAgentData?.getHighEntropyValues(['fullVersionList'])")
            remote = adb("reverse", "tcp:0", f"tcp:{server.server_port}")
            try:
                server.timeout = 6
                thread = Thread(target=server.handle_request)
                thread.start()
                evaluate(socket, f"void fetch('http://127.0.0.1:{remote}/ua', "
                         "{mode:'no-cors',credentials:'omit'}).catch(()=>{})")
                thread.join()
                header = getattr(server, "header", None)
            finally:
                adb("reverse", "--remove", "tcp:" + remote)
        print(json.dumps(dict(javascript=js, http=header, clientHints=hints, expected=full), indent=2))
        token = re.search(r"\bChrome/([\d.]+)", js)
        assert js == header and token and token[1] in (full, version["MAJOR"] + ".0.0.0")
        if hints:
            assert any(b["brand"] == "Chromium" and b["version"] == full
                       for b in hints["fullVersionList"])
    finally:
        adb("forward", "--remove", "tcp:" + port)


if __name__ == "__main__":
    main()
