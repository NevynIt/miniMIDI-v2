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
native.digest.restype = ctypes.c_void_p
assert not native.render(0)
ctypes.memmove(native.digest(0),hashlib.sha256(Path("listen.so").read_bytes()).digest(),32)
ctypes.memmove(native.digest(1),bytes.fromhex("6d9b425ab85cb8379df5256d464ce4df81cca3562b7eaa8ba997abaef032c71f"),32)
assert not native.render(2) and not native.render(3)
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
    for mode, label in enumerate(("Pulse", "Accent")):
        page.select_option("select",str(mode))
        page.wait_for_function("bar.value > 0 && bar.value < 0.5")
        assert "Accent" in page.locator("output").inner_text()
        page.wait_for_function("bar.value >= 1 && bar.value < 1.5")
        assert page.locator("output").inner_text() == "3 / 4 · " + label
        audible = page.evaluate("""() => {
            const pcm = source.buffer.getChannelData(0)
            return [0,1,2,3].map(i => pcm.slice(i*24000,(i+1)*24000).some(x => x !== 0))
        }""")
        assert all(audible)
        ptr = native.render(mode)
        assert ptr
        expected = [[2,1,1,1],[2,1,2,1]][mode]
        assert [native.accent(i) for i in range(4)] == expected
        assert page.evaluate("[0,1,2,3].map(i=>wasm.accent(i))") == expected
        pcm = ctypes.string_at(ptr, 96000*4)
        samples = memoryview(pcm).cast("f")
        assert all(-0.4 <= x <= 0.4 for x in samples) and min(samples) < -0.01
        digest = page.evaluate("""async () => {
            const bytes = source.buffer.getChannelData(0).buffer
            return Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',bytes)))
        }""")
        assert bytes(digest) == hashlib.sha256(pcm).digest()
        digests.append(pcm)
    one, two = digests
    assert one[:192000] == two[:192000] and one[288000:] == two[288000:]
    assert max(memoryview(two[192000:288000]).cast('f')) == 2*max(memoryview(one[192000:288000]).cast('f'))
    for mode,reason in [(2,"136 frames"),(3,"pin 2")]:
        page.select_option("select",str(mode))
        assert reason in page.locator("#validation").inner_text()
        assert page.evaluate("!source && play.disabled && !wasm.render(+slots.value)")
    page.select_option("select","0")
    page.click("#play")
    page.wait_for_function("peak() > 0.01")
    page.click("#mute")
    page.wait_for_function("bar.value < 0.3 && peak() === 0 && muted && source !== null")
    page.click("#mute")
    page.wait_for_function("peak() > 0.01")
    page.click("#stop")
    page.wait_for_function("peak() === 0 && !source && bar.value === 0")
    print("offline ok: native PCM match, cue plans, lead, pin, signal, mute, resume, stop")
    browser.close()
