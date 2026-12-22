from playwright.sync_api import sync_playwright
from pathlib import Path
with sync_playwright() as p:
    browser=p.chromium.launch(args=['--no-sandbox'])
    pg=browser.new_page(viewport={'width':390,'height':844},has_touch=True,is_mobile=True)
    pg.add_init_script('''window.events=[];window.Pocket={
      wrap(on){window.wrapEnabled=on},enable(on){events.push(on)},ready(){events.push('ready')},
      event(e){events.push(e)},load(text){events.push(atob(text).length);return true}}''')
    pg.goto(Path('app/assets/index.html').resolve().as_uri())
    pg.tap('#sound')
    pg.tap('#demo')
    pg.tap('nav button:nth-child(2)')
    pg.locator('apc-key-25 [data-note="91"]').tap()
    seq=pg.evaluate('events')
    print(seq)
    assert seq==[192000,'ready',True,192000,-2,0x01905b7f,0x01805b00]
    pg.tap('nav button:nth-child(5)')
    pg.set_input_files('#file','out/24.wav')
    pg.wait_for_timeout(300)
    assert pg.evaluate('events.at(-1)')==96000
    pg=browser.new_page()
    pg.goto('http://127.0.0.1:8103/pocket/')
    pg.route('**/minimidi',lambda route:route.fulfill(body="menu"))
    pg.focus('#logo')
    pg.keyboard.press('Enter')
    pg.wait_for_url('**/minimidi',timeout=2000)
    print('Native shell mock, WAV and menu OK')
    browser.close()
