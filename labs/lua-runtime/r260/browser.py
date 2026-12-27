"""Muted verification through the existing lab server."""

from playwright.sync_api import sync_playwright, expect

with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--no-sandbox", "--mute-audio"])
    errors = []
    for width in [1280, 360]:
        page = browser.new_page(viewport={"width": width, "height": 850})
        page.set_default_timeout(3000)
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.goto("http://127.0.0.1:8108/")
        page.locator('a[href="r260.html"]').click()
        loc = page.locator
        loc("#learn").click()
        loc("#axis").fill("47")
        expect(loc("#tone")).to_have_text("41")
        loc("#axis").fill("44")
        expect(loc("#tone")).to_have_text("44")
        loc("#recall").click()
        loc("#axis").fill("90")
        expect(loc("#tone")).to_have_text("44")
        loc("#start").click()
        loc("#queue").click()
        expect(loc("#send")).to_have_text("12")
        loc("#step").click()
        expect(loc("#send")).to_have_text("100")
        for button, value, word in [
            ("good", "57", "4/4"),
            ("bad", "100", "Refused"),
            ("race", "88", "Stale"),
        ]:
            loc("#" + button).click()
            expect(loc("#send")).to_have_text(value)
            expect(loc("#status" if button == "good" else "#log")).to_contain_text(word)
        assert page.evaluate("document.documentElement.scrollWidth<=innerWidth")
        page.route(
            "**/minimidi", lambda r: r.fulfill(body="Labs", content_type="text/plain")
        )
        if width == 360:
            loc(".brand svg").click()
        else:
            loc(".brand").press("Enter")
        expect(loc("body")).to_have_text("Labs")
        print(
            width,
            "PASS menu, pickup, recall, queued vs applied, order, refusal, race, Labs link (destination stub)",
        )
        page.close()
    browser.close()
    assert not errors, errors
