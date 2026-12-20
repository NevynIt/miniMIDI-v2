"""Silent checks against the served workbench, never the Web Serial API."""

import sys

from playwright.sync_api import expect, sync_playwright


def previous_engine(route):
    """Emulate an old cached r69.js which lacks the frame export."""
    response = route.fetch()
    script = response.text()
    assert 'Module["_frame"]' in script
    route.fulfill(
        response=response,
        body=script.replace('Module["_frame"]', 'Module["_oldFrame"]'),
    )


with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--no-sandbox", "--mute-audio"])
    page = browser.new_page()
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.route("**/r69.js", previous_engine)
    page.goto(sys.argv[1])
    page.locator('a[href="r69.html"]').click()
    expect(page.locator("#applied")).to_have_text("Play", timeout=2500)
    page.locator("#demo").click()
    ports = page.locator("article")
    for p, result in enumerate([12, 23, 34]):
        expect(ports.nth(p).locator("pre")).to_contain_text(
            "\n" + str(result) + "\n", use_inner_text=True
        )
    usb = ports.nth(0)
    uart = ports.nth(2)
    usb.get_by_text("Pause output").click()
    usb.get_by_text("First note", exact=True).click()
    expect(page.locator("#applied")).to_have_text("First note")
    uart.get_by_text("Read", exact=True).click()
    expect(uart.locator("pre")).to_contain_text("read firstNote 1")
    usb.get_by_text("Resume output").click()
    expect(usb.locator("pre")).to_contain_text("applied firstNote 1")
    uart.locator("input").fill("mm.seq.recordStart('pl")
    uart.get_by_text("Partial").click()
    uart.get_by_text("Reconnect").click()
    uart.locator("input").fill("x")
    uart.locator("input").press("Enter")
    expect(uart.locator("pre")).to_contain_text("nil")
    page.locator("summary").filter(has_text="R47 replay").click()
    expect(page.locator("#trace")).to_contain_text("busy play 2")
    for width in [1280, 360]:
        page.set_viewport_size({"width": width, "height": 850})
        assert page.evaluate("document.documentElement.scrollWidth") <= width
    page.route("**/minimidi", lambda r: r.fulfill(body="index"))
    page.locator(".brand").press("Enter")
    assert page.url.endswith("/minimidi") and not errors, errors
    # A background tab can defer interval callbacks indefinitely. No terminal
    # should claim to be ready before the initial setting and frame are visible.
    page.add_init_script("window.setInterval = () => 0")
    page.goto(sys.argv[1] + "r69.html#take")
    expect(page.locator("#demo")).to_be_enabled()
    expect(page.locator("#applied")).to_have_text("Play")
    expect(page.locator("#stats")).to_have_text("Revision 0 · 0 B Lua heap")
    expect(page.locator("#frame")).to_have_text("Frame 0")
    assert not errors, errors
    browser.close()
    print("R69 browser passed")
