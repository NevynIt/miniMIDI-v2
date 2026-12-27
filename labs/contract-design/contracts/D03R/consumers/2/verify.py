"""Run beside player.html. Check the embedded module against the fresh build."""
from pathlib import Path
import base64
import re
from playwright.sync_api import sync_playwright

html = Path("player.html").read_text()
payload = base64.b64encode(Path("loop.wasm").read_bytes()).decode()
assert re.search(r"atob\('([^']+)'", html)[1] == payload
with sync_playwright() as pw:
    browser = pw.chromium.launch()
    page = browser.new_page(offline=True, viewport={"width": 320, "height": 600})
    page.goto(Path("player.html").resolve().as_uri())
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
    chord = page.evaluate("source.buffer.getChannelData(0).slice(0,512).join()")
    page.select_option("select", "1")
    assert chord != page.evaluate("source.buffer.getChannelData(0).slice(0,512).join()")
    page.wait_for_function("peak() > 0.01")
    page.click("#mute")
    page.wait_for_function("peak() === 0 && muted && source !== null")
    page.click("#mute")
    page.wait_for_function("peak() > 0.01")
    page.click("#stop")
    page.wait_for_function("peak() === 0 && !source && bar.value === 0")
    print("offline ok: chord != solo, signal, mute, resume, stop")
    browser.close()
