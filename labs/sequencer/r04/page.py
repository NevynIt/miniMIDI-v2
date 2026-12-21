"""Bundle the single local visual editor and test its controls with sound disabled."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path("tools").resolve()))
from sound_header import with_sound

folder = Path("build/r04").resolve()
folder.mkdir(exist_ok=True, parents=True)
page = Path("r04/index.html")
html = with_sound(page.read_text(), preview='score')
for script in ("../build/engine.js", "fixture.js", "editor.js"):
    data = (page.parent / script).read_text().replace("</script>", r"<\/script>")
    html = html.replace(f'<script src="{script}"></script>', f"<script>{data}</script>")
bundle = folder / "Glasshouse.html"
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
    assert "Glass + Echo" in p.inner_text("#straight") and "80% R" in p.inner_text("#straight")
    assert "Felt + Room" in p.inner_text("#jump") and "D3 held" in p.inner_text("#jump")
    assert "864000" in p.inner_text("#trace")
    p.screenshot(path=folder / "compare.png", full_page=True)
    p.click("#cut")
    assert "96000" in p.inner_text("#trace") and "120000" in p.inner_text("#trace")
    p.click("#through")
    p.click('[aria-label="Bar 4"]')
    actions = p.locator("#trace tr td:nth-child(3)").all_text_contents()
    assert actions[:8] == ["Tempo","Instrument","Effect","Routes","Pan","MIDI PC","CC 74","Note on"]
    assert "288124" in p.inner_text("#trace") and "Skipped" in p.inner_text("#jump")
    p.screenshot(path=folder / "order.png", full_page=True)
    p.click('[aria-label="Bar 9"]')
    p.fill("#value","80")
    p.fill("#end","-80")
    p.click("#apply")
    assert "80% L" in p.inner_text("#straight") and "Centre" in p.inner_text("#jump")
    with p.expect_download() as save:
        p.click("#save")
    edited = folder / "edited.sqc"
    save.value.save_as(edited)
    original = Path("r04/fixtures/switch.sqc").read_bytes()
    assert edited.read_bytes() != original
    p.click("#reset")
    assert "80% R" in p.inner_text("#straight")
    p.set_input_files("#file", edited)
    p.wait_for_selector('#straight:has-text("80% L")')
    p.set_input_files("#file", {"name":"bad.sqc", "mimeType":"application/octet-stream", "buffer":b"SQC1"})
    p.wait_for_selector("#message.error")
    assert "80% L" in p.inner_text("#straight")
    p.click("#reset")
    with p.expect_download() as save:
        p.click("#save")
    assert save.value.path().read_bytes() == original
    p.click('[aria-label="Bar 4"]')
    p.click('[data-key="c9"]')
    p.select_option("#value", "10")
    p.click("#apply")
    assert "Felt + Echo" in p.inner_text("#straight")
    p.click("#undo")
    assert "Glass + Echo" in p.inner_text("#straight")
    p.click('[data-key="m10"]')
    p.fill("#a","62")
    p.click("#apply")
    assert "PC 62" in p.inner_text("#straight") and "Glass + Echo" in p.inner_text("#straight")
    p.click("#add")
    p.select_option("#kind","routes")
    p.select_option("#value","0")
    p.click("#apply")
    assert "Bus A" in p.inner_text("#straight")
    p.click("#remove")
    assert "Bus B" in p.inner_text("#straight")
    p.click("#add")
    p.select_option("#kind","on")
    p.fill("#a","66")
    p.click("#apply")
    assert "F♯4" in p.inner_text("#trace")
    p.click("#reset")
    for width in [950, 768, 390, 350]:
        p.set_viewport_size({"width":width,"height":830})
        assert p.evaluate("document.documentElement.scrollWidth <= innerWidth"), width
        if width == 390:
            p.screenshot(path=folder / "mobile.png", full_page=True)
    assert not errors, errors
    browser.close()
    print("R04 offline Chromium PASS. Both paths, event edits, undo, save, reopen, bad input, 350–1240 px.")
