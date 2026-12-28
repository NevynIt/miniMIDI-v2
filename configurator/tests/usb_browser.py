"""USB workflow on the served editor. Uses no device or hardware API."""
import json
import os
import re
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

from playwright.sync_api import sync_playwright, expect
from replay_browser import Rig


def reader(path, status=0):
    result = subprocess.run(['node', 'firmware-input.mjs', path], text=True, capture_output=True)
    assert result.returncode == status, result.stderr
    return json.loads(result.stdout)['hardware']['processors']


def capture(r, name):
    if os.getenv('USB_SCREENSHOTS'):
        r.loc('#ports').evaluate("e => e.scrollIntoView()")
        r.p.mouse.move(0, 0)
        prefix = 'phone-' if r.touch else 'wide-'
        r.loc('#ports').screenshot(path=Path(os.environ['USB_SCREENSHOTS']) / (prefix + name + '.png'))


def stack(r):
    p, loc = r.p, r.loc
    p.goto(r.url + '?example=stack&view=usb')
    expect(loc('#pd-target')).to_have_value('bay1h1-processing')
    expect(loc('#usb-setting')).to_have_value('detect')
    before = r.save('as-built')
    original = loc('#source').input_value()
    for style in ['overview', 'wires']:
        n = 1 if style == 'overview' else 2
        r.hit('#pd-' + style)
        for level in ['low', 'high']:
            r.hit('#usb-' + level)
            expect(loc('#usb-' + level)).to_have_attribute('aria-pressed', 'true')
            expect(loc('#pd-map .pd-trace')).to_have_count((4 if level == 'low' else 3) * n + 2)
            expect(loc('#pd-map')).to_contain_text('GP22')
            expect(loc('#pd-map')).to_contain_text('U10')
            expect(loc('#usb-routes')).to_contain_text('VBUS output')
            expect(loc('#usb-routes')).to_contain_text('GP4 / GP5' if level == 'low' else 'Data disconnected')
            assert loc('#source').input_value() == original
            assert loc('#pd-map').evaluate("""s => {
              const view=s.getBoundingClientRect()
              return [...s.querySelectorAll('[data-node]')].every(n=>{
                const b=n.getBoundingClientRect()
                return b.left >= view.left-1 && b.right <= view.right+1 &&
                  b.top >= view.top-1 && b.bottom <= view.bottom+1
              })
            }""")
            capture(r, style+'-'+level)
            r.check()
        # One selection must follow the entire native path through the two switches.
        r.hit('#pd-index > summary')
        r.hit(loc('#pd-results button').first)
        expect(loc('#pd-map .pd-lit')).to_have_count(3)
        expect(loc('#pd-info')).to_contain_text('U7 ↔ U10')
        r.hit('#pd-clear')
        r.hit('#pd-fit')
        r.hit('#pd-index > summary')
    assert before.read_bytes() == r.save('after-preview').read_bytes()
    r.hit('#pd-wide')
    loc('#usb-setting').select_option('high')
    expect(loc('#source')).to_have_value(re.compile('usbMode: high'))
    r.hit('#usb-low')
    expect(loc('#usb-controls')).to_contain_text('differs')
    r.hit('#pd-wide')
    saved = r.save('expected-high')
    base, processor = reader(saved)
    assert base['usb']['policy'] == 'fixed'
    assert processor['usb']['requiredModes'] == ['high']
    assert len(processor['usb']['modes']) == 2
    loc('#pd-target').select_option('main')
    expect(loc('#usb-controls')).to_contain_text('Fixed wiring')
    expect(loc('#usb-setting')).to_have_count(0)
    expect(loc('#usb-routes')).to_contain_text('GP4 / GP5')
    p.route('**/standard.zip', lambda route: route.fulfill(status=404))
    p.route('**/inventory/*.json', lambda route: route.fulfill(status=404))
    p.goto(r.url, wait_until='networkidle')
    r.load('#open', saved)
    r.hit('#pd-usb')
    expect(loc('#usb-setting')).to_have_value('high')
    expect(loc('#usb-high')).to_have_attribute('aria-pressed','true')
    assert r.save('without-catalogue').read_bytes() == saved.read_bytes()
    loc('#usb-setting').select_option('detect')
    assert reader(r.save('auto'))[1]['usb']['requiredModes'] == ['low','high']
    r.check()


def custom(r):
    loc = r.loc
    r.add('Raspberry Pi Pico 2')
    r.add('USB Device')
    expect(loc('#usb-controls')).to_contain_text('needs a processor')
    loc('#usb-route-usbDevice').select_option('pico2:native')
    r.add('USB Host')
    loc('#usb-route-usbHost').select_option('pico2:native')
    expect(loc('#usb-controls')).to_contain_text('cannot share')
    assert reader(r.save('conflict'),2)
    loc('#usb-route-usbHost').select_option('pico2:pio')
    loc('#usb-pins-usbHost').select_option('GP4')
    for key, value in [('connector','USB-A'),('power','External supply')]:
        field = loc('#usb-'+key+'-usbHost')
        field.fill(value)
        field.press('Tab')
    expect(loc('#usb-controls .usb-alert')).to_have_count(0)
    expect(loc('#usb-routes')).to_contain_text('External supply')
    expect(loc('#pd-map')).to_contain_text('GP4')
    capture(r,'added')
    path=r.save('added')
    usb = reader(path)[0]['usb']
    assert usb['ports'][1]['connector']=='USB-A'
    assert usb['modes'][0]['paths'][1]['pins']=={'dp':'GP4','dm':'GP5'}
    r.hit('.sections a[href="#pin-audit"]')
    loc('#pin-find').fill('USB.usbHost')
    expect(loc('#pin-rows tbody tr')).to_have_count(2)
    r.hit('.sections a[href="#ports"]')
    r.hit('#pd-overview')
    loc('#pd-layer').select_option('all')
    expect(loc('#pd-map')).to_contain_text('USB Device')
    r.hit('#pd-usb')
    loc('#usb-pins-usbHost').select_option('GP8')
    assert reader(r.save('moved'))[0]['usb']['modes'][0]['paths'][1]['pins']['dm']=='GP9'
    r.load('#open',path)
    r.hit('#pd-usb')
    expect(loc('#usb-pins-usbHost')).to_have_value('GP4')
    r.hit('#usb-editor .usb-assignment:last-child button')
    r.hit('#remove')
    assert len(reader(r.save('removed'))[0]['usb']['ports'])==1
    r.check()
    r.p.goto(r.url + '?example=usb')
    expect(loc('#pd-layer')).to_have_value('usb')
    expect(loc('#usb-pins-keyboard')).to_have_value('GP4')
    expect(loc('#usb-route-computer')).to_have_value('main:native')
    r.hit('#usb-guide > summary')
    with r.p.expect_download() as downloaded:
        r.hit('#usb-guide a')
    assert downloaded.value.path().read_bytes() == Path('web/model/usb.md').read_bytes()
    r.check()
    r.p.locator('.brand').focus()
    r.p.keyboard.press('Enter')
    r.p.wait_for_url('**/minimidi')


with sync_playwright() as pw, TemporaryDirectory() as tmp:
    browser = pw.chromium.launch()
    for touch in (False,True):
        for case in [stack,custom]:
            r = Rig(browser, os.environ.get('CONFIGURATOR_URL','http://127.0.0.1:8115/'), touch, Path(tmp))
            case(r)
            r.p.close()
            print('PASS','touch' if touch else 'desktop',case.__name__)
    browser.close()
