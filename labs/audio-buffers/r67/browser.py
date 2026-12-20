"""Public service and single-file replay. Silent and read-only."""

import json
from pathlib import Path
import socket
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]
src = root / "r67/results"
out = root / "build/r67"
url = "http://" + socket.gethostbyname(socket.gethostname()) + ":8104/"
with sync_playwright() as pw:
    chrome = pw.chromium.launch(
        args=["--no-sandbox", "--mute-audio", "--no-proxy-server"]
    )
    for width, path in [
        (1190, url),
        (360, url),
        (390, (root / "build/Switchback.html").as_uri()),
    ]:
        page = chrome.new_page(
            viewport={"width": width, "height": 920}, accept_downloads=True
        )
        errors = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.goto(path)
        page.evaluate("document.fonts.ready")
        page.click(".r67-link")
        page.wait_for_url(path + "#r67")
        assert page.get_attribute(".brand", "href") == (
            "https://ai.dweomyr.it/minimidi"
            if path.startswith("file:")
            else "/minimidi"
        )
        assert not errors, errors
        assert page.locator("#gate-take option").count() == 26
        assert page.evaluate("document.body.scrollWidth <= innerWidth")
        page.locator("#r67").screenshot(path=str(out / f"gate-{width}.png"))
        for key in ["interval", "missed", "perframe", "recover"]:
            page.click(f'[data-take="{key}"]')
            read = page.inner_text("#gate-read")
            assert "A sends 0" in read and ("B sends 1" in read) == (
                key in ("interval", "missed")
            ), read
        page.locator("#gate-frame").press("ArrowLeft")
        assert "B sends 1" in page.inner_text("#gate-read")
        page.select_option("#gate-take", "lost")
        assert "released" in page.inner_text("#gate-read")
        page.locator("#gate-bit").press("ArrowRight")
        assert "bit 134" in page.inner_text("#gate-pos")
        for key in page.locator("#gate-take option").evaluate_all(
            "oo=>oo.map(o=>o.value)"
        ):
            page.select_option("#gate-take", key)
            assert "bit 133" in page.inner_text("#gate-pos") or key == "lost"
        for key, file in [("download", "captures.tar.xz"), ("results", "summary.json")]:
            with page.expect_download() as save:
                page.click("#gate-" + key)
            actual = save.value.path().read_bytes()
            ref = (src / file).read_bytes()
            assert (
                actual == ref
                if key == "download"
                else json.loads(actual) == json.loads(ref)
            )
        # Exercise the top-left mark. The container service serves only
        # lab assets, so intercept the parent index at the proxy boundary.
        if path == url:
            page.route(
                url + "minimidi",
                lambda r: r.fulfill(body="index", content_type="text/html"),
            )
            if width > 500:
                page.locator(".brand svg").click()
            else:
                page.locator(".brand").press("Enter")
            page.wait_for_url(url + "minimidi", timeout=3500)
        assert not errors, errors
        print(width, path, "replay + downloads OK")
        page.close()
    chrome.close()
