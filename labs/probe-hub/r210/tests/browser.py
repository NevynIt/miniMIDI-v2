"""Static server only. Match all actual control events against the C trace."""
import sys,csv
from playwright.sync_api import sync_playwright
base=sys.argv[1].rstrip('/')+'/'
with open('golden.csv') as f:
    rows=list(csv.DictReader(f))
with sync_playwright() as pw:
    browser=pw.chromium.launch(args=['--mute-audio','--no-sandbox'])
    for width in (360,1280):
        page=browser.new_page(viewport={'width':width,'height':920})
        errors=[]
        page.on('pageerror',lambda e: errors.append(str(e)))
        page.route('**/*',lambda r:r.continue_() if r.request.url.startswith(base) else r.abort())
        page.goto(base+'#r210')
        page.wait_for_selector('#hc-rows div',timeout=5000)
        log=page.locator('#hc-rows')
        assert page.locator('#r210').evaluate('e=>e.scrollWidth<=e.clientWidth')
        assert page.locator('.brand').get_attribute('href')=='/minimidi'
        page.locator('#hc-next').click()
        assert log.inner_text().count('synthetic')==4
        assert 'Disconnect' in log.inner_text()
        page.locator('#r210').screenshot(path=f'build/host-{width}.png')
        for i in range(4):
            page.locator('#hc-pick').select_option(index=i)
            page.locator('#hc-all').click()
            events=[r for r in rows if int(r['fixture'])==i and int(r['kind'])]
            assert log.locator('div').count()==len(events)
            assert log.locator('div span:first-child').all_text_contents()==[r['frame'] for r in events]
            if i==1:assert '-1 ticks' in log.inner_text() and 'Absolute 49152' in log.inner_text()
            if i==2:
                page.locator('#hc-adc').fill('4500')
                assert '5 V · ADC 4500 · cal 7 · clipped' in log.inner_text()
                page.locator('#hc-adc').fill('0')
                assert '-5 V · ADC 0 · cal 7 · clipped' in log.inner_text()
            if i==3:assert 'Stale session refused' in page.locator('#hc-status').inner_text()
        page.locator('#hc-reset').click()
        assert log.locator('div').count()==1
        assert not errors,errors
        print(width,'px · all sequences, event frames, clipping, stale release, reset and Labs link passed')
        page.close()
    browser.close()
