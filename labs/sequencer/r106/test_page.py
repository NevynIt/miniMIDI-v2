"""Verify the shipped player as a standalone offline file. No media or external I/O."""
import csv
from pathlib import Path
import tempfile
import wave
import zlib

from playwright.sync_api import sync_playwright

out = Path("build/r106").resolve()
fixtures = Path("r106/fixtures")
with (fixtures / "bars.csv").open() as f:
    checks = {row['pass']: row for row in csv.DictReader(f) if row['bar'] == 'all'}


def seek(frame):
    page.locator('#position').evaluate('''(slider,f) => {
        slider.value=f;
        slider.dispatchEvent(new Event('input'));
    }''', frame)
    assert page.inner_text('#frame') == f'{frame:,} fr'


def get_file(selector):
    with page.expect_download() as download:
        page.click(selector)
    return download.value


with sync_playwright() as pw, tempfile.TemporaryDirectory() as tmp:
    browser = pw.chromium.launch(args=['--no-sandbox', '--mute-audio', '--disable-audio-output'])
    context = browser.new_context(offline=True, accept_downloads=True)
    context.set_default_timeout(6000)
    context.add_init_script('''
    for (const k of ['mediaDevices','requestMIDIAccess','serial','usb'])
        Object.defineProperty(navigator,k,{value:undefined});
    window.AudioContext=class Silent extends AudioContext {
        constructor(opts){ super({...opts,sinkId:{type:'none'}}); }
    };
    ''')
    page = context.new_page()
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.on("request", lambda r: errors.append(r.url) if r.url.startswith("http") else None)
    page.goto((out / 'Two-bars-clear.html').as_uri())
    page.wait_for_function('!document.querySelector("#play").disabled')
    assert page.inner_text('#sound') == 'Enable sound' and page.inner_text('#frame') == '0 fr'
    assert page.locator('#cells strong').all_text_contents() == ['D4', 'F4', 'A4', 'C5']
    assert page.locator('header a').first.get_attribute('href') == '/minimidi'
    page.click('#grid summary')
    page.wait_for_selector('#grid-results td')
    assert page.locator('#grid-results tr').all_text_contents() == [
        '0 ms0 ms4000 ms', '1 msNone4000 ms', '62 msNone4000 ms', '63 ms125 ms4125 ms']
    assert page.inner_text('#frame') == '0 fr'
    for w in [320, 360, 390, 480, 600, 630, 631, 720, 780, 781, 960, 1280]:
        page.set_viewport_size(dict(width=w, height=920))
        assert page.evaluate('document.documentElement.scrollWidth <= innerWidth'), w
        if w in (390, 1280):
            page.screenshot(path=out / f'proof-{w}.png', full_page=True)
    for name in ['Record', 'Loop', 'Break', 'Return']:
        page.click(f'.cues button:has-text("{name}")')
        frame = ['Record', 'Loop', 'Break', 'Return'].index(name)*192000
        assert page.inner_text('#frame') == f'{frame:,} fr'
        assert page.inner_text('#play') == 'Play'
    for frame, lamp in [(383952,'2'), (384000,'0'), (575952,'2'), (576000,'1')]:
        seek(frame)
        assert page.locator('#kit').get_attribute('data-state') == lamp
        assert page.locator('#bass').get_attribute('data-state') == lamp
    for frame, count in [(480, 1), (191952, 0), (192000, 1), (666000, 4), (719040, 4), (756000, 0)]:
        seek(frame)
        assert page.locator('.cell.active').count() == count
    seek(767000)
    page.click('#play')
    page.wait_for_function("document.querySelector('#play').innerText==='Replay'")
    assert page.inner_text('#frame') == '768,000 fr'
    page.click('#play')
    page.wait_for_timeout(150)
    page.click('#play')
    assert 0 < int(page.input_value('#position')) < 96000
    page.click('#reset')
    for i, (name, check) in enumerate(checks.items()):
        page.select_option('#pass', str(i))
        if i in (3, 4, 5):
            assert int(page.input_value('#position')) == {3:360000, 4:552000, 5:624000}[i]
        if i == 5:
            seek(672048)
            assert page.locator('.cell.active').count() == 4
            seek(672096)
            assert page.locator('.cell.active').count() == 0
            assert 'Panic' in page.inner_text('#action')
        render = get_file('#wav')
        assert render.suggested_filename == f'Two-bars-clear-{name}.wav'
        file = Path(tmp) / render.suggested_filename
        render.save_as(file)
        with wave.open(str(file), "rb") as f:
            assert f.getparams()[:4] == (2, 2, 48000, 768000)
            data = f.readframes(768000)
        assert f'{zlib.crc32(data):08x}' == check['stereo_crc32']
        assert check['stereo_crc32'] in page.text_content('#result')
        if i == 1:
            assert not any(data[384000*4:576000*4])
        if i == 5:
            assert not any(data[672096*4:])
    # Verify all generated Blob contents and download the actual control
    # file. Avoid Chromium throttling a burst of 15 automated downloads.
    page.click('summary:has-text("Timing")')
    links = page.locator('#downloads a').evaluate_all("""async links =>
        Promise.all(links.map(async a=>[a.download, await (await fetch(a.href)).text()]))""")
    assert dict(links) == {p.name: p.read_text() for p in fixtures.glob('*.csv')}
    saved = get_file('#downloads a[download="score.csv"]')
    saved.save_as(Path(tmp)/'score.csv')
    assert (fixtures/'score.csv').read_bytes() == (Path(tmp)/'score.csv').read_bytes()
    assert not errors, errors
    assert page.evaluate('!LabSound.enabled && !LabSound.listening')
    browser.close()
    print('Offline Chromium · 12 widths, transport, 4 cues, pedal, lamps, Panic, 8 exact WAVs, 7 CSVs')
