"""Offline-only. Intercept serial, MIDI, audio sink and capture before loading Studio."""

import subprocess
import sys
from pathlib import Path

from playwright.sync_api import sync_playwright

B = Path("build/r168")
V = B / "r164"
APP = Path("artifacts/miniMIDI-Studio.html").resolve().as_uri()
GUARD = """
window.AudioContext=class extends window.AudioContext {
  constructor(options){ super({...options,sinkId:{type:'none'}}); }
};
navigator.mediaDevices.getUserMedia=()=>{throw Error('capture blocked')};
navigator.mediaDevices.enumerateDevices=async()=>[];
window.input1={name:'Board',id:'port1',state:'connected'};
window.fakeMidi={inputs:new Map([['port1',input1]]),outputs:new Map()};
navigator.requestMIDIAccess=async()=>fakeMidi;
Object.defineProperty(navigator,'serial',{value:{requestPort:()=>{throw Error('physical port blocked')}}});
"""


def run(page, url):
    page.goto(url + "#crossing")
    page.wait_for_function(
        "document.querySelector('#x-budget').innerText.includes('6 inputs')"
    )
    print(
        "Quiet start",
        page.inner_text("#x-msg"),
        page.inner_text("#x-profile"),
        flush=True,
    )
    wait = page.wait_for_function
    click = page.click

    def msg(t):
        wait("t=>document.querySelector('#x-msg').textContent.includes(t)", arg=t)

    def budget(t):
        wait("t=>document.querySelector('#x-budget').textContent.includes(t)", arg=t)

    def reference(label):
        click("#x-check")
        wait("!document.querySelector('#x-after').disabled")
        verdict = page.inner_text("#x-checks")
        assert "SHA-256 match" in verdict or (
            url.startswith("http:") and "Local WASM" in verdict
        )
        print(label, verdict, flush=True)

    def exported(label):
        with page.expect_download() as downloaded:
            click("#x-save")
        dest = B / (label + ".mmp")
        downloaded.value.save_as(dest)
        return dest

    def hybrid(label):
        click("#x-after")
        msg("Ready · Generation 3")
        page.select_option("#x-program", "6")
        click("#x-load")
        wait("document.querySelector('#x-slots button').textContent.includes('Hybrid')")
        dest = exported(label)
        assert dest.read_bytes() == (V / "build/Return.mmp").read_bytes()
        subprocess.run([V / "build/check", dest], check=True)

    assert page.get_attribute("#deck a.brand", "href").endswith("/minimidi")
    assert page.inner_text("#mm-sound") == "Enable sound"
    reference("Local")
    page.screenshot(path=B / "view.png", full_page=True)
    page.evaluate("""() => {
      const pcm=mmSound.pcm;
      window.stereo=0;
      mmSound.pcm=(samples,stream,channels)=>{
        if(stream && channels===2 && samples.some(Boolean)) stereo++;
        return pcm(samples,stream,channels);
      };
    }""")
    key = page.locator('#x-keys [aria-label="C4"]')
    key.focus()
    page.keyboard.down("Space")
    budget("1 held")
    assert page.evaluate("stereo") == 0
    page.keyboard.up("Space")
    budget("0 held")
    click("#mm-sound")
    key.hover()
    page.mouse.down()
    wait("stereo>0")
    page.mouse.up()
    budget("0 held")
    print("C4 on screen, opt-in stereo and paired keyboard/pointer releases passed")
    click("#x-hear")
    click("#mm-sound")
    assert not page.evaluate("mmSound.enabled")
    hybrid("local")
    click("#x-boot")
    msg("startup saved")
    page.reload()
    msg("Ready · Generation 4")
    assert page.inner_text("#x-play") == "Play"
    assert "Hybrid" in page.inner_text("#x-slots button:first-child")
    click("#x-clear")
    page.set_input_files("#x-file", V / "build/Missing.mmp")
    msg("Dusk.wav")
    assert "Hybrid" in page.inner_text("#x-slots button:first-child")
    click("#x-reset")
    msg("Ready · Generation 2")
    click("#x-band")
    budget("3/3 pages")
    click("#x-slots button:nth-child(3)")
    click("#x-enable")
    msg("Disable another instrument")
    click("#x-slots button:nth-child(2)")
    click("#x-free")
    budget("2/3 pages")
    click("#x-slots button:nth-child(3)")
    click("#x-enable")
    budget("3/3 pages")
    click("#x-play")
    wait("document.querySelector('#x-play').innerText==='Stop'")
    click('nav a[href="#synth"]')
    click('nav a[href="#crossing"]')
    assert page.inner_text("#x-play") == "Stop"
    click("#x-play")
    click("#x-panic")
    budget("PANIC")
    click("#x-resume")
    wait("!document.querySelector('#x-budget').innerText.includes('PANIC')")
    click("#crossing details:has(#x-devices) summary")
    click("#x-devices")
    page.select_option("#x-port0", "port1")
    msg("Keyboard · Board")
    page.evaluate("input1.onmidimessage({data:[144,61,101]})")
    budget("1 held")
    page.evaluate(
        "input1.state='disconnected';fakeMidi.inputs.clear();fakeMidi.onstatechange()"
    )
    msg("Keyboard · On screen")
    budget("0 held")
    print(
        "Local boot, missing sample, capacity, navigation, Panic and MIDI unplug passed",
        flush=True,
    )
    click("#simulate")
    wait("Ensemble.status?.sim && Ensemble.status.blocks>0")
    status = page.evaluate("Ensemble.status")
    assert not status["show"][4]

    def device():
        page.select_option("#x-target", "device")
        msg("Choose Load Crossing")
        click("#x-reset")
        msg("Ready · Generation 2")

    device()
    click("#x-band")
    budget("3/3 pages")
    click("#x-play")
    wait("document.querySelector('#x-play').innerText==='Stop'")
    wait("signal.value>0.01 || signalR.value>0.01")
    click("#x-play")
    reference("Simulated Pico worker")
    hybrid("worker")
    click("#simulate")
    msg("Browser project restored")
    budget("3/3 pages")
    page.evaluate(Path("r168/serial.js").read_text(), status)
    click("#plug")
    wait("Ensemble.status?.mhz===125")
    page.evaluate("wire.legacy=true")
    page.select_option("#x-target", "device")
    msg("lacks Crossing")
    page.evaluate("wire.legacy=false")
    device()
    reference("Simulated Web Serial")
    hybrid("wire")
    print("Wire", page.evaluate("wire"), flush=True)
    click("#plug")
    msg("Browser project restored")
    budget("3/3 pages")
    click("#x-board-box summary")
    for kind in (165, 166):
        page.evaluate(Path("r168/boards-test.js").read_text(), kind)
        click("#x-board")
        click("#x-board-patch")
        assert page.evaluate("sent.at(-1)").startswith(
            "program " if kind == 165 else "patch "
        )
        with page.expect_download() as downloaded:
            click("#x-board-read")
        assert (
            downloaded.value.path().read_bytes()
            == (V / "reference/Crossing.mmp").read_bytes()
        )
        print(f"R{kind} simulated board MMP1 readback exact")
        click("#x-board")
    page.set_viewport_size({"width": 390, "height": 844})
    assert page.evaluate("document.querySelector('#crossing').scrollWidth<=innerWidth")


if __name__ == "__main__":
    with sync_playwright() as pw:
        browser = pw.chromium.launch(channel="chromium", args=["--mute-audio"])
        print(browser.version)
        page = browser.new_page(viewport={"width": 1200, "height": 920})
        page.set_default_timeout(6000)
        page.add_init_script(GUARD)
        page.context.set_offline(len(sys.argv) == 1)
        errors = []
        page.on("pageerror", lambda e: (errors.append(str(e)), print("JS", e)))
        try:
            run(page, sys.argv[1] if len(sys.argv) > 1 else APP)
            assert not errors, errors
        finally:
            print(page.locator("#x-msg").text_content(timeout=1000))
            browser.close()
