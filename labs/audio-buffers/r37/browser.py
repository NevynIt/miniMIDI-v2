"""Silent checks on the live service and offline bundle. No audio devices."""

from pathlib import Path
import socket
from playwright.sync_api import sync_playwright
import replay

build = replay.HERE.parent / "build"
url = "http://" + socket.gethostbyname(socket.gethostname()) + ":8104/"
with sync_playwright() as pw:
    browser = pw.chromium.launch(
        args=["--no-sandbox", "--mute-audio", "--no-proxy-server"]
    )
    for width, src in [
        (1200, url),
        (360, url),
        (390, (build / "Switchback.html").as_uri()),
    ]:
        page = browser.new_page(
            viewport={"width": width, "height": 920}, accept_downloads=True
        )
        errors = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.on(
            "console",
            lambda msg: print(msg.text[:240]) if msg.type == "error" else None,
        )
        page.goto(src)
        page.evaluate("document.fonts.ready")
        page.wait_for_selector("#play:enabled", timeout=6000)
        page.wait_for_selector("#lane-data:enabled", timeout=6000)
        assert page.inner_text("#wet").startswith("4 ms")
        assert page.evaluate("document.body.scrollWidth <= innerWidth")
        page.click(".r37-link")
        page.wait_for_url(src + "#r37")
        assert page.locator("#lane-grid [data-board=out]").count() == 4
        page.locator("#r37").screenshot(path=str(build / f"r37/lane-{width}.png"))
        page.locator("#lane-grid button").nth(3).click()
        assert "0 PCM" in page.inner_text("#lane-word")
        for slot, needle in [
            (1610, "reject"),
            (1620, "twelve"),
            (1632, "fresh"),
            (2197, "D4"),
            (5555, "D3"),
            (5777, "decayed"),
        ]:
            page.click(f'[data-k="{slot}"]')
            assert needle in page.inner_text("#lane-story")
        assert page.inner_text("#lane-map") == "Map 7 · CH 0 → C"
        page.locator("#lane-slot").press("ArrowLeft")
        assert page.inner_text("#lane-map") == "Map 6 · CH 0 → B"
        page.locator("#lane-frame").press("End")
        assert "frame 31" in page.inner_text("#lane-word")
        for btn, want in [
            ("data", replay.reference()),
            ("trace", (replay.DATA / "trace.csv.gz").read_bytes()),
        ]:
            with page.expect_download() as save:
                page.click("#lane-" + btn)
            assert save.value.path().read_bytes() == want, btn
        page.locator("#r37 a").click()
        assert page.get_by_role("link", name="miniMIDI Labs index").get_attribute(
            "href"
        ) == ("/minimidi" if src == url else "https://ai.dweomyr.it/minimidi")
        if src == url:
            page.route("**/minimidi", lambda r: r.fulfill(body="Labs"))
            if width > 500:
                page.locator(".brand").press("Enter")
            else:
                page.locator(".brand svg").click()
            page.wait_for_url(url + "minimidi")
        assert not errors, errors
        print("OK", width, src)
        page.close()
    browser.close()
