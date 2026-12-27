import sys
from pathlib import Path
from playwright.sync_api import sync_playwright

base = sys.argv[1].rstrip('/')+'/'
with sync_playwright() as pw:
    browser = pw.chromium.launch(args=['--mute-audio','--disable-audio-output','--no-sandbox'])
    page = browser.new_page()
    page.set_default_timeout(4000)
    errors = []
    page.on('pageerror', lambda e: errors.append(str(e)))
    page.goto(base)
    page.click('.night-links summary')
    page.click('a[href="clock/index.html"]')
    assert page.url == base+'clock/index.html'
    assert page.request.get(page.url).body() == Path('../dist/clock/index.html').read_bytes()
    assert page.get_attribute('header a','href') == '/minimidi'
    for width in [320, 1280]:
        page.set_viewport_size(dict(width=width,height=840))
        page.select_option('#fixture','1')
        page.click('#reset')
        page.click('#tick')
        page.click('#tick')
        assert page.text_content('#frame') == '4294967296'
        assert 'wrapped' in page.text_content('#status')
        assert page.locator('#bits .on').count() == 0
        page.select_option('#fixture','0')
        assert page.text_content('tbody td:nth-child(2)') == '100'
        page.select_option('#fixture','2')
        page.click('#tick')
        page.click('#tick')
        assert page.is_disabled('#tick') and 'refused' in page.text_content('#status')
        assert page.text_content('#frame') == '18446744073709551552'
        assert page.evaluate('document.documentElement.scrollWidth <= innerWidth')
        page.click('#reset')
        assert page.is_enabled('#tick')
        print('PASS hosted menu, byte match, wrap, block 100, exhaustion and restart',width)
    assert not errors, errors
    browser.close()
