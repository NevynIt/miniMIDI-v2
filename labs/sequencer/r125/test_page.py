"""No physical audio or devices. Check the actual single-file player and its downloads."""
from pathlib import Path
import tempfile
import wave
import zlib
import csv
import json
from playwright.sync_api import sync_playwright

out = Path("build/r125").resolve()
fixtures = Path("r125/fixtures")
with (fixtures / "renders.csv").open() as f:
    checks = {r["pass"]: r for r in csv.DictReader(f)}

def get(selector):
    # Chromium throttles bursts of more than ten downloads in one second.
    page.wait_for_timeout(170)
    with page.expect_download() as save:
        page.click(selector)
    return save.value.path()

def wav():
    with wave.open(str(get("#wav")), "rb") as f:
        assert (f.getframerate(), f.getnchannels(), f.getsampwidth()) == (48000, 2, 2)
        return f.readframes(f.getnframes())

def listen(name):
    pcm = wav()
    assert len(pcm) == 4 * int(checks[name]["frames"])
    assert f"{zlib.crc32(pcm):08x}" == checks[name]["stereo_crc32"], name

def choose(i):
    page.click(f'[data-pass="{i}"]')

with sync_playwright() as pw, tempfile.TemporaryDirectory() as tmp:
    browser = pw.chromium.launch(args=["--no-sandbox", "--mute-audio", "--disable-audio-output"])
    ctx = browser.new_context(offline=True, accept_downloads=True)
    ctx.add_init_script('''
    for (const k of ["mediaDevices","requestMIDIAccess","serial","usb"])
      Object.defineProperty(navigator,k,{value:undefined});
    window.AudioContext=class Silent extends AudioContext {
      constructor(opts) {super({...opts,sinkId:{type:"none"}});}
    };
    const start=AudioBufferSourceNode.prototype.start;
    window.starts=0;
    AudioBufferSourceNode.prototype.start=function(...args) {
      ++window.starts; window.last=this; return start.apply(this,args);
    };
    ''')
    page = ctx.new_page()
    page.set_default_timeout(6000)
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.goto((out / "After-you.html").as_uri())
    page.wait_for_selector("#play:visible")
    assert page.inner_text("#bars") == "Bars 5–6"
    assert page.inner_text("#clock") == "8.00"
    for w in [320, 390, 650, 760, 920, 1280]:
        page.set_viewport_size(dict(width=w, height=920))
        assert page.evaluate('document.documentElement.scrollWidth <= innerWidth'), w
        assert page.locator('#score text').count() >= 8
        if w in [320, 390, 1280]:
            page.screenshot(path=out / f"after-you-{w}.png", full_page=True)
    page.locator("#position").press("ArrowRight")
    assert page.input_value("#position") == "6000"
    page.click("#restart")
    assert page.input_value("#position") == "0"
    assert page.evaluate("starts===0 && !LabSound.enabled")
    page.click("#sound")
    assert page.evaluate("starts===0 && LabSound.listening")
    page.click("#loop")
    page.click("#play")
    assert page.evaluate("last.loop && last.loopStart===8 && last.loopEnd===12")
    page.click('[data-bar="6"]')
    assert page.evaluate("last.loopStart===12 && last.loopEnd===16")
    page.click("#sound")
    assert page.evaluate("!LabSound.listening && LabSound.output.gain.value===0")
    count = page.evaluate("starts")
    choose(2)
    assert page.evaluate("starts") == count
    page.click("#play")
    page.click("#loop")
    assert page.inner_text("#play") == "Play"
    for i, name in [(7,"trade"),(0,"control"),(1,"hesitation"),(4,"played"),
                    (5,"grid"),(2,"chord"),(6,"answer")]:
        choose(i)
        listen(name)
    assert get("#pair").read_bytes() == (fixtures/"played-grid.json").read_bytes()
    assert get("#reply").read_bytes() == (fixtures/"delta.json").read_bytes()
    page.click("#try")
    assert page.inner_text("#notes button:nth-child(2)") == "B♭5"
    listen("edit")
    edited = get("#reply")
    assert edited.read_bytes() == (fixtures/"delta-edit.json").read_bytes()
    page.click("#notes button:nth-child(4)")
    page.click("#raise")
    assert page.inner_text("#notes button:nth-child(4)") == "E♭5"
    page.click("#lower")
    listen("edit")
    page.click("#undo")
    listen("answer")
    page.set_input_files("#upload", fixtures/"delta-edit.json")
    page.wait_for_function('document.querySelector("#result").textContent.startsWith("Opened")')
    listen("reload")
    page.set_input_files("#upload", fixtures/"played-grid.json")
    page.wait_for_function('document.querySelector("#result").textContent.includes("played-grid")')
    listen("trade")
    # Change an attack by one frame, independently of the block width.
    pair = json.loads((fixtures/"played-grid.json").read_text())
    pair["rows"][2][1] += 1
    pair["rows"][2][2] += 120
    custom = Path(tmp)/"one-frame.json"
    custom.write_text(json.dumps(pair))
    page.set_input_files("#upload", custom)
    page.wait_for_function('document.querySelector("#result").textContent.includes("one-frame")')
    choose(4)
    assert "32449" in page.get_attribute("#score", "aria-label")
    page.set_input_files("#upload", fixtures/"chord.csv")
    page.wait_for_function('document.querySelector("#result").textContent.includes("Couldn")')
    assert json.loads(get("#pair").read_bytes()) == pair
    choose(2)
    for w in [320, 390, 1280]:
        page.set_viewport_size(dict(width=w, height=920))
        assert page.evaluate('document.documentElement.scrollWidth <= innerWidth'), w
    page.click("#empty")
    assert page.is_disabled("#ask") and page.is_disabled("#keep")
    for n in [1,3,5]:
        page.click(f"#keyboard button:nth-child({n})")
    page.click("#ask")
    assert page.inner_text("#play") == "Pause"
    assert page.inner_text("#bars") == "Bars 3–4"
    assert "C5 · G5 · E5 · C5" in page.inner_text("#answerLine")
    listen("major")
    page.click("#keep")
    assert page.inner_text("#play") == "Pause"
    page.click("#play")
    assert page.locator("#notes button").all_text_contents() == ["C5","G5","E5","C5"]
    custom_answer = json.loads(get("#reply").read_text())
    assert [r[1] for r in custom_answer["rows"]] == [390000,402000,420000,432000,438000,450000,468000,480000]
    choose(8)
    split = memoryview(wav()).cast("h")
    for ch, side in enumerate("AC"):
        page.select_option("#desk", side)
        raw = wav()
        assert raw == (out / f"canon/0-{side}.out").read_bytes()[:192000*4]
        stereo = memoryview(raw).cast("h")
        assert all(split[2*i+ch] == int((l+r)/2)
                   for i,(l,r) in enumerate(zip(stereo[::2],stereo[1::2])))
    page.click("summary")
    for button, name in [("events","chord"),("timings","hesitation"),("duet","trade"),
                         ("canon","canon"),("matrix","routes")]:
        assert get("#"+button).read_bytes() == (fixtures/(name+".csv")).read_bytes()
    assert not errors, errors
    browser.close()
    print("Offline Chromium passed the muted transport, 7 performances, edits, reload, one-frame move, malformed input, stereo senders and matrix.")
