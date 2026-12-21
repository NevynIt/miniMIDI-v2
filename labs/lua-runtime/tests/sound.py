"""Measure the Web Audio graph in muted Chromium. Never access a real device."""

import sys
from pathlib import Path
from urllib.parse import urljoin

from playwright.sync_api import expect, sync_playwright

root = Path(__file__).resolve().parents[1]
url = sys.argv[1]
# A tap in front of the browser's muted destination verifies actual PCM,
# including the oscillator envelopes, without accessing an input device.
meter = """
window.contexts = [];
window.notes = [];
window.clips = [];
window.peak = 0;
window.AudioContext = class extends AudioContext {
  constructor(...args) {
    super(...args);
    contexts.push(this);
  }
};
for (const name of ["mediaDevices", "serial", "requestMIDIAccess"])
  Object.defineProperty(navigator,name,{value:undefined});
const connect = AudioNode.prototype.connect;
AudioNode.prototype.connect = function(dst,...args) {
  if (dst !== this.context.destination) return connect.call(this, dst,...args);
  const scope = this.context.createAnalyser();
  connect.call(this,scope);
  const data = new Float32Array(scope.fftSize);
  const id = setInterval(()=>{
    if (this.context.state==='closed') return clearInterval(id);
    scope.getFloatTimeDomainData(data);
    for(const v of data) peak=Math.max(peak,Math.abs(v));
  },6);
  return connect.call(scope,dst);
};
const osc = OscillatorNode.prototype.start;
OscillatorNode.prototype.start = function(...args) {
  notes.push([this.frequency.value,this.type]);
  return osc.apply(this,args);
};
const play = AudioBufferSourceNode.prototype.start;
AudioBufferSourceNode.prototype.start = function(...args) {
  const b=this.buffer;
  const levels=Array.from({length:b.numberOfChannels},(_,c)=>
    b.getChannelData(c).reduce((a,v)=>Math.max(a,Math.abs(v)),0));
  clips.push({frames:b.length,levels});
  return play.apply(this,args);
};
"""
pages = {
    "": "body[data-ready]",
    "r43.html": "#log .line",
    "r69.html": "#step:enabled",
    "r86.html": "#device:enabled",
    "r93.html": "#desk:enabled",
    "tide/": "[data-t=run]:enabled",
}
disk = root / "build-tide/START.HTM"
if disk.exists() and 'id="listen"' in disk.read_text():
    pages[disk.as_uri()] = "#sample"

