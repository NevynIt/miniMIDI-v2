"""File and in-memory prefix tests. No server, operator or real devices."""
from pathlib import Path
import sys
import json
from urllib.parse import urlsplit
from playwright.sync_api import sync_playwright

lab = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(lab / 'tools'))
from serve import ASSETS  # noqa: E402

file = lab / "web/inspector.html"
assert ASSETS["/inspector.html"] == file
fixtures = json.loads((lab/"r26/results/traces.json").read_text())
origin = "https://labs.invalid"
prefix = "/minimidi/probe-hub/"
errors, requests = [], []
# Only the static header is needed to exercise navigation. Keep all other
# scripts, the camera and the operator out of this isolated browser.
index = ASSETS["/index.html"].read_text().split("</header>")[0]
index = index.replace('<script defer src="./bench.js"></script>', '') + "</header></body></html>"
assets = {
    "/minimidi": ("text/html", "<title>Labs index</title>"),
    prefix: ("text/html", index),
    prefix+"bench.css": ("text/css", ASSETS["/bench.css"].read_text()),
    prefix+"inspector.html": ("text/html", file.read_text()),
}


def route(request):
    address = urlsplit(request.request.url)
    if address.scheme == "file" and Path(address.path) == file:
        request.continue_()
        return
    if address.hostname != 'labs.invalid' or address.path not in assets:
        errors.append(request.request.url)
        request.abort()
        return
    requests.append(address.path)
    mime, content = assets[address.path]
    request.fulfill(content_type=mime+"; charset=utf-8", body=content)


def check_size(page, width):
    page.set_viewport_size(dict(width=width, height=890))
    page.wait_for_timeout(70)
    sizes = page.evaluate("""() => [document.documentElement.scrollWidth,
        ...[...document.querySelectorAll('header,.panel,.tools,#readout,#events,#follow,#paths,.timebar')]
          .filter(e=>e.scrollWidth>e.clientWidth+1).map(e=>e.id||e.className)]""")
    assert sizes == [width], sizes
    assert not page.locator('#error').is_visible()


