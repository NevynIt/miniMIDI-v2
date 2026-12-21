"""Bundle the single local visual editor and test its controls with sound disabled."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path("tools").resolve()))
from sound_header import with_sound

folder = Path("build/r24").resolve()
folder.mkdir(exist_ok=True, parents=True)
page = Path("r24/index.html")
html = with_sound(page.read_text(), preview='score')
for script in ("../build/r24/player.js", "files.js", "editor.js"):
    data = (page.parent / script).read_text().replace("</script>", r"<\/script>")
    html = html.replace(f'<script src="{script}"></script>', f"<script>{data}</script>")
bundle = folder / "Afterimage.html"
for forbidden in ("getUserMedia", "requestMIDIAccess", "<audio", "new Audio("):
    assert forbidden not in html
bundle.write_text(html)
Path("dist").mkdir(exist_ok=True)
if "--build" in sys.argv:
    (Path("dist") / bundle.name).write_text(html)
    sys.exit()

from playwright.sync_api import sync_playwright

with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--mute-audio", "--disable-audio-output", "--no-sandbox"])
    p = browser.new_page(viewport={"width": 1240, "height": 900}, offline=True)
    p.set_default_timeout(4000)
    errors = []
    p.on("pageerror", lambda e: errors.append(str(e)))
    p.on("console", lambda m: errors.append(m.text) if m.type == "error" else None)
    p.on("request", lambda r: errors.append(r.url) if r.url.startswith(("http:", "https:")) else None)
    p.add_init_script("""
        for (const k of ['Audio','AudioContext','OfflineAudioContext','webkitAudioContext'])
            Object.defineProperty(window,k,{value:undefined});
        for (const k of ['mediaDevices','requestMIDIAccess'])
            Object.defineProperty(navigator,k,{value:undefined});
    """)
    p.goto(bundle.as_uri())
    assert not errors, errors
    p.wait_for_selector("body[data-ready]")
    assert p.locator("a.brand").get_attribute("href") == "/minimidi"
    assert p.locator("a.brand svg").is_visible()
    assert "60 events" in p.inner_text("#notice")
    assert "3 held in" in p.inner_text("#metrics") and "1 held out" in p.inner_text("#metrics")
    assert "Glass + Echo" in p.inner_text("#replay") and "0 × D3" in p.inner_text("#replay")
    assert "Felt + Room" in p.inner_text("#jump") and "2 × D3" in p.inner_text("#jump")
    assert "76.38% R" in p.inner_text("#result")
    p.screenshot(path=folder / "afterimage.png", full_page=True)
    p.fill("#value","0")
    p.click("#apply")
    assert "100% L" in p.inner_text("#result")
    p.select_option("#events","23")
    assert "40% L" in p.inner_text("#result")
    p.select_option("#events","22")
    for mode,cause in [("short","Only 3 bars"),("missing","Missing downbeat"),("overflow","14 of 60")]:
        p.select_option("#mode",mode)
        p.click("#keep")
        assert cause in p.inner_text("#notice")
        assert p.input_value("#value") == "0"
    p.screenshot(path=folder / "overflow.png", full_page=True)
    with p.expect_download() as save:
        p.click("#save")
    edited = folder / "edited.json"
    save.value.save_as(edited)
    import json
    data = json.loads(edited.read_text())
    assert data["project"] == json.loads(Path("r24/fixtures/start.json").read_text())
    assert "176,1,0,2" in data["take"]
    p.select_option("#mode","normal")
    p.click("#keep")
    assert p.input_value("#value") == "112"
    p.set_input_files("#file",edited)
    p.wait_for_selector('#notice:has-text("Opened")')
    assert p.input_value("#value") == "0"
    p.set_input_files("#file",{"name":"broken.json","mimeType":"application/json","buffer":b"{}"})
    p.wait_for_selector("#notice.bad")
    assert p.input_value("#value") == "0"
    p.click("#remove")
    assert "59 events" in p.inner_text("#metrics")
    p.click("#undo")
    assert "60 events" in p.inner_text("#metrics")
    p.select_option("#events","59")
    p.fill("#number","62")
    p.fill("#value","98")
    p.click("#apply")
    assert "Note D4 · 98" in p.inner_text("#events")
    p.click("#undo")
    p.select_option("#events","12")
    p.select_option("#value","10")
    p.click("#apply")
    assert "Felt + Echo" in p.inner_text("#replay")
    p.click("#undo")
    p.select_option("#events","14")
    p.select_option("#value","0")
    p.click("#apply")
    assert "Bus A" in p.inner_text("#replay")
    p.click("#keep")
    p.fill("#frame","212415")
    p.click("#apply")
    assert "212,415" in p.inner_text("#events")
    p.click("#undo")
    for width in [940,768,390,350]:
        p.set_viewport_size({"width":width,"height":870})
        assert p.evaluate("document.documentElement.scrollWidth <= innerWidth"),width
        if width==390:
            p.screenshot(path=folder / "mobile.png", full_page=True)
    assert not errors,errors
    browser.close()
    print("R24 silent offline Chromium passed. Capture, failures, edits, file restore, 350–1240 px.")
