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
    for mode, label in enumerate(("Duet", "Late", "Stale")):
        page.select_option("select",str(mode))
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
        assert ptr
        expected = [0,0,750 if mode else 0,0]
        assert [native.misses(i) for i in range(4)] == expected
        assert page.evaluate("[0,1,2,3].map(i=>wasm.misses(i))") == expected
        assert page.locator("#credit").inner_text() == f"{expected[2]} missing blocks this beat"
        pcm = ctypes.string_at(ptr, 96000*4)
        digest = page.evaluate("""async () => {
            const bytes = source.buffer.getChannelData(0).buffer
            return Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',bytes)))
        }""")
        assert bytes(digest) == hashlib.sha256(pcm).digest()
        digests.append(pcm)
    duet, late, stale = digests
    assert late == stale
    assert duet[:192000] == late[:192000] and duet[288000:] == late[288000:]
    assert duet[192000:288000] != late[192000:288000]
    for data in digests:
        assert all(-0.32 <= x <= 0.32 for x in memoryview(data).cast('f'))
    page.wait_for_function("peak() > 0.01")
    page.click("#mute")
    page.wait_for_function("bar.value < 0.3 && peak() === 0 && muted && source !== null")
    page.click("#mute")
    page.wait_for_function("peak() > 0.01")
    page.click("#stop")
    page.wait_for_function("peak() === 0 && !source && bar.value === 0")
    print("offline ok: native PCM match, duet, late, stale, signal, mute, resume, stop")
    browser.close()