with sync_playwright() as pw:
    browser = pw.chromium.launch(headless=True, args=[
        "--disable-background-networking", "--disable-device-discovery",
        "--disable-audio-output", "--mute-audio",
    ])
    page = browser.new_page(offline=True, service_workers="block")
    page.set_default_timeout(3000)
    page.route("**/*",route)
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.on("websocket", lambda _: errors.append("socket"))
    page.on("console", lambda m: errors.append(m.text) if m.type=="error" else None)
    page.add_init_script("""(() => {
      const deny = name => () => { console.error(name); throw Error(name); };
      for(const name of ['Audio','AudioContext','OfflineAudioContext','WebSocket','fetch'])
        Object.defineProperty(window,name,{get:deny(name)});
      for(const name of ['mediaDevices','requestMIDIAccess','usb','serial'])
        Object.defineProperty(navigator,name,{get:deny(name)});
      HTMLMediaElement.prototype.play=deny('play');
    })()""")
    page.goto(file.as_uri())
    assert page.locator("#engine").inner_text().startswith("WASM")
    assert not page.locator('audio,video,iframe').count()
    assert not requests
    for w in [1440,1120,920,890,770,640,390,350,320]:
        check_size(page,w)
    for width in [1280,360]:
        check_size(page,width)
        def click(selector):
            page.locator(selector).first.click()

        def value(selector):
            return page.locator(selector).inner_text()

        def number(selector):
            return int(value(selector))

        def load(scene):
            click(f'[data-scene="{scene}"]')

        for name in ['silence','attack','echo','tie','chord','burst']:
            load(name)
            item = fixtures[name]
            assert number('#count') == item['rows']
            assert page.evaluate("data.lost") == item['lost']
            assert page.evaluate("Array.from(data.stats.slice(8,11))")==[
                item['clips'],item['first_clip'],item['changed']]
            assert page.locator('#lost').is_visible() == bool(item['lost'])
        assert "48 matching" in value('#lost')
        page.select_option('#port','4')
        # Three CCs plus the 96-write burst. The fourth extra row is a repeat.
        assert page.evaluate("data.lost")==35
        assert page.evaluate("data.events.every(e=>e.port===4)")
        click('#flood')
        assert number('#count')==3 and not page.locator('#lost').is_visible()
        load('silence')
        assert value('#rmsD')=='−∞' and value('#freqW')=='—' and page.locator('#empty').is_visible()
        load('tie')
        rows = page.locator("#events tbody tr")
        assert "off" in rows.nth(0).inner_text() and "on" in rows.nth(1).inner_text()
        assert rows.nth(0).locator("button").inner_text()==rows.nth(1).locator("button").inner_text()=="103200"
        rows.nth(1).locator('button').click()
        assert 'on' in value('#name') and '90 45 5A' in value('#bytes')
        assert page.locator('#events tbody tr.related').count()==3
        load('attack')
        for f in [19200,19296,19392,31392,19200]:
            click(f'#paths [data-frame="{f}"]')
            assert number('#pos')==f and page.locator('#events tbody tr.match').count()==1
        load('echo')
        assert value('#rmsD')=='−∞' and value('#rmsW')!='−∞' and number('#pos')==31392
        assert page.locator('#gain').is_disabled()
        page.select_option('#lane','1')
        assert 'Pan' in value('#controlValue')
        page.select_option('#link','3')
        assert value('#before')=='C echo'
        for mode in ['diff','wet','dry','both']:
            click('[data-view="'+mode+'"]')
            assert page.locator('[data-view="'+mode+'"]').get_attribute('aria-pressed')=='true'
        load('chord')
        # A previous repeat and the four returned notes occupy the same instant.
        assert page.evaluate("data.events.filter(e=>e.frame===175392).map(e=>e.port)") == [3,3,3,3,5]
        page.locator('#gain').press('Home')
        assert value('#clip')=='No clipping'
        click('#reset')
        assert '263' in value('#clip')
        click('#events button')
        assert number('#pos')==175200
        click('#clip')
        assert number('#pos')==175736 and value('#wetValue')=='Wet 32767'
        page.locator('#screen').press('Shift+ArrowRight')
        assert number('#pos')==175768
        page.select_option('#size','256')
        assert number('#pos')==175768
        page.locator('#screen').press('Home')
        assert number('#pos')==int(page.input_value('#start'))
        page.locator('#screen').press('End')
        assert number('#pos')==int(page.input_value('#start'))+255
        page.locator('#screen').click(position={'x':90,'y':70})
        assert int(page.input_value('#start')) < number('#pos') < int(page.input_value('#start'))+255
        click('#next')
        click('#prev')
        page.fill('#start','239999')
        page.locator('#start').press('Enter')
        assert page.input_value('#start')=='239744'
        assert page.locator('#next').is_disabled()
        page.locator('#position').press('Home')
        assert page.input_value('#start')=='0' and page.locator('#prev').is_disabled()
        page.locator('#fft').hover()
        assert 'Hz' in value('#freqTitle')
        click('#timingLink')
        assert page.locator('#times tbody tr').count()==4 and page.locator('#times').is_visible()
        assert '192 of 192' in value('#analysisCost')
        check_size(page,width)
        print(f'{width}px · scenes, route, samples, FFT, CC pressure, ties, cursor and timing passed')
    assert not requests
    for w in [1150,940,865,740,390,320]:
        page.goto(origin+prefix)
        page.set_viewport_size(dict(width=w,height=880))
        assert page.evaluate("document.documentElement.scrollWidth<=innerWidth")
        page.get_by_role('link', name='Inspector', exact=True).click()
        assert page.url==origin+prefix+'inspector.html'
        assert number('#count')==16
        page.keyboard.press('Tab')
        assert page.evaluate('document.activeElement.className') == 'brand'
        page.keyboard.press('Enter')
        page.wait_for_url(origin+'/minimidi')
    assert not errors, errors[:4]
    print('Local file and mock Labs prefix passed. No external, device or playback calls.')
    browser.close()
