"""Cold mobile startup, including resources cached from the single-patch bench."""

import os
import wave
from pathlib import Path
from tempfile import TemporaryDirectory
from urllib.parse import urljoin

from playwright.sync_api import expect, sync_playwright

base = os.environ.get("DSP_URL", "http://127.0.0.1:8101/")
page_url = urljoin(base, "studio.html")
key = '#keys [data-key="60"]'


def phone(browser):
    page = browser.new_page(**pw.devices["Pixel 7"])
    page.set_default_timeout(5000)
    return page


def tap_center(page):
    # A real touch can land while the main controls are still inert.
    target = page.locator(key)
    target.scroll_into_view_if_needed()
    box = target.bounding_box()
    page.touchscreen.tap(box["x"] + box["width"] / 2, box["y"] + box["height"] * 0.8)


def stale_cache(browser):
    page = phone(browser)

    # Model the previous parser at its old URL, without keeping an obsolete
    # engine in the test suite. Only its handling of .shared differs.
    def old_parser(route):
        js = route.fetch().text().replace("'.shared'", "'.unknown'")
        route.fulfill(body=js, content_type="text/javascript")

    page.route(urljoin(base, "engine.js"), old_parser)
    page.goto(page_url)
    page.wait_for_function(
        """() => document.querySelector('#state').textContent === 'Ready'
        || !document.querySelector('#message').hidden"""
    )
    expect(page.locator("#message")).to_be_hidden(timeout=500)
    expect(page.locator("#state")).to_have_text("Ready")
    expect(page.locator("#path")).to_contain_text("B2 · depth")
    expect(page.locator("#path")).to_contain_text("B3 · controls")
    page.locator("#example").select_option("track")
    expect(page.locator("#path")).to_contain_text("B1 · wet")
    page.close()


def loading(browser):
    page = phone(browser)
    delayed = []
    page.route("**/FLOAT32.wasm", lambda route: delayed.append(route))
    page.goto(page_url, wait_until="commit")
    tap_center(page)
    page.keyboard.press("a")
    first = page.locator("#message").text_content()
    expect(page.locator("#state")).to_have_text("Loading")
    assert len(delayed) == 1
    delayed[0].fulfill(status=503, body="Unavailable")
    assert not first, first
    expect(page.locator("#state")).to_have_text("Load failed")
    message = page.locator("#message").text_content()
    assert "503" in message, message
    tap_center(page)
    page.keyboard.press("a")
    expect(page.locator("#message")).to_have_text(message)
    page.unroute("**/FLOAT32.wasm")
    page.locator("#retry").tap()
    expect(page.locator("#state")).to_have_text("Ready")
    page.close()


def cold_tap(browser):
    page = phone(browser)
    page.add_init_script("""{
      const start = Worklet.prototype.addModule
      Worklet.prototype.addModule = async function (...args) {
        await new Promise(resolve => window.resumeLoad = resolve)
        return start.apply(this, args)
      }
    }""")
    page.goto(page_url)
    expect(page.locator("#state")).to_have_text("Ready")
    page.locator(key).tap()
    # Release the worklet only after the finger is off the key.
    page.wait_for_function("typeof window.resumeLoad === 'function'")
    page.evaluate("window.resumeLoad()")
    expect(page.locator("#state")).to_have_text("Live")
    page.wait_for_function(
        "parseInt(document.querySelector('#capacity').textContent) >= 32"
    )
    page.locator("#capture").tap()
    expect(page.locator("#position")).not_to_contain_text("/207 ·")
    with TemporaryDirectory() as tmp, page.expect_download() as grab:
        page.locator("#save").select_option("wav")
        file = Path(tmp) / "tap.wav"
        grab.value.save_as(file)
        with wave.open(str(file)) as audio:
            assert any(
                audio.readframes(audio.getnframes())
            ), "First tap produced silence"
    expect(page.locator("#voice1")).to_have_attribute("data-v", "0")
    expect(page.locator("#message")).to_be_hidden()
    page.close()


with sync_playwright() as pw:
    browser = pw.chromium.launch()
    failures = []
    for case in (stale_cache, loading, cold_tap):
        try:
            case(browser)
            print(case.__name__, "passed")
        except Exception as error:
            print(case.__name__, str(error)[:450])
            failures.append(case.__name__)
    browser.close()
    assert not failures, failures
