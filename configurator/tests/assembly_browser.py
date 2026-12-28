"""Replay in the combined static tree with CONFIGURATOR_URL pointing at web/."""
import os
from pathlib import Path
from tempfile import TemporaryDirectory
from playwright.sync_api import sync_playwright, expect
from replay_browser import Rig, cases


def assembly(r):
    r.add('Raspberry Pi Pico')
    r.add('OLED')
    bus = r.wire('i2c', SDA=6, SCL=7)
    r.hit(bus.get_by_text('Lock SCL', exact=True))
    cards = r.loc('.wire-card')
    cards.first.get_by_label('Wire colour').select_option('blue')
    r.hit(cards.first.locator('input'))
    expect(cards.first).to_contain_text('Unlocked')
    expect(cards.first).to_contain_text('unverified')
    expect(cards.last).to_contain_text('Locked')
    expect(cards.last).to_contain_text('Pending')
    for key, value in [('component', 'oled'), ('signal', 'sda'), ('colour', 'blue')]:
        r.p.get_by_label('Filter by ' + key).select_option(value)
    expect(cards).to_have_count(1)
    r.hit('#start-link')
    assert r.loc('#guide').evaluate('n=>n.open')
    r.hit('a[href="#groups"]')
    r.loc('#group-name').fill('Panel')
    group = r.loc('#groups')
    for key in ['pico', 'oled', 'Expose i2c on pico']:
        r.hit(group.get_by_label(key, exact=True))
    group.get_by_label('Port name').fill('extension')
    r.hit(group.get_by_role('button', name='Create group'))
    expect(r.loc('#blocks .block')).to_have_count(1)
    expect(r.loc('#blocks')).to_contain_text('extension')
    expect(r.loc('#wiring .endpoint')).to_have_count(0)
    expect(r.loc('#handoff')).to_contain_text('oled-display · SCL')
    r.hit(group.get_by_text('Edit ports'))
    group.get_by_label('Port name').fill('expansion')
    r.hit(group.get_by_text('Save ports'))
    expect(r.loc('#handoff')).to_contain_text('expansion → i2c')
    r.check()
    with r.p.expect_download() as grab:
        r.hit(group.get_by_text('Export group'))
    part = r.folder / 'group.yaml'
    grab.value.save_as(part)
    saved = r.save('assembled')
    r.p.close()
    r.start()
    r.load('#open', saved)
    cards = r.loc('.wire-card')
    expect(cards.first.locator('input')).to_be_checked()
    r.hit(cards.first.get_by_text('Trace wire'))
    pin = r.loc('#bus-i2c').get_by_label(' · SDA')
    expect(pin).to_be_focused()
    pin.select_option('GP5')
    expect(cards.first.locator('input')).not_to_be_checked()
    pin.select_option('')
    expect(cards).to_have_count(1)
    r.check()
    r.p.close()
    r.start()
    r.load('#open', 'web/examples/design.yaml')
    expect(r.loc('.block')).to_have_count(2)
    r.load(r.p.get_by_text('Import group YAML'), part)
    r.p.get_by_label('New instance ID').fill('kit')
    r.hit('#reuse')
    expect(r.loc('#group-kit')).to_be_visible()
    cards = r.loc('.wire-card')
    expect(cards.first.locator('input')).not_to_be_checked()
    expect(cards.first.get_by_label('Wire colour')).to_have_value('blue')
    expect(cards.last).to_contain_text('Locked')
    r.hit('#bus-kit-i2c > summary')
    r.hit('#bus-kit-i2c >> text=Connect port')
    expect(r.loc('.wire-alerts')).to_contain_text('address 0x3c is shared')
    expect(r.loc('#handoff')).to_contain_text('address 0x3c is shared')
    expect(r.loc('#group-kit')).to_contain_text('address 0x3c is shared')
    r.check()
    r.load('#open', 'web/model/panel.yaml')
    expect(r.loc('#group-panel')).to_be_visible()
    expect(r.loc('.wire-card').first.locator('input')).to_be_checked()
    r.check()


with sync_playwright() as pw, TemporaryDirectory() as tmp:
    browser = pw.chromium.launch()
    for touch in (False, True):
        for case in [assembly, *cases]:
            rig = Rig(browser, os.environ['CONFIGURATOR_URL'], touch, Path(tmp))
            case(rig)
            rig.p.close()
            print('PASS', 'touch' if touch else 'desktop', case.__name__, flush=True)
