"""Replay the static build in Chromium without a server."""
from pathlib import Path
import sys
from playwright.sync_api import sync_playwright

root = Path(sys.argv[1]).resolve()
with sync_playwright() as pw:
    browser = pw.chromium.launch()
    for width in (320, 1120):
        page = browser.new_page(viewport={"width": width, "height": 780})
        errors = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.add_init_script("""{
          const start = AudioBufferSourceNode.prototype.start;
          AudioBufferSourceNode.prototype.start = function(...args) {
            window.voice = this;
            return start.apply(this,args);
          };
          const create = AudioContext.prototype.createGain;
          AudioContext.prototype.createGain = function() {
            const node = create.call(this); window.master ||= node; return node;
          };
        }""")
        page.goto((root / 'index.html').as_uri())
        page.wait_for_selector('#play:enabled', timeout=5000)
        assert page.evaluate('document.documentElement.scrollWidth <= innerWidth')
        assert page.evaluate('!window.voice && !window.master')
        page.keyboard.press('Tab')
        assert page.evaluate("document.activeElement.getAttribute('href')") == '/minimidi'
        page.keyboard.press('Tab')
        page.keyboard.press('Enter')
        page.wait_for_function("window.voice && voice.context.state === 'running'")
        assert page.evaluate("""() => {
          window.original = voice.buffer.getChannelData(0).slice();
          return original.length === 92160 && original.every(Number.isFinite)
            && original.some(x => Math.abs(x) > .05);
        }""")
        page.check('#edit')
        assert page.evaluate("original.some((v,i)=>v !== voice.buffer.getChannelData(0)[i])")
        page.check('#solo')
        page.select_option('#time','1')
        assert '180 blocks ago' in page.inner_text('#route')
        page.click('#mute')
        page.wait_for_function('master.gain.value < .001')
        page.click('#mute')
        page.wait_for_function('master.gain.value > .3')
        page.click('#play')
        assert page.inner_text('#status').startswith('Paused.')
        page.click('#play')
        page.select_option('#time','5')
        assert page.is_disabled('#play') and 'four-step limit' in page.inner_text('#error')
        page.select_option('#time','4')
        page.click('#play')
        page.click('#stop')
        assert page.inner_text('#beat') == 'Step 1 of 16'
        page.click('#play')
        page.wait_for_function("document.querySelector('#play').textContent === 'Pause'")
        page.evaluate('window.melody = voice')
        # Starting one block late changes which sample the reader sees.
        for _ in range(4):
            page.click('#advance')
        page.click('#read')
        assert 'sample is 0.' in page.inner_text('#result')
        page.click('#clear')
        assert page.input_value('#offset') == '-1'
        assert page.locator('#trace li').count() == 1
        for index in (7, 6, 5, 4):
            if index != 7:
                page.click('#advance')
            assert page.locator('#cells b').nth(index).inner_text() == '12000'
        page.click('#read')
        assert '12000' in page.inner_text('#result')
        page.click('#write')
        page.click('#read')
        assert '-6000' in page.inner_text('#result')
        for n in ('3','-6'):
            page.fill('#offset',n)
            page.click('#write')
            assert 'No sample changed' in page.inner_text('#result')
            assert page.locator('#cells b').nth(4).inner_text() == '-6000'
        page.fill('#offset','-1')
        page.click('#read')
        assert '-6000' in page.inner_text('#result')
        page.click('#clear')
        assert page.locator('#cells b').nth(7).inner_text() == '12000'
        assert page.evaluate('voice === melody')
        assert page.inner_text('#play') == 'Pause'
        page.click('#reset')
        assert page.inner_text('#status').startswith('Stopped')
        assert not page.is_checked('#solo') and page.input_value('#volume') == '35'
        assert page.input_value('#time') == '3' and not page.is_checked('#edit')
        assert 'Block 0' in page.inner_text('#now')
        assert page.evaluate('document.documentElement.scrollWidth <= innerWidth')
        with page.expect_download() as download:
            page.click('[download]')
        assert download.value.path().read_bytes() == (root/'windows-demo.zip').read_bytes()
        assert not errors, errors
        print(width, 'passed')
        page.close()
    # Exercise the authenticated return path on a synthetic static origin.
    page = browser.new_page()
    page.route("https://labs.test/**", lambda route: route.fulfill(
        body="Labs" if route.request.url.endswith("/minimidi") else
        (root / route.request.url.split("/")[-1]).read_bytes(),
        content_type="text/html" if route.request.resource_type == "document"
        else "text/css" if route.request.resource_type == "stylesheet" else "text/javascript"))
    for action in ("click", "keyboard"):
        page.goto("https://labs.test/library/demo/index.html")
        if action == "click":
            page.click("header svg")
        else:
            page.focus("header a")
            page.keyboard.press("Enter")
        page.wait_for_url("https://labs.test/minimidi", timeout=3000)
    print("Labs return passed")
    browser.close()
