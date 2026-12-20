from playwright.sync_api import sync_playwright,expect
from pathlib import Path
import json
data=json.loads((Path(__file__).parent/'results/r44.json').read_text())
with sync_playwright() as pw:
    browser=pw.chromium.launch(args=['--no-sandbox'])
    for width in (360,1280):
        page=browser.new_page(viewport={'width':width,'height':920})
        page.set_default_timeout(4000)
        page.goto('http://127.0.0.1:8102/')
        page.click('a[href="r44.html"]')
        for mode,route in [('T','tdm'),('U','uart'),('I','i2c')]:
            run=data['modes'][mode]
            page.click('#pick'+mode)
            expect(page.locator('#pick'+mode)).to_contain_text(f"{sum(run['sendMs'])/1000:.2f} s")
            page.press('#stage','Home')
            expect(page.locator('#command')).to_have_text(f"mm.update('B','sampler','{route}')")
            for i in range(1,10):
                page.press('#stage','ArrowRight')
                expect(page.locator('#position')).to_contain_text(f'Step {i+1} of 10')
                if i in (6,8):
                    trial='F' if i==6 else 'G'
                    expect(page.locator('#command')).to_contain_text(f'sampler {mode} {trial} '+data['sha256'])
                assert page.evaluate('document.documentElement.scrollWidth')==width
            page.press('#sector','End')
            expect(page.locator('#checkpoint')).to_contain_text('1,458,176 bytes')
            page.press('#sector','Home')
            expect(page.locator('#sectorLabel')).to_contain_text(f"Sector 0 · {run['sectorMs'][0]:.2f} ms")
        closed=page.locator('details:not([open]) summary')
        for _ in range(closed.count()): closed.first.click()
        assert page.evaluate('document.documentElement.scrollWidth')==width
        for path in ('trial.py','results/bench.txt','build/terminal'):
            assert page.request.get('http://127.0.0.1:8102/'+path).status==404
        page.route('**/minimidi',lambda route:route.fulfill(body='Labs'))
        page.press('nav a','Enter')
        expect(page).to_have_url('http://127.0.0.1:8102/minimidi')
        page.close()
        print(width,'passed')
    browser.close()
