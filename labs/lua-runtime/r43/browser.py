"""Check the published capture and play through the silent Wasm guide."""

import re
import sys
from pathlib import Path

from playwright.sync_api import expect, sync_playwright

here = Path(__file__).resolve().parent
url = sys.argv[1]
errors = []
with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--no-sandbox", "--mute-audio"])
    page = browser.new_page(viewport={"width": 1350, "height": 900})
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.route("**/minimidi", lambda route: route.fulfill(body="index"))
    page.goto(url)
    page.locator('a[href="r43.html"]').click()
    expect(page.locator("#median")).to_have_text("9.12")
    expect(page.locator("#timing rect")).to_have_count(64)
    expect(page.locator("#log")).to_contain_text("Lua 0 B")
    expect(page.locator("#log")).to_contain_text("18336")
    tests = {
        "Private shells": "128/128 checked replies",
        "Reconnect": "nil",
        "Record": "busy play 2",
        "Recovery": "ERR not enough memory",
        "Slow reader": "port 0 dropped 89024 bytes",
        "Lost reply": "read play 4",
        "Exit Lua": "13248",
    }
    for width in (1350, 360):
        page.set_viewport_size({"width": width, "height": 900})
        for label, marker in tests.items():
            page.get_by_role("button", name=label, exact=True).click()
            expect(page.locator("#log")).to_contain_text(marker)
            assert page.evaluate("document.documentElement.scrollWidth") <= width
        page.evaluate("scrollTo(0,0)")
        page.screenshot(
            path=str(here.parent / f"build-r43/page-{width}.png"), full_page=True
        )
    page.locator('a[href="r43.txt"]').click()
    expect(page.locator("pre")).to_contain_text("read play 4")
    assert (
        page.locator("pre").text_content()
        == (here / "results/transcript.txt").read_text()
    )
    for click in (True, False):
        page.goto(url + "r43.html")
        if click:
            page.locator(".brand svg").click()
        else:
            page.locator(".brand").press("Enter")
        assert page.url.endswith("/minimidi")
    page.set_viewport_size({"width": 1350, "height": 900})
    page.goto(url + "r43.html")
    page.locator(".try").click()
    step = page.locator("#step")
    expect(step).to_be_enabled()
    usb, uart = (page.locator("article pre").nth(i) for i in [0, 1])
    step.click()
    expect(usb).to_contain_text("applied firstNote 1")
    step.click()
    expect(uart).to_contain_text("true")
    expect(page.locator("#frame")).to_have_text("Frame 0")
    step.click()
    expect(page.locator("#frame")).to_have_text(re.compile("Frame [1-9]"))
    step.click()
    expect(uart).to_contain_text("busy firstNote 1")
    step.click()
    expect(usb).to_contain_text("closed")
    expect(uart).to_contain_text("closed")
    expect(page.locator("#stats")).to_have_text("Revision 1 · 0 B Lua heap")
    f = page.locator("#frame").text_content()
    expect(page.locator("#frame")).not_to_have_text(f)
    step.click()
    expect(usb).to_contain_text("true -3 3")
    step.click()
    step.click()
    expect(uart).to_contain_text("false -3 -1")
    step.click()
    expect(usb).to_contain_text("applied play 2")
    page.screenshot(path=str(here.parent / "build-r43/guide.png"))

    def command(cmd, answer):
        terminal = page.locator("article input").first
        terminal.fill(cmd)
        terminal.press("Enter")
        expect(usb).to_contain_text(cmd + "\n" + answer, use_inner_text=True)

    command("mm.panic(); print(mm.seq.play())", "false")
    command(":resume", "resumed")
    command("mm.seq.play()", "true")
    command(":panic", "silenced")
    page.locator('a[href="r43.html"]').click()
    expect(page.locator("h1")).to_have_text("Two shells, one take")
    assert not errors, errors
    browser.close()
    print("R43 web passed · 7 cases, phone, desktop, transcript, index and 9-step take")
