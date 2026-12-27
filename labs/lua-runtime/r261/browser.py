from playwright.sync_api import sync_playwright, expect

with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--no-sandbox", "--mute-audio"])
    errors = []
    for width in [1280, 360]:
        page = browser.new_page(viewport={"width": width, "height": 850})
        page.set_default_timeout(3000)
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.goto("http://127.0.0.1:8108/")
        page.locator('a[href="r261.html"]').click()
        loc = page.locator
        expect(loc("#run")).to_be_enabled()
        for i, reply in enumerate(
            [
                "OK 100",
                "LIMIT",
                "MEMORY",
                "DENIED",
                "OK 100",
                "OK 42",
                "link closed",
                "OK 100",
                "OK 42",
                "STALE",
            ]
        ):
            loc("#scenario").select_option(index=i)
            loc("#run").click()
            expect(loc("#reply")).to_contain_text(reply)
            loc("#next").click()
            loc("#back").click()
            loc("#end").click()
            expect(loc("#vm")).to_have_text("Off")
            expect(loc("#music")).to_contain_text("64 / 64")
            expect(loc("#send")).to_have_text(
                str([100, 12, 12, 12, 100, 12, 12, 100, 12, 88][i])
            )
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
            "PASS live menu, ten Lua cases, scrub, unload, Send and 64 events, Labs return (destination stub)",
        )
        page.close()
    browser.close()
    assert not errors, errors
