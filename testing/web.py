"""Runs the web build of the tests in a headless Chromium.

Usage: web.py <directory of the test page>
The BROWSER environment variable can name the browser's executable.
"""

import functools
import http.server
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading

TIMEOUT = 120


class Handler(http.server.SimpleHTTPRequestHandler):
    def end_headers(self):
        # Builds with threads require an isolated page.
        self.send_header("Cross-Origin-Opener-Policy", "same-origin")
        self.send_header("Cross-Origin-Embedder-Policy", "require-corp")
        super().end_headers()

    def log_message(self, *args):
        pass


def find_browser():
    names = ["google-chrome", "chromium", "chromium-browser", "chrome"]
    for name in [os.environ.get("BROWSER", "")] + names:
        if shutil.which(name):
            return name
    sys.exit("no Chromium-based browser was found")


def main():
    handler = functools.partial(Handler, directory=sys.argv[1])
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()

    # Browsers that are installed as snaps can only access some directories.
    snap = os.path.expanduser("~/snap/chromium/common")
    profile = tempfile.mkdtemp(dir=snap if os.path.isdir(snap) else None)
    browser = subprocess.Popen([
        find_browser(), "--headless=new", "--no-sandbox",
        "--user-data-dir=" + profile, "--use-angle=swiftshader",
        "--enable-unsafe-swiftshader", "--enable-logging=stderr",
        "--autoplay-policy=no-user-gesture-required",
        "http://127.0.0.1:%d/index.html" % server.server_port,
    ], stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True, errors="replace")
    timer = threading.Timer(TIMEOUT, browser.terminate)
    timer.start()

    result = None
    for line in browser.stderr:
        message = re.search(r'CONSOLE.*?\] "(.*)", source: ', line)
        if not message:
            continue
        print(message[1], flush=True)
        result = re.fullmatch(r"(\d+) passed, (\d+) failed, .*", message[1])
        if result:
            break

    timer.cancel()
    browser.terminate()
    browser.wait()
    shutil.rmtree(profile, ignore_errors=True)
    if not result:
        sys.exit("the tests did not finish")
    sys.exit(0 if int(result[1]) > 0 and int(result[2]) == 0 else 1)


main()
