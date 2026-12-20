"""Check the running workbench through its container address. Never operate a board."""

from pathlib import Path
import sys
import urllib.request
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]
url = sys.argv[1].rstrip("/") + "/"
opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
for resource in ["", "app.js", "style.css"]:
    with opener.open(url + resource, timeout=4) as response:
        assert (
            response.read() == (root / "web" / (resource or "index.html")).read_bytes()
        )
with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--mute-audio"])
    page = browser.new_page()
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))

    def require_static(route):
        req = route.request
        if req.method != "GET" or not req.url.startswith(url) or "/api" in req.url:
            errors.append(req.url)
            route.abort()
        else:
            route.continue_()

    page.route("**/*", require_static)
    page.goto(url + "#roles", wait_until="networkidle")
    get = page.locator
    assert get(".brand").get_attribute("href") == "/minimidi"
    assert get(".brand svg").count() == 1
    assert get("#roles-view").is_visible() and not get("#connect").is_visible()
    assert get("#r50-mode").inner_text() == "Tested on USB"
    capture = root / "build/r50"
    capture.mkdir(exist_ok=True, parents=True)
    for width in [1366, 1024, 930, 812, 801, 768, 655, 530, 440, 390, 375, 366, 320]:
        page.set_viewport_size({"width": width, "height": 920})
        for boot in ["ram", "normal", "fault"]:
            get("#r50-boot").select_option(boot)
            for high in [16, 0, 8]:
                get(f'[data-high="{high}"]').click()
                expected = (
                    0
                    if boot == "fault" or high == 8
                    else 1 if high == 16 else 2 if boot == "normal" else 0
                )
                assert int(get("#r50-map").get_attribute("data-mode")) == expected
                assert (
                    get("#r50-native").inner_text()
                    == ["BOOTSEL", "Device", "Host"][expected]
                )
                assert get("#r50-pio").inner_text() == (
                    "Host" if expected == 1 else "Parked"
                )
                assert (
                    page.evaluate("document.documentElement.scrollWidth") <= width
                ), width
                assert page.evaluate(
                    "[...document.querySelectorAll('nav button')].every(b=>b.scrollWidth <= b.clientWidth+1)"
                ), width
                if width in (1366, 390) and boot == "ram" and high == 16:
                    page.screenshot(
                        path=str(capture / f"roles-{width}.png"), full_page=True
                    )
    for button in get(".r50-detail summary").all():
        button.click()
    assert get(".r50-detail ol").is_visible()
    assert page.evaluate("document.documentElement.scrollWidth") <= 320
    for target in ["concert", "roles", "designer", "roles"]:
        get(f'[data-page="{target}"]').click()
        assert page.url == url + ("#" + target if target != "designer" else "")
        assert get("#roles-view").is_visible() == (target == "roles")
    assert not errors, errors
    browser.close()
    print(
        "R50 live page passed. Nine selector scenarios, 13 widths, static requests only."
    )
