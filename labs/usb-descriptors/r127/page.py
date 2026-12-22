"""Static GET only. Disable all device, sound and remote access."""
from pathlib import Path
import sys
import base64
import hashlib
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]
folder = root / "build/r127"
url = sys.argv[1].rstrip("/") + "/"
reference = (folder / "web-native.txt").read_text().splitlines()
errors = []
with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--mute-audio", "--disable-background-networking"])
    page = browser.new_page()
    page.set_default_timeout(6500)
    page.on("pageerror", lambda e: errors.append(str(e)))
    def static(route):
        req = route.request
        if req.method == "GET" and req.url.startswith(url) and "/api" not in req.url:
            route.continue_()
        else:
            errors.append(req.url)
            route.abort()
    page.route("**/*", static)
    page.add_init_script("""window.AudioContext=class{ constructor() {throw Error("unexpected audio context");} };""")
    page.goto(url + "#hub", wait_until="networkidle")
    get = page.locator
    assert get(".brand").get_attribute("href") == "/minimidi"
    assert get("#hub-view").is_visible() and not get("#connect").is_visible()
    assert get("#r127-hear-a").is_disabled() and get("#r127-hear-c").is_disabled()
    assert page.get_by_role("button", name="Enable sound").is_visible()
    assert not get("#error").is_visible(), (get("#error").inner_text(), errors)
    got = page.evaluate("""async () => {
      const m = await UsbModel(), run = m.cwrap("r127Run","string",["number","number","number"]);
      const results=[];
      for(let j=0;j<5;j++) for(let c=0;c<2;c++) {
        const at=m._r127Play(j,c)/2;
        let h=2166136261;
        for(const v of m.HEAP16.subarray(at,at+192000)) h=Math.imul(h^(v&65535),16777619)>>>0;
        results.push(String(h));
      }
      for(const f of [0,1]) {
        let v=run(0,300,f);
        for(let i=1;i<40;i++) v=run(-1,300,f);
        results.push(v);
      }
      return results;
    }""")
    assert got == reference, (got,reference)
    for width in (1366, 780, 390, 320):
        page.set_viewport_size({"width":width,"height":920})
        for i in range(5):
            get("#r127-mode").select_option(index=i)
            assert get(".r127-wave rect").count() == 512
        get("#r127-mode").select_option(index=0)
        get("#r127-correct").select_option("1")
        get("#r127-run").press("Enter")
        page.wait_for_function("document.querySelector('#r127-result').textContent.includes('0 mismatches')")
        assert "3,838,992" in get("#r127-result").inner_text()
        assert page.evaluate("document.documentElement.scrollWidth") <= width
        assert get("#r143-hear").is_disabled() and get("#r143-slow").is_disabled()
        assert "3.00 ms early" in get("#r143-result").inner_text()
        get("#r143-delay").press("End")
        assert "3.00 ms late" in get("#r143-result").inner_text()
        get("#r143-reset").press("Enter")
        get(".rim143").screenshot(path=folder / f"rim-{width}.png")
        get(".bridge127").screenshot(path=folder / f"card-{width}.png")
        get("#r127-correct").select_option("0")
        get("#r127-run").press("Enter")
        page.wait_for_function("document.querySelector('#r127-result').textContent.includes('12.338 s')")
        assert get("#h79-clock").inner_text() == "0 ms"
        assert not errors, errors
    # Inspect the gate with an inert PCM spy. No audio context is created.
    page.evaluate("() => {window.mmSound.pcm=(pcm,stream,ch)=>window.preview=[pcm.length,stream,ch];}")
    page.get_by_role("button",name="Enable sound").click()
    get("#r127-hear-c").press("Enter")
    assert page.evaluate("window.preview")==[192000,False,2]
    # Capture only the argument to the silent spy. Check all 24,000 frames.
    page.evaluate("window.mmSound.pcm=(pcm,stream,ch)=>{window.rim=[pcm,stream,ch]}")
    get("#r143-hear").press("Enter")
    clip = page.evaluate("""() => {
      const [pcm,stream,ch]=window.rim;
      if(stream || ch!==2) throw Error("not stereo");
      return btoa(String.fromCharCode(...new Uint8Array(pcm.buffer)));
    }""")
    expected = (root / "r143/results/files.sha256").read_text().split()[0]
    assert hashlib.sha256(base64.b64decode(clip)).hexdigest() == expected
    get("#r143-delay").fill("144")
    assert "Aligned" in get("#r143-result").inner_text()
    get("#r143-slow").press("Enter")
    assert page.evaluate("""() => {
      const [pcm]=window.rim;
      return [pcm.length,pcm.findIndex((v,i)=>v && i%2===0),pcm.findIndex((v,i)=>v && i%2===1)];
    }""") == [384000,17664,17665]
    page.get_by_role("button",name="Mute sound").click()
    assert get("#r127-hear-c").is_disabled()
    assert get("#r143-hear").is_disabled() and get("#r143-slow").is_disabled()
    assert not errors, errors
    browser.close()
    print("R127 live static page · native/WASM match all ten stereo clips and two 40 s trials. Keys, gate and width 1366/780/390/320 passed. No audio context or board API.")
    print("R143 live · 24,000 stereo frames identical to virtual IN, delayed attacks aligned, gate and reset passed.")
