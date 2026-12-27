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
    page.click('a[href="sram/index.html"]')
    assert page.url == base+'sram/index.html'
    assert page.request.get(page.url).body() == Path('../dist/sram/index.html').read_bytes()
    assert page.get_attribute('header a','href') == '/minimidi'
    page.wait_for_function('pcm && tape.info(0)===1')
    for width,size in [(320,'12000'),(390,'24000'),(1280,'192000')]:
        page.set_viewport_size(dict(width=width,height=820))
        page.select_option('#size',size)
        page.click('#reset')
        page.click('#play')
        assert page.evaluate('playing&&!node')
        page.click('#sound')
        page.wait_for_function('!!node')
        page.click('#add')
        page.evaluate('window.saved=pcm.slice()')
        page.click('#add')
        assert page.evaluate('tape.info(0)===3&&pcm.some((x,i)=>x!==saved[i])')
        page.click('#undo')
        assert page.evaluate('tape.info(0)===2&&pcm.every((x,i)=>x===saved[i])')
        page.check('#drop')
        page.click('#add')
        assert page.evaluate('!playing&&!node&&tape.info(0)===2&&pcm.every((x,i)=>x===saved[i])')
        page.select_option('#gain','5000')
        page.click('#add')
        page.click('#play')
        page.click('#sound')
        assert page.evaluate('!node&&LabSound.output.gain.value===0')
        page.click('#stop')
        assert page.evaluate('!playing&&document.documentElement.scrollWidth<=innerWidth')
        print('PASS served menu, capture, dub, undo, dropout, retry, mute and stop',width,size)
    assert not errors,errors
    browser.close()
