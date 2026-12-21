"""Check the read-only lab view on the static origin and a simulated lab path."""

from pathlib import Path
import sys
import zipfile
from urllib.parse import urlsplit

from playwright.sync_api import sync_playwright

LAB = Path(__file__).resolve().parents[1]
OUT = LAB / "build/r38"
ORIGIN = sys.argv[1].rstrip("/") if len(sys.argv) > 1 else "http://127.0.0.1:8113"
PREFIX = "/minimidi/probe-hub/"


def test(browser, width, prefix):
    page = browser.new_page(viewport=dict(width=width, height=950))
    page.set_default_timeout(5000)
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.on("websocket", lambda ws: errors.append("unexpected socket"))

    def static(route):
        path = urlsplit(route.request.url).path
        if path == "/minimidi":
            return route.fulfill(body="Test index", content_type="text/html")
        if path.endswith("/observations.json"):
            return route.fulfill(status=404, body="")
        if not path.startswith(prefix) or path[len(prefix) :] not in (
            "",
            "bench.js",
            "bench.css",
            "soak.json",
        ):
            errors.append(path)
            return route.abort()
        return route.continue_(url=ORIGIN + "/" + path[len(prefix) :])

    page.route("**/*", static)
    page.goto(ORIGIN + prefix + "#r38")
    loc = page.locator
    loc("#r38Wave circle").first.wait_for()
    assert loc("#pair").is_hidden() and loc("#benchView").is_hidden()
    assert "A + B enabled" in loc("#r38Mark").inner_text()
    assert "A = 0, B = 1" in loc("#r38Now").inner_text()
    assert "304 shared bits · 181 opposed" in loc("#r38Mode").inner_text()
    assert "48.828 ns" in loc("#r38Resolution").inner_text()
    assert loc("#r38Edges option").count() == 204
    page.screenshot(path=OUT / f"view-{width}.png", full_page=True)
    assert page.evaluate("document.documentElement.scrollWidth <= innerWidth"), width
    for mode, number in zip(
        ("base", "pulse", "guard", "starve", "late", "lockout", "halt", "missed"),
        (11008, 0, 0, 0, 2435, 0, 0, 304),
    ):
        loc('[data-run="' + mode + '"]').click()
        assert loc("#r38Mode").inner_text().startswith(f"{number} shared bits")
    loc("#r38Worst").click()
    assert "20.345 ns" in loc("#r38Resolution").inner_text()
    assert "36.621 ns" in loc("#r38Resolution").inner_text()
    loc("#r38Wrap").click()
    assert "C → B" in loc("#r38Resolution").inner_text()
    assert "255" in loc("#r38Wave").text_content()
    loc("#r38Back").click()
    assert "32767" in loc("#r38Index").inner_text()
    loc("#r38Forward").click()
    loc("#r38Edges").select_option(value="256")
    assert loc("#r38Back").is_disabled()
    loc("#r38Frame").select_option(value="43")
    loc("#r38Channel").select_option(value="15")
    loc("#r38Position").press("End")
    assert loc("#r38Forward").is_disabled()
    with page.expect_download() as grab:
        loc("#r38Download").click()
    with zipfile.ZipFile(grab.value.path()) as z:
        assert len(z.namelist()) == 5
        for name in z.namelist():
            assert z.read(name) == (LAB / "r38/results" / name).read_bytes()
    for path in ("results", "bench", "r38"):
        loc('nav [href="#' + path + '"]').click()
        assert loc('nav [href="#' + path + '"]').get_attribute("aria-current") == "page"
        assert page.evaluate("document.documentElement.scrollWidth <= innerWidth"), (width, path)
    loc(".brand").focus()
    page.keyboard.press("Enter")
    page.wait_for_url(ORIGIN + "/minimidi")
    assert not errors, errors
    page.close()
    print("Saved replay, edge controls, evidence, navigation passed", prefix, width)


with sync_playwright() as pw:
    with pw.chromium.launch(args=["--no-sandbox"]) as browser:
        for width, prefix in [(1320, "/"), (360, PREFIX), (900, PREFIX)]:
            test(browser, width, prefix)
