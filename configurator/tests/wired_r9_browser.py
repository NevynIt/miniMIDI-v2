"""From configurator, replay the reference against the local static files only."""
from functools import partial
from http.server import ThreadingHTTPServer
from pathlib import Path
from tempfile import TemporaryDirectory
from threading import Thread

from playwright.sync_api import sync_playwright
from replay_browser import Rig, Static, reference_button


with ThreadingHTTPServer(('127.0.0.1', 0), partial(Static, directory='web')) as server:
    Thread(target=server.serve_forever, daemon=True).start()
    with sync_playwright() as pw, TemporaryDirectory() as folder:
        browser = pw.chromium.launch()
        for touch in (False, True):
            rig = Rig(browser, f'http://127.0.0.1:{server.server_port}/', touch, Path(folder))
            rig.hit('#references > summary')
            rig.hit(reference_button(rig.p, 'wired-r9.yaml'))
            rig.loc('#bus-tdmBus').wait_for(state='attached')
            rig.expand()
            rig.check()
            saved = rig.save('wired')
            assert 'GP36' in saved.read_text() and 'charlieToAlpha' in saved.read_text()
            rig.p.close()
            rig.start()
            rig.load('#open', saved)
            rig.loc('#bus-tdmBus').wait_for(state='attached')
            rig.check()
            assert rig.save('reopened').read_bytes() == saved.read_bytes()
            rig.p.close()
            print('PASS', 'touch' if touch else 'desktop')
        browser.close()
    server.shutdown()
