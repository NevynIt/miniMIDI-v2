"""Silent Chromium tests of the live page and downloaded workbench."""

from pathlib import Path
import json
import socket
import sys
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]
src = root / "r72/results"
out = root / "build/r72"
url = "http://" + socket.gethostbyname(socket.gethostname()) + ":8104/"
archive = (src / "rotations.tar.xz").read_bytes()
metrics = json.loads((src / "measurements.json").read_bytes())
files = [
    (1200, url),
    (320, url),
    (390, (root / "build/Switchback.html").as_uri()),
]
if sys.argv[1:] == ["--preview"]:
    files = [(w, (out / "preview/Switchback.html").as_uri()) for w, _ in files]


def ready(page):
    page.wait_for_function(
        """() => document.querySelector('#rot-lines').dataset.shot
        === document.querySelector('#rot-shot').value""",
        timeout=2500,
    )
    assert page.locator("#rot-lines path").count() >= 14


with sync_playwright() as pw:
    chrome = pw.chromium.launch(
        args=["--no-sandbox", "--mute-audio", "--no-proxy-server"]
    )
    for width, path in files:
        page = chrome.new_page(
            viewport=dict(width=width, height=950), accept_downloads=True
        )
        page.set_default_timeout(4000)
        errors = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        if path == url:
            page.route(
                url + "app.js",
                lambda r: r.fulfill(body="/* old */", content_type="text/javascript"),
            )
            page.route(
                url + "style.css",
                lambda r: r.fulfill(body="/* old */", content_type="text/css"),
            )
        page.goto(path)
        page.evaluate("document.fonts.ready")
        page.click(".r72-link")
        page.wait_for_url(path + "#r72")
        ready(page)
        assert not errors, errors
        assert page.evaluate("document.body.scrollWidth <= innerWidth")
        assert page.locator(".brand").get_attribute("href") == (
            "/minimidi" if path == url else "https://ai.dweomyr.it/minimidi"
        )
        assert "Inconclusive" in page.inner_text("#rot-read")
        page.locator("#r72").screenshot(path=str(out / f"rot-{width}.png"))
        tests = page.locator("#rot-test option").evaluate_all("oo=>oo.map(o=>o.value)")
        assert len(tests) == 18
        for pair in ("AB", "BA", "AC", "CA", "BC", "CB"):
            page.click(f'[data-pair="{pair}"]')
            ready(page)
            observer = next(b for b in "ABC" if b not in pair)
            assert page.inner_text("#rot-observer").startswith(observer + " watches")
            for mode in tests if width > 500 else ["missed", "exact", "g16"]:
                page.select_option("#rot-test", mode)
                ready(page)
                assert (
                    page.eval_on_selector(
                        "#rot-shot", "s=>s.value.split('/')[1].slice(2,4)"
                    )
                    == observer + pair[0]
                )
                if mode == "missed":
                    assert "32 of 3071" in page.inner_text("#rot-local")
                if mode == "exact":
                    assert "0 of 3071" in page.inner_text("#rot-local")
                if mode == "g16":
                    assert page.locator("#rot-event option").count() == 23
                    page.select_option("#rot-event", index=1)
                    assert "bit 0." in page.inner_text("#rot-detail")
                    assert pair[1] + " → " + pair[
                        0
                    ] + " · Level gap" in page.inner_text("#rot-read")
        page.click('[data-rot="g0"]')
        ready(page)
        assert "Level overlap" in page.inner_text("#rot-read")
        page.click('[data-span="2500"]')
        page.locator("#rot-pan").press("End")
        assert "31999" in page.inner_text("#rot-end")
        page.click("#rot-home")
        assert "31999" not in page.inner_text("#rot-end")
        cells = page.locator("#rot-summary button")
        assert cells.count() == 36
        for i in range(36) if width > 500 else (1, 3):
            cells.nth(i).click()
            ready(page)
            pair = list(("AB", "BA", "AC", "CA", "BC", "CB"))[i // 6]
            mode = ("g0", "g8", "g16", "g32", "invert", "toggle")[i % 6]
            expected = metrics["directions"][mode][pair]
            assert page.input_value("#rot-shot") == expected["record"]
            assert "bit " + str(expected["bit"]) + "." in page.inner_text("#rot-detail")
            read = page.inner_text("#rot-read")
            if expected["minimum_ns"] is None:
                assert "Inconclusive" in read
            else:
                assert f'{abs(expected["minimum_ns"]):.1f} ns' in read
        if width > 500:
            page.click('[data-pair="CA"]')
            page.select_option("#rot-test", "aligned")
            ready(page)
            page.select_option("#rot-shot", "base-sync-reverse/71BC09aligned")
            ready(page)
            assert "disagrees" in page.inner_text("#rot-local")
            page.click("#rot-old")
            ready(page)
            assert "bit 128 · neither enabled" in page.inner_text("#rot-read")
            page.click("#rot-new")
            ready(page)
            assert "bit 128 · A enabled" in page.inner_text("#rot-read")
            assert "disagrees" not in page.inner_text("#rot-local")
            for key, fmt in [("capture", "xz"), ("save", "json")]:
                with page.expect_download() as save:
                    page.click("#rot-" + key)
                actual = save.value.path().read_bytes()
                assert (
                    actual == archive if fmt == "xz" else json.loads(actual) == metrics
                )
        assert not errors, errors
        print("OK", width, path)
        page.close()
    chrome.close()
