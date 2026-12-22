from playwright.sync_api import sync_playwright
from pathlib import Path
with sync_playwright() as p:
    browser=p.chromium.launch(args=['--no-sandbox'])
    pg=browser.new_page(viewport={'width':390,'height':844},has_touch=True,is_mobile=True)
    pg.add_init_script('''
      // Exercise the Android 9 WebView path even in current Chromium.
      Object.fromEntries = Element.prototype.replaceChildren = Element.prototype.toggleAttribute = undefined;
      window.events=[];window.Pocket={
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
    pg.evaluate('apc.setKeyLights(Uint8Array.from([0,0,21,45,...Array(69).fill(0)]))')
    assert pg.locator('apc-key-25 .key[data-layered]').count()==25
    pg.tap('nav button:nth-child(6)')
    assert pg.locator('.piano button').count()==88
    assert abs(pg.locator('.piano .split').bounding_box()['x']-195)<20
    for note in [59,60]:
        pg.locator(f'.piano button[value="{note}"]').tap(position={'x':12,'y':175})
    assert pg.evaluate('events.slice(-4)')==[0x03113b66,0x03113b00,0x03123c66,0x03123c00]
    pg.tap('nav button:nth-child(5)')
    assert pg.locator('#wave path').get_attribute('d').count('M')==225
    pg.set_input_files('#file','out/24.wav')
    pg.wait_for_timeout(300)
    assert pg.evaluate('events.at(-1)')==96000
    pg=browser.new_page()
    pg.route('https://labs.invalid/pocket/',lambda route:route.fulfill(path='out/index.html'))
    pg.goto('https://labs.invalid/pocket/')
    pg.route('**/minimidi',lambda route:route.fulfill(body="menu"))
    pg.focus('#logo')
    pg.keyboard.press('Enter')
    pg.wait_for_url('**/minimidi',timeout=2000)
    print('Native shell mock, WAV and menu OK')
    browser.close()
