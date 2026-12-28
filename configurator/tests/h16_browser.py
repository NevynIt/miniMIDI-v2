"""Independent expanded checks. Run from configurator with the browser venv."""
from pathlib import Path
from playwright.sync_api import expect
from replay_browser import reference_button, cases, run
from end_to_end_browser import fresh, progress, reuse

designs = Path('web/designs')


def reference(r, file):
    if not r.loc('#references').evaluate('d => d.open'):
        r.hit('#references > summary')
    entry = reference_button(r.p, file)
    r.hit(entry)
    name = (designs / file).read_text().split('name: ')[1].splitlines()[0]
    expect(r.loc('#name')).to_have_value(name)
    r.expand()
    r.check()


def reopen(r, name):
    saved = r.save(name)
    fresh(r, saved)
    expect(r.loc('#name')).to_have_value(saved.read_text().split('name: ')[1].splitlines()[0])
    assert saved.read_bytes() == r.save(name + '-again').read_bytes()
    r.check()


def editor(r):
    reference(r, 'isolated.yaml')
    r.hit('[data-instance="right"]')
    r.hit('.sections a[href="#project"]')
    src = r.loc('#source')
    expect(src).to_be_focused()
    expect(r.loc('#instance')).to_be_in_viewport()
    expect(r.loc('#instance')).to_have_value('right')
    r.loc('#instance').select_option('left')
    r.hit('.sections a[href="#diagram"]')
    expect(r.loc('[data-instance="left"]')).to_be_focused()
    r.hit('.sections a[href="#project"]')
    expect(r.loc('#instance')).to_have_value('left')
    src.fill(src.input_value().replace('I²C OLED', 'Stage meter'))
    blocks = r.loc('#blocks .block').filter(has_text='Stage meter')
    expect(blocks).to_have_count(2)
    src.fill('ports: [')
    expect(src).to_have_attribute('aria-invalid', 'true')
    r.hit('#project')
    src.fill('components: [')
    expect(blocks).to_have_count(2)
    expect(r.loc('#add-bus')).to_be_disabled()
    # Dismiss the actual replacement dialog instead of the runner's default accept.
    if not r.loc('#references').evaluate('d => d.open'):
        r.hit('#references > summary')
    r.dismiss_dialogs = True
    with r.p.expect_event('dialog') as prompt:
        r.hit(reference_button(r.p, 'base.yaml'))
    assert 'Replace this design' in prompt.value.message
    expect(src).to_have_value('components: [')
    r.hit('#profile')
    expect(src).to_have_value('ports: [')
    r.check()


def controllers(r):
    reference(r, 'alternative.yaml')
    text = (designs / 'alternative.yaml').read_text()
    text = text.replace('buses:', '- {id: extra, profile: oled, revision: 1}\nbuses:')
    text = text.replace('connections:', '- {id: second, type: i2c, controller: main}\nconnections:')
    text = text.replace('groups:', '- {id: other, bus: second, component: extra, port: display, pins: {sda: GP0, scl: GP1}}\ngroups:')
    src = r.loc('#source')
    src.fill(text)
    panel = r.loc('#handoff')
    expect(panel).to_contain_text('PIO-i2c')
    src.fill(text.replace('scl: GP1}', 'scl: GP5}'))
    expect(panel).to_contain_text('i2c0 cannot serve separate buses')
    expect(panel).not_to_contain_text('0x3c is shared')
    src.fill(text.replace('{sda: GP0, scl: GP1}', '{}'))
    r.hit('#bus-second > summary')
    r.hit('#link-other > summary')
    link = r.loc('#link-other')
    pair = link.get_by_label('Pin pair (SDA / SCL)')
    options = pair.locator('option').all_text_contents()[1:]
    pins = set(range(23)) | {26, 27, 28}
    expected = {f'i2c{a//2%2} · GP{a} / GP{b}' for a in pins for b in pins
                if a % 2 == 0 and b % 4 == a % 4 + 1}
    programmable = {f'PIO · GP{a} / GP{a+1}' for a in pins if a%2 and a+1 in pins}
    assert set(options) == expected | programmable and len(expected) == 84
    r.hit(link.get_by_text('Find suggestions'))
    offers = link.get_by_label('Suggested changes')
    labels = [s for s in offers.locator('option').all_text_contents() if ' / ' in s]
    assert {s for s in labels if not s.startswith('PIO')} == {s for s in expected if s.startswith('i2c1')}, labels
    assert 'PIO-i2c · GP1 / GP2' in labels
    before = src.input_value()
    offers.select_option(label='i2c1 · GP26 / GP27')
    assert src.input_value() == before
    r.hit(link.get_by_text('Accept', exact=True))
    expect(panel).to_contain_text('second uses main.i2c1')
    expect(panel).not_to_contain_text('cannot serve separate buses')
    assert 'sda: GP26' in src.input_value() and 'scl: GP27' in src.input_value()
    r.check()


