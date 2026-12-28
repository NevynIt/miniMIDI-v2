"""Export, discard the browser context and reopen only the two personal files."""
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from threading import Thread
from playwright.sync_api import sync_playwright

with ThreadingHTTPServer(("127.0.0.1", 0), SimpleHTTPRequestHandler) as server:
    Thread(target=server.serve_forever, daemon=True).start()
    try:
        with sync_playwright() as pw:
            browser = pw.chromium.launch()
            url = f"http://127.0.0.1:{server.server_port}/web/examples/"
            page = browser.new_page()
            page.goto(url)
            files = page.evaluate("""async () => {
                const f = await import('../files.mjs')
                const profiles = await f.standardLibrary()
                const oled = profiles.find(p => p.id === 'oled')
                oled.revision++
                oled.ports[0].address.fixed = 61
                const design = await f.readDesign(await (await fetch('design.yaml')).blob())
                return [Array.from(new Uint8Array(await (await f.writeLibrary(profiles)).arrayBuffer())),
                        await (await f.writeDesign(design)).text()]
            }""")
            page.close()
            page = browser.new_page()
            requests = []
            page.on("request", lambda r: requests.append(r.url))
            page.goto(url)
            assert page.evaluate("""async ([zip, yaml]) => {
                const f = await import('../files.mjs')
                const {inspect} = await import('../model/index.mjs')
                const active = await f.readLibrary(new File([new Uint8Array(zip)], 'mine.zip'))
                const draft = await f.readDesign(new File([yaml], 'draft.yaml'))
                const {warnings, resolved} = inspect(draft, active)
                return active.length === 22 && resolved.get('screen').ports[0].address.fixed === 61
                    && warnings[0].saved === 1 && warnings[0].current === 2
            }""", files)
            assert not any("standard.zip" in r for r in requests)
            print(browser.version, "fresh library and design passed")
            browser.close()
    finally:
        server.shutdown()
