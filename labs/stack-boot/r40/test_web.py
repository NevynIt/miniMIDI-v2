from playwright.sync_api import sync_playwright, expect

with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--no-sandbox"])
    for width in (360,1280):
        page=browser.new_page(viewport={"width":width,"height":920})
        page.set_default_timeout(3000)
        page.goto("http://127.0.0.1:8102/")
        page.click('a[href="r40.html"]')
        expect(page.locator('#time')).to_have_text('910.65 ms')
        for i,value in enumerate(['1584.55','49.45','1575.33','910.65','61.77']):
            page.select_option('#attempt',index=i)
            expect(page.locator('#time')).to_have_text(value+' ms')
            assert page.evaluate('document.documentElement.scrollWidth') == width
        expect(page.locator('#detail')).to_contain_text('49.58 ms')
        assert page.request.get('http://127.0.0.1:8102/session.py').status==404
        page.route('**/minimidi',lambda route:route.fulfill(body="Labs"))
        page.press('nav a','Enter')
        expect(page).to_have_url('http://127.0.0.1:8102/minimidi')
        page.close()
        print(width,'passed')
    browser.close()
