"""Start from an untouched page. No fixture expands the panels for these checks."""
import json
import os
from pathlib import Path
import subprocess
from replay_browser import reference_button
from tempfile import TemporaryDirectory
from playwright.sync_api import expect, sync_playwright


def run(browser, url, touch, folder):
    page = browser.new_page(viewport=dict(width=360 if touch else 1280, height=810),
                            is_mobile=touch, has_touch=touch)
    page.set_default_timeout(6500)
    errors = []
    page.on('pageerror', lambda e: errors.append(str(e)))
    page.on('dialog', lambda d: d.accept())
    page.goto(url, wait_until='networkidle')
    loc = page.locator

    def hit(selector):
        item = loc(selector)
        item.tap() if touch else item.click()

    def compact():
        expect(loc('details[open]')).to_have_count(0)
        expect(loc('#port-intro, #context, #guide, #stack-example, #start-link')).to_have_count(0)
        assert page.evaluate('document.documentElement.scrollWidth <= innerWidth')
        assert page.evaluate('scrollY === 0')
        assert not errors, errors

    def load(path):
        with page.expect_file_chooser() as picker:
            hit('#open')
        picker.value.set_files(path)
        expect(loc('details[open]')).to_have_count(0, timeout=15000)
        compact()

    compact()
    expect(loc('#library > .panel > summary')).to_have_count(2)
    hit('#references > summary')
    expect(loc('details[open]')).to_have_count(1)
    titles = [item['name'] for item in json.loads(Path('web/designs/index.json').read_text())]
    expect(loc('#design-list button strong')).to_have_text(titles)
    expect(loc('.design-family[open]')).to_have_count(0)
    expect(loc('.design-family')).to_have_count(3)
    for name in ['pico-display', 'pico-display-spi', 'pico-playback', 'compute-pair']:
        if not loc('#references').evaluate('n=>n.open'):
            hit('#references > summary')
        entry = '#design-list button[data-design="' + name + '.yaml"]'
        title = reference_button(page, name + '.yaml').locator('strong').inner_text()
        hit(entry)
        expect(loc('#current-design')).to_have_text(title)
        compact()
    hit('.sections a[href="#ports"]')
    expect(loc('details[open]')).to_have_count(1)
    hit('#pd-stack > summary')
    if source := os.environ.get('HARDWARE_REPLAY'):
        load(source)
        expect(loc('#pin-totals')).to_contain_text('21 processors')
        expect(loc('#wiring .bus')).to_have_count(31)
        expect(loc('#wiring .endpoint')).to_have_count(77)
        assert loc('article .panel > summary').bounding_box()['y'] < 810
        count = 4
        hit('#ports > summary')
    else:
        count = 2
    hit('#pd-compute')
    hit('#pd-debug')
    expect(loc('#pd-target option')).to_have_count(count)
    targets = loc('#pd-target option').evaluate_all('ns=>ns.map(n=>n.value)')
    for board in targets:
        loc('#pd-target').select_option(board)
        for style in ('wires', 'overview'):
            hit('#pd-' + style)
            expect(loc('#pd-map .pd-trace')).to_have_count(9)
            expect(loc('#pd-map [data-cpus]')).to_have_count(4)
            assert all(t not in loc('#ports').inner_text().lower() for t in
                       ['candidate', 'proposed layout', 'a0 draft', 'floorplan'])
            assert page.evaluate('document.documentElement.scrollWidth <= innerWidth')
        clock = loc('#pd-map .pd-trace[aria-label*="SWCLK_LOCAL"]')
        expect(clock).to_have_count(3)
        clock.first.press('Enter')
        for n in (1, 2, 3):
            expect(loc('#pd-info')).to_contain_text(f'LINK_SWCLK_{n}')
        expect(loc('#pd-go')).to_be_hidden()
        hit('#worker-focus button:last-child')
        expect(loc('#pd-map .pd-trace')).to_have_count(3)
        expect(loc('#pd-map [data-cpus]')).to_have_count(2)
        expect(loc('#pd-map .pd-trace[aria-label*="Q_RUN_3"]')).to_have_count(1)
        hit('#worker-focus button:first-child')
    hit('#pd-tdm')
    hit('#pd-wires')
    expect(loc('#pd-map .pd-trace')).to_have_count(24)
    hit('.sections a[href="#pin-audit"]')
    loc('#pin-cpu').select_option(targets[-1]+'-compute-U1')
    loc('#pin-find').fill('SWCLK_LOCAL')
    expect(loc('#pin-rows tbody tr')).to_have_count(1)
    for n in (1,2,3):
        expect(loc('#pin-rows')).to_contain_text(f'LINK_SWCLK_{n}')
    hit('#part-audit > summary')
    loc('#part-board').select_option(targets[0])
    loc('#pin-find').fill('Q_RUN_3')
    expect(loc('#part-rows')).to_contain_text('N3_RUN')
    with page.expect_download() as grab:
        hit('#save')
    export = folder/'result.yaml'
    grab.value.save_as(export)
    data = json.loads(subprocess.check_output(['node', 'firmware-input.mjs', str(export)]))
    assert not data['requiresReview']
    plans = [s for s in data['hardware']['services'] if s['kind']=='compute']
    assert len(plans)==count
    assert all(len(s['debug'])==9 and len(s['tdm'])==24 for s in plans)
    for cpu in data['hardware']['processors']:
        if cpu['board'] in targets:
            assert all(row['users'] for row in cpu['gpio'] if row['pin'] in
                       {'GP2','GP3','GP4','GP5','GP14','GP15'})
    load(export)
    with page.expect_download() as grab:
        hit('#save')
    copy = folder/'reopened.yaml'
    grab.value.save_as(copy)
    assert export.read_bytes()==copy.read_bytes()
    hit('a[href="#project"]')
    expect(loc('#source')).to_be_focused()
    expect(loc('details[open]')).to_have_count(1)
    assert len(loc('#preview').inner_text()) < 80
    assert not errors, errors
    page.route('**/minimidi', lambda route: route.fulfill(content_type='text/html', body='<title>Labs</title>'))
    if touch:
        hit('a.brand svg')
    else:
        loc('a.brand').press('Enter')
    expect(page).to_have_title('Labs')
    page.close()


if __name__ == '__main__':
    with sync_playwright() as pw, TemporaryDirectory() as tmp:
        browser = pw.chromium.launch()
        for touch in (False, True):
            run(browser, os.environ.get('CONFIGURATOR_URL','http://127.0.0.1:8115/'), touch, Path(tmp))
            print('PASS', 'phone' if touch else 'desktop', 'compact workspace, reference designs, Compute wiring, portable YAML and Labs link')
        browser.close()
