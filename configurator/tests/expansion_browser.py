"""Run from configurator with the expanded static tree served at CONFIGURATOR_URL."""
import json
import os
from pathlib import Path
from tempfile import TemporaryDirectory
from playwright.sync_api import sync_playwright, expect
from replay_browser import reference_button, Rig
from end_to_end_browser import progress, reuse


def reference(r, file):
    if not r.loc('#references').evaluate('d => d.open'):
        r.hit('#references > summary')
    entry = reference_button(r.p, file)
    name = entry.locator('strong').inner_text()
    r.hit(entry)
    expect(r.loc('#name')).to_have_value(name)
    r.expand()
    r.check()


def panels(r):
    reference(r, 'isolated.yaml')
    r.hit('#bus-root > summary')
    original = r.loc('#source').input_value()
    for key in ('library', 'diagram', 'wiring', 'groups', 'checklist', 'handoff', 'project'):
        panel = r.loc('.panel').filter(has=r.loc('#' + key)) if key not in ('diagram', 'library') else r.loc('#' + key + ' > .panel').first
        r.hit(panel.locator(':scope > summary'))
        expect(panel).not_to_have_attribute('open', '')
        r.hit('.sections a[href="#' + key + '"]')
        expect(panel).to_have_attribute('open', '')
    r.hit('#diagram > .panel:first-child > summary')
    r.hit('.sections a[href="#diagram"]')
    expect(r.loc('#blocks')).to_be_visible()
    r.hit('article > .panel > summary')
    r.hit('.sections a[href="#project"]')
    expect(r.loc('#source')).to_have_value(original)
    expect(r.loc('#source')).to_be_focused()
    expect(r.loc('#bus-root')).to_have_attribute('open', '')
    assert r.p.evaluate('document.documentElement.scrollWidth <= innerWidth')
    r.check()


def context(r):
    reference(r, 'isolated.yaml')
    r.hit('[data-instance="left"]')
    expect(r.loc('#instance')).to_have_value('left')
    expect(r.loc('#caption')).to_contain_text('I²C OLED')
    r.hit('.sections a[href="#project"]')
    expect(r.loc('#source')).to_be_focused()
    expect(r.loc('#instance')).to_be_in_viewport()
    bar = r.loc('.sections').bounding_box()
    label = r.loc('label[for=instance]').bounding_box()
    assert label['y'] >= bar['y'] + bar['height'], 'Sticky header obscures the selected instance'
    r.loc('#instance').select_option('right')
    expect(r.loc('[data-instance="right"]')).to_have_attribute('aria-pressed','true')
    r.hit('.sections a[href="#diagram"]')
    expect(r.loc('[data-instance="right"]')).to_be_focused()
    r.hit('.sections a[href="#project"]')
    src = r.loc('#source')
    src.fill(src.input_value().replace('I²C OLED','Tour OLED'))
    expect(r.loc('#blocks .block').filter(has_text='Tour OLED')).to_have_count(2)
    src.fill('invalid: [')
    r.hit('#project')
    src.fill('draft: [')
    r.hit('#references > summary')
    r.hit(reference_button(r.p, 'sdio.yaml'))
    expect(r.loc('#name')).to_have_value('Pico • Twin displays')
    r.p.wait_for_function('window.promptText !== undefined')
    assert 'Replace this design' in r.p.evaluate('window.promptText')
    expect(src).to_have_value('draft: [')
    r.hit('#profile')
    expect(src).to_have_value('invalid: [')
    r.check()


