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
    page.add_init_script("window.AudioContext=class extends AudioContext{constructor(o){super({...o,sinkId:{type:'none'}})}}")
    page.goto(base)
    page.click('.night-links summary')
    page.click('a[href="edit/index.html"]')
    assert page.url == base+'edit/index.html'
    assert page.request.get(page.url).body() == Path('../dist/edit/index.html').read_bytes()
    assert page.get_attribute('header a','href') == '/minimidi'
    for width in [320,1280]:
        page.set_viewport_size(dict(width=width,height=820))
        page.click('#reset')
        page.check('#hold')
        page.click('#play')
        assert page.evaluate('playing&&!node')
        page.click('#sound')
        page.wait_for_function('!!node')
        page.click('#swap')
        page.evaluate('start-=2000')
        page.wait_for_function('bar>=2')
        assert page.evaluate('e.revision()===1&&pending&&!ready')
        page.click('#finish')
        page.evaluate('start-=2000')
        page.wait_for_function('e.revision()===2')
        assert page.text_content('#scenes').startswith('Phrase B')
        page.click('#sound')
        assert page.evaluate('!node&&LabSound.output.gain.value===0')
        page.click('#stop')
        page.uncheck('#hold')
        page.click('#undo')
        page.click('#next')
        assert page.text_content('#scenes').startswith('Phrase A')
        page.click('#pad')
        page.click('#next')
        assert page.evaluate('trace.some(x=>x[0]===24017&&x[3]===2)')
        page.click('#pitch')
        page.click('#next')
        assert page.evaluate('trace[1][4]>>8&127')==62
        assert page.evaluate('document.documentElement.scrollWidth<=innerWidth')
        print('PASS served menu, delayed swap, pad, pitch, undo, null sink opt-in and mute',width)
    assert not errors,errors
    browser.close()
