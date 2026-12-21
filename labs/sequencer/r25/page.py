"""Bundle the private file and test with only an in-memory audio destination."""
import base64
import hashlib
import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path("tools").resolve()))
from sound_header import with_sound

out = Path("build/r25").resolve()
src = Path("r25")
bars = json.loads(Path("r24/fixtures/start.json").read_text())["barFrames"]
html = with_sound((src / "index.html").read_text())
for script in ["print.js", "listen.js"]:
    code = (src / script).read_text().replace("</script>", r"<\/script>")
    html = html.replace(f'<script src="{script}"></script>', f"<script>{code}</script>")
html = html.replace("/*WASM*/", base64.b64encode((out / "print.wasm").read_bytes()).decode())
html = html.replace("/*BAR_FRAMES*/[]", json.dumps(bars))
assert not any(k in html for k in ["getUserMedia", "requestMIDIAccess", "<audio", "fetch(", "autoplay"])
bundle = out / "Afterimage-AB.html"
bundle.write_text(html)
Path("dist").mkdir(exist_ok=True)
if "--build" in sys.argv:
    (Path("dist") / bundle.name).write_text(html)
    sys.exit()

from playwright.sync_api import sync_playwright

checks = json.loads((src / "evidence/comparison.json").read_text())["outputs"]
with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--mute-audio", "--disable-audio-output", "--no-sandbox"])
    page = browser.new_page(viewport={"width": 1240, "height": 890}, offline=True)
    page.set_default_timeout(5000)
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.on("console", lambda m: errors.append(m.text) if m.type == "error" else None)
    page.on("request", lambda r: errors.append(r.url) if r.url.startswith(("http:", "https:")) else None)
    # No real context can be opened. Start a virtual clock only when explicitly
    # verifying monitor gains, then inspect those samples without playing them.
    page.add_init_script("""
      for (const k of ['Audio','webkitAudioContext'])
        Object.defineProperty(window,k,{value:undefined});
      for (const k of ['mediaDevices','requestMIDIAccess'])
        Object.defineProperty(navigator,k,{value:undefined});
      Object.defineProperty(window, 'AudioContext', {value:
        class Memory extends OfflineAudioContext {
          constructor(opts) {
            super(2,6*48000,opts.sampleRate);
            window.sink=this;
          }
          resume() { return Promise.resolve(); }
        }
      });
    """)
    page.goto(bundle.as_uri())
    assert not errors, errors
    page.wait_for_selector("body[data-ready]")
    assert page.locator("a.brand").get_attribute("href") == "/minimidi"
    assert page.locator("a.brand svg").is_visible()
    assert "60 events" in page.inner_text("#info")
    assert page.evaluate("!window.sink")
    page.screenshot(path=out / "desktop.png", full_page=True)
    for i, label in enumerate(["A-Glass", "B-Felt"]):
        page.click(["#glass", "#felt"][i])
        assert label[-4:] in page.inner_text("#current")
        # Browser re-renders from the bytecode. Check all 14 actual downloads.
        for j, entry in enumerate(checks[label]["wav"]):
            page.select_option("#stem", index=j)
            with page.expect_download() as job:
                page.click("#save")
            dl = job.value
            assert dl.suggested_filename == f"Afterimage-{label}-{entry['name']}.wav"
            assert hashlib.sha256(dl.path().read_bytes()).hexdigest() == entry["sha256"]
            dl.delete()
            page.wait_for_timeout(120)  # Chromium throttles bursts of ten downloads per second.
    page.select_option("#stem", index=0)
    page.click("#jump")
    assert page.input_value("#position") == str(bars[2])
    page.click("#loop")
    assert page.is_visible("#repeat")
    page.keyboard.press("a")
    page.get_by_role("button", name="Keys", exact=True).click()
    assert page.inner_text("#current") == "A · Glass / Keys"
    page.set_viewport_size({"width": 390, "height": 844})
    page.screenshot(path=out / "mobile.png", full_page=True)
    for width in [320,375,430,658,768,980,1360]:
        page.set_viewport_size({"width": width, "height": 900})
        assert page.evaluate("document.documentElement.scrollWidth <= innerWidth"), width
    page.get_by_role("button", name="Full mix").click()
    assert page.evaluate("!window.sink")
    page.click("#sound")
    page.click("#play")
    assert page.evaluate("sink instanceof OfflineAudioContext && active.sources.every(s=>s.node.loop)")
    page.evaluate("""async () => {
      window.original = active.sources[0].node;
      const switchAt = sink.suspend(.50);
      window.rendered = sink.startRendering();
      await switchAt;
    }""")
    page.keyboard.press("b")
    assert page.evaluate("active.sources[0].node === original && offset === 192000 && version===1")
    assert page.evaluate("""async () => {
      await OfflineAudioContext.prototype.resume.call(sink);
      const buf = await rendered;
      const f = buf.getChannelData(0);
      // A, then B, then the first phrase of B after the 4.8 s loop wraps.
      // Account for the 384-frame common scheduling lead and skip fades.
      return [[0,12000],[1,36000],[1,230400+12000]].every(([v,k])=>{
        let difference = 0;
        for (let i=0; i<512; i++) {
          const index = (192000 + k%230400 + i)*Print.stride;
          const expected = takes[v].pcm[index]/32768;
          difference += Math.abs(expected-takes[1-v].pcm[index]/32768);
          if (Math.abs(f[384+k+i]-expected) > .00001) return false;
        }
        return difference > .01;
      });
    }""")
    page.click("#play")
    page.click("#reset")
    assert not page.is_visible("#repeat")
    assert page.input_value("#position") == "0"
    assert not errors, errors
    print("Offline Chromium", browser.version, "· 14 WAV hashes, same-clock swap, loop, memory preview and sizes passed.")
    browser.close()
