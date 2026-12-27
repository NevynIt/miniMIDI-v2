import sys
import csv
from pathlib import Path
from playwright.sync_api import sync_playwright

with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--no-sandbox", "--mute-audio", "--no-proxy-server"])
    for width in (390, 1280):
        page = browser.new_page(viewport={"width": width, "height": 850})
        errors = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.set_default_timeout(4000)
        page.goto(sys.argv[1])
        page.locator('a[href="#r280"]').click()
        panel = page.locator("#r280")
        assert page.locator(".brand").first.get_attribute("href") == "/minimidi"
        assert panel.evaluate("el=>el.scrollWidth<=el.clientWidth")
        play=panel.locator('button').first
        mute=page.locator('#sound')
        play.click()
        assert mute.get_attribute('aria-pressed')=='false'
        mute.click()
        for v in range(2):
            panel.locator('select').first.select_option(index=v)
            for i in range(4):
                panel.locator('select').last.select_option(index=i)
                import json
                raw=json.loads(Path(__file__).with_name(f'main{i+1}.json').read_text())['A']['pcm']
                assert f'Peak {max(map(abs,raw[256*v:256*v+256]))} ·' in panel.locator('[role=status]').inner_text()
            panel.locator('select').last.select_option(index=0)
            play.click()
            assert 'playing' in play.get_attribute('class')
            mute.click()
            assert 'playing' not in play.get_attribute('class')
            if v==0:mute.click()
        assert not errors,errors
        print(width,'PASS eight slices, opt-in and immediate mute')
    browser.close()
