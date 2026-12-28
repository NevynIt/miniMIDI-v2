from http.server import ThreadingHTTPServer,SimpleHTTPRequestHandler
from threading import Thread
from pathlib import Path
from functools import partial
from playwright.sync_api import sync_playwright
site=Path('../../web')
for file in ['index.html','golden.csv','adapters.hpp']:
    assert (site/'V03'/file).read_bytes()==Path(file).read_bytes()
with ThreadingHTTPServer(('127.0.0.1',0),partial(SimpleHTTPRequestHandler,directory=str(site))) as srv, sync_playwright() as pw:
    Thread(target=srv.serve_forever,daemon=True).start()
    browser=pw.chromium.launch(args=['--mute-audio','--no-sandbox'])
    base=f'http://127.0.0.1:{srv.server_port}/'
    for width in [320,1200]:
        p=browser.new_page(viewport=dict(width=width,height=800))
        p.set_default_timeout(4000)
        p.add_init_script('window.AudioContext=class extends AudioContext{constructor(){super({sinkId:{type:"none"}})}}')
        assert p.goto(base).ok
        assert p.goto(base+'V03/').ok
        assert p.get_attribute('header a','href')=='/minimidi'
        assert p.evaluate('!ac && document.documentElement.scrollWidth<=innerWidth')
        for link in p.locator('footer a').all():
            name=link.get_attribute('href')
            assert p.request.get(base+'V03/'+name).body()==Path(name).read_bytes()
        for mask in ['3','2','1']:
            p.select_option('#part',mask)
            p.click('#play')
            p.wait_for_function('peak>0 && node && ac.currentTime>start+0.1')
            assert p.evaluate('parseInt(document.querySelector("output").textContent.split("·")[1])>=2')
            p.click('#mute')
            assert p.evaluate('gain.gain.value===0')
            p.click('#stop')
            assert p.evaluate('!node')
            p.click('#mute')
        print('PASS local HTTP, downloads, silent start, 3 mixes, progress, mute, stop',width)
        p.close()
    browser.close()
    srv.shutdown()
