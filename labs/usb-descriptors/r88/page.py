"""Offline-only Chromium checks for the two extracted files and the hosted WASM preview."""

from pathlib import Path
import json
import mimetypes
import subprocess
import sys
import urllib.request
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]
b = root / "build/r88"
url = (
    "http://"
    + subprocess.check_output(["hostname", "-I"], text=True).split()[0]
    + ":8111/"
)
sys.path.insert(0, str(root / "host"))
from pages import content

stage = "--staged" in sys.argv
if stage:
    from server import FILES
else:
    opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
    for name, file in [
        ("", "web/index.html"),
        ("app.js", "web/app.js"),
        ("style.css", "web/style.css"),
        ("solo.js", "web/solo.js"),
        ("solo.htm", "r88/START.HTM"),
        ("solo-core.js", "build/r88/wasm/model.js"),
        ("solo-sizes.json", "r88/results/sizes.json"),
        ("studio-solo-pico.uf2", "artifacts/miniMIDI-Studio-Solo-pico.uf2"),
        ("studio-solo-pico2.uf2", "artifacts/miniMIDI-Studio-Solo-pico2.uf2"),
    ]:
        with opener.open(url + name, timeout=4) as response:
            assert response.read() == content(file), name
disabled = """
for (const k of ["mediaDevices","requestMIDIAccess","serial","usb"])
  Object.defineProperty(navigator,k,{value:undefined,configurable:true});
window.AudioContext=class {constructor(){throw Error("Offline digital only")}};
"""
studio = json.loads(
    subprocess.check_output([root / "build/r08/pico"], input=b"status\n")
)
studio.update(sim=False, mhz=125)
# Web Serial mock is used only for the extracted standalone files. Actual Lua
# and synth are tested separately in the hosted iframe and C++ model.
mock = """
window.sent=[];let replies=[], resolver, level=96, revision=0;
function push(data){
  const item={done:false,value:new TextEncoder().encode(data+'\\n')};
  if(resolver){let r=resolver;resolver=null;r(item)}else replies.push(item);
}
Object.defineProperty(navigator,"serial",{value:{requestPort:async({filters})=>{
 const full=location.href.includes("both-start");
 if(filters[0].usbProductId!==(full?0x4052:0x4088))throw Error("PID");
 return {open:async()=>{},setSignals:async()=>{},close:async()=>{},
 readable:{getReader:()=>({read:()=>replies.length?Promise.resolve(replies.shift()):new Promise(r=>resolver=r),
      cancel:async()=>{if(resolver)resolver({done:true})},releaseLock:()=>{}})},
 writable:{getWriter:()=>({write:async data=>{
    const s=new TextDecoder().decode(data).trim();sent.push(s);
    if(full){push('\\x1e'+(s==='@status'?JSON.stringify(STATUS):'OK'));return;}
    if(s==='status')return push('solo level='+level+' rev='+revision+' voices=0');
    if(s==='mm.level(74)'){level=74;revision++;}
    push(s==='lua return 6*7'?'42':'OK');
 },close:async()=>{},releaseLock:()=>{}})}};}}});
""".replace("STATUS", json.dumps(studio))
with sync_playwright() as pw:
    browser = pw.chromium.launch(
        args=["--mute-audio", "--disable-audio-output", "--no-proxy-server"]
    )
    errors = []

    def create(file=False):
        p = browser.new_page(viewport={"width": 1280, "height": 975})
        p.set_default_timeout(3700)
        p.on(
            "pageerror",
            lambda e: (print(str(e)[:134], flush=True), errors.append(str(e))),
        )
        p.add_init_script(disabled + (mock if file else ""))

        def allow(route):
            req = route.request
            if not file and req.url == url + "minimidi":
                # The lab proxy owns this route. Check the browser target locally.
                return route.fulfill(content_type="text/html", body="<title>Labs</title>")
            if (
                file
                and req.url.startswith(b.as_uri() + "/")
                and req.url.endswith("-start.htm")
            ):
                return route.continue_()
            if (
                file
                or not req.url.startswith(url)
                or req.method != "GET"
                or "/api" in req.url
            ):
                errors.append(req.url[:110])
                return route.abort()
            if stage:
                path = FILES["/" + req.url[len(url) :]]
                return route.fulfill(body=content(path), content_type=mimetypes.guess_type(path)[0])
            return route.continue_()

        p.route("**/*", allow)
        return p

    for name in ("both", "solo"):
        p = create(True)
        p.goto((b / f"{name}-start.htm").as_uri(), wait_until="domcontentloaded")
        if name == "both":
            p.on("dialog", lambda d: d.accept())
            p.locator("#plug").click()
            p.locator("#solo88").click()
            p.wait_for_function("sent.includes('@profile solo')")
            p.wait_for_function(
                "document.getElementById('linkState').textContent.includes('SOLO drive')"
            )
        else:
            p.locator("#link").click()
            p.wait_for_function("sent.includes('status')")
            p.locator("#level").evaluate(
                "e=>{e.value=74;e.dispatchEvent(new Event('change'))}"
            )
            p.wait_for_function("document.getElementById('gain').textContent==='74'")
            p.locator('[aria-label="MIDI 60"]').click()
            p.wait_for_function(
                "sent.includes('mm.note(60,0)') && sent.includes('mm.note(60,100)')"
            )
            p.locator("#line").fill("return 6*7")
            p.locator("#run").click()
            p.wait_for_function("document.getElementById('reply').textContent==='42'")
            p.locator("#return").click()
            p.wait_for_function("sent.includes('profile studio')")
        p.close()
    print(
        "Both extracted START.HTM files passed offline with mock serial transport.",
        flush=True,
    )
    p = create()
    p.goto(url + "#solo", wait_until="domcontentloaded")
    get = p.locator
    assert get(".brand").get_attribute("href") == "/minimidi"
    ui = p.frame_locator("#solo-ui")
    ui.get_by_role("button", name="Disconnect").wait_for()
    get("#solo-phrase").click()
    assert "48,000" in get("#solo-meter").inner_text() and not get(
        "#solo-meter"
    ).inner_text().endswith("peak 0")
    get("[data-chip=pico2]").click()
    assert "RP2350" in get("#solo-chip").inner_text()
    get("[data-chip=pico]").click()
    for width in (1280, 1150, 1111, 1080, 1000, 921, 920, 801, 800, 550, 485, 390, 320):
        p.set_viewport_size({"width": width, "height": 980})
        p.wait_for_timeout(40)
        doc = p.evaluate(
            "[document.documentElement.scrollWidth,document.getElementById('solo-ui').contentDocument.documentElement.scrollWidth,document.getElementById('solo-ui').clientWidth]"
        )
        assert doc[0] <= width and doc[1] <= doc[2], (doc, width)
        if width in (1280, 390):
            p.screenshot(path=str(b / f"page-{width}.png"), full_page=True)
    p.set_viewport_size({"width": 1280, "height": 980})

    def lua(code, expected):
        ui.locator("#line").fill(code)
        ui.locator("#run").click()
        ui.get_by_text(expected, exact=True).first.wait_for()

    lua("return 6*7", "42")
    lua("return mm.level(79)", "79")
    lua("return mm.level()+1", "80")
    ui.locator("#link").click()
    ui.locator("#link").click()
    ui.get_by_text("0/4 voices · revision 1").wait_for()
    ui.locator("#line").fill("return mm.status()")
    ui.locator("#run").click()
    assert "level=79" in ui.locator("#reply").inner_text()
    ui.locator('[aria-label="MIDI 60"]').click()
    ui.locator("#stop").click()
    ui.locator("#return").click()
    assert "Studio selected" in get("#solo-meter").inner_text()
    assert get("#solo-phrase").is_disabled()
    ui.locator("#link").click()
    assert ui.locator("#gain").inner_text() == "96"
    get("[data-page=sessions]").click()
    assert get("#sessions-view").is_visible()
    get("[data-page=solo]").click()
    assert get("#solo-view").is_visible()
    get(".brand").press("Enter")
    p.wait_for_url(url + "minimidi")
    p = create()
    p.goto(url + "solo.htm", wait_until="domcontentloaded")
    p.get_by_role("link", name="miniMIDI index").click()
    p.wait_for_url(url + "minimidi")
    assert not errors, errors[:6]
    print(
        "Hosted page OK",
        url if not stage else "staged",
        "13 widths, both boards, WASM MIDI, Lua gain, DTR, return and index links.",
    )
    browser.close()
