"""Run beside player.html. Check the embedded module against the fresh build."""
from pathlib import Path
import base64
import re
import sys
import ctypes
import hashlib
from playwright.sync_api import sync_playwright

html = Path("player.html").read_text()
payload = base64.b64encode(Path("loop.wasm").read_bytes()).decode()
assert re.search(r"atob\('([^']+)'", html)[1] == payload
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
    for mode, label in enumerate(("Buffered", "Just in time", "Bass only")):
        page.select_option("select", str(mode))
        page.wait_for_function("bar.value > 0 && bar.value < 0.5")
        assert "Duet" in page.locator("output").inner_text()
        page.wait_for_function("bar.value >= 1 && bar.value < 1.5")
        assert page.locator("output").inner_text() == "3 / 4 · " + label
        audible = page.evaluate("""() => {
            const pcm = source.buffer.getChannelData(0)
            return [0,1,2,3].map(i => pcm.slice(i*24000,(i+1)*24000).some(x => x !== 0))
        }""")
        assert all(audible)
        ptr = native.render(mode)
        assert ptr and native.outcome() == mode
        expected = [90, 30, 0][mode]
        assert native.readyAt(1500) == expected
        assert page.evaluate("wasm.readyAt(1500)") == expected
        assert page.evaluate("get('#credit').textContent === wasm.readyAt(Math.floor(bar.value*1500))+' melody blocks ready'")
        pcm = ctypes.string_at(ptr, 96000*4)
        digest = page.evaluate("""async () => {
            const bytes = source.buffer.getChannelData(0).buffer
            return Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',bytes)))
        }""")
        assert bytes(digest) == hashlib.sha256(pcm).digest()
        digests.append(pcm)
    normal, buffered, missed = digests
    assert normal == buffered
    assert normal[:48000*4] == missed[:48000*4]
    for beat in (2, 3):
        part = slice(beat*24000*4, (beat+1)*24000*4)
        assert normal[part] != missed[part]
    page.wait_for_function("peak() > 0.01")
    page.click("#mute")
    page.wait_for_function("bar.value < 0.3 && peak() === 0 && muted && source !== null")
    page.click("#mute")
    page.wait_for_function("peak() > 0.01")
    page.click("#stop")
    page.wait_for_function("peak() === 0 && !source && bar.value === 0")
    print("offline ok: native PCM match, normal, buffered, missed cue, signal, mute, resume, stop")
    browser.close()
