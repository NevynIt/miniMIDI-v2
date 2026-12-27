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
        page.locator('a[href="#r275"]').click()
        panel = page.locator("#r275")
        assert page.locator(".brand").first.get_attribute("href") == "/minimidi"
        assert panel.evaluate("el=>el.scrollWidth<=el.clientWidth")
        import json
        root=Path(__file__).parent
        for p in range(2):
            for b in range(4):
                record=json.loads((root/f'm{p}{b}.json').read_text())
                for m in range(8):
                    panel.evaluate("""(el,[p,b,m])=>{
                    const s=el.querySelectorAll('select'), i=el.querySelectorAll('input');
                    s[0].selectedIndex=p;s[1].selectedIndex=b;s[2].selectedIndex=m<2?0:Math.floor(m/2)-1;
                    i[0].checked=m>=2;i[1].checked=m%2;i[2].value=32;
                    i[2].dispatchEvent(new Event('input',{bubbles:true}));
                    }""",[p,b,m])
                    result=panel.locator('.sample').inner_text()
                    assert all(str(record[key][m][-1])+' cycles' in result for key in ['rows','span'])
        panel.locator('[type=range]').press('Home')
        assert 'Trial 1 ·' in panel.locator('.sample').inner_text()
        assert not errors,errors
        print(width,'PASS all 64 groups and keyboard')
    browser.close()
