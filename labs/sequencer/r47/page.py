"""Bundle the exact tested WebAssembly, fixtures, NIGHT 8 samples and local fonts."""
import base64
import json
from pathlib import Path
import shutil
import sys

sys.path.insert(0, str(Path("tools").resolve()))
from sound_header import with_sound

out = Path("build/r47").resolve()
src = Path("r47")
html = with_sound((src / "index.html").read_text(), preview="night")
credits = (out / "mmedia/LICENSE").read_text()
for f in ("Space","Plex"):
    folder = Path("web/fonts")
    credits += "\n" + (folder / (f+"-LICENSE.txt")).read_text()
    name = f+".woff2"
    html = html.replace(name, "data:font/woff2;base64,"+base64.b64encode((folder/name).read_bytes()).decode())
html = html.replace("</head>", "<!--\n"+credits.replace("--","—")+"\n--></head>")
script = (src/"workbench.js").read_text()
script = script.replace("/*REPLAY*/{}",(src/"fixtures/replay.json").read_text().strip())
script = script.replace("/*STUDIO*/''",json.dumps((src/"fixtures/settings.jsonl").read_text()))
script = script.replace("/*REPORT*/''",json.dumps((src/"README.md").read_text()))
for name, text in [("player.js",(out/"player.js").read_text()), ("workbench.js",script)]:
    html = html.replace(f'<script src="{name}"></script>',"<script>"+text.replace("</script>",r"<\/script>")+"</script>")
bundle = out/"NIGHT-8.html"
bundle.write_text(html)
def install():
    dist = Path("dist")
    dist.mkdir(exist_ok=True)
    for artifact, name in [(bundle,"night8.html"),
                           (src/"fixtures/replay.json","r47-replay.json"),
                           (src/"fixtures/settings.jsonl","r47-settings.jsonl")]:
        temp = out / (name+".new")
        shutil.copyfile(artifact,temp)
        temp.replace(dist/name)

if "--build" in sys.argv:
    install()
    sys.exit()

from playwright.sync_api import sync_playwright
with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--mute-audio","--disable-audio-output","--no-sandbox"])
    errors = []
    p = browser.new_page(viewport={"width":1280,"height":920},offline=True)
    p.on("pageerror",lambda e: errors.append(str(e)))
    p.on("console",lambda m: errors.append(m.text) if m.type=="error" else None)
    p.on("request",lambda r: errors.append(r.url) if r.url.startswith(("http:","https:")) else None)
    p.set_default_timeout(5000)
    p.add_init_script("""
        Object.defineProperty(window,'AudioContext',{value:class Memory extends OfflineAudioContext {
          constructor(){super(2,48000,48000);window.sink=this}
          resume(){return Promise.resolve()}
        }});
        for (const k of ['mediaDevices','requestMIDIAccess','serial','usb'])
          Object.defineProperty(navigator,k,{value:undefined});
    """)
    p.goto(bundle.as_uri())
    assert not errors,errors
    p.wait_for_selector("body[data-ready]")
    assert p.locator("a.brand").get_attribute("href")=="/minimidi"
    check=p.evaluate
    click=p.click
    assert check("!state.running && state.armed===-3 && !window.sink")
    p.screenshot(path=out/"desktop.png",full_page=True)
    click("#record")
    p.keyboard.press("a")
    assert check("state.armed===3 && state.rows.length===0 && !state.running")
    click("#play")
    p.wait_for_timeout(145)
    p.keyboard.press("s")
    assert check("state.rows.length===6 && state.rows[0][0]>0")
    click("#finish")
    click("#keep")
    assert check("clip.length===737280 && clip.take.length===6")
    old=check("clip.take")
    assert check("document.querySelector('#proof').textContent.includes((clip.take[0][1]/48).toFixed(1)+' ms')")
    assert check("clip.barFrames[8]===737280")
    click("#later")
    assert check("clip.take")!=old
    click("#undo")
    assert check("clip.take")==old
    with p.expect_download() as job:
        click("#export")
    assert json.loads(job.value.path().read_text())["take"]==old
    click("#reset")
    click("#play")
    p.keyboard.press("f")
    click("#finish")
    click("#keep")
    assert check("state.rows.length===0 && clip.take.length===6 && !state.running")
    click("#reset")
    click("#first")
    click('[aria-label="Record PC"]')
    click('[aria-label="Hear APC keys"]')
    click("#record")
    p.keyboard.press("d")
    assert check("state.armed===3 && !state.running")
    p.select_option("#source",index=1)
    p.keyboard.down("a")
    assert check("state.recording===3 && state.rows.length===3 && state.rows.every(r=>!r[0]&&r[4]===1)")
    p.keyboard.up("a")
    assert "0.0 ms" in p.inner_text("#proof")
    click("#scene")
    assert check("state.pending===1")
    click("#panic")
    assert check("state.panic && !state.running && state.recording===-1")
    click("#panic")
    assert check("!state.panic && !state.running")
    click("#setup summary")
    click("#save")
    p.reload()
    p.wait_for_selector("body[data-ready]")
    assert check("state.settings.recordStart==='play'")
    click("#setup summary")
    click("#load")
    assert check("state.settings.recordStart==='firstNote' && state.settings.record===6 && state.settings.monitor===5")
    p.select_option("#follow",index=1)
    p.select_option("#remote",index=1)
    click("#ticks")
    assert check("!state.running && state.clock===1 && state.bpm===100000")
    click("#remotePlay")
    assert check("state.running")
    click("#remoteStop")
    assert check("!state.running")
    click("#continue")
    assert check("state.running")
    click("#stop")
    click("#setup summary")
    click("#reset")
    click("#sound")
    p.keyboard.down("a")
    p.keyboard.up("a")
    assert check("sink instanceof OfflineAudioContext")
    assert check("async ()=>(await sink.startRendering()).getChannelData(0).some(x=>x!==0)")
    click("#sound")
    click("#evidence summary")
    for button,name in [("#replay","fixtures/replay.json"),("#studio","fixtures/settings.jsonl"),("#report","README.md")]:
        with p.expect_download() as job:
            click(button)
        assert job.value.path().read_bytes()==(src/name).read_bytes()
    click("#evidence summary")
    click("#first")
    click("#record")
    for width in [320,390,575,712,820,1030]:
        p.set_viewport_size({"width":width,"height":860})
        if width==390:
            p.screenshot(path=out/"mobile.png",full_page=True)
        assert check("document.documentElement.scrollWidth <= innerWidth"),width
    assert not errors,errors
    print("Chromium",browser.version,"· arm, routing, scene, Panic, Keep 8, edit, undo, clock, settings, memory audio and trace downloads passed.")
    browser.close()

install()
