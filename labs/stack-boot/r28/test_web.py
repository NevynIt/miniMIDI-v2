"""Browser checks against the local Stack Boot server."""
from playwright.sync_api import sync_playwright, expect

with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--no-sandbox"])
    for width in (1280, 360):
        page = browser.new_page(viewport={"width": width, "height": 900})
        errors = []
        page.on("pageerror", lambda e: errors.append(e))
        page.goto("http://127.0.0.1:8102/")
        expect(page.locator("#summary")).to_contain_text("Board C")
        assert page.evaluate("document.documentElement.scrollWidth") == width
        expect(page.locator("[data-board=A]")).to_be_disabled()
        page.click("[data-board=B]")
        page.click("#save")
        page.reload()
        expect(page.locator("#path")).to_contain_text("B · Reverb")
        page.select_option("#tail", "1")
        expect(page.locator("#save")).to_be_disabled()
        expect(page.locator("#saved")).to_contain_text("Board B")
        page.select_option("#ram", "1")
        expect(page.locator("#path")).to_contain_text("C · Reverb")
        page.click("#budget summary")
        expect(page.locator("#table")).to_contain_text("674.2 / 666.667 over")
        page.select_option("#speed", "10 MB/s")
        expect(page.locator("#save")).to_be_disabled()
        page.select_option("#speed", "40 MB/s")
        expect(page.locator("[data-board=B]")).to_be_enabled()
        page.select_option("#swap", "1")
        expect(page.locator("#save")).to_be_disabled()
        page.reload()
        expect(page.locator("#saved")).to_contain_text("Board B")
        expect(page.locator("#tail")).to_have_value("0")
        assert page.request.get("http://127.0.0.1:8102/fit.py").status == 404
        page.route("**/minimidi", lambda route: route.fulfill(body="Labs"))
        if width == 360:
            page.click("nav svg")
        else:
            page.press("nav a", "Enter")
        expect(page).to_have_url("http://127.0.0.1:8102/minimidi")
        assert not errors, errors
        page.close()
        print(width, "passed")
    browser.close()
