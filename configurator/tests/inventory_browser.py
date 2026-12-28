"""Run from configurator with the project browser venv. No device or network access."""
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import csv
import json
from pathlib import Path
from threading import Thread

from playwright.sync_api import sync_playwright, expect


class Quiet(SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


def data():
    boards = [json.loads(p.read_text()) for p in Path('web/inventory').glob('*.json')]
    assert len(boards) == 12
    for board in boards:
        parts = board['parts']
        assert len({p['ref'] for p in parts}) == len(parts)
        assert any(p['ref'] == 'J100' and p['pins'] for p in parts)
        root = Path('../hardware') / board['folder']
        assert all((root / file).is_file() for file in board['sources'])
        pcb = next(root.glob('*.kicad_pcb')).read_text()
        assert sum(bool(p['footprint']) for p in parts) == pcb.count('(footprint "')
        assert sum(len(p['pins']) for p in parts) == pcb.count('(pad ')
        if board['id'] == 'compute':
            refs = {p['ref'] for p in parts}
            with (root / 'candidate_pin_connections.csv').open() as stream:
                board['extra'] = len({row['Ref'] for row in csv.DictReader(stream)} - refs)
    return boards


def trial(browser, url, touch, boards):
    p = browser.new_page(viewport={'width': 360 if touch else 1360, 'height': 800},
                         has_touch=touch, is_mobile=touch)
    errors = []
    p.on('pageerror', lambda e: errors.append(str(e)))
    p.set_default_timeout(2100)
    p.goto(url, wait_until='networkidle')
    p.evaluate("""async () => {
      const library = await import('./inventory/index.mjs')
      const box = document.createElement('details')
      const slot = document.createElement('div')
      box.append(slot)
      document.body.replaceChildren(box)
      window.selectBoard = library.mountInventory(slot)
      await window.selectBoard('codec')
    }""")
    picker = p.get_by_role('combobox', name='Board', exact=True)
    expect(picker).to_be_visible()
    query = p.get_by_role('searchbox')
    query.fill('TLV320AIC3101')
    hit = lambda item: item.tap() if touch else item.click()
    hit(p.locator('summary').filter(has_text='U1 · TLV320'))
    hit(p.get_by_role('button', name='BCLK', exact=True).first)
    expect(p.locator('[tabindex="-1"]')).to_contain_text('J100 · pad 2')
    hit(p.get_by_role('button', name='Close net'))
    query.fill('missing-device-999')
    expect(p.get_by_role('status')).to_contain_text('No matching')
    for board in boards:
        p.evaluate('id => window.selectBoard(id)', board['id'])
        expect(picker).to_have_value(board['id'])
        total = len(board['parts']) + board.get('extra', 0)
        expect(p.get_by_role('status')).to_contain_text(f'of {total} matching')
        if total > 20:
            hit(p.get_by_role('button', name='Show more parts'))
            expect(p.get_by_role('status')).to_contain_text(str(min(40, total)) + ' of')
        if board['id'] == 'compute':
            query.fill('SWCLK_LOCAL')
            hit(p.locator('summary').filter(has_text='LINK_SWCLK_1'))
            hit(p.get_by_role('button', name='SWCLK_LOCAL', exact=True).first)
            for contact in ['U1 · pad 27', 'LINK_SWCLK_2 · pad 1', 'LINK_SWCLK_3 · pad 1']:
                expect(p.locator('[tabindex="-1"]')).to_contain_text(contact)
        query.fill('J100')
        hit(p.locator('summary').filter(has_text='J100 ·').first)
        assert p.evaluate('document.documentElement.scrollWidth <= innerWidth'), board['id']
    assert not errors, errors
    p.close()
    print('PASS', 'touch' if touch else 'desktop', 'all boards, search, net trace and overflow')


if __name__ == '__main__':
    boards = data()
    with ThreadingHTTPServer(('127.0.0.1', 0), partial(Quiet, directory='web')) as server, sync_playwright() as pw:
        Thread(target=server.serve_forever, daemon=True).start()
        browser = pw.chromium.launch()
        for touch in (False, True):
            trial(browser, f'http://127.0.0.1:{server.server_port}/', touch, boards)
        browser.close()
        server.shutdown()
