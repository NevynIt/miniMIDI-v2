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
    page.click('a[href="timed/index.html"]')
    assert page.url == base+'timed/index.html'
    assert page.request.get(page.url).body() == Path('../dist/timed/index.html').read_bytes()
    assert page.get_attribute('header a','href') == '/minimidi'
    for width in [320,1280]:
        page.set_viewport_size(dict(width=width,height=820))
        page.select_option('#taps','2')
        page.select_option('#root','5')
        for i in range(7):
            page.select_option('#mode',index=i)
            assert page.evaluate('trace.length===document.querySelectorAll("tbody tr").length && pcm.some(x=>x!==0)')
            assert page.evaluate('document.documentElement.scrollWidth<=innerWidth'), (width,i)
            assert page.evaluate('trace.find(r=>r[1]===144)[0]')==[5,5,5,5,0,31,6000][i]
        page.click('#play')
        assert page.evaluate('playing&&!node')
        page.click('#sound')
        page.wait_for_function('!!node')
        page.select_option('#mode',index=4)
        assert page.evaluate('playing&&node&&trace.some(r=>r[1]===176)')
        page.click('#sound')
        assert page.evaluate('!node&&LabSound.output.gain.value===0')
        page.click('#stop')
        assert not page.evaluate('playing')
        print('PASS menu, identical served page, seven traces, null sink opt-in, mute and stop',width)
    assert not errors,errors
    browser.close()