def occupied(r):
    r.add('Raspberry Pi Pico')
    r.add('microSD')
    r.wire('spi', SCK=2, MOSI=3, MISO=4, CS=5)
    r.add('OLED')
    bus = r.wire('i2c')
    r.hit(bus.get_by_text('Find suggestions'))
    offers = bus.get_by_label('Suggested changes')
    labels = [s for s in offers.locator('option').all_text_contents() if ' / ' in s]
    occupied = {'GP2', 'GP3', 'GP4', 'GP5'}
    assert not [s for s in labels if occupied.intersection(s.split())], labels
    for label in ('i2c0 · GP8 / GP9', 'i2c1 · GP6 / GP7'):
        offers.select_option(label=label)
    r.hit(bus.get_by_text('Accept', exact=True))
    expect(bus.get_by_label(' · SDA')).to_have_value('GP6')
    expect(bus.get_by_label(' · SCL')).to_have_value('GP7')
    expect(r.loc('.wire-alerts')).to_have_count(0)
    r.check()


def paths(r):
    reference(r, 'isolated.yaml')
    panel = r.loc('#handoff')
    shared = '0x3c is shared'
    expect(panel).not_to_contain_text(shared)
    r.hit('#bus-rightBus > summary')
    bus = r.loc('#bus-rightBus')
    for ch in ('0', '1'):
        bus.get_by_label('Upstream path').select_option('select:' + ch)
        r.hit(bus.get_by_text('Change path'))
        if ch == '0':
            expect(panel).to_contain_text(shared)
            expect(r.loc('.wire-alerts')).to_contain_text(shared)
        else:
            expect(panel).not_to_contain_text(shared)
    src = r.loc('#source')
    text = (designs / 'isolated.yaml').read_text()
    src.fill(text.replace('bus: leftBus', 'bus: root'))
    expect(panel).to_contain_text(shared)
    src.fill(text.replace('channel: 1', 'channel: 4'))
    expect(panel).to_contain_text('requires channel 0 through 3')
    src.fill(text.replace('bus: root', 'bus: leftBus'))
    expect(panel).to_contain_text('loops through')
    expect(panel).to_contain_text('Incomplete design')
    src.fill(text)
    expect(panel).not_to_contain_text('loops through')
    reopen(r, 'twins')


def storage(r):
    reference(r, 'sdio.yaml')
    expect(r.loc('.wire-card')).to_have_count(6)
    panel = r.loc('#handoff')
    expect(panel).to_contain_text('requires PIO')
    r.hit(r.loc('.wire-card').filter(has_text='D3').get_by_text('Trace wire'))
    link = r.loc('#link-reader')
    for n, signal in enumerate(['CLK', 'CMD', 'D0', 'D1', 'D2', 'D3']):
        expect(link.get_by_label('main · ' + signal)).to_have_value(f'GP{16+n}')
    d3 = link.get_by_label('main · D3')
    d3.select_option('GP20')
    expect(r.loc('.wire-alerts')).to_contain_text('GP20')
    d3.select_option('GP21')
    expect(r.loc('.wire-alerts')).to_have_count(0)
    reopen(r, 'wide')


def codec(r):
    reference(r, 'base.yaml')
    panel = r.loc('#handoff')
    expect(panel).to_contain_text('sound.control')
    expect(panel).to_contain_text('0x18')
    expect(panel).to_contain_text('sound.audio')
    r.hit('#bus-stream > summary')
    r.hit('#link-pcm > summary')
    expect(r.loc('#link-pcm .wire-row')).to_have_count(4)
    expect(r.p.get_by_label('Peer clock role')).to_have_count(0)
    reopen(r, 'audio')
    expect(r.loc('#handoff')).to_contain_text('sound.audio')
    expect(r.loc('#handoff')).to_contain_text('sound.control')


def library(r):
    for file in sorted(designs.glob('*.yaml')):
        reference(r, file.name)
        expect(r.loc('.wire-alerts')).to_have_count(0)
        reopen(r, file.stem)


if __name__ == '__main__':
    cases.extend([progress, reuse, editor, controllers, occupied, paths, storage, codec, library])
    run()
