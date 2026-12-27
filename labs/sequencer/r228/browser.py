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
    page.click('a[href="transport/index.html"]')
    assert page.url == base+'transport/index.html'
    assert page.request.get(page.url).body() == Path('../dist/transport/index.html').read_bytes()
    assert page.get_attribute('header a','href') == '/minimidi'
    for width in [320,1280]:
        page.set_viewport_size(dict(width=width,height=840))
        page.click('#jump')
        assert page.text_content('#score').startswith('Bar 9 ')
        assert '96048' in page.text_content('#meta')
        page.locator('#scrub').press('ArrowLeft')
        assert page.text_content('#score').startswith('Bar 2 ')
        assert '96047' in page.text_content('#meta')
        page.click('#loss')
        assert 'Freewheel' in page.text_content('#read')
        page.click('#return')
        assert '124.5 BPM · Following' in page.text_content('#read')
        page.click('#settle')
        assert '100 BPM' in page.text_content('#read')
        page.click('#stop')
        tick=page.text_content('#meta').split('TICK ')[1]
        page.click('#advance')
        assert page.text_content('#meta').endswith(tick)
        page.click('#resume')
        page.click('#next')
        assert not page.text_content('#meta').endswith(tick)
        page.click('#meter')
        page.click('#slow')
        assert '90 BPM · Internal' in page.text_content('#read')
        page.click('#start')
        assert page.text_content('#meta').endswith('TICK 0')
        assert page.evaluate('document.documentElement.scrollWidth <= innerWidth')
        print('PASS menu, served bytes, jump, loss, return, transport and width',width)
    assert not errors, errors
    browser.close()
