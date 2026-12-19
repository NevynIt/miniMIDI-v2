"""Check the gallery language and home links with the Labs Playwright installation."""

import sys
from urllib.parse import urljoin

from playwright.sync_api import sync_playwright


def check(browser, base):
    errors = []
    page = browser.new_page(locale="it-IT")
    page.on("pageerror", lambda exc: errors.append(str(exc)[:180]))
    page.set_default_timeout(10000)
    page.goto(base)
    assert page.locator("html").get_attribute("lang") == "it"
    page.get_by_text("English", exact=True).click()
    assert page.locator("h1").inner_text() == "Six sets. One Pico."
    page.goto(base)
    assert page.locator("html").get_attribute("lang") == "en"
    english = set(page.locator("main a:visible").evaluate_all("links => links.map(a => a.href)"))
    page.get_by_text("Italiano", exact=True).press("Enter")
    assert page.title() == "miniMIDI Labs · Suona nel browser"
    assert page.locator("h1").inner_text().split() == "Sei brani. Un solo Pico.".split()
    assert page.locator(".covers img").first.get_attribute("src") == "sets-it.png"
    assert page.locator("main a:visible").count() > 0
    italian = set(page.locator("main a:visible").evaluate_all("links => links.map(a => a.href)"))
    assert italian == english
    for width in (320, 390, 768, 1150):
        page.set_viewport_size({"width": width, "height": 900})
        assert page.evaluate("document.documentElement.scrollWidth <= innerWidth"), width
    page.locator("header .home").click()
    assert page.url == base
    pages = italian | {urljoin(base, name) for name in (
        "patchbay/Patchbay.html", "sequencer/miniMIDI-sequencer.html"
    )}
    for url in sorted(pages):
        assert url.startswith(base), url
        # Give each workbench time to fetch its engine before leaving the page.
        assert page.goto(url, wait_until="networkidle", timeout=30000).ok, url
        if url == base + "studio/":
            page.locator("#deck nav a[href='#synth']").click()
            page.locator("#deck nav a[href='#home']").click()
            assert page.locator("#home").is_visible()
        logo = page.locator("header a[href]").filter(has_text="miniMIDI")
        assert logo.count() == 1 and logo.evaluate("a => a.href") == base, url
        logo.click()
        page.wait_for_url(base)
        assert page.locator("html").get_attribute("lang") == "it", url
        assert page.locator("[aria-current=true]").inner_text() == "Italiano"
    page.close()
    assert not errors, errors
    print(f"English and Italian, four widths, {len(pages)} home links passed")


if __name__ == "__main__":
    with sync_playwright() as pw:
        browser = pw.chromium.launch()
        check(browser, sys.argv[1])
        browser.close()
