"""Run on the actual gallery build. No live AudioContext or physical devices."""

import functools
import hashlib
import http.server
from pathlib import Path
import sys
import threading
from playwright.sync_api import sync_playwright

site = Path(sys.argv[1]).resolve()
lab = site / "dsp-vm"
binary = (lab / "player.wasm").read_bytes()
assert (site / "index.html").exists()
assert binary == (site.parents[1] / "labs/dsp-vm/build-sampler/player.wasm").read_bytes()
print("player.wasm", len(binary), "bytes", hashlib.sha256(binary).hexdigest())


class Static(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


# Scheduling uses wall time. Every node connects exclusively to an offline buffer.
isolate = """
window.AudioContext = window.webkitAudioContext = class extends OfflineAudioContext {
  constructor() {
    super(2, 96000, 48000);
    window.testAudio = this;
    this.t = performance.now();
  }
  get currentTime(){ return (performance.now()-this.t)/1000; }
  async resume() {}
};
const instantiate = WebAssembly.instantiate.bind(WebAssembly);
WebAssembly.instantiate = async (...args) => {
  const result = await instantiate(...args);
  window.sampler = result.instance.exports;
  window.moduleBytes = args[0].byteLength;
  window.moduleHash = [...new Uint8Array(await crypto.subtle.digest("SHA-256",args[0]))]
    .map(x=>x.toString(16).padStart(2,"0")).join("");
  window.stats = () => [...new Uint32Array(sampler.memory.buffer, sampler.counts(), 9)];
  return result;
};
"""
render = """async () => {
    const b = await testAudio.startRendering();
    const channels = [0,1].map(ch => {
        let peak = 0, energy = 0;
        for (const x of b.getChannelData(ch)) {peak=Math.max(peak,Math.abs(x));energy+=x*x;}
        return [peak,energy];
    });
    return [channels,stats()];
}"""
errors = []
with http.server.ThreadingHTTPServer(
    ("127.0.0.1", 0), functools.partial(Static, directory=site)
) as server:
    threading.Thread(target=server.serve_forever, daemon=True).start()
    url = f"http://127.0.0.1:{server.server_port}/"
    with sync_playwright() as pw:
        browser = pw.chromium.launch(
            args=["--mute-audio", "--disable-audio-output", "--no-sandbox"]
        )
        page = browser.new_page(viewport={"width": 1100, "height": 850}, has_touch=True)
        page.set_default_timeout(5000)
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.on("response", lambda r: errors.append(r.url) if r.status >= 400 else None)
        page.route("**/*", lambda r: r.continue_() if r.request.url.startswith(url) else r.abort())
        page.add_init_script(isolate)
        page.goto(url)
        page.locator('a[href="dsp-vm/sampler.html"]').first.click()
        for demo in ("keys", "bells"):
            page.wait_for_function(
                "window.stats && document.querySelector('#status').textContent.includes('B index')"
            )
            if demo == "bells":
                page.set_viewport_size({"width": 370, "height": 770})
                page.tap("#bells")
                page.wait_for_function(
                    "document.querySelector('#layer').textContent === '2 regions'"
                )
            assert not page.evaluate("!!window.testAudio || stats().some(Boolean)")
            if demo == "keys":
                page.click("#soundToggle")
            assert page.get_attribute("#soundToggle", "aria-pressed") == "true"
            assert page.evaluate("moduleHash") == hashlib.sha256(binary).hexdigest()
            assert page.evaluate("moduleBytes") == len(binary)
            assert page.evaluate("document.body.scrollWidth <= innerWidth")
            assert page.locator("header a").first.get_attribute("href") == "../"
            page.screenshot(path=site.parent / (demo + ".png"), full_page=True)
            page.click("#pedal")
            page.locator("#velocity").fill("79")
            page.keyboard.down("a")
            page.wait_for_function("stats()[0] > 4")
            page.keyboard.up("a")
            assert page.inner_text("#layer") == (
                "Soft.wav" if demo == "bells" else "Cloud Keys.sf2"
            )
            assert page.evaluate("sampler.active() === 1 && stats()[2] === 0")
            page.locator("#velocity").fill("80")
            page.tap('#piano [aria-label="E4"]')
            assert page.inner_text("#layer") == (
                "Bright.wav" if demo == "bells" else "Cloud Keys.sf2"
            )
            page.wait_for_function("sampler.active() === 2")
            page.click("#pedal")
            page.wait_for_function("stats()[2] === 2 && !sampler.active()")
            assert "KiB" in page.inner_text("#reads")
            channels, counts = page.evaluate(render)
            assert all(0 < peak < 1 and energy > 1 for peak, energy in channels)
            assert counts[1:8] == [2, 2, 0, 0, 0, 0, 2], counts
            print(
                demo,
                page.inner_text("#status"),
                page.inner_text("#reads"),
                "L/R peak",
                [round(peak, 5) for peak, _ in channels],
                "stats",
                counts,
            )
            if demo == "keys":
                page.reload()
        page.locator("header a").first.focus()
        page.keyboard.press("Enter")
        page.wait_for_url(url)
        page.goto(url + "dsp-vm/")
        page.locator('a[href="sampler.html"]').click()
        page.wait_for_function(
            "window.stats && document.querySelector('#status').textContent.includes('B index')"
        )
        page.click("#ember")
        page.click("#phrase")
        page.wait_for_function("stats()[1]>=3")
        page.click("#stop")
        assert page.evaluate("!sampler.active()")
        page.click("#bells")
        page.wait_for_function("document.querySelector('#layer').textContent === '2 regions'")
        page.keyboard.down("d")
        page.wait_for_function("stats()[0]>0")
        page.evaluate("window.dispatchEvent(new Event('blur'))")
        assert page.evaluate("!sampler.active()")
        page.keyboard.up("d")
        page.click("summary")
        # Populate the real HTML file inputs with freshly generated files.
        for ext in ("sf2", "dspreset"):
            page.evaluate(
                """async ext => {
                const js = document.querySelector('script[type=module]').src;
                const src = await import(new URL('samples.js',js));
                const notes = new Int16Array(22050);
                for(let i=0;i<notes.length;i++) notes[i]=Math.round(3800*Math.sin(i/15));
                const pcm=new Uint8Array(notes.buffer);
                const files=new DataTransfer();
                const add=(name,bytes)=>{
                    const f = new File([bytes],name.split('/').pop());
                    Object.defineProperty(f,'webkitRelativePath',{value:name});
                    files.items.add(f);
                };
                const input=document.querySelector(ext==='sf2'?'#sf':'#tree');
                if(ext==='sf2') add('Practice.sf2',src.soundfont(pcm,'Practice'));
                else {
                    add('Bank/Waves/A.wav',src.wave(pcm));
                    add('Bank/Practice.dspreset','<DecentSampler><groups><group><sample path="Waves/A.wav" rootNote="60" loNote="48" hiNote="72"/></group></groups></DecentSampler>');
                }
                input.files=files.files;
                input.dispatchEvent(new Event('change'));
            }""",
                ext,
            )
            page.wait_for_function(
                "document.querySelector('#note').textContent === 'Practice' && document.querySelector('#status').textContent.includes('B index')"
            )
            page.keyboard.down("a")
            page.wait_for_function("stats()[0]>4")
            assert page.inner_text("#layer") == ("Practice.sf2" if ext == "sf2" else "A.wav")
            page.keyboard.up("a")
            page.click("#stop")
            assert page.evaluate("stats()[1]===1 && !stats()[4] && !sampler.active()")
        page.click("#keys")
        page.wait_for_function("document.querySelector('#note').textContent === 'Cloud Keys'")
        page.keyboard.down("Space")
        page.keyboard.press("a")
        page.wait_for_function("sampler.active()===1")
        assert page.evaluate("stats()[2]===0")
        page.keyboard.up("Space")
        page.wait_for_function("stats()[2]===1")
        page.click("#stop")
        page.click("header svg")
        page.wait_for_url(url)
        assert not errors, errors
        print(
            "Offline gallery controls, switch, phrase, stop, blur, logo and keyboard return passed"
        )
        browser.close()
    server.shutdown()
