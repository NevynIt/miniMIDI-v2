"""From configurator run with the browser venv. Includes both earlier demos."""
from pathlib import Path

from playwright.sync_api import expect
from replay_browser import cases, run

inputs = Path(__file__).parent / 'h11'
collision = 'address 0x3c is shared'


def fresh(r, file):
    r.check()
    r.p.close()
    r.start()
    r.load('#open', file)


def handoff(r, *items):
    r.hit('a[href="#handoff"]')
    panel = r.loc('#handoff')
    expect(panel).to_be_visible()
    expect(panel.locator('input, button, select, textarea, [contenteditable]')).to_have_count(0)
    for item in ('No hardware tested here', 'Fixed reservations', 'Pending firmware decisions', *items):
        expect(panel).to_contain_text(item, timeout=1500)
    r.check()


def check_wires(r, connected):
    cards = r.loc('.wire-card')
    data = cards.filter(has_text='SDA')
    clock = cards.filter(has_text='SCL')
    expect(data).to_contain_text('Locked')
    expect(data).to_contain_text('Pending')
    expect(data.locator('input')).not_to_be_checked()
    expect(clock).to_contain_text('Unlocked')
    expect(clock.get_by_label('Wire colour')).to_have_value('orange')
    assert clock.locator('input').is_checked() == connected
    for card in (data, clock):
        expect(card).to_contain_text('Verification: unverified')


def source(r):
    r.load('#open', inputs / 'source.yaml')
    expect(r.loc('#group-gauge')).to_contain_text('through')
    clock = r.loc('.wire-card').filter(has_text='SCL')
    clock.get_by_label('Wire colour').select_option('orange')
    r.hit(clock.locator('input'))
    check_wires(r, True)
    r.p.get_by_label('Filter by colour').select_option('orange')
    expect(r.loc('.wire-card')).to_have_count(1)
    expect(clock).to_be_visible()
    r.hit(r.p.get_by_text('Clear filters', exact=True))
    expect(r.loc('.wire-card')).to_have_count(2)


def progress(r):
    source(r)
    first = r.save('progress')
    path = first
    for n in range(2):
        fresh(r, path)
        expect(r.loc('#group-gauge')).to_be_visible()
        check_wires(r, True)
        handoff(r, 'core (primary)', 'meter.display (device 0x3c, native)',
                'through → aux', 'ribbon · SDA', 'GP6', 'GP7', 'aux uses core.i2c1',
                'aux DMA and IRQ allocation', 'orange · Marked connected · unverified',
                'Pending · unverified')
        path = r.save(f'again-{n}')
        assert first.read_bytes() == path.read_bytes(), 'progress changed across saves'
    r.hit(r.loc('.wire-card').filter(has_text='SCL').get_by_text('Trace wire'))
    pin = r.loc('#bus-aux').get_by_label(' · SCL')
    expect(pin).to_be_focused()
    pin.select_option('GP5')
    expect(r.loc('.wire-card').filter(has_text='SCL').locator('input')).not_to_be_checked()
    expect(r.loc('#handoff')).not_to_contain_text('Marked connected')


def reuse(r):
    source(r)
    with r.p.expect_download() as grab:
        r.hit(r.p.get_by_text('Export group', exact=True))
    part = r.folder / 'module.yaml'
    grab.value.save_as(part)
    fresh(r, inputs / 'receiver.yaml')
    expect(r.loc('#handoff')).to_contain_text('base (primary)')
    r.load(r.p.get_by_text('Import group YAML'), part)
    r.p.get_by_label('New instance ID').fill('copy')
    r.hit('#reuse')
    expect(r.loc('#group-copy')).to_contain_text('through')
    check_wires(r, False)
    expect(r.loc('#handoff')).not_to_contain_text(collision)
    r.hit('#bus-copy-aux > summary')
    bus = r.loc('#bus-copy-aux')
    expect(bus.locator('.endpoint')).to_have_count(0)
    r.hit(bus.get_by_text('Connect port', exact=True))
    for signal, pin in [('SDA', 'GP6'), ('SCL', 'GP7')]:
        bus.get_by_label(' · ' + signal).select_option(pin)
    for stage in ('joined', 'reopened'):
        expect(r.loc('#group-copy')).to_contain_text(collision)
        expect(r.loc('.wire-alerts')).to_contain_text(collision)
        handoff(r, 'base (primary)', 'through → copy-aux', 'copy-meter.display',
                'status.display', 'copy-ribbon · SDA', collision, 'Incomplete design')
        expect(r.loc('#handoff')).not_to_contain_text('Marked connected')
        if stage == 'joined':
            fresh(r, r.save('joined'))


if __name__ == '__main__':
    cases.extend([progress, reuse])
    run()
