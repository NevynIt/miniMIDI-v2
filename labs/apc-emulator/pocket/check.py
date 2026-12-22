from playwright.sync_api import sync_playwright
from pathlib import Path
import math,wave,struct,sys
def wav(n,width=3):
    with wave.open(n,'wb') as w:
        w.setparams((2,width,44100,0,'NONE',''))
        w.writeframes(b''.join(int((1<<(8*width-2))*math.sin(i*2*math.pi/100)).to_bytes(width,'little',signed=True)*2 for i in range(44100)))
wav('out/24.wav')
wav('out/16.wav',2)
with sync_playwright() as p:
    browser=p.chromium.launch(args=['--no-sandbox'])
    pg=browser.new_page(viewport={'width':390,'height':844},has_touch=True,is_mobile=True)
    errors=[]
    pg.on('pageerror',lambda e: errors.append(str(e)))
    pg.on('console',lambda msg: print(msg.text[:170]) if msg.type=='error' else None)
    pg.set_default_timeout(3700)
    pg.goto(sys.argv[1] if len(sys.argv)>1 else Path('out/index.html').resolve().as_uri())
    def snap(name):pg.screenshot(path='out/'+name+'.png',full_page=True)
    def wait(expr):
        for _ in range(60):
            if pg.evaluate(expr):return
            pg.wait_for_timeout(60)
        raise AssertionError(expr)
    def testnote():
        b=pg.locator('#keys button').first.bounding_box()
        pg.mouse.move(b['x']+8,b['y']+b['height']-12)
        pg.mouse.down();wait('parseFloat(document.querySelector("#meter i").style.width)>0');pg.mouse.up()
    try:
        snap('initial');pg.tap('#sound');wait('active&&previous.length===248')
        print('Enabled',pg.inner_text('#state'))
        testnote();pg.locator('#voices button').nth(3).tap();wait('previous[165]===8')
        pg.tap('#play');wait('mode===1');snap('play')
        pg.tap('nav button:nth-child(2)');pg.select_option('section:nth-child(2) select','5')
        wait('page===5');snap('apc')
        pg.tap('#stop');wait('mode===0')
        pg.locator('apc-key-25 .pad').nth(33).tap()
        pg.locator('apc-key-25 [data-note="91"]').tap();wait('mode===1')
        pg.tap('nav button:nth-child(3)');wait('page===5');snap('grid')
        pg.tap('nav button:nth-child(4)');pg.tap('.slider button');wait('previous[166]&1');snap('mixer')
        pg.tap('#stop');pg.tap('nav button:nth-child(5)')
        pg.tap('#panic');wait('mode===0')
        for file in ['24.wav','16.wav']:
            pg.set_input_files('#file','out/'+file)
            wait('document.querySelector("#filename").textContent==="'+file+'"')
            wait('bank.length===48000')
            testnote()
            pg.wait_for_timeout(180)
        snap('sample')
        pg.tap('#demo');wait('mode===2')
        pg.tap('#panic');wait('mode===0')
        pg.tap('#sound');wait('!active')
        pg.tap('#sound');wait('active&&previous.length===248')
        pg.set_viewport_size({'width':844,'height':390})
        pg.tap('nav button:nth-child(2)');snap('wide')
        print('PASS',pg.inner_text('#state'))
        assert not errors
    finally:
        print('errors',errors,pg.inner_text('#notice'));snap('last')
    browser.close()
