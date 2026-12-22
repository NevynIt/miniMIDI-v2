"""Static and live USB web audit. Chromium sink is null. No USB, MIDI or system audio."""

import argparse
import mimetypes
import os
import shutil
import subprocess
import sys
import tempfile
import urllib.request
from pathlib import Path
from zipfile import ZipFile

from playwright.sync_api import Error as BrowserError
from playwright.sync_api import sync_playwright

lab = Path(__file__).resolve().parents[1]
repo = lab.parents[1]
sys.path[:0] = [str(lab / "host"), str(repo / "docs/showcase")]
import extras
from pages import DEMOS, content, decorate
from server import FILES

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--live", action="store_true")
parser.add_argument("--only", default="")
parser.add_argument("--pics", action="store_true")
args = parser.parse_args()
out = lab / "build/sound"
out.mkdir(exist_ok=True, parents=True)
url = "https://labs.invalid/minimidi/usb-descriptors/"
home = "https://labs.invalid/minimidi"
gallery = "https://gallery.invalid/miniMIDI-v2/"
server = (
    "http://"
    + subprocess.check_output(["hostname", "-I"], text=True).split()[0]
    + ":8111"
)
opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))


# Exercise the gallery's real packaging steps against this checkout only.
def pack(folder):
    desk = folder / "studio"
    desk.mkdir()
    for name in ["miniMIDI-Studio.html", "Studio.html", "First-Light.html", "apc.html"]:
        shutil.copyfile(
            lab / "artifacts" / name,
            desk / ("index.html" if name.startswith("mini") else name),
        )
    os.chdir(repo)
    try:
        extras.concert(folder)
        subprocess.run(
            [sys.executable, "-B", "docs/showcase/navigation.py", folder], check=True
        )
    finally:
        os.chdir(lab)


instrument = """
for (const name of ["mediaDevices","requestMIDIAccess","serial","usb"])
  Object.defineProperty(navigator,name,{value:undefined,configurable:true});
window.audit={taps:[],created:0,peak:0,plays:0};
const ac=window.AudioContext, connect=AudioNode.prototype.connect;
window.AudioContext=class extends ac {
  constructor(opts){super({...opts,sinkId:{type:"none"}}); audit.created++;}
};
AudioNode.prototype.connect=function(node,...rest){
 if(node===this.context.destination) {
   if(this.context.sinkId?.type!=="none")throw Error("Non-silent sink");
   const tap=this.context.createAnalyser();
   tap.fftSize=2048;
   connect.call(this,tap);
   audit.taps.push({tap,node:this,buf:new Float32Array(tap.fftSize)});
 }
 return connect.call(this,node,...rest);
};
addEventListener("play",()=>audit.plays++,true);
setInterval(()=>{
 for(const {tap,buf} of audit.taps){
   tap.getFloatTimeDomainData(buf);
   for(const v of buf) audit.peak=Math.max(audit.peak,Math.abs(v));
 }
},10)
"""

views = [
    "designer",
    "bench",
    "results",
    "concert",
    "roles",
    "hub",
    "weact",
    "timing",
    "sessions",
    "solo",
]
pages = [
    v for v, p in FILES.items() if v != "/" and p.lower().endswith((".htm", ".html"))
]
gal = [
    "studio/",
    "studio/Studio.html",
    "studio/First-Light.html",
    "studio/apc.html",
    "afterglow/",
]


