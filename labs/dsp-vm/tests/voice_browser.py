"""Run the optional CMake voice_bench target in Chromium, without an audio device."""
import sys
from pathlib import Path

from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]


def run(browser, mode):
    directory = root / ("build-wasm-" + mode)
    files = {"voice_bench.js": "text/javascript", "voice_bench.wasm": "application/wasm"}

    def serve(route):
        name = route.request.url.rsplit("/", 1)[-1]
        if not name:
            route.fulfill(content_type="text/html", body='<script src="voice_bench.js"></script>')
        elif name in files:
            route.fulfill(path=directory / name, content_type=files[name])
        else:
            route.fulfill(status=404)

    page = browser.new_page()
    errors = []
    page.on("pageerror", lambda exc: errors.append(str(exc)))
    page.on("console", lambda msg: print(msg.text, flush=True))
    page.route("http://localhost/**", serve)
    with page.expect_console_message(
        predicate=lambda m: m.text.startswith(("PASS:", "ERROR:")), timeout=60000
    ) as result:
        page.goto("http://localhost/")
    if errors or not result.value.text.startswith("PASS:"):
        raise RuntimeError(mode, result.value.text, errors)
    page.close()


with sync_playwright() as pw:
    browser = pw.chromium.launch()
    print("Chromium", browser.version, flush=True)
    for mode in sys.argv[1:] or ["FIXED16", "FLOAT32"]:
        run(browser, mode)
    browser.close()
