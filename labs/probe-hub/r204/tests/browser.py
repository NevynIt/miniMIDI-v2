"""Use the hosted lab over its container address, with no external requests."""
from playwright.sync_api import sync_playwright
from pathlib import Path
import sys
base=sys.argv[1].rstrip('/')+'/'
with sync_playwright() as pw:
    browser=pw.chromium.launch(args=['--mute-audio','--no-sandbox'])
    for width in (360,1280):
        page=browser.new_page(viewport={'width':width,'height':860})
        errors=[]
        page.on('pageerror',lambda e: errors.append(str(e)))
        page.route('**/*',lambda r:r.continue_() if r.request.url.startswith(base) else r.abort())
        page.goto(base+'#r204')
        out=page.locator('#t-out')
        page.wait_for_selector('#t-out[data-match=true]',timeout=5000)
        assert page.locator('#r204').evaluate('e=>e.scrollWidth<=e.clientWidth')
        assert page.locator('.brand').get_attribute('href')=='/minimidi'
        assert '+31 [B0 01 67]' in out.inner_text()
        page.locator('#t-step').click()
        assert out.get_attribute('data-match')=='false'
        assert '+0 [B0 01 67] · +0 [B0 4A 1C]' in out.inner_text()
        page.locator('#t-reset').click()
        for i in range(8):
            page.locator('#t-case').select_option(index=i)
            assert out.get_attribute('data-match')=='true'
            assert ('Rejected' in out.inner_text())==(i>=5)
        page.locator('#t-case').select_option(index=0)
        page.locator('#r204').screenshot(path=f'build/host-{width}.png')
        assert not errors,errors
        print(width,'px · all 8 golden cases, 31→32, reset and Labs link passed')
        page.close()
    browser.close()
