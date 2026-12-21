"""Bundle the recorded measurements. Test locally without a physical sink."""
from pathlib import Path
import base64
import json
import shutil
import sys

sys.path.insert(0, str(Path("tools").resolve()))
from sound_header import with_sound

out=Path("build/r83").resolve()
src=Path("r83")
html = with_sound((src/"index.html").read_text(), preview='night')
credits=""
for face in ("Space","Plex"):
    name=face+".woff2"
    folder=Path("web/fonts")
    credits+=(folder/(face+"-LICENSE.txt")).read_text()+"\n"
    html=html.replace(name,"data:font/woff2;base64,"+base64.b64encode((folder/name).read_bytes()).decode())
html=html.replace("</head>","<!--\n"+credits.replace("--","—")+"\n--></head>")
data={key:json.loads((out/(file+".json")).read_text()) for key,file in
      [("trace","board"),("metrics","metrics"),("input","lines")]}
data["csv"]=(src/"results/timing.csv").read_text()
js=(src/"page.js").read_text().replace("/*DATA*/{}",json.dumps(data,separators=(",",":")))
bundle=out/"R83-Night-8.html"
bundle.write_text(html.replace('<script src="page.js"></script>',"<script>"+js.replace("</script>",r"<\/script>")+"</script>"))

def publish():
    dist=Path("dist")
    dist.mkdir(exist_ok=True)
    for artifact, name in [(bundle,"r83.html"),(out/"board.json","r83-board.json"),
                           (out/"lines.json","r83-input.json"),(src/"results/timing.csv","r83-timing.csv")]:
        temp=out/(name+".new")
        shutil.copyfile(artifact,temp)
        temp.replace(dist/name)

if "--build" in sys.argv:
    publish()
    sys.exit()

from playwright.sync_api import sync_playwright
with sync_playwright() as pw:
    browser=pw.chromium.launch(args=["--mute-audio","--disable-audio-output","--no-sandbox"])
    errors=[]
    p=browser.new_page(viewport={"width":1280,"height":920},offline=True)
    p.on("pageerror",lambda e: errors.append(str(e)))
    p.on("console",lambda m: errors.append(m.text) if m.type=="error" else None)
    p.on("request",lambda r: errors.append(r.url) if r.url.startswith(("http:","https:")) else None)
    p.set_default_timeout(5000)
    p.goto(bundle.as_uri())
    assert not errors,errors
    p.wait_for_selector("body[data-ready]")
    assert p.locator("a.brand").get_attribute("href")=="/minimidi"
    assert p.inner_text("#first")=="17,280"
    assert "Halo On A4" in p.inner_text("#events") and "Pocket On F♯2" in p.inner_text("#events")
    p.screenshot(path=out/"desk.png",full_page=True)
    p.click("#old")
    assert "keep" in p.inner_text("#events")
    p.click("#new")
    assert "46,080" in p.inner_text("#time")
    for w in (32,48,64):
        p.click(f'[data-w="{w}"]')
        for sink in ("keys","events"):
            p.select_option("#sink",sink)
            for name in data["trace"]:
                p.select_option("#case",name)
                expected=[r for r in data["metrics"] if r["case"]==name and r["sink"]==sink and r["block"]==w]
                assert p.locator("#plot [data-late]").all_text_contents()==[str(r["misses"]) for r in expected]
                assert p.inner_text("#rows")==str(expected[0]["midi"])
                assert p.evaluate("Number(document.querySelector('#pos').max)+1")==expected[0]["blocks"]
    p.select_option("#case","keepEight")
    p.select_option("#sink","keys")
    p.click('[data-w="32"]')
    p.click("#new")
    assert "move 4" in p.inner_text("#events") and "−" in p.inner_text("#margin")
    p.locator("#pos").press("Home")
    assert "Frame 0 " in p.inner_text("#time")
    p.locator("summary").last.click()
    for button,key in [("#csv","csv"),("#trace","trace"),("#replay","input")]:
        with p.expect_download() as job:p.click(button)
        raw=job.value.path().read_bytes()
        assert (raw.decode() if key=="csv" else json.loads(raw))==data[key]
    p.locator("summary").last.click()
    p.click('[data-w="48"]')
    for w in [320,390,520,640,700,780,885,930,1050]:
        p.set_viewport_size({"width":w,"height":900})
        if w==390:p.screenshot(path=out/"phone.png",full_page=True)
        assert p.evaluate("document.documentElement.scrollWidth <= innerWidth"),w
    assert not errors,errors
    print("Chromium",browser.version,"· all 48 selections, frame navigation, three downloads and responsive layout passed")
    browser.close()
publish()
