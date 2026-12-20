"""Static trace in the existing USB lab. Use the container IP, disable all I/O."""

import json
from pathlib import Path
import sys
import urllib.request
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]
url = sys.argv[1].rstrip("/") + "/"
opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
for resource in ["", "app.js", "style.css"]:
    with opener.open(url + resource, timeout=5) as response:
        assert (
            response.read() == (root / "web" / (resource or "index.html")).read_bytes()
        ), resource

trace = json.loads((root / "r45/results/summary.json").read_text())
actual = [r for t in trace if t["source"] == "live" for r in t["trials"]]
available = len(actual) == 2 and all(r["latency_us"] for r in actual)
with sync_playwright() as pw:
    browser = pw.chromium.launch(
        args=["--mute-audio", "--disable-audio-output", "--no-proxy-server"]
    )
    page = browser.new_page(viewport={"width": 1280, "height": 920})
    page.set_default_timeout(4000)
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))

    def require_static(route):
        req = route.request
        if req.method != "GET" or not req.url.startswith(url) or "/api" in req.url:
            errors.append(req.url[:96])
            return route.abort()
        route.continue_()

    page.route("**/*", require_static)
    page.add_init_script("""
        for(const k of ['serial','requestMIDIAccess','mediaDevices','usb'])
           Object.defineProperty(navigator,k,{value:undefined});
        window.AudioContext = class {constructor() {throw Error("Audio requested")}};
    """)
    get = page.locator
    page.goto(url + "#timing", wait_until="networkidle")
    get("#timing-view").wait_for()
    assert get(".brand").get_attribute("href") == "/minimidi"
    assert not get("#connect").is_visible()
    assert get("#r45-live").is_enabled() == available
    assert get("#r45-cards article").count() == 2
    assert get("#r45-cards .lit").count() == 2
    if available:
        assert get("#r45-live").get_attribute("aria-pressed") == "true"
        assert "APC key packet at C" in get("#r45-start").inner_text()
        assert get("#r45-notes button").count() == max(
            len(row["latency_us"]) for row in actual
        )
    get("#r45-scheduled").click()
    assert "17,000 LED messages" in get("#r45-cards").inner_text()
    assert get("#r45-notes button").count() == 8
    for i, button in enumerate(get("#r45-notes button").all()):
        button.click()
        for j, bar in enumerate(get("#r45-bars strong").all()):
            us = trace[j]["trials"][0]["latency_us"][i]
            assert bar.inner_text() == f"{us/1000:.3f} ms"
    get(".r45-method summary").click()
    assert "key travel" in get(".r45-method").inner_text()
    if available:
        get("#r45-live").click()
    for width in [
        1440,
        1280,
        1231,
        1111,
        1024,
        950,
        900,
        820,
        801,
        750,
        640,
        520,
        390,
        320,
    ]:
        page.set_viewport_size({"width": width, "height": 920})
        if width in (1280, 390):
            page.screenshot(
                path=str(root / f"build/r45/page-{width}.png"), full_page=True
            )
        if not page.evaluate("""() => {
          const nav = document.querySelector("nav").getBoundingClientRect();
          return document.documentElement.scrollWidth <= innerWidth && nav.right <= innerWidth
            && [...document.querySelectorAll('nav button')].every(b => b.scrollWidth<=b.clientWidth+1);
        }"""):
            errors.append(width)
    get("[data-page=weact]").click()
    assert get("#weact-view").is_visible() and not get("#timing-view").is_visible()
    get("[data-page=timing]").click()
    assert page.url == url + "#timing" and get("#timing-view").is_visible()
    browser.close()
    assert not errors, errors
print(
    "Live page matches disk. Controls, timing, navigation and 14 widths passed. Player data:",
    available,
)
