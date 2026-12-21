"""Bundle the same WASM adapter as the native comparison. Test silent operation with audio disabled."""
import base64
import json
from pathlib import Path
import shutil
import sys

sys.path.insert(0, str(Path("tools").resolve()))
from sound_header import with_sound

out = Path("build/r92").resolve()
src = Path("r92")
fixture = src / "fixtures"
html = with_sound((src / "index.html").read_text(), preview='score')
css = (src / "style.css").read_text()
credits = ""
for font in ("Plex", "Space"):
    path = Path("web/fonts")
    credits += (path / (font + "-LICENSE.txt")).read_text() + "\n"
    name = font + ".woff2"
    css = css.replace(name, "data:font/woff2;base64," +
                      base64.b64encode((path / name).read_bytes()).decode())
html = html.replace('<link rel="stylesheet" href="style.css">',
                    '<style>' + css + '</style><!--\n' + credits.replace("--", "—") + '\n-->')
for script in [out / "memory.js", src / "page.js"]:
    html = html.replace(f'<script src="{script.name}"></script>',
                        '<script>\n' + script.read_text().replace('</script>', r'<\/script>') + '\n</script>')
bundle = out / "R92-Memory.html"
bundle.write_text(html)


def publish():
    dist = Path("dist")
    dist.mkdir(exist_ok=True)
    for file, target in [(bundle, "memory.html"), (fixture / "memory-1.json", "memory-1.json"),
                         (fixture / "replay.csv", "memory-replay.csv"), (fixture / "cases.csv", "memory-cases.csv")]:
        tmp = out / (target + ".new")
        shutil.copyfile(file, tmp)
        tmp.replace(dist / target)


if "--build" in sys.argv:
    publish()
    sys.exit()


def validate_midi(raw, take):
    # Parse the actual downloaded file independently of the JS writer.
    assert raw[:18] == b"MThd\0\0\0\6\0\0\0\1\x5a\x00MTrk"
    assert int.from_bytes(raw[18:22], "big") == len(raw) - 22
    pos = 22
    events, frame, port, tempo = [], 0, None, None
    while True:
        delta = 0
        while True:
            x = raw[pos]
            pos += 1
            delta = (delta << 7) + (x & 127)
            if x < 128:
                break
        frame += delta
        st = raw[pos]
        pos += 1
        if st == 255:
            kind, n = raw[pos:pos+2]
            value = int.from_bytes(raw[pos+2:pos+2+n], "big")
            pos += 2+n
            if kind == 47:
                assert not n and pos == len(raw)
                break
            if kind == 81:
                tempo = value
            else:
                assert kind == 33 and n == 1
                port = value
        else:
            assert 128 <= st < 240
            size = 1 if st & 240 in (192, 208) else 2
            events.append([frame, port, st, raw[pos], raw[pos+1] if size == 2 else 0])
            pos += size
    assert tempo == 480000 and frame == take["length"]
    assert events == [[r[1], *r[3:]] for r in take["rows"]]


from playwright.sync_api import sync_playwright
original = json.loads((fixture / "memory-1.json").read_text())
with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--no-sandbox", "--mute-audio", "--disable-audio-output"])
    p = browser.new_page(offline=True, viewport={"width": 1280, "height": 1000})
    p.set_default_timeout(5000)
    p.add_init_script("""for (const name of ['AudioContext','webkitAudioContext','Audio'])
          Object.defineProperty(window,name,{value:undefined});
        for (const name of ['mediaDevices','requestMIDIAccess','serial','usb'])
          Object.defineProperty(navigator,name,{value:undefined});""")
    errors = []
    p.on("pageerror", lambda e: errors.append(str(e)))
    p.on("request", lambda r: errors.append(r.url) if r.url.startswith(("http:", "https:")) else None)
    p.on("console", lambda m: errors.append(m.text) if m.type == "error" else None)
    p.goto(bundle.as_uri())
    assert not errors, errors
    p.wait_for_selector("body[data-ready]")
    assert p.locator("a.brand").get_attribute("href") == "/minimidi"

    def get(button):
        with p.expect_download() as dl:
            p.click("#" + button)
        return dl.value.path().read_bytes()

    def read():
        return p.evaluate("call('read')")

    assert p.inner_text("#to2") == "0" and p.inner_text("#sent2") == "12"
    assert "68 events" in p.inner_text("#count")
    p.screenshot(path=out/"desk.png", full_page=True)
    assert read() == json.loads(get("json")) == original
    mid = get("mid")
    validate_midi(mid, original)
    (out / "Memory.mid").write_bytes(mid)
    p.click("#play")
    p.wait_for_function("document.querySelector('#timer').textContent.startsWith('0.') && parseFloat(document.querySelector('#timer').textContent) > .05")
    p.click("#play")
    p.click("#later")
    assert p.input_value("#frame") == "17893"
    p.fill("#b", "112")
    p.click("#apply")
    edited = read()
    assert edited == json.loads(get("json"))
    assert edited["rows"][4] == [5,17893,original["rows"][4][2],0,144,65,112]
    validate_midi(get("mid"), edited)
    p.select_option("#scene", "over")
    assert p.is_disabled("#keep") and "101" in p.inner_text("#writes")
    assert read() == edited
    p.uncheck("#enabled")
    assert p.is_disabled("#keep") and p.inner_text("#to0") == "0"
    assert read() == edited
    p.click("#undo")
    assert read()["rows"][4][-1] == 84
    p.select_option("#scene", "relay")
    p.click("#keep")
    assert read() != original
    p.click("#keep")
    assert read() == original
    p.click("#remove")
    assert len(read()["rows"]) == 67
    p.click("#undo")
    assert read() == original
    p.click('#patch [data-source="2"][data-bar="0"]')
    p.click("#keep")
    assert any(r[3] == 2 for r in read()["rows"])
    p.click('[data-all="2"]')
    p.click('[data-all="2"]')
    p.click("#keep")
    assert read() == original
    for scene, count in [("keys",52),("pads",54),("both",106),("unplug",61),("none",0),("relay",68)]:
        p.select_option("#scene", scene)
        p.click("#keep")
        t = read()
        assert len(t["rows"]) == count
        validate_midi(bytes(p.evaluate("Array.from(midiFile(take))")), t)
        if scene == "unplug":
            assert "7 missed" in p.inner_text("#retention")
        if not count:
            assert p.is_disabled("#play")
    p.locator("#proof summary").click()
    p.click("#test")
    p.wait_for_function("document.getElementById('result').textContent.includes('match exactly')")
    assert read() == original
    p.locator("#proof summary").click()
    p.evaluate("window.scrollTo(0,0)")
    for width in [320,360,390,420,480,521,630,631,700,780,840,851,920,1040,1100]:
        p.set_viewport_size({"width":width,"height":920})
        if width == 390:
            p.screenshot(path=out/"phone.png", full_page=True)
        assert p.evaluate("document.documentElement.scrollWidth <= innerWidth"),width
    assert not errors,errors
    print("Chromium",browser.version,"· patch, keep, edit, undo, silent replay, overload, disconnect, 15 widths, isolation, JSON and MIDI round trip passed.")
    browser.close()
publish()
