"""QA inventory: route, lock, interrupt, deny switching, force, reconnect,
finish a valid write, power failure, malformed command, log controls and
restart. Check no horizontal clipping on desktop or mobile. No hardware."""

from playwright.sync_api import sync_playwright

with sync_playwright() as pw:
    browser = pw.chromium.launch(headless=True)
    for width, height in [(1360, 940), (390, 844)]:
        page = browser.new_page(viewport={"width": width, "height": height})
        errors = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.goto("http://127.0.0.1:8113/simulator.html")
        page.get_by_text("WASM ready").wait_for(timeout=5000)
        assert page.evaluate("document.documentElement.scrollWidth <= innerWidth")

        def click(text):
            page.get_by_role("button", name=text, exact=True).click()

        def issue(text):
            page.locator("#line").fill(text)
            page.locator("#line").press("Enter")

        click("Select target 1")
        click("Start debug")
        click("Queue write")
        click("Drop client")
        click("Select target 2")
        assert "ERR BUSY" in page.locator("#log").inner_text()
        assert page.locator("#owner").inner_text() == "Target 1"
        page.screenshot(path=f"build/bench-{width}.png", full_page=True)
        click("Force release")
        assert page.locator("#discard").inner_text() == "1"
        click("Select target 2")
        click("Start debug")
        click("Queue write")
        click("Finish")
        assert "1 write" in page.locator(".slot").nth(1).inner_text()
        click("Deselect target 2")
        issue("power 3")
        issue("reset 3")
        assert "ERR NO_TARGET" in page.locator("#log").inner_text()
        issue("select 4")
        assert "ERR COMMAND" in page.locator("#log").inner_text()
        click("Unplug USB")
        click("Clear")
        assert not page.locator("#log").inner_text()
        click("Start over")
        page.get_by_text("WASM ready").wait_for()
        assert page.locator("#discard").inner_text() == "0"
        assert not errors, errors
        print(width, "OK")
        page.close()
    browser.close()
