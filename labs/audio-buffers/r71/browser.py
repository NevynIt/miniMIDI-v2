"""Silent checks for the published view, including the single-file build."""

import json
from pathlib import Path
import socket
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]
url = "http://" + socket.gethostbyname(socket.gethostname()) + ":8104/"
with sync_playwright() as pw:
    chrome = pw.chromium.launch(
        args=["--no-sandbox", "--mute-audio", "--no-proxy-server"]
    )
    for width, path in [
        (1180, url),
        (320, url),
        (390, (root / "build/Switchback.html").as_uri()),
    ]:
        page = chrome.new_page(
            viewport=dict(width=width, height=940), accept_downloads=True
        )
        errors = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.goto(path)
        page.evaluate("document.fonts.ready")
        page.click(".r71-link")
        page.wait_for_url(path + "#r71")
        assert not errors, errors
        assert page.evaluate("document.body.scrollWidth <= innerWidth")
        assert "synthetic" in page.inner_text("#r71").lower()
        assert "304" in page.inner_text("#scope-archive")
        page.locator("#r71").screenshot(path=str(root / f"build/r71/view-{width}.png"))
        for b in "CBA":
            page.click(f'[data-observer="{b}"]')
            assert b + " · GP" not in page.inner_text("#scope-pins")
            for n, term in [
                ("4", "gap"),
                ("-6", "overlap"),
                ("1", "Inconclusive"),
                ("0", "Inconclusive"),
            ]:
                page.click(f'[data-ticks="{n}"]')
                assert term in page.inner_text("#scope-label")
                assert "Observer " + b in page.inner_text("#scope-text")
                assert page.locator("#scope-lines path").count() == 54
        with page.expect_download() as save:
            page.click("#scope-save")
        assert json.loads(save.value.path().read_bytes()) == json.loads(
            (root / "r71/results/offline.json").read_bytes()
        )
        assert not errors, errors
        page.close()
        print("OK", width, path)
    chrome.close()
