"""Run against the local, read-only workbench after build-web.sh."""

from pathlib import Path
import socket
from playwright.sync_api import sync_playwright

BUILD = Path(__file__).resolve().parents[1] / "build"
url = "http://" + socket.gethostbyname(socket.gethostname()) + ":8104/"

with sync_playwright() as pw:
    browser = pw.chromium.launch(
        args=["--no-sandbox", "--mute-audio", "--no-proxy-server"]
    )
    # A returning visitor can still have the pre-R67 scripts and styles
    # cached at the original URLs. Those files know neither replay.
    page = browser.new_page()
    for asset, mime in (("app.js", "text/javascript"), ("style.css", "text/css")):
        page.route(
            url + asset,
            lambda route, request, mime=mime: route.fulfill(
                body="/* earlier build */", content_type=mime
            ),
        )
    page.goto(url + "#r71")
    page.click('[data-ticks="-6"]')
    page.click('[data-take="perframe"]')
    traces = page.locator("#scope-lines path").count()
    captures = page.locator("#gate-take option").count()
    print("Cached assets check: R71 paths", traces, "R67 options", captures)
    assert traces and "overlap" in page.inner_text("#scope-label")
    assert captures and page.inner_text("#gate-read") == "A sends 0"
    for plot in (".scope-layout", ".gate-plot"):
        assert page.locator(plot).evaluate("el => getComputedStyle(el).display") == "grid"
    page.close()

    for width, height, source in [
        (1220, 970, url),
        (390, 844, (BUILD / "Switchback.html").as_uri()),
    ]:
        page = browser.new_page(
            viewport={"width": width, "height": height}, accept_downloads=True
        )
        errors = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.goto(source)
        page.wait_for_selector("#play:enabled", timeout=6000)
        page.evaluate("document.fonts.ready")
        assert page.evaluate("document.body.scrollWidth <= innerWidth")
        page.screenshot(path=str(BUILD / f"view-{width}.png"), full_page=True)
        assert page.inner_text("#wet").startswith("4 ms")
        page.get_by_role("button", name="Enable sound").click()
        page.click("#example")
        page.wait_for_function("() => +document.querySelector('#seek').value > 1200")
        assert page.inner_text("#status") == "1,457 echo samples differ"
        assert page.inner_text("#misses").startswith("62 ")
        page.click("#play")
        assert page.inner_text("#play") == "Play"
        page.screenshot(path=str(BUILD / f"load-{width}.png"), full_page=True)
        page.click("#example")
        assert page.inner_text("#status") == "240,000 frames match"
        page.click("[data-tap='0']")
        page.click("#reset")
        assert page.locator("#seek").input_value() == "0"
        page.locator("#seek").press("ArrowRight")
        assert page.locator("#seek").input_value() == "1"
        with page.expect_download() as download:
            page.click("#save")
        assert download.value.suggested_filename == "Switchback-dry-plus2-load.wav"
        wav = download.value.path().read_bytes()
        assert wav[:4] == b"RIFF" and len(wav) == 480044
        if (BUILD / "base2/dry.wav").exists():
            assert (BUILD / "base2/dry.wav").read_bytes() == wav
        page.locator('label:has([name=lead][value="3"])').click()
        assert page.inner_text("#wet").startswith("5.33 ms")
        link = page.get_by_role("link", name="miniMIDI Labs index")
        assert link.get_attribute("href") == (
            "/minimidi" if source == url else "https://ai.dweomyr.it/minimidi"
        )
        if source == url:
            for keyboard in (True, False):
                page.route("**/minimidi", lambda r: r.fulfill(body="Labs"))
                if keyboard:
                    page.locator(".brand").press("Enter")
                else:
                    page.locator(".brand svg").click()
                page.wait_for_url(url + "minimidi")
                page.goto(url)
        assert not errors, errors
        print("OK", width, source)
        page.close()
    browser.close()
