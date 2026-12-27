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
    page.click('a[href="player/index.html"]')
    assert page.url == base+'player/index.html'
    assert page.request.get(page.url).body() == Path('../dist/player/index.html').read_bytes()
    assert page.get_attribute('header a','href') == '/minimidi'
    for width in [320,1280]:
        page.set_viewport_size(dict(width=width,height=820))
        for mode in range(4):
            page.select_option('#path',index=mode)
            assert page.evaluate('document.documentElement.scrollWidth <= innerWidth'),width
            assert page.evaluate('trace.length===document.querySelectorAll("tbody tr").length')
            page.click('#play')
            assert page.evaluate('playing&&!node&&pcm.some(x=>x!==0)')
            page.click('#sound')
            page.wait_for_function('!!node')
            page.click('#click')
            page.click('#sound')
            assert page.evaluate('!node&&LabSound.output.gain.value===0')
            page.click('#stop')
            page.evaluate('paint('+str([96000,24000,864000,96000][mode])+')')
            assert page.text_content('#voice').startswith(['Glass','Felt'][mode%2])
        print('PASS menu, served bytes, four routes, null sink opt-in, mute, stop and width',width)
    assert not errors, errors
    browser.close()
