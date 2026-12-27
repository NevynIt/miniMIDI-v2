"""Run beside player.html. Check the embedded module against the fresh build."""
from pathlib import Path
import sys
import ctypes
import hashlib
from playwright.sync_api import sync_playwright

html = Path("player.html").read_text()
assert "\n".join(line.rstrip() for line in Path("cue.js").read_text().splitlines()) in html
native = ctypes.CDLL(str(Path("listen.so").resolve()))
native.render.restype = ctypes.c_void_p
assert not native.render(3)
digests = []
with sync_playwright() as pw:
    browser = pw.chromium.launch()
    page = browser.new_page(viewport={"width": 320, "height": 600})
    page.goto(sys.argv[1])
    page.context.set_offline(True)
    assert page.locator("a").get_attribute("href") == "/minimidi"
    assert page.evaluate("document.documentElement.scrollWidth <= innerWidth")
    page.click("#play")
    page.wait_for_function("source && bar.value > 0")
    page.evaluate("""() => {
        window.monitor = ctx.createAnalyser()
        gain.connect(monitor)
        window.peak = () => {
            const data = new Float32Array(monitor.fftSize)
            monitor.getFloatTimeDomainData(data)
            return Math.max(...data.map(Math.abs))
        }
    }""")
    page.wait_for_function("peak() > 0.01")
    for mode in range(3):
        page.select_option("select",str(mode))
        page.wait_for_function("bar.value > 0 && bar.value < 0.5")
        accent = 3 if mode == 0 else 1
        assert ("Accent" in page.locator("output").inner_text()) == (accent == 1)
        page.wait_for_function("bar.value >= 1 && bar.value < 1.5")
        assert ("Accent" in page.locator("output").inner_text()) == (accent == 3)
        ptr = native.render(mode)
        assert ptr and native.selected() == accent
        turns = native.countTurns()
        assert turns == [189,10,0][mode]
        assert page.locator("#credit").inner_text() == f"{turns} scan turns · accent on {accent}"
        pcm = ctypes.string_at(ptr, 96000*4)
        digest = page.evaluate("""async () => {
            const bytes = source.buffer.getChannelData(0).buffer
            return Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',bytes)))
        }""")
        assert bytes(digest) == hashlib.sha256(pcm).digest()
        digests.append(pcm)
    finished, interrupted, omitted = digests
    assert interrupted == omitted
    for data, accent in [(finished,2),(omitted,0)]:
        samples = memoryview(data).cast('f')
        peaks = [max(samples[i:i+24000]) for i in range(0,96000,24000)]
        assert peaks.index(max(peaks)) == accent and min(peaks)>0.01
    page.wait_for_function("peak() > 0.01")
    page.click("#mute")
    page.wait_for_function("bar.value < 0.3 && peak() === 0 && muted && source !== null")
    page.click("#mute")
    page.wait_for_function("peak() > 0.01")
    page.click("#stop")
    page.wait_for_function("peak() === 0 && !source && bar.value === 0")
    print("offline ok: native PCM match, completed, interrupted, omitted, signal, mute, resume, stop")
    browser.close()
