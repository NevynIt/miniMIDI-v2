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
        page.locator('a[href="#r278"]').click()
        panel = page.locator("#r278")
        assert page.locator(".brand").first.get_attribute("href") == "/minimidi"
        assert panel.evaluate("el=>el.scrollWidth<=el.clientWidth")
        for index in range(2):
            panel.locator("select").select_option(index=index)
            slider=panel.locator("input")
            slider.fill(str(32*(index+1)-1))
            status=panel.locator("[role=status]")
            assert "Priming" in status.inner_text()
            slider.press("ArrowRight")
            assert "Sent at 0 · Left 1 · Right -23206" in status.inner_text()
        assert not errors,errors
        print(width,"PASS both alignment boundaries")
    browser.close()
