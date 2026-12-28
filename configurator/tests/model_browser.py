"""Load static modules through a loopback-only server without a UI."""
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from threading import Thread
from playwright.sync_api import sync_playwright

with ThreadingHTTPServer(("127.0.0.1", 0), SimpleHTTPRequestHandler) as server:
    Thread(target=server.serve_forever, daemon=True).start()
    try:
        with sync_playwright() as pw:
            browser = pw.chromium.launch()
            page = browser.new_page()
            page.goto(f"http://127.0.0.1:{server.server_port}/web/examples/")
            assert page.evaluate("""async () => {
                const {example} = await import('./index.mjs')
                const {read, write, inspect} = await import('../model/index.mjs')
                const {design, profiles} = await example()
                profiles[1].ports[0].address.fixed = 61
                const result = inspect(read(write(design)), profiles.map(p => read(write(p))))
                return result.incomplete && result.resolved.get('screen').ports[0].address.fixed === 61
            }""")
            browser.close()
            print("Chromium example edit and reload passed")
    finally:
        server.shutdown()