def routing(r):
    reference(r,'alternative.yaml')
    r.hit('#bus-displayBus > summary')
    r.hit('#link-screenLink > summary')
    pair = r.p.get_by_label('Pin pair (SDA / SCL)')
    pair.select_option('GP6:GP7')
    assert 'sda: GP8' in r.p.input_value('#source')
    r.hit(r.p.get_by_text('Apply pair'))
    assert 'sda: GP6' in r.p.input_value('#source')
    expect(r.loc('#handoff')).to_contain_text('i2c1')
    reference(r,'isolated.yaml')
    r.hit('#bus-root > summary')
    r.hit('#link-select > summary')
    r.p.get_by_label('Switch channel').select_option('2')
    r.hit(r.p.get_by_text('Add branch'))
    expect(r.loc('#bus-selector-ch2')).to_contain_text('selector channel 2')
    r.hit('#bus-rightBus > summary')
    right=r.loc('#bus-rightBus')
    right.get_by_label('Upstream path').select_option('select:0')
    r.hit(right.get_by_text('Change path'))
    expect(r.loc('.wire-alerts')).to_contain_text('0x3c')
    right.get_by_label('Upstream path').select_option('select:1')
    r.hit(right.get_by_text('Change path'))
    expect(r.loc('#handoff')).not_to_contain_text('0x3c is shared')
    expect(r.loc('#checklist')).to_contain_text('selector channel 1')
    reference(r,'sdio.yaml')
    expect(r.loc('#bus-wide')).to_contain_text('SDIO')
    expect(r.loc('.wire-card')).to_have_count(6)
    r.hit(r.loc('.wire-card').filter(has_text='D3').get_by_text('Trace wire'))
    expect(r.loc('#link-reader').get_by_label('main · D3')).to_be_focused()
    reference(r,'base.yaml')
    r.hit('#bus-stream > summary')
    r.hit('#link-pcm > summary')
    expect(r.loc('#link-pcm .wire-row')).to_have_count(4)
    expect(r.p.get_by_label('Peer clock role')).to_have_count(0)
    expect(r.loc('#handoff')).to_contain_text('sound.control')
    expect(r.loc('#handoff')).to_contain_text('sound.audio')
    expect(r.loc('#checklist')).to_contain_text('audioMux channel')
    for item in json.loads(Path('web/designs/index.json').read_text()):
        reference(r,item['file'])


def pickers(r):
    r.add('Raspberry Pi Pico')
    r.add('OLED')
    bus = r.wire('i2c')
    r.hit('#project')
    original = r.p.input_value('#source')
    picker = bus.get_by_label('Pin pair (SDA / SCL)')
    r.hit(bus.get_by_text('Find suggestions'))
    offers = bus.get_by_label('Suggested changes')
    for menu in [picker, offers]:
        labels = [x for x in menu.locator('option').all_text_contents() if ' / ' in x]
        assert any('GP1 / GP2' in x and x.startswith('PIO') for x in labels)
        labels = [x for x in labels if not x.startswith('PIO')]
        assert len(labels) == 84, len(labels)
        assert all(x.startswith(('i2c0 · ', 'i2c1 · ')) for x in labels)
        pairs = [tuple(int(pin[2:]) for pin in text.split(' · ')[1].split(' / ')) for text in labels]
        adjacent = [p for p in pairs if p[1] == p[0]+1]
        assert pairs[:len(adjacent)] == adjacent
        assert (6,7) in pairs[:2] and (0,1) in adjacent and (8,9) in adjacent
        menu.select_option(label='i2c1 · GP26 / GP27')
        assert r.p.input_value('#source') == original
        menu.select_option(label='i2c0 · GP8 / GP9')
        assert r.p.input_value('#source') == original
    r.check()
    r.hit(bus.get_by_text('Accept', exact=True))
    assert 'sda: GP8' in r.p.input_value('#source')
    r.add('SDIO')
    wide = r.wire('sdio')
    r.hit(wide.get_by_text('Find suggestions'))
    r.hit(wide.get_by_text('Accept', exact=True))
    expect(wide).to_contain_text('SDIO')
    expect(wide).to_contain_text('GP21')
    r.check()


def build(r):
    r.add('Four-slot Base')
    r.add('TLV320AIC3101')
    r.wire('i2c',SDA=28,SCL=29)
    r.wire('tdm',BCLK=20,FS=21,DIN=22,DOUT=23)
    r.hit('#project')
    text=r.p.input_value('#source')
    assert 'peerPins' not in text and 'clock:' not in text
    expect(r.loc('#handoff')).to_contain_text('codecIO')
    r.check()


class DeclineRig(Rig):
    def start(self):
        super().start()
        self.p.evaluate('window.confirm = text => {window.promptText=text;return false}')

with sync_playwright() as pw, TemporaryDirectory() as tmp:
    browser=pw.chromium.launch()
    for touch in (False,True):
        for case in (panels,context,pickers,routing,build,progress,reuse):
            r=(DeclineRig if case is context else Rig)(browser,os.environ['CONFIGURATOR_URL'],touch,Path(tmp))
            case(r)
            r.p.close()
            print('PASS', 'touch' if touch else 'desktop',case.__name__,flush=True)