errors = []
with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--no-sandbox", "--mute-audio"])
    context = browser.new_context(viewport={"width": 1280, "height": 900})
    page = context.new_page()
    page.set_default_timeout(4500)
    page.add_init_script(meter)
    page.on("pageerror", lambda exc: errors.append(str(exc)))
    page.route(
        "**/minimidi", lambda r: r.fulfill(body="menu", content_type="text/html")
    )
    el = page.locator
    listen = el("header #listen")

    def enable():
        expect(listen).to_have_accessible_name("Enable sound")
        expect(listen).to_have_attribute("aria-pressed", "false")
        listen.press("Enter")
        expect(listen).to_have_accessible_name("Mute sound")
        expect(listen).to_have_attribute("aria-pressed", "true")
        page.wait_for_function("LabSound.enabled")

    def audible():
        page.wait_for_function("peak>0.0001")

    def mute():
        listen.press("Space")
        assert page.evaluate("!LabSound.enabled && LabSound.queued===0")
        expect(listen).to_have_accessible_name("Enable sound")
        expect(listen).to_have_attribute("aria-pressed", "false")
        page.wait_for_function("contexts.every(c=>c.state==='closed')")
        count = page.evaluate("notes.length+clips.length")
        page.wait_for_timeout(140)
        assert count == page.evaluate("notes.length+clips.length")

    def silence():
        assert page.evaluate(
            "!contexts.length && !peak && !clips.length && !notes.length"
        )

    def clear():
        page.evaluate("peak=0; notes.length=clips.length=0")

    for path, ready in pages.items():
        src = urljoin(url, path)
        page.goto(src)
        el(ready).first.wait_for()
        logo = el("header a.brand")
        expect(logo).to_have_count(1)
        home = (
            "https://ai.dweomyr.it/minimidi"
            if path.startswith("file:")
            else "/minimidi"
        )
        expect(logo).to_have_attribute("href", home)
        expect(logo).to_contain_text("miniMIDI")
        expect(logo.locator("svg")).to_have_count(1)
        for width in (320, 360, 768, 1280):
            page.set_viewport_size({"width": width, "height": 900})
            assert page.evaluate(
                "document.documentElement.scrollWidth <= innerWidth"
            ), (path, width)
            assert abs(logo.bounding_box()["y"] - listen.bounding_box()["y"]) < 14, (
                path,
                width,
            )
        if path == "":
            el('[data-note="60"]').press("Enter")
            el("[data-page=trace]").click()
            el("#atlas").click()
            expect(el("#replay")).to_contain_text("Stop replay")
            el("#replay").click()
            el("[data-page=studio]").click()
            el("#panic").click()
            el("#code").fill(el("#code").input_value() + "\n-- unsaved")
        elif path == "r69.html":
            el("#demo").click()
            expect(el("article pre").last).to_contain_text("34")
        elif path == "r43.html":
            el("#phrase").click()
        elif path == "r86.html":
            el("#key").click()
        elif path == "r93.html":
            el("#pad24 button").click()
        elif path == "tide/":
            el("[data-t=try]").click()
            el("[data-t=stop]").click()
        else:
            el("#sample").click()
        drafts = el("textarea").evaluate_all("aa=>aa.map(x=>x.value)")
        silence()
        enable()
        if path == "":
            el("#run").click()
        elif path == "r69.html":
            el("#demo").click()
            page.wait_for_function("notes.length===3")
            el("article input").nth(2).fill("mm.seq.note(40+29,84)")
            el("article input").nth(2).press("Enter")
            page.wait_for_function("notes.some(n=>n[0]===440)")
            el("article input").first.fill("mm.seq.note(69,0)")
            el("article input").first.press("Enter")
            el("details summary").last.click()
            clear()
            el("#settings").click()
            assert page.evaluate("notes.length===10")
        elif path == "r43.html":
            for case in range(7):
                clear()
                el("#cases button").nth(case).click()
                assert page.evaluate("notes.length>0"), case
            clear()
            el("#cases button").nth(2).click()
            assert page.evaluate("notes.some(n=>Math.abs(n[0]-146.832)<0.01)")
        elif path == "r86.html":
            audible()
            el("#panic").click()
            expect(el("#panic")).to_have_text("Resume")
            page.wait_for_timeout(110)
            clear()
            page.wait_for_timeout(110)
            assert page.evaluate("!peak")
            el("#panic").click()
            el("#next").click()
            page.wait_for_function("clips.some(c=>c.frames===9600 && c.levels[0]>0)")
        elif path == "r93.html":
            el("#raw").click()
            page.wait_for_function(
                "clips.some(c=>c.frames===4096 && c.levels.every(v=>v>0))"
            )
            el("#cases button").nth(2).click()
            el("[data-t='2210']").click()
            assert page.evaluate(
                "clips.at(-1).levels[0]>0 && clips.at(-1).levels[1]===0"
            )
            el("#play").click()
        elif path == "tide/":
            el("[data-t=run]").click()
            page.wait_for_function(
                "clips.some(c=>c.levels.length===2 && c.levels.every(v=>v>0))"
            )
        else:
            el("#sample").click()
            assert page.evaluate("notes.length===80")
        audible()
        print(path or "index", "peak", round(page.evaluate("peak"), 4), flush=True)
        mute()
        assert drafts == el("textarea").evaluate_all("aa=>aa.map(x=>x.value)")
        page.evaluate("listen.click();listen.click()")
        page.wait_for_function("contexts.every(c=>c.state==='closed')")
        expect(listen).to_have_text("Enable sound")
        for key in (False, True):
            if key:
                page.goto(src)
                logo.press("Enter")
            else:
                logo.locator("svg").click()
            page.wait_for_url(urljoin(src, home))
        assert not errors, errors
    # Each example must produce output even from an otherwise empty station.
    for path, selector, run, count in [
        ("", "#example", "#run", 9),
        ("tide/", "[data-t=pick]", "[data-t=try]", 6),
    ]:
        for i in range(count):
            page.goto(urljoin(url, path))
            el(pages[path]).first.wait_for()
            enable()
            el(selector).select_option(index=i)
            el(run).click()
            audible()
            print(el(selector).input_value(), "signal OK", flush=True)
            mute()
    page.goto(url)
    el(pages[""]).wait_for()
    enable()
    el("[data-page=binary]").click()
    for i, count in enumerate([2, 1, 1]):
        el("#codecDemo").select_option(index=i)
        clear()
        el("#unpack").click()
        page.wait_for_function(f"notes.length==={count}")
        if i == 0:
            el("#hex").fill("02 77 40 5c 43 58")
            el("#unpack").click()
            page.wait_for_function(
                "notes.length===4 && Math.abs(notes[2][0]-329.628)<0.01"
            )
        if i == 1:
            assert page.evaluate("notes[0][0]===442")
    el("[data-page=library]").click()
    el("#previewCfg").click()
    page.wait_for_function("clips.some(c=>c.frames===49152 && c.levels[0]>0)")
    el("[data-page=trace]").click()
    clear()
    el("#stress").click()
    page.wait_for_function("notes.length===3")
    mute()
    # One origin, independent documents. Only a gesture may open an output.
    stored = "localStorage.getItem('minimidi.sound')"
    assert page.evaluate(stored) == "off"
    page.goto(url)
    el(pages[""]).wait_for()
    el("#code").fill("-- unsaved")
    peer = context.new_page()
    peer.on("pageerror", lambda exc: errors.append(str(exc)))
    peer.add_init_script(meter)
    peer.goto(urljoin(url, "r43.html"))
    other = peer.locator("#listen")
    other.click()
    expect(listen).to_have_accessible_name("Mute sound")
    expect(listen).to_have_attribute("aria-pressed", "true")
    assert page.evaluate(stored) == "on"
    silence()
    el("#audition").click()
    audible()
    other.click()
    expect(listen).to_have_accessible_name("Enable sound")
    page.wait_for_function("contexts.every(c=>c.state==='closed')")
    assert page.evaluate(stored) == "off"
    assert el("#code").input_value() == "-- unsaved"
    enable()
    expect(other).to_have_accessible_name("Mute sound")
    assert peer.evaluate("contexts.every(c=>c.state==='closed')")
    peer.evaluate("peak=0")
    peer.locator("#phrase").press("Enter")
    peer.wait_for_function("peak>0.0001")
    mute()
    expect(other).to_have_accessible_name("Enable sound")
    peer.wait_for_function("contexts.every(c=>c.state==='closed')")
    # An independent lab can write the same preference directly.
    peer.evaluate("localStorage.setItem('minimidi.sound','on')")
    expect(listen).to_have_text("Mute sound")
    peer.close()
    for path, action in [
        ("r86.html", "#key"),
        ("r69.html", "#demo"),
        ("r93.html", "#raw"),
        ("tide/", "[data-t=run]"),
        ("", "#run"),
        ("r43.html", "#phrase"),
    ]:
        page.goto(urljoin(url, path))
        el(pages[path]).first.wait_for()
        expect(listen).to_have_text("Mute sound")
        assert page.evaluate(stored) == "on"
        page.wait_for_timeout(120)
        silence()
        el(action).click()
        audible()
    restore = "dispatchEvent(new PageTransitionEvent('pageshow',{persisted:true}))"
    page.evaluate("localStorage.setItem('minimidi.sound','off');" + restore)
    expect(listen).to_have_text("Enable sound")
    page.wait_for_function("contexts.every(c=>c.state==='closed')")
    page.evaluate("localStorage.setItem('minimidi.sound','on');" + restore)
    expect(listen).to_have_text("Mute sound")
    assert page.evaluate("contexts.every(c=>c.state==='closed')")
    page.evaluate("localStorage.setItem('minimidi.sound','ON')")
    page.reload()
    expect(listen).to_have_text("Enable sound")
    assert page.evaluate(stored) == "ON"
    silence()
    page.add_init_script("""Object.defineProperty(window, 'localStorage', {
        get() {throw new DOMException('Storage blocked','SecurityError')}
    })""")
    page.reload()
    silence()
    enable()
    page.evaluate(restore)
    expect(listen).to_have_text("Mute sound")
    el("#phrase").click()
    audible()
    mute()
    print(
        "Both tabs, persisted on/off, first action on six pages, pageshow and blocked storage passed"
    )
    assert not errors, errors
    browser.close()
    print("All muted-browser signal, draft, opt-in, cutoff and menu checks passed")
