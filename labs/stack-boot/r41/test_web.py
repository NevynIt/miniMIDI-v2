"""Test only local read-only summaries."""
from playwright.sync_api import sync_playwright,expect
import json
from pathlib import Path
large=json.loads((Path(__file__).parent/'full/results/times.json').read_text())
uart=json.loads((Path(__file__).parent.parent/'r73/results/times.json').read_text())
with sync_playwright() as pw:
    browser=pw.chromium.launch(args=['--no-sandbox'])
    for width in (360,1280):
        page=browser.new_page(viewport={'width':width,'height':920})
        page.set_default_timeout(4000)
        page.goto('http://127.0.0.1:8102/')
        page.click('a[href="r41.html"]')
        expect(page.locator('#uartTime')).to_have_text(f"{sum(uart['sendMs'])/1000:.2f} s")
        expect(page.locator('#busTime')).to_have_text('180.86 s')
        expect(page.locator('#comparisonRows tr')).to_have_count(7)
        expect(page.locator('#comparisonRows')).to_contain_text(f"{uart['bootMs'][1]/1000:.3f} s")
        expect(page.locator('#time')).to_have_text('892.58 ms')
        for k,t in [('restart','63.30'),('accept','83.47'),('deny','—'),('retry','—')]:
            page.select_option('#case',k)
            expect(page.locator('#time')).to_contain_text(t)
        expect(page.locator('#healthy')).to_have_text(f"{large['bootMs'][2]:.2f} ms")
        expect(page.locator('#checkpoint')).to_contain_text('four sectors left')
        page.press('#sector','End')
        expect(page.locator('#sectorInfo')).to_contain_text('1,458,176 bytes')
        page.press('#sector','Home')
        expect(page.locator('#sectorInfo')).to_contain_text('Sector 0 ')
        closed = page.locator("details:not([open]) summary")
        for _ in range(closed.count()):
            closed.first.click()
        assert page.evaluate('document.documentElement.scrollWidth')==width
        assert page.request.get('http://127.0.0.1:8102/full/physical.py').status==404
        page.route('**/minimidi',lambda route:route.fulfill(body='Labs'))
        page.press('nav a','Enter')
        expect(page).to_have_url('http://127.0.0.1:8102/minimidi')
        page.close()
        print(width,'passed')
    browser.close()