def check(playwright, folder):
    menu_url = "https://ai.dweomyr.it/minimidi"
    portable = [lab / name for name in DEMOS]
    backing = []
    bundle = lab / "build/miniMIDI-Showcase.zip"
    if bundle.is_file():
        with ZipFile(bundle) as z:
            extra = folder / "collection.html"
            extra.write_text(decorate(z.read("START.html").decode(), "tour"))
            portable.append(extra)
            (folder / "Audio").mkdir()
            for item in z.namelist():
                if item.startswith("Audio/") and item.endswith(".mp3"):
                    f = folder / "Audio" / Path(item).name
                    f.write_bytes(z.read(item))
                    backing.append(f)
    browser = playwright.chromium.launch(
        args=[
            "--mute-audio",
            "--disable-audio-output",
            "--no-proxy-server",
            "--disable-background-networking",
        ]
    )
    errors = []
    visited = set()

    def allow(route):
        req = route.request
        uri = req.url.split("#")[0].split("?")[0]
        if req.method == "GET" and uri in [home, gallery, menu_url]:
            return route.fulfill(
                content_type="text/html", body="<title>Experiment menu</title>"
            )
        if uri in [p.as_uri() for p in portable + backing]:
            return route.continue_()
        if req.method == "GET" and uri.startswith(url):
            path = "/" + uri[len(url) :]
            if path in FILES:
                name = FILES[path]
                data = content(name)
                if args.live:
                    with opener.open(server + path, timeout=5) as res:
                        saved = res.read()
                        assert data == saved, (path, len(saved), len(data))
                        data = saved
                visited.add(path)
                return route.fulfill(
                    body=data, content_type=mimetypes.guess_type(name)[0]
                )
        if req.method == "GET" and uri.startswith(gallery):
            file = folder / uri[len(gallery) :]
            if file.is_dir():
                file = file / "index.html"
            if file.is_file() and folder in file.parents:
                return route.fulfill(path=file)
        errors.append("Unexpected request " + uri[:120])
        route.abort()

    def open_page(target, context=None):
        p = (
            context.new_page()
            if context
            else browser.new_page(
                viewport={"width": 1280, "height": 920}, reduced_motion="reduce"
            )
        )
        p.set_default_timeout(4400)
        p.route("**/*", allow)
        p.on("pageerror", lambda e: errors.append(str(e)[:175]))
        p.add_init_script(instrument)
        p.goto(target, wait_until="domcontentloaded")
        p.locator("#mm-sound").wait_for()
        return p

    def audit(p, name, menu):
        loc = p.locator
        btn = loc("#mm-sound")
        if name in views:
            loc('[data-page="' + name + '"]').click()
            if name == "solo":
                loc("#solo-phrase:enabled").wait_for()
            if name == "hub":
                loc("[data-scene='1']").wait_for()
        p.wait_for_timeout(90)
        assert not errors, errors[:3]
        assert loc("header #mm-sound").count() == 1
        assert (
            btn.inner_text() == "Enable sound"
            and btn.get_attribute("aria-pressed") == "false"
        )
        assert p.evaluate(
            "!audit.plays && !audit.created && !audit.peak && [...document.querySelectorAll('audio')].every(e=>e.muted&&e.paused)"
        )
        logo = loc('header a[aria-label^="miniMIDI"]')
        assert logo.count() == 1 and logo.evaluate("a=>a.href") == menu, (
            name,
            logo.count(),
        )
        assert logo.bounding_box()["x"] < 500 and "miniMIDI" in logo.inner_text()
        if p.evaluate("!!window.Ensemble"):
            active = p.evaluate("Ensemble.active")
            expected = {
                "synth": "Glass Tide",
                "sequencer": "Night Train",
                "patchbay": "Night Ferry",
                "lua": "Tide",
            }
            if active in expected:
                assert expected[active] in loc("#mm-preview").get_attribute("title"), (
                    active,
                    name,
                )
        assert loc("#mm-preview").is_disabled()
        btn.press("Enter")
        assert (
            btn.inner_text() == "Mute sound"
            and btn.get_attribute("aria-pressed") == "true"
        )
        assert p.evaluate("!audit.plays && !audit.created && !audit.peak")
        media = loc("audio").count()
        if media:
            loc("#play").click()
            p.wait_for_function(
                "document.querySelector('audio').currentTime > 0.1 && !document.querySelector('audio').muted"
            )
        else:
            loc("#mm-preview").click()
            p.wait_for_function("audit.peak>0.00005")
            assert p.evaluate("audit.taps.every(x=>x.node.gain.value===1)")
        btn.press("Space")
        assert btn.inner_text() == "Enable sound"
        assert p.evaluate(
            "audit.taps.every(x=>x.node.gain.value===0) && [...document.querySelectorAll('audio')].every(e=>e.muted&&e.paused)"
        )
        p.wait_for_timeout(90)
        p.evaluate("audit.peak=0")
        p.wait_for_timeout(90)
        assert p.evaluate("audit.peak===0")
        for w in [1280, 920, 390, 320]:
            p.set_viewport_size({"width": w, "height": 920})
            p.wait_for_timeout(35)
            overflow = p.evaluate("document.documentElement.scrollWidth-innerWidth")
            assert overflow <= 1, (name, w, overflow)
            assert btn.bounding_box()["x"] + btn.bounding_box()["width"] <= w + 1
            if args.pics and w in [1280, 390]:
                p.evaluate("window.scrollTo(0,0)")
                p.screenshot(
                    path=out
                    / ("view-" + name.replace("/", "_") + "-" + str(w) + ".png")
                )
        if name.endswith("/"):
            logo.click()
        else:
            logo.press("Enter")
        p.wait_for_url(menu)
        assert not errors, errors[:3]

    def reset(p):
        p.wait_for_timeout(120)
        p.evaluate("audit.peak=0")

    def quiet(p):
        reset(p)
        p.wait_for_timeout(110)
        assert p.evaluate("audit.peak===0"), p.evaluate("audit.peak")

    def audible(p):
        p.wait_for_function("audit.peak>0.00005")

    def preferences():
        # A peer on the experiment menu's origin stands in for another lab.
        p = open_page(url + "#sessions", browser.new_context())
        peer = p.context.new_page()
        peer.route("**/*", allow)
        peer.goto(home)
        p.bring_to_front()

        def state(on):
            title = "Mute sound" if on else "Enable sound"
            p.get_by_role("button", name=title, exact=True).wait_for()
            assert (
                p.locator("#mm-sound").get_attribute("aria-pressed") == str(on).lower()
            )
            assert p.evaluate("mmSound.enabled") == on

        def put(value):
            peer.evaluate("v=>localStorage.setItem('minimidi.sound', v)", value)
            state(value == "on")

        def stored():
            return peer.evaluate("localStorage.getItem('minimidi.sound')")

        def idle():
            p.wait_for_timeout(120)
            assert p.evaluate("!audit.plays && !audit.created && !audit.peak")

        def show():
            p.evaluate(
                "dispatchEvent(new PageTransitionEvent('pageshow',{persisted:true}))"
            )

        state(False)
        assert stored() is None
        peer.evaluate("localStorage.setItem('draft.probe', 'keep')")
        put("ON")
        p.reload()
        state(False)
        assert stored() == "ON"
        p.locator("#mm-sound").press("Enter")
        assert stored() == "on"
        # Both views preselect an item at startup. Neither may play it.
        p.reload()
        state(True)
        idle()
        p.goto(url + "#weact")
        p.reload()
        state(True)
        idle()
        p.locator("#w80-sets button").first.click()
        audible(p)
        put("off")
        assert p.evaluate("audit.taps.every(x=>x.node.gain.value===0)")
        quiet(p)
        put("on")
        quiet(p)
        p.locator("#mm-preview").click()
        audible(p)
        p.locator("#mm-sound").click()
        assert stored() == "off"
        p.goto(url + "studio/SYNTH.HTM")
        p.wait_for_url(url + "studio/START.HTM#synth")
        state(False)
        put("on")
        idle()
        p.locator("#mm-preview").click()
        audible(p)
        # No storage event is delivered to the writer. pageshow must re-read.
        p.evaluate("localStorage.setItem('minimidi.sound','off')")
        show()
        state(False)
        quiet(p)
        p.evaluate("localStorage.setItem('minimidi.sound','on')")
        show()
        state(True)
        quiet(p)
        p.goto(url + "#solo")
        p.locator("#solo-phrase:enabled").wait_for()
        state(True)
        idle()
        p.frame_locator("#solo-ui").locator('[aria-label="MIDI 60"]').press(
            "Enter", delay=130
        )
        audible(p)
        p.goto(url + "Studio.html")
        state(True)
        idle()
        p.locator("#play").click()
        p.wait_for_function("!sound.muted && sound.currentTime>0.1")
        put("off")
        assert p.evaluate("sound.paused && sound.muted")
        put("on")
        assert p.evaluate("sound.paused && audit.plays===1")
        peer.evaluate("localStorage.removeItem('minimidi.sound')")
        state(False)
        assert stored() is None
        assert peer.evaluate("localStorage.getItem('draft.probe')") == "keep"
        print(
            "PASS cross-lab on/off, nested navigation, pageshow, live mute, first gesture and no autoplay"
        )
        put("on")
        p.evaluate(
            """() => {Storage.prototype.setItem=()=>{throw new DOMException("Full","QuotaExceededError")}}"""
        )
        p.locator("#mm-sound").click()
        show()
        state(False)
        assert stored() == "on"
        peer.evaluate("localStorage.removeItem('minimidi.sound')")
        p.add_init_script("""Object.defineProperty(window,"localStorage",{
            get(){throw new DOMException("Blocked","SecurityError")}
        })""")
        p.goto(url)
        state(False)
        p.locator("#mm-sound").click()
        show()
        state(True)
        p.locator("#mm-preview").click()
        audible(p)
        p.locator("#mm-sound").click()
        state(False)
        quiet(p)
        assert stored() is None
        assert not errors, errors[:3]
        p.context.close()
        print("PASS blocked storage with a working in-page toggle")

    def details():
        # A master mute must leave the simulated transport and edits intact.
        for endpoint in [url + "studio/START.HTM", gallery + "studio/?lang=it"]:
            p = open_page(endpoint)
            get = p.locator
            get("#simulate").click()
            p.wait_for_function(
                "Ensemble.status?.sim && Ensemble.status.blocks>90 && document.getElementById('signal').value>0"
            )
            quiet(p)
            get("#mm-sound").click()
            audible(p)
            before = p.evaluate("Ensemble.status.blocks")
            get('nav [href="#synth"]').click()
            editor = get("#svCode")
            draft = editor.input_value() + "\n; Work in progress"
            editor.fill(draft)
            get("#mm-sound").click()
            quiet(p)
            p.wait_for_function("n=>Ensemble.status.blocks>n", arg=before)
            get("#mm-sound").press("Space")
            audible(p)
            label = "Disattiva audio" if endpoint.endswith("?lang=it") else "Mute sound"
            assert get("#mm-sound").inner_text() == label
            assert get("#mm-sound").get_attribute("aria-pressed") == "true"
            get("#mm-sound").click()
            assert editor.input_value() == draft
            assert not errors, errors[:3]
            print(
                "PASS Studio WASM bus, running transport and assembly draft",
                endpoint,
                flush=True,
            )
            p.close()

        p = open_page(url + "apc.html")
        get = p.locator
        get("#mm-sound").click()
        get(".src").first.click()
        audible(p)
        get("#pad39").click()
        quiet(p)
        get("#mm-preview").click()
        quiet(p)
        get("#pad39").click()
        audible(p)
        get("#mm-sound").click()
        quiet(p)
        print("PASS APC routed row, mute, unmute and master mute", flush=True)
        p.close()

        p = open_page(url + "#solo")
        get = p.locator
        get("#solo-phrase:enabled").wait_for()
        frame = p.frame_locator("#solo-ui")
        get("#mm-sound").click()
        frame.locator('[aria-label="MIDI 60"]').press("Enter", delay=150)
        audible(p)
        get("#mm-sound").click()
        quiet(p)
        frame.locator("#line").fill("mm.level(0)")
        frame.locator("#run").click()
        frame.locator("#gain:text-is('0')").wait_for()
        get("#mm-sound").click()
        get("#solo-phrase").click()
        quiet(p)
        assert get("#solo-meter").inner_text().endswith("peak 0")
        print("PASS Solo WASM live key and level-zero chord", flush=True)
        p.close()

        p = open_page(url + "#weact")
        get = p.locator
        # A decode already requested in an enabled session cannot sound after re-enable.
        p.evaluate("""() => {
            const decode=AudioContext.prototype.decodeAudioData;
            AudioContext.prototype.decodeAudioData=async function(data) {
              await new Promise(resolve=>window.finishDecode=resolve);
              return decode.call(this,data);
            };
        }""")
        get("#mm-sound").click()
        get("#mm-preview").click()
        p.wait_for_function("!!window.finishDecode")
        get("#mm-sound").click()
        get("#mm-sound").click()
        p.evaluate("finishDecode()")
        quiet(p)
        assert not p.evaluate("audit.taps.length")
        print("PASS mute and re-enable cancel pending decode", flush=True)
        p.close()

        p = open_page(url)
        get = p.locator
        get("#mm-sound").click()
        get('[data-page="weact"]').click()
        for b in get("#w80-sets button").all():
            b.click()
            audible(p)
            p.evaluate("mmSound.stop()")
            reset(p)
        get('[data-page="concert"]').click()
        get("#r29-play").click()
        audible(p)
        get("#r29-play").click()
        quiet(p)
        get('[data-page="hub"]').click()
        get("#r112-solo").press("Enter")
        audible(p)
        get("#r112-play").click()
        quiet(p)
        get('[data-scene="1"]').click()
        get("#h79-step").click()
        audible(p)
        get('[data-page="results"]').click()
        quiet(p)
        for selector in ("#solo-keys", "#solo-wet", "#solo-dry", "[data-solo='1']"):
            get(selector).click()
            audible(p)
            p.evaluate("mmSound.stop()")
            reset(p)
        get("#mm-sound").press("Enter")
        get("#solo-keys").click()
        quiet(p)
        assert not errors, errors[:3]
        p.close()
        print(
            "PASS six WeAct tracks, concert transport, hub steps, USB stems and tones",
            flush=True,
        )

    failures = []
    targets = [(name, url, home) for name in views]
    targets += [(path, url + path[1:], home) for path in pages]
    targets += [("gallery/" + path, gallery + path, gallery) for path in gal]
    targets += [("portable/" + path.name, path.as_uri(), menu_url) for path in portable]
    for name, link, menu in targets:
        if args.only and args.only not in name:
            continue
        p = None
        errors.clear()
        try:
            p = open_page(link)
            audit(p, name, menu)
            print("PASS", name, flush=True)
        except (AssertionError, BrowserError) as e:
            failures.append(name)
            print("FAIL", name, repr(e)[:180], errors[:3], flush=True)
            if p:
                print(
                    p.evaluate(
                        "[location.href,document.querySelector('.mm-sound-error')?.textContent,audit.created,audit.peak]"
                    )
                )
                p.screenshot(path=out / ("fail-" + name.replace("/", "_") + ".png"))
        finally:
            if p:
                p.close()
    if args.only in ("", "preferences"):
        errors.clear()
        preferences()
    if args.only in ("", "details"):
        errors.clear()
        try:
            details()
        except Exception:
            print(errors[:3], flush=True)
            raise
    print(
        "Verified",
        len(visited),
        "hosted assets",
        "via " + server if args.live else "staged",
    )
    browser.close()
    assert not failures, failures


with tempfile.TemporaryDirectory(dir=out) as folder:
    pack(Path(folder))
    with sync_playwright() as pw:
        check(pw, Path(folder))
