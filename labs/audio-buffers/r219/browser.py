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
        page.locator('a[href="#r219"]').click()
        panel = page.locator("#r219")
        assert page.locator(".brand").first.get_attribute("href") == "/minimidi"
        assert panel.evaluate("el=>el.scrollWidth<=el.clientWidth")
        for mode,step,expected in [(2,10,"Left Underrun"),(2,13,"Right Underrun"),(1,0,"Left Priming"),(0,0,"-32768"),(1,10,"-7168")]:
            panel.locator("select").select_option(index=mode)
            panel.locator("button").nth(step).click()
            assert expected in panel.locator("[role=status]").inner_text()
        assert not errors, errors
        print(width, "PASS stereo trace navigation, both misses, lead and recovery")
    browser.close()
