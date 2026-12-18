"""Check the self-contained recordings and screenshots without a network or board."""

from pathlib import Path

from playwright.sync_api import sync_playwright

with sync_playwright() as pw:
    browser = pw.chromium.launch()
    page = browser.new_page(viewport={"width": 1180, "height": 970})
    page.context.set_offline(True)
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.set_default_timeout(5000)
    page.goto(Path("artifacts/Studio.html").resolve().as_uri())
    page.click("#play")
    page.wait_for_function("sound.currentTime > 1.3")
    assert (
        abs(page.evaluate("sound.duration") - page.evaluate("tape.reduce((n,t)=>n+t.length,0)"))
        < 0.1
    )
    page.screenshot(path="build/listen.png", full_page=True)
    for i in [3, 5, 0, 1, 2, 4]:
        page.locator("#deck button").nth(i).click()
        page.wait_for_function("i=> !sound.paused && sound.currentTime>tape[i].start+0.12", arg=i)
        assert page.evaluate("selected") == i
        print(page.locator("h1").inner_text(), page.locator("#peak").inner_text())
    page.click("#play")
    page.click("summary")
    for i in range(5):
        page.locator("#tabs button").nth(i).click()
        page.locator("#desk").evaluate("img=>img.decode()")
        assert page.locator("#desk").evaluate("img=>img.naturalWidth===1200")
        assert page.locator("#tabs button").nth(i).get_attribute("aria-pressed") == "true"
    page.set_viewport_size({"width": 350, "height": 840})
    assert page.evaluate("document.documentElement.scrollWidth") == 350
    assert not errors, errors
    print("All six USB recordings + five editor images, offline, desktop and 350 px")
    browser.close()
