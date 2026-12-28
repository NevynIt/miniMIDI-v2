"""Check bus traces and Compute on desktop and touch. Serve web/ and set CONFIGURATOR_URL."""
import json
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from playwright.sync_api import expect, sync_playwright
from replay_browser import Rig


def reopen(r, name):
    exported = r.save(name)
    result = json.loads(subprocess.check_output(['node', 'firmware-input.mjs', str(exported)]))
    assert not result['requiresReview']
    r.p.close()
    r.start()
    r.load('#open', exported)
    expect(r.loc('#ports')).to_be_visible(timeout=15000)
    assert r.save(name + '-copy').read_bytes() == exported.read_bytes()
    r.check()
    return result


def trace(r):
    loc = r.loc
    r.hit('.sections a[href="#wiring"]')
    search = loc('#wiring .bus-finder input')
    search.fill('2A 0x18')
    expect(loc('#wiring .bus:not([hidden])')).to_have_count(1)
    branch = loc('#bus-bay2h1Local')
    expect(branch.locator('.route-root')).to_contain_text('Base')
    muxes = branch.locator('.route-mux')
    expect(muxes).to_have_count(2)
    for i, labels in enumerate([('0x72', 'channel 1'), ('0x70', 'channel 0')]):
        for label in labels:
            expect(muxes.nth(i)).to_contain_text(label)
    expect(branch.locator('.route-ends')).to_contain_text('0x18')
    r.hit(branch.locator('.trace-bus'))
    expect(loc('#pd-target')).to_have_value('bay2h1Local')
    for label in ['0x72', '0x70']:
        expect(loc('#pd-bus-path')).to_contain_text(label)
    loc('#pd-bus-path select').select_option('bay2h1-codec-control')
    expect(loc('#pd-map')).to_contain_text('0x18')
    expect(loc('#pd-map [data-node="bay2h1-id"]')).to_have_count(0)
    r.check()
    r.hit('#pd-bus-path button')
    expect(branch).to_have_attribute('open', '')
    r.check()
    search.fill('')


def workers(r, board):
    loc = r.loc
    expect(loc('#pd-layer')).to_have_value('compute')
    expect(loc('#pd-target')).to_have_value(board)
    for mode, count in [('overview', 8), ('wires', 24)]:
        r.hit('#pd-' + mode)
        expect(loc('#pd-map [data-cpus]')).to_have_count(4)
        expect(loc('#pd-map .pd-trace')).to_have_count(count)
        for n in range(1, 5):
            expect(loc('#pd-map')).to_contain_text('U' + str(n))
        r.check()
    r.hit('#worker-focus button:last-child')
    cpu = board + '-compute-U4'
    expect(loc('#pd-map [data-cpus]')).to_have_count(1)
    expect(loc('#pd-map .pd-trace')).to_have_count(6)
    handle = loc(f'#pd-map [data-node="cpu:{cpu}"] .pd-handle')
    if r.touch:
        r.hit(handle)
    else:
        handle.press('Enter')
    expect(loc('#pd-layer')).to_have_value('local')
    expect(loc('#pd-target')).to_have_value(cpu)
    expect(loc('#pin-cpu')).to_have_value(cpu)
    expect(loc('#pd-map .pd-trace')).to_have_count(30)
    r.check()


def large_stack(r, source):
    """Optional offline replay of a four-Compute stack. Keep the input outside web/."""
    loc = r.loc
    r.load('#open', source)
    expect(loc('#pin-totals')).to_contain_text('21 processors', timeout=15000)
    expect(loc('#pd-stack')).not_to_have_attribute('open', '')
    expect(loc('#wiring .bus')).to_have_count(31)
    boards = ['bay3h1', 'bay3h2', 'bay4h1', 'bay4h2']
    ids = {f'{board}-compute-U{i}' for board in boards for i in range(1,5)}
    for expand in [False, True]:
        if expand:
            r.hit('#pd-expand')
        for mode in ['overview', 'wires']:
            r.hit('#pd-' + mode)
            cpus = loc('#pd-map [data-cpus]').evaluate_all("ns=>ns.flatMap(n=>n.dataset.cpus.split(' '))")
            assert set(cpus) == ids and len(cpus) == len(ids)
            refs = loc('#pd-map .pd-trace').evaluate_all("ns=>ns.flatMap(n=>n.dataset.links.split(' ').filter(Boolean))")
            assert len(set(refs)) == 77
            r.check()
    r.hit('#pd-fold')
    for board in boards:
        if not loc('#pd-stack').evaluate('n=>n.open'):
            r.hit('#pd-stack summary')
        r.hit(f'#pd-bays [data-board="{board}"]')
        workers(r,board)
    trace(r)
    result = reopen(r, 'large-stack')
    assert len(result['design']['connections']) == 77
    assert len(result['hardware']['processors']) == 21
    assert sum(len(c['gpio']) for c in result['hardware']['processors']) == 630


def run(r, origin):
    loc = r.loc
    r.p.goto(origin+'?example=compute')
    workers(r, 'bay1h1')
    trace(r)
    result = reopen(r, 'compute')
    assert len(result['hardware']['processors']) == 5
    r.p.goto(origin+'?example=stack&view=codec')
    expect(r.loc('#pd-target')).to_have_value('bay2h1Local')
    r.check()
    r.p.goto(origin+'?example=compute')
    expect(r.loc('#pd-layer')).to_have_value('compute')
    r.check()
    for kind in ['spi', 'sdio']:
        r.p.goto(origin+'?example=pico&card='+kind)
        expect(r.loc('#port-title')).to_contain_text('OLED and microSD')
        expect(r.loc('#port-title')).to_contain_text(kind.upper())
        r.check()
    if source := os.environ.get('HARDWARE_REPLAY'):
        r.p.goto(origin)
        large_stack(r,source)
    r.p.close()


if __name__ == '__main__':
    origin = os.environ.get('CONFIGURATOR_URL', 'http://127.0.0.1:8115/')
    with sync_playwright() as pw, TemporaryDirectory() as tmp:
        browser = pw.chromium.launch()
        for touch in (False, True):
            run(Rig(browser, origin, touch, Path(tmp)), origin)
            print('PASS', 'touch' if touch else 'desktop', 'switches, Compute chips, direct links and file round trip')
        browser.close()
