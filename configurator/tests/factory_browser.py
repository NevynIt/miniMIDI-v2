"""Replay factory and manual paths in an isolated offline workspace."""
from functools import partial
from http.server import ThreadingHTTPServer
from pathlib import Path
from tempfile import TemporaryDirectory
from threading import Thread

from playwright.sync_api import sync_playwright, expect
from replay_browser import Rig, Static


def replay(r):
    r.load('#open', 'web/designs/compute-pair.yaml')
    expect(r.loc('#checklist')).to_contain_text('61 built-in signals')
    expect(r.loc('#checklist')).to_contain_text('0 jumper wires to fit')
    expect(r.loc('.wire-card')).to_have_count(0)
    expect(r.loc('#handoff')).to_contain_text('Built-in · Connected · unverified')
    r.hit('#checklist summary')
    expect(r.loc('#checklist button')).to_have_count(61)
    r.check()
    r.load('#open', r.save('compute'))
    expect(r.loc('#checklist')).to_contain_text('61 built-in signals')
    r.load('#open', 'web/designs/pico-display.yaml')
    expect(r.loc('.wire-card')).to_have_count(2)
    r.hit(r.loc('.wire-card input').first)
    r.load('#open', r.save('pico'))
    expect(r.loc('#checklist')).to_contain_text('1 pending')
    expect(r.loc('.wire-card input').first).to_be_checked()
    r.check()
    r.p.close()


if __name__ == '__main__':
    with ThreadingHTTPServer(('127.0.0.1', 0), partial(Static, directory='web')) as server:
        Thread(target=server.serve_forever, daemon=True).start()
        url = f'http://127.0.0.1:{server.server_port}/'
        with sync_playwright() as pw, TemporaryDirectory() as tmp:
            browser = pw.chromium.launch()
            for touch in (False, True):
                replay(Rig(browser, url, touch, Path(tmp)))
                print('PASS', 'touch' if touch else 'desktop')
            browser.close()
        server.shutdown()
