import sys
import csv
from pathlib import Path
from playwright.sync_api import sync_playwright

with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--no-sandbox", "--mute-audio", "--no-proxy-server"])
    for width in (390, 1280):
        page = browser.new_page(viewport={"width": width, "height": 850})
        errors = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.set_default_timeout(4000)
        page.goto(sys.argv[1])
        page.locator('a[href="#r237"]').click()
        panel = page.locator("#r237")
        assert page.locator(".brand").first.get_attribute("href") == "/minimidi"
        assert panel.evaluate("el=>el.scrollWidth<=el.clientWidth")
        for i,expected in enumerate(["3 blocks","just before","One block late","block 13"]):
            panel.locator("button").nth(i).click()
            assert expected in panel.locator("[role=status]").inner_text()
            assert ("No MIDI" in panel.locator(".takes").inner_text()) == (i==2)
        panel.locator("input").press("Home")
        assert "Priming" in panel.locator(".takes").inner_text()
        assert not errors, errors
        print(width,"PASS skew, deadline, drop, recovery and priming")
    browser.close()
