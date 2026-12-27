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
        page.locator('a[href="#r207"]').click()
        panel = page.locator("#r207")
        assert page.locator(".brand").first.get_attribute("href") == "/minimidi"
        assert panel.evaluate("el=>el.scrollWidth<=el.clientWidth")
        for t, *values in csv.reader(Path(__file__).with_name("golden.csv").read_text().splitlines()):
            if t != "6":
                panel.get_by_text("Next", exact=True).click()
            assert panel.locator(".cells strong").all_text_contents() == values
            assert panel.locator("output").inner_text() == t
        panel.locator("input").press("Home")
        assert panel.locator("output").inner_text() == "6"
        assert not errors, errors
        print(width, "PASS all 10 rows, navigation and keyboard")
    browser.close()
