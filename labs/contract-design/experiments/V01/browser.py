import threading,http.server
from pathlib import Path
from playwright.sync_api import sync_playwright
def handler(*args,**kw):
    return http.server.SimpleHTTPRequestHandler(*args,directory='../../web',**kw)
server=http.server.ThreadingHTTPServer(('127.0.0.1',0),handler)
threading.Thread(target=server.serve_forever,daemon=True).start()
with sync_playwright() as pw:
    b=pw.chromium.launch(args=['--mute-audio','--no-sandbox'])
    for width in [360,1280]:
        p=b.new_page(viewport={'width':width,'height':840})
        assert p.goto(f'http://127.0.0.1:{server.server_port}/V01/').ok
        assert p.locator('header a').first.get_attribute('href')=='/minimidi'
        assert p.evaluate('document.documentElement.scrollWidth<=innerWidth')
        for row in Path('build/native').read_text().splitlines():
            t,*v=row.split(',')
            p.locator('input').fill(t)
            assert p.locator('#cells b').all_text_contents()==v
        p.locator('select').select_option(index=1)
        assert '306 B' in p.locator('#cost').inner_text()
        for link in p.locator('nav a').all():
            with p.expect_download() as dl:link.click()
            assert dl.value.path().read_bytes()==Path(link.inner_text()).read_bytes()
        p.locator('header a').last.click()
        assert p.url.endswith('/')
        print(width,'PASS trace, costs, downloads and parent')
    b.close()
server.shutdown()
