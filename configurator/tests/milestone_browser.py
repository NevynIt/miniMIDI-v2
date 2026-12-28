"""Check nested ports and profile changes on the actual local Labs server."""
import os
from pathlib import Path
from tempfile import TemporaryDirectory

from playwright.sync_api import expect, sync_playwright
from replay_browser import Rig


def nested(r):
    r.load('#open', 'tests/h11/receiver.yaml')
    expect(r.loc('#name')).to_have_value('Console')
    r.load(r.p.get_by_text('Import group YAML'), 'web/model/panel.yaml')
    name = r.p.get_by_label('New instance ID')
    name.fill('base')
    r.hit('#reuse')
    expect(r.loc('#notice')).to_contain_text('unused instance ID')
    expect(r.loc('#blocks .block')).to_have_count(2)
    name.fill('rack')
    r.hit('#reuse')
    expect(r.loc('#group-rack')).to_contain_text('expansion')
    expect(r.loc('.wire-card input:checked')).to_have_count(0)
    bus = r.loc('#bus-rack-displayBus')
    r.hit(bus.locator('summary').first)
    r.hit(bus.get_by_text('Connect port', exact=True))
    for signal, pin in [('SDA', 'GP6'), ('SCL', 'GP7')]:
        bus.get_by_label(' · ' + signal).select_option(pin)
    for selector in ('#group-rack', '#handoff', '.wire-alerts'):
        expect(r.loc(selector)).to_contain_text('address 0x3c is shared')
    saved = r.save('nested')
    r.check()
    r.p.close()
    r.start()
    r.load('#load', 'web/review/fixtures/panel.yaml')
    expect(r.loc('#notice')).to_contain_text('Imported')
    r.load('#open', saved)
    expect(r.loc('#checks')).to_contain_text('local revision 10')
    expect(r.loc('#handoff')).to_contain_text('rack-screen')
    expect(r.loc('#group-rack')).to_contain_text('choose address')
    expect(r.loc('#wiring')).not_to_contain_text('address 0x3c is shared')
    r.check()


with sync_playwright() as pw, TemporaryDirectory() as tmp:
    browser = pw.chromium.launch()
    url = os.environ.get('CONFIGURATOR_URL', 'http://127.0.0.1:8115/')
    for touch in (False, True):
        rig = Rig(browser, url, touch, Path(tmp))
        nested(rig)
        rig.p.close()
        print('PASS', 'touch' if touch else 'desktop', 'nested group, ID collision and catalogue change')
    browser.close()
