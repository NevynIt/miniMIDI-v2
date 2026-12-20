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
    page.goto(url + "#concert", wait_until="networkidle")

    def get(selector):
        return page.locator(selector)

    assert (
        get(".brand").get_attribute("href") == "/minimidi"
        and get(".brand svg").count() == 1
    )
    assert get("#concert-view").is_visible() and not get("#connect").is_visible()
    assert get("#r29-count").inner_text() == "314"
    for width in [1366, 1024, 812, 768, 390, 375, 320]:
        page.set_viewport_size({"width": width, "height": 920})
        assert page.evaluate("document.documentElement.scrollWidth") <= width
        assert get("#r29-pads .lit").count() == 1
        assert get("#r29-peaks").bounding_box()["width"] >= 240
        print("fits", width)
    for tick, fx, count, pad in [
        (91, "darker", 98, 5),
        (300, "darker", 314, 5),
        (703, "darker", 735, 7),
        (711, "restored", 745, 0),
    ]:
        get(f'[data-tick="{tick}"]').click()
        assert fx in get("#r29-fx").inner_text()
        assert get("#r29-count").inner_text() == str(count)
        assert str(pad) in get("#r29-led").inner_text()
        if tick == 703:
            assert "Rejoined" in get("#r29-mode").inner_text()
        print("tick", tick, count, fx, pad)
    get("#r29-position").press("End")
    assert (
        get("#r29-count").inner_text() == "1,246" and not get("#r29-pads .lit").count()
    )
    get("#r29-play").click()
    page.wait_for_function("document.querySelector('#r29-position').valueAsNumber > 5")
    get("#r29-play").click()
    paused = get("#r29-position").input_value()
    page.wait_for_timeout(120)
    assert paused == get("#r29-position").input_value() and 0 < int(paused) < 1200
    get(".r29-notes summary").click()
    assert get(".r29-notes p").first.is_visible()
    get('[data-page="designer"]').click()
    assert (
        get("#designer").is_visible()
        and get("#connect").is_visible()
        and "#" not in page.url
    )
    get('[data-page="concert"]').click()
    assert get("#concert-view").is_visible() and page.url.endswith("#concert")
    assert not errors, errors
    print("static only, replay, pause, End, details, profile and deep link passed")
    browser.close()
