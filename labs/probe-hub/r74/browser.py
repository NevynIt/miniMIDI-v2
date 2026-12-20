"""Load every browser response from files. No server, hardware path or live observations."""

import re
from pathlib import Path
from urllib.parse import urlsplit
from playwright.sync_api import sync_playwright

LAB = Path(__file__).resolve().parents[1]
OUT = LAB / "build/r74"
OUT.mkdir(exist_ok=True, parents=True)
WEB = LAB / "web"


def check(browser, width, prefix):
    page = browser.new_page(viewport=dict(width=width, height=1000), service_workers="block")
    page.set_default_timeout(4500)
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.on("websocket", lambda ws: errors.append("Unexpected socket"))
    origin = "https://offline.invalid"

    def local(route):
        url = urlsplit(route.request.url)
        path = url.path
        if path == "/minimidi":
            return route.fulfill(body="Fake Labs index", content_type="text/html")
        if url.netloc != "offline.invalid" or not path.startswith(prefix):
            errors.append(path)
            return route.abort()
        name = path[len(prefix) :] or "index.html"
        if name == "observations.json":
            return route.fulfill(status=404, body="")
        if name == "soak.json":
            return route.fulfill(path=LAB / "docs/results/soak.json")
        if name not in (
            "simulator.html",
            "view.js",
            "probe.js",
            "probe.wasm",
            "style.css",
            "index.html",
            "bench.css",
            "bench.js",
        ):
            errors.append(name)
            return route.abort()
        return route.fulfill(path=WEB / name)

    page.route("**/*", local)
    page.goto(origin + prefix)
    page.locator('.intro a[href="./simulator.html?four"]').click()
    loc = lambda selector: page.locator("#r74").locator(selector)

    def click(selector):
        loc(selector).click()

    def fits():
        assert page.evaluate("document.documentElement.scrollWidth <= innerWidth"), (
            width,
            page.url,
        )

    loc("#ports .port").first.wait_for()
    fits()
    assert loc(".port").count() == 4
    assert "SWD released" in loc("#active").inner_text()
    assert loc("#matrix tr").count() == 4
    page.screenshot(path=OUT / f"ports-{width}.png", full_page=True)
    click("#back")
    assert "mirrored" in loc("#caption").inner_text()
    assert "MIRRORED" in loc("#map").text_content()
    assert "MIRRORED" in loc("#printBack").text_content()
    assert "BOOT" in loc("#printFront").text_content()
    click("#face")
    click("#run60")
    assert all("TX 691200 · RX 691200" in s for s in loc(".count").all_inner_texts())
    click('[aria-label="Select P2"]')
    click("#enqueue")
    assert "1 queued" in loc("#queue").inner_text()
    click('[aria-label="Select P1"]')
    assert "Busy" in loc("#event").inner_text() and "P2" in loc("#active").inner_text()
    click('[aria-label="Inspect P2"]')
    assert loc("#peer").input_value() == "3"
    click("#swap")
    assert "SWD released" in loc("#active").inner_text() and "1 stale" in loc("#queue").inner_text()
    assert "YD C" in loc(".port").nth(1).inner_text()
    click('[aria-label="Select P2"]')
    click("#stale")
    assert "refused" in loc("#event").inner_text()
    assert all("Writes 0" in s for s in loc(".count small").all_inner_texts())
    click("#enqueue")
    click("#apply")
    assert "Writes 1" in loc(".count").nth(1).inner_text()
    click("#release")
    assert "SWD released" in loc("#active").inner_text()
    click('[aria-label="Inspect P4"]')
    assert loc('[aria-label="UART only P4"]').is_disabled()
    assert loc("#pins").inner_text().count("Open") == 2
    click("#short")
    assert "0 bytes lost" in loc("#event").inner_text()
    click("#long")
    assert "Lost 0 " not in loc(".count small").nth(3).inner_text()
    click("#swap")
    click('[aria-label="Select P4"]')
    click("#enqueue")
    click("#force")
    click("#loss")
    assert all("UART off" in s for s in loc(".count").all_inner_texts())
    click("#loss")
    assert "SWD released" in loc("#active").inner_text()
    fits()
    with page.expect_download() as grab:
        click("#csv")
    assert grab.value.path().read_bytes() == (LAB / "r74/connectors.csv").read_bytes()
    if width > 1000:
        page.pdf(
            path=OUT / "connectors.pdf",
            format="A4",
            print_background=True,
            margin={k: "12mm" for k in ("left", "right", "top", "bottom")},
        )
        pdf = (OUT / "connectors.pdf").read_bytes()
        assert len(re.findall(rb"/Type /Page\b", pdf)) == 1
        page.emulate_media(media="print")
        page.set_viewport_size(dict(width=700, height=970))
        page.screenshot(path=OUT / "print.png", full_page=True)
        page.emulate_media(media="screen")
        page.set_viewport_size(dict(width=width, height=1000))
    loc(".brand").focus()
    page.keyboard.press("Enter")
    page.wait_for_url(origin + "/minimidi")
    page.goto(origin + prefix + "simulator.html")
    page.get_by_text("WASM ready").wait_for()
    assert page.locator(".slot").count() == 3
    fits()
    assert not errors, errors
    page.close()
    print("Offline simulator, connector, CSV, swap, stale, release, legacy page OK", prefix, width)


with sync_playwright() as pw:
    with pw.chromium.launch(args=["--no-sandbox"]) as browser:
        for width, prefix in [
            (1350, "/minimidi/probe-hub/"),
            (375, "/"),
            (900, "/minimidi/probe-hub/"),
            (320, "/"),
        ]:
            check(browser, width, prefix)
