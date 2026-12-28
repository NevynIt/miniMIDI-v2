"""Run against the combined static web tree, with R552_ROOT pointing to configurator."""
from pathlib import Path
from tempfile import TemporaryDirectory
import os
from replay_browser import expand_workspace, open_workspace
from playwright.sync_api import sync_playwright

base = os.environ.get('CONFIGURATOR_URL', 'http://127.0.0.1:8115/')
examples = Path(os.environ.get('R552_ROOT', '.')) / 'web/examples'


def upload(button, file):
    with p.expect_file_chooser() as picker:
        p.click(button)
    if button == '#open':
        open_workspace(p, picker.value, file)
    else:
        picker.value.set_files(file)


def download(name):
    with p.expect_download() as save:
        p.click('#save')
    path = Path(tmp) / name
    save.value.save_as(path)
    return path


def visit(width):
    page = browser.new_page(viewport={'width': width, 'height': 850}, has_touch=True)
    page.set_default_timeout(3500)
    page.on('pageerror', lambda e: errors.append(str(e)))
    page.on('dialog', lambda d: d.accept())
    page.goto(base)
    page.wait_for_selector('#parts button', state='attached')
    expand_workspace(page)
    return page


def add(name):
    item = p.locator('#parts button').filter(has_text=name).first
    if width == 360:
        item.tap()
    else:
        item.press('Enter')


def connect(protocol, pins):
    p.get_by_label('Bus type').select_option(protocol)
    p.locator('#add-bus').press('Enter')
    bus = p.locator('#bus-' + protocol)
    bus.get_by_text('Connect port').click()
    for signal, pin in pins.items():
        bus.get_by_label(' · ' + signal, exact=False).first.select_option('GP' + str(pin))
    return bus


def fits():
    assert p.evaluate('document.documentElement.scrollWidth <= innerWidth')
    assert not errors, errors


errors = []
with sync_playwright() as pw, TemporaryDirectory() as tmp:
    browser = pw.chromium.launch()
    for width in (360, 1360):
        p = visit(width)
        add('Raspberry Pi Pico 2' if width == 360 else 'Raspberry Pi Pico')
        add('OLED')
        oled = connect('i2c', {'SDA': 6, 'SCL': 7})
        oled.get_by_text('Lock SDA', exact=True).press('Enter')
        oled.get_by_text('Lock SCL', exact=True).click()
        assert oled.get_by_label(' · SDA').is_disabled()
        add('microSD')
        sd = connect('spi', {'SCK': 2, 'MOSI': 3, 'MISO': 4, 'CS': 6})
        sd.get_by_text('Lock CS', exact=True).click()
        assert 'GP6' in sd.locator('.warn').first.inner_text()
        assert 'SDA' in sd.inner_text() and 'CS' in sd.inner_text()
        fits()
        saved = download('conflict.yaml')
        p.close()
        p = visit(width)
        upload('#open', saved)
        p.locator('#bus-spi > summary').click()
        p.locator('#bus-spi .endpoint > summary').click()
        sd = p.locator('#bus-spi')
        sd.get_by_text('Unlock CS', exact=True).click()
        before = p.input_value('#source')
        sd.get_by_text('Find suggestions').click()
        offer = sd.locator('.proposal').filter(has_text='GP5').first
        offer.get_by_text('Decline').click()
        assert before == p.input_value('#source')
        sd.get_by_text('Find suggestions').click()
        offer.get_by_text('Accept').press('Enter')
        assert sd.get_by_label(' · CS').input_value() == 'GP5'
        assert not p.locator('.wire-alerts').count()
        add('DAC')
        connect('i2s', {'BCLK': 10, 'LRCLK': 11, 'DIN': 12})
        assert not p.locator('.wire-alerts').count()
        repaired = download('repaired.yaml')
        assert 'cs: GP5' in repaired.read_text()
        assert 'cs: GP6' in saved.read_text()
        p.click('#project')
        p.fill('#source', 'bad: [')
        assert p.is_disabled('#add-bus')
        p.click('#reset')
        p.locator('.block').filter(has_text='OLED').click()
        p.click('#remove')
        assert 'Unlock' in p.inner_text('#notice')
        p.locator('.block').filter(has_text='microSD').click()
        p.click('#remove')
        assert not p.locator('#bus-spi .endpoint').count()
        fits()
        p.close()
        print(width, 'conflict, locks, repair and removal passed')

    p = visit(360)
    add('Raspberry Pi Pico')
    add('OLED')
    bus = connect('i2c', {})
    bus.get_by_text('Find suggestions').click()
    assert 'SDA → GP6' in bus.inner_text()
    bus.get_by_text('Accept', exact=True).click()
    add('OLED')
    bus.get_by_text('Connect port').click()
    assert bus.locator('.branch').count() == 2
    assert 'address 0x3c is shared' in p.inner_text('#wiring')
    upload('#load', Path('web/review/fixtures/panel.yaml'))
    address = bus.get_by_label('I²C address · Solder bridge')
    address.first.select_option('60')
    address.last.select_option('61')
    assert 'address 0x3c is shared' not in p.inner_text('#wiring')
    assert 'Address 0x3d' in bus.inner_text()
    p.click('#add-bus')
    first = bus.locator('.endpoint').first
    first.get_by_label('Move port to bus').select_option('i2c-2')
    moved = p.locator('#bus-i2c-2')
    assert moved.get_by_label(' · SDA').input_value() == 'GP6'
    moved.get_by_label(' · SDA').select_option('')
    assert moved.get_by_label(' · SDA').input_value() == ''
    moved.get_by_text('Disconnect oled', exact=True).click()
    moved.get_by_text('Remove bus').click()
    assert not moved.count()
    fits()
    p.close()
    print('Grouped proposal, shared address, move, clear and disconnect passed')

    p = visit(360)
    upload('#load', examples / 'peer.yaml')
    p.wait_for_function("document.querySelector('#notice').innerText.includes('Imported')")
    upload('#open', examples / 'tdm.yaml')
    p.locator('#bus-audio > summary').click()
    p.locator('#link-link > summary').click()
    clock = p.get_by_label('Peer clock role')
    clock.select_option('driver')
    assert 'must follow' in p.inner_text('#wiring')
    clock.select_option('follower')
    assert not p.locator('.wire-alerts').count()
    fits()
    upload('#load', examples / 'host.yaml')
    p.wait_for_function("document.querySelector('#notice').innerText.includes('Imported')")
    upload('#open', examples / 'virtual.yaml')
    p.wait_for_selector('#add-bus', state='detached')
    assert not p.locator('#wiring select').count()
    fits()
    print('TDM and virtual passed')
