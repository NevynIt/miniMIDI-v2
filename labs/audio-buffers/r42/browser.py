"""Silent live and offline replay checks. No probe imports."""

import json
from pathlib import Path
import socket
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]
src = root / "r42/results"
out = root / "build/r42"
host = "http://" + socket.gethostbyname(socket.gethostname()) + ":8104/"
records = json.loads((src / "references.json").read_text())
records["R42"] = json.loads((src / "times.json").read_text())
control = json.loads((src / "control.json").read_text())
with sync_playwright() as pw:
    chrome = pw.chromium.launch(
        args=["--no-sandbox", "--mute-audio", "--no-proxy-server"]
    )
    for width, url in [
        (1280, host),
        (500, host),
        (320, host),
        (390, (root / "build/Switchback.html").as_uri()),
    ]:
        page = chrome.new_page(
            viewport=dict(width=width, height=960), accept_downloads=True
        )
        page.set_default_timeout(4000)
        errors = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        if url == host:
            for name in ("app.js", "style.css"):
                page.route(host + name, lambda r: r.fulfill(body="/* stale */"))
        page.goto(url)
        page.evaluate("document.fonts.ready")
        page.click(".r42-link")
        page.wait_for_url(url + "#r42")
        assert not errors, errors
        assert page.evaluate("document.body.scrollWidth <= innerWidth"), width
        assert page.eval_on_selector(
            "#r42 .rot-table", "e => e.scrollWidth<=e.clientWidth"
        ), width
        assert page.locator("#up-timeline path").count() == 2
        page.locator("#r42").screenshot(path=str(out / f"view-{width}.png"))
        for key, d in records.items():
            page.click(f'[data-link="{key}"]')
            assert page.inner_text("#up-total") == f"{sum(d['sendMs'])/1000:.3f} s"
            for i in [0, 197, 198, 240, 352, 355]:
                page.click(f'#up-jumps [data-i="{i}"]')
                text = page.inner_text("#up-inspect")
                assert text.startswith("Sector " + str(i) + " ·")
                assert f"{d['sectorMs'][i]:.2f} ms" in text
        page.locator("#up-sector").press("Home")
        assert "Sector 0 ·" in page.inner_text("#up-inspect")
        page.locator("#up-sector").press("ArrowRight")
        assert "Sector 1 ·" in page.inner_text("#up-inspect")
        for n, term in enumerate(
            ("MISSING", "FRAME", "CRC", "CUT", "VERIFIED DUP", "DUP")
        ):
            page.locator("#up-faults button").nth(n).click()
            assert term in page.inner_text("#up-attempts")
            assert page.locator("#up-attempts div").count() == (4 if n == 5 else 3)
        page.click("#r42 summary")
        assert "604f4e8d" in page.inner_text("#r42 details")
        with page.expect_download() as save:
            page.click("#up-download")
        assert json.loads(save.value.path().read_bytes()) == dict(
            records=records, control=control
        )
        page.click('[data-take="perframe"]')
        assert page.inner_text("#gate-read")
        page.click('[data-observer="B"]')
        page.click('[data-ticks="-6"]')
        assert "overlap" in page.inner_text("#scope-label")
        page.click('[data-rot="g0"]')
        assert "Level overlap" in page.inner_text("#rot-read")
        assert not errors, errors
        if url == host:
            page.route(host + "minimidi", lambda r: r.fulfill(body="Labs"))
            if width == 1280:
                page.locator(".brand svg").click()
            else:
                page.locator(".brand").press("Enter")
            page.wait_for_url(host + "minimidi")
        page.close()
        print("OK", width, url)
    chrome.close()
