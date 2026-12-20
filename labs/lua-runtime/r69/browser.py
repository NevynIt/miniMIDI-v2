"""Silent checks against the served workbench, never the Web Serial API."""

from playwright.sync_api import sync_playwright, expect
import sys

with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--no-sandbox", "--mute-audio"])
    page = browser.new_page()
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.goto(sys.argv[1])
    page.locator('a[href="r69.html"]').click()
    expect(page.locator("#applied")).to_have_text("Play")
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
    browser.close()
    print("R69 browser passed")
