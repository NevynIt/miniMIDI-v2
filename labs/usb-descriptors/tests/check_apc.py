from pathlib import Path

from playwright.sync_api import sync_playwright

with sync_playwright() as pw:
    b = pw.chromium.launch()
    p = b.new_page(viewport={"width": 1050, "height": 920})
    p.context.set_offline(True)
    p.on("pageerror", lambda e: print(e))
    p.goto(Path("artifacts/apc.html").resolve().as_uri())
    p.set_default_timeout(2000)
    for n in [33, 34, 27, 17, 16, 15]:
        p.click("#pad" + str(n))
    p.get_by_text("APC Keys", exact=True).click()
    print(p.inner_text("output"))
    assert p.inner_text("output") == "APC Keys → Prism + Reed + USB 1"
    p.screenshot(path="build/apc.png", full_page=True)
    p.locator("input").nth(1).uncheck()
    assert p.locator("#pad34").get_attribute("data-v") == "9"
    p.locator("input").nth(1).check()
    assert p.locator("#pad34").get_attribute("data-v") == "21"
    p.click("#shift")
    assert p.locator(".src").last.inner_text() == "USB 5"
    p.set_viewport_size({"width": 360, "height": 760})
    assert p.evaluate("document.documentElement.scrollWidth<=360")
    b.close()
