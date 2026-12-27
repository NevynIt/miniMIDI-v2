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
    for mode, label in enumerate(("Applied", "Stale", "Refused")):
        page.select_option("select", str(mode))
        page.wait_for_function("bar.value > 0 && bar.value < 0.5")
        assert "Playing" in page.locator("output").inner_text()
        page.wait_for_function("bar.value >= 0.5 && bar.value < 1")
        assert "Queued" in page.locator("output").inner_text()
        assert page.locator("#credit").inner_text() == "Score step 2"
        page.wait_for_function("bar.value >= 1 && bar.value < 1.5")
        assert page.locator("output").inner_text() == "3 / 4 · " + label
        audible = page.evaluate("""() => {
            const pcm = source.buffer.getChannelData(0)
            return [0,1,2,3].map(i => pcm.slice(i*24000,(i+1)*24000).some(x => x !== 0))
        }""")
        assert all(audible)
        ptr = native.render(mode)
        assert ptr and native.outcome() == mode
        expected = [1,2,9,10] if mode == 0 else [1,2,3,4]
        assert [native.stepAt(i) for i in range(4)] == expected
        assert page.evaluate("[0,1,2,3].map(i=>wasm.stepAt(i))") == expected
        assert page.locator("#credit").inner_text() == f"Score step {expected[2]}"
        pcm = ctypes.string_at(ptr, 96000*4)
        digest = page.evaluate("""async () => {
            const bytes = source.buffer.getChannelData(0).buffer
            return Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',bytes)))
        }""")
        assert bytes(digest) == hashlib.sha256(pcm).digest()
        digests.append(pcm)
    applied, stale, refused = digests
    assert stale == refused
    assert applied[:48000*4] == stale[:48000*4]
    for beat in (2, 3):
        part = slice(beat*24000*4, (beat+1)*24000*4)
        assert applied[part] != stale[part]
    page.wait_for_function("peak() > 0.01")
    page.click("#mute")
    page.wait_for_function("bar.value < 0.3 && peak() === 0 && muted && source !== null")
    page.click("#mute")
    page.wait_for_function("peak() > 0.01")
    page.click("#stop")
    page.wait_for_function("peak() === 0 && !source && bar.value === 0")
    print("offline ok: native PCM match, applied, stale, refused, signal, mute, resume, stop")
    browser.close()
