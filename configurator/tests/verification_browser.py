"""Desktop serial simulation and phone report replay. No real device required."""
import os
from pathlib import Path
from tempfile import TemporaryDirectory
from playwright.sync_api import sync_playwright, expect
from replay_browser import open_workspace

# Model a serial port with fragmented replies. This exercises the browser streams.
USB = """
window.sent = []
Object.defineProperty(navigator,'serial',{value:{
  async requestPort({filters}) {
    const role = filters[0].usbProductId === 9 ? 'A' : 'C'
    return {
      async open() {
        let reply
        this.readable = new ReadableStream({start(c) { reply=c }})
        this.writable = new WritableStream({write(bytes) {
          const cmd = new TextDecoder().decode(bytes).trim()
          window.sent.push([role,cmd])
          const answer = {ok:true,cmd}
          if (cmd === 'id') Object.assign(answer,{board:role,uid:role==='A'?'A1257247063E2178':'50447350C057631C',build:'H28'})
          if (cmd === 'tdm') Object.assign(answer,{frames:128,errors:0})
          const chunk = new TextEncoder().encode(JSON.stringify(answer)+'\\r\\n')
          reply.enqueue(chunk.slice(0,5))
          reply.enqueue(chunk.slice(5))
        }})
      },
      async setSignals(){}, async close(){}
    }
  }
}})
"""


def run(browser, url, touch, folder):
    page = browser.new_page(viewport=dict(width=360 if touch else 1280, height=800),
                            is_mobile=touch, has_touch=touch)
    page.set_default_timeout(6000)
    errors = []
    page.on('pageerror', lambda e: errors.append(str(e)))
    page.on('dialog', lambda d: d.accept())
    page.add_init_script("Object.defineProperty(navigator,'serial',{value:undefined})" if touch else USB)
    page.goto(url + '?example=wired', wait_until='networkidle')
    verify = page.locator('#verify')
    expect(verify).to_be_visible()
    button = lambda name: verify.get_by_role('button', name=name, exact=True)

    def hit(item):
        if touch:
            item.tap()
        else:
            item.click()

    def upload():
        with page.expect_file_chooser() as picker:
            hit(button('Import diagnostic report'))
        picker.value.set_files('evidence/H29/wired-r9.json')

    if touch:
        upload()
        expect(verify.get_by_role('status')).to_contain_text('Confirm')
        expect(verify).to_contain_text('Web Serial')
    else:
        hit(button('Identify Alpha'))
        hit(button('Identify Charlie'))
        expect(button('Show OLED pattern')).to_be_disabled()
        expect(button('Test TDM link')).to_be_disabled()
        assert page.evaluate('window.sent') == [['A','id'],['C','id']]
    for _ in range(2):
        hit(button('I checked these wires').first)
    if touch:
        upload()
    else:
        hit(button('Show OLED pattern'))
        hit(button('Test TDM link'))
        expect(verify).to_contain_text('128/128 frames')
        assert page.evaluate('window.sent.slice(-4)') == [['A','id'],['C','id'],['C','tdm'],['A','tdm']]
    expect(verify).to_contain_text('128/128 frames')
    expect(verify).to_contain_text('I²C writes accepted')
    verify.locator('#observed-part').select_option('screen')
    verify.locator('#observed-detail').fill('Display remained dark.')
    verify.get_by_role('checkbox').check()
    hit(button('Failed'))
    expect(verify).to_contain_text('Disabled for firmware planning')
    with page.expect_download() as grab:
        hit(page.locator('#save'))
    copy = folder/'verified.yaml'
    grab.value.save_as(copy)
    with page.expect_file_chooser() as picker:
        hit(page.locator('#open'))
    open_workspace(page,picker.value,copy)
    expect(verify).to_contain_text('Display remained dark.')
    expect(page.locator('#handoff')).to_contain_text('3 recorded · 1 failed')
    hit(page.locator('.wire-card input[type=checkbox]').first)
    expect(verify).not_to_contain_text('I²C writes accepted')
    expect(verify).not_to_contain_text('Display remained dark.')
    expect(verify).to_contain_text('128/128 frames')
    assert page.evaluate('document.documentElement.scrollWidth <= innerWidth')
    page.goto(url+'?example=wired&view=results',wait_until='networkidle')
    expect(verify).to_contain_text('The display lit up')
    expect(verify).to_contain_text('Imported report')
    if not touch:
        assert not page.evaluate('window.sent')
    assert not errors, errors
    page.close()


if __name__ == '__main__':
    with sync_playwright() as pw, TemporaryDirectory() as tmp:
        browser = pw.chromium.launch()
        for touch in (False, True):
            run(browser,os.environ.get('CONFIGURATOR_URL','http://127.0.0.1:8115/'), touch, Path(tmp))
            print('PASS', 'phone' if touch else 'desktop', 'verification, reports and stale results')
        browser.close()
