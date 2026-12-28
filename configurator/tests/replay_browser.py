"""Run from configurator. Serve only the clean worktree's web directory."""
import os
import subprocess
import sys
import threading
import traceback
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from tempfile import TemporaryDirectory

from playwright.sync_api import sync_playwright, expect


class Static(SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


def run():
    if subprocess.check_output(['git', 'status', '--porcelain', '--', 'web']):
        raise RuntimeError('Dirty product tree')
    print(subprocess.check_output(['git', 'rev-parse', 'HEAD'], text=True).strip(), flush=True)
    failures = []
    with ThreadingHTTPServer(('127.0.0.1', 0), partial(Static, directory='web')) as server:
        threading.Thread(target=server.serve_forever, daemon=True).start()
        url = f'http://127.0.0.1:{server.server_port}/'
        prior = subprocess.run([sys.executable, 'tests/editor_browser.py'],
                               env=dict(os.environ, CONFIGURATOR_URL=url))
        if prior.returncode:
            failures.append('editor')
        with sync_playwright() as pw, TemporaryDirectory() as tmp:
            browser = pw.chromium.launch()
            for touch in (False, True):
                for case in cases:
                    label = ('touch' if touch else 'desktop') + ' ' + case.__name__
                    try:
                        case(Rig(browser, url, touch, Path(tmp)))
                        print('PASS', label)
                    except Exception:
                        traceback.print_exc()
                        failures.append(label)
                    finally:
                        for context in browser.contexts:
                            context.close()
            browser.close()
        server.shutdown()
    if failures:
        sys.exit('FAILED ' + ', '.join(failures))


def expand_workspace(page):
    """Prepare a fully visible workbench for tests that edit several panels at once."""
    page.evaluate("""() => {
        for (const summary of document.querySelectorAll('details.panel:not(#references):not([hidden]):not([open]) > summary'))
            summary.click()
    }""")


def open_workspace(page, chooser, path):
    before = page.evaluate_handle("document.querySelector('#parts button')")
    chooser.set_files(path)
    page.wait_for_function("previous => document.querySelector('#parts button') !== previous || document.querySelector('#notice').textContent",
                           arg=before, timeout=15000)
    before.dispose()
    expand_workspace(page)


def reference_button(page, file):
    """Expand only the matching board family in the reference library."""
    entry = page.locator(f'#design-list [data-design="{file}"]')
    group = page.locator('.design-family').filter(has=page.locator(f'[data-design="{file}"]'))
    if not group.evaluate('d => d.open'):
        group.locator('summary').click()
    return entry


class Rig:
    dismiss_dialogs = False

    def __init__(self, browser, url, touch, folder):
        self.browser, self.url, self.touch, self.folder = browser, url, touch, folder
        self.errors = []
        self.start()

    def start(self):
        self.p = self.browser.new_page(viewport=dict(width=360 if self.touch else 1360, height=800),
                                       is_mobile=self.touch, has_touch=self.touch)
        self.p.set_default_timeout(3000)
        self.p.on('pageerror', lambda e: self.errors.append(str(e)))
        self.p.on('dialog', lambda d: d.dismiss() if self.dismiss_dialogs else d.accept())
        self.p.goto(self.url)
        self.loc = self.p.locator
        self.loc('#parts button').first.wait_for(state='attached')
        expand_workspace(self.p)

    def expand(self):
        expand_workspace(self.p)

    def hit(self, item):
        if isinstance(item, str):
            item = self.loc(item)
        item.tap() if self.touch else item.click()

    def add(self, name):
        self.hit(self.loc('#parts button').filter(has_text=name).first)

    def wire(self, kind, **pins):
        self.p.get_by_label('Bus type').select_option(kind)
        self.hit('#add-bus')
        bus = self.loc('#bus-' + kind)
        self.hit(bus.get_by_text('Connect port'))
        for key, number in pins.items():
            bus.get_by_label(' · ' + key).first.select_option(f'GP{number}')
        return bus

    def load(self, button, path):
        with self.p.expect_file_chooser() as picker:
            self.hit(button)
        if button == '#open':
            open_workspace(self.p, picker.value, path)
        else:
            picker.value.set_files(path)

    def save(self, name):
        with self.p.expect_download() as grab:
            self.hit('#save')
        path = self.folder / (name + '.yaml')
        grab.value.save_as(path)
        return path

    def check(self):
        assert self.p.evaluate('document.documentElement.scrollWidth <= innerWidth'), 'overflow'
        assert not self.errors, self.errors

    def reopen(self, path, broken):
        original = path.read_bytes()
        for n in range(2):
            self.check()
            self.p.close()
            self.start()
            self.load('#open', path)
            for bus in ('spi', 'i2c'):
                self.hit(f'#bus-{bus} > summary')
                self.hit(f'#bus-{bus} .endpoint > summary')
            self.pins(broken, broken)
            assert bool(self.loc('.wire-alerts').count()) == broken
            if not broken:
                expect(self.loc('#bus-i2s')).to_be_visible()
            path = self.save(f'{broken}-{n}')
            assert path.read_bytes() == original, 'saved draft changed on reopen'
            self.check()

    def pins(self, broken, locked):
        for bus, pins in [('i2c', dict(SDA=6, SCL=7)),
                          ('spi', dict(SCK=2, MOSI=3, MISO=4, CS=6 if broken else 5))]:
            for key, number in pins.items():
                field = self.loc('#bus-' + bus).get_by_label(' · ' + key).first
                assert field.input_value() == f'GP{number}', key
                assert field.is_disabled() == (bus == 'i2c' or (key == 'CS' and locked)), key


def conflict(r):
    r.add('Raspberry Pi Pico')
    r.add('OLED')
    display = r.wire('i2c', SDA=6, SCL=7)
    for signal in ('SDA', 'SCL'):
        r.hit(display.get_by_text('Lock ' + signal, exact=True))
    r.add('microSD')
    card = r.wire('spi', SCK=2, MOSI=3, MISO=4, CS=6)
    r.hit(card.get_by_text('Lock CS', exact=True))
    r.hit('#project')
    r.pins(True, True)
    warning = card.locator('.warn').first.inner_text()
    assert all(word in warning for word in ('GP6', 'SDA', 'CS')), warning
    suggest = card.get_by_text('Find suggestions')
    r.hit(suggest)
    expect(card).to_contain_text('No local repair')
    broken = r.save('broken')
    assert "profile: pico\n" in broken.read_text()
    r.hit(card.get_by_text('Unlock CS', exact=True))
    r.pins(True, False)
    before = r.p.input_value('#source')
    assert 'cs: GP6' in before, before
    draft = r.save('unlocked').read_bytes()
    for decision in ('Decline', 'Accept'):
        r.hit(suggest)
        offer = card.locator('.proposal').filter(has_text='GP5').first
        assert r.p.input_value('#source') == before
        r.hit(offer.get_by_text(decision))
        if decision == 'Decline':
            r.pins(True, False)
            assert r.p.input_value('#source') == before
            assert draft == r.save('declined').read_bytes()
            assert r.loc('.wire-alerts').count()
    r.pins(False, False)
    assert r.p.input_value('#source') == before.replace('cs: GP6', 'cs: GP5')
    r.add('DAC')
    r.wire('i2s', BCLK=10, LRCLK=11, DIN=12)
    assert not r.loc('.wire-alerts').count()
    repaired = r.save('repaired')
    assert 'cs: GP6' in broken.read_text() and 'cs: GP5' in repaired.read_text()
    r.reopen(broken, True)
    r.reopen(repaired, False)


def address(r):
    r.add('Raspberry Pi Pico')
    r.add('OLED')
    bus = r.wire('i2c', SDA=6, SCL=7)
    message = 'address 0x3c is shared'
    assert message not in bus.inner_text()
    r.add('OLED')
    r.hit(bus.get_by_text('Connect port'))
    expect(bus.locator('.branch')).to_have_count(2)
    expect(r.loc('#wiring')).to_contain_text(message)
    r.check()
    r.load('#load', 'web/review/fixtures/panel.yaml')
    choices = bus.get_by_label('I²C address · Solder bridge')
    choices.first.select_option('60')
    choices.last.select_option('61')
    expect(bus).to_contain_text('Address 0x3d')
    expect(r.loc('#wiring')).not_to_contain_text(message)
    choices.last.select_option('60')
    expect(r.loc('#wiring')).to_contain_text(message)
    r.check()


def clocks(r):
    r.load('#load', 'web/examples/peer.yaml')
    expect(r.loc('#notice')).to_contain_text('Imported')
    r.load('#open', 'web/examples/tdm.yaml')
    r.hit('#bus-audio > summary')
    r.hit('#link-link > summary')
    clock = r.p.get_by_label('Peer clock role')
    expect(clock).to_have_value('follower')
    assert not r.loc('.wire-alerts').count()
    clock.select_option('driver')
    expect(r.loc('#wiring')).to_contain_text('must follow')
    r.check()
    clock.select_option('follower')
    assert not r.loc('.wire-alerts').count()
    r.check()


def virtual(r):
    r.load('#load', 'web/examples/host.yaml')
    expect(r.loc('#notice')).to_contain_text('Imported')
    r.load('#open', 'web/examples/virtual.yaml')
    expect(r.loc('#blocks')).to_contain_text('Browser')
    expect(r.loc('#add-bus, #wiring select')).to_have_count(0)
    assert 'GP6' not in r.loc('#wiring').inner_text()
    r.check()


cases = [conflict, address, clocks, virtual]
if __name__ == '__main__':
    run()
