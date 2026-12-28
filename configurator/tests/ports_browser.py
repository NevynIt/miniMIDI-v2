"""Replay the portable stack against an existing static server. No board connection."""
from pathlib import Path
from tempfile import TemporaryDirectory
import os

from playwright.sync_api import expect, sync_playwright
from replay_browser import Rig


def run(r, touch):
    page, loc = r.p, r.loc
    page.goto(r.url + '?example=stack')
    expect(loc('#pd-wires')).to_have_attribute('aria-pressed', 'true')
    expect(loc('#pin-totals')).to_contain_text('60 GPIOs')
    expect(loc('#pin-totals')).to_contain_text('536 parts')
    expect(loc('#pin-totals')).to_contain_text('2,006 pads')
    assert loc('#wiring .endpoint').count() == 20
    endpoints = set(loc('#wiring .endpoint').evaluate_all("rows=>rows.map(r=>r.id.slice(5))"))
    wires = loc('#pd-map .pd-trace')
    def cover():
        refs = set(wires.evaluate_all("rows=>rows.flatMap(r=>r.dataset.links.split(' ')).filter(Boolean)"))
        assert refs == endpoints, (refs-endpoints, endpoints-refs)
        r.check()
    for style in ('overview','wires'):
        r.hit('#pd-'+style)
        cover()
        expect(loc('#pd-map')).to_contain_text('Audio codec')
        expect(loc('#pd-map')).to_contain_text('microSD')
        r.hit('#pd-expand')
        cover()
        expect(loc('#pd-map [data-node="bay2h1-codec"]')).to_have_count(1)
        r.hit('#pd-fold')
        cover()
    # Both local card readers and the actual pin-to-pin clock.
    r.hit('#pd-clock')
    expect(loc('#pd-info')).to_contain_text('GP20')
    r.hit('#pd-codec')
    expect(loc('#pd-target')).to_have_value('bay2h1-codec')
    expect(loc('#pd-map')).to_contain_text('0x18')
    loc('#pd-layer').select_option('i2c')
    loc('#pd-target').select_option('bay2h1-codec')
    expect(loc('#pd-map')).to_contain_text('0x72')
    expect(loc('#pd-map')).to_contain_text('0x18')
    r.hit('#pd-cards')
    expect(wires).to_have_count(8)
    loc('#pd-layer').select_option('audio')
    expect(loc('#pd-map')).to_contain_text('GP12 BCLK')
    r.hit('#pd-index > summary')
    loc('#pd-query').fill('GP20')
    r.hit(loc('#pd-results button').first)
    expect(loc('#pd-info')).to_contain_text('GP20')
    expect(loc('#pd-info')).to_contain_text('bay2h1-codec')
    r.hit('#pd-go')
    expect(loc('#link-bay1h1-processing-lane0')).to_be_visible()
    r.hit('.sections a[href="#ports"]')
    r.hit('#pd-fold')
    loc('#pd-layer').select_option('i2c')
    expect(loc('#pd-map')).to_contain_text('0x18')
    expect(loc('#pd-map')).to_contain_text('0x3C')
    loc('#pd-layer').select_option('headers')
    for board in ('bay1h1','bay1h2','bay2h1','bay2h2'):
        loc('#pd-target').select_option(board)
        expect(wires).to_have_count(28)
    loc('#pd-layer').select_option('services')
    loc('#pd-target').select_option('bay1h1-processing')
    expect(loc('#pd-map')).to_contain_text('PSRAM')
    r.hit('.sections a[href="#pin-audit"]')
    expect(loc('#pin-rows tbody tr')).to_have_count(30)
    loc('#pin-cpu').select_option('bay1h1-processing')
    expect(loc('#pin-rows tbody tr')).to_have_count(30)
    loc('#pin-find').fill('SD_MISO')
    expect(loc('#pin-rows tbody tr')).to_have_count(1)
    r.hit(loc('#pin-rows button'))
    expect(loc('#pd-info')).to_contain_text('GP16')
    r.hit('#part-audit > summary')
    loc('#pin-find').fill('TLV320')
    loc('#part-board').select_option('bay2h1')
    expect(loc('#part-rows')).to_contain_text('TLV320AIC3101')
    r.hit('.sections a[href="#ports"]')
    loc('#pd-layer').select_option('all')
    r.hit('#pd-wide')
    expect(loc('#ports')).to_have_class('panel pd-wide')
    page.keyboard.press('Escape')
    r.hit('#pd-fit')
    handle = loc('#pd-map [data-node=main] .pd-handle')
    node = loc('#pd-map [data-node=main]')
    before = node.get_attribute('transform')
    if touch:
        pos = handle.bounding_box()
        x, y = pos['x']+8, pos['y']+4
        cdp = page.context.new_cdp_session(page)
        for kind, delta in [('touchStart',0),('touchMove',10),('touchMove',20),('touchMove',21),('touchEnd',None)]:
            # Allow the browser to sample a drag rather than injecting a single-frame fling.
            page.wait_for_timeout(120)
            cdp.send('Input.dispatchTouchEvent', dict(type=kind, touchPoints=[] if delta is None else [dict(x=x+delta,y=y+delta)]))
        cdp.detach()
    else:
        handle.press('ArrowDown')
        pos = handle.bounding_box()
        x, y = pos['x']+10, pos['y']+10
        page.mouse.move(x, y)
        page.mouse.down()
        page.mouse.move(x+18, y+12, steps=4)
        page.mouse.up()
    after = node.get_attribute('transform')
    assert before != after, (before,after)
    r.check()
    saved = r.save('two-stacks')
    for key in ('portLayout:', 'profiles:', 'boards:', 'gpio:', 'headers:', 'services:', 'deferred:'):
        assert key in saved.read_text(), key
    r.p.close()
    r.start()
    r.load('#open', saved)
    expect(r.loc('#pd-map [data-node=main]')).to_have_attribute('transform', after)
    assert r.save('reopened').read_bytes() == saved.read_bytes()
    r.hit('#pd-reset')
    expect(r.loc('#pd-map [data-node=main]')).to_have_attribute('transform',before)
    r.hit('#pd-undo')
    expect(r.loc('#pd-map [data-node=main]')).to_have_attribute('transform',after)
    r.check()
    # Open only the downloaded file with an empty catalogue and no external board data.
    r.p.route('**/standard.zip',lambda route:route.fulfill(status=404))
    r.p.route('**/inventory/*.json',lambda route:route.fulfill(status=404))
    r.p.reload(wait_until='networkidle')
    r.load('#open',saved)
    expect(r.loc('#pin-totals')).to_contain_text('536 parts')
    assert r.save('empty-library').read_bytes() == saved.read_bytes()
    r.check()
    r.p.close()


with sync_playwright() as pw, TemporaryDirectory() as tmp:
    browser = pw.chromium.launch()
    for touch in (False, True):
        rig=Rig(browser,os.environ.get('CONFIGURATOR_URL','http://127.0.0.1:8115/'),touch,Path(tmp))
        run(rig,touch)
        print('PASS', 'touch' if touch else 'desktop', 'port views, pins, stack contacts, drag and isolated YAML reload')
