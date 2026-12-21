"""Check the live page against the native rescue trace. Never open devices."""

import csv
import sys
from pathlib import Path

from playwright.sync_api import expect, sync_playwright

with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--no-sandbox", "--mute-audio"])
    page = browser.new_page()
    page.add_init_script("""for (const name of ['AudioContext','webkitAudioContext','Audio'])
        window[name]=class { constructor(){throw Error('audio requested')} };
        for (const name of ['mediaDevices','serial','requestMIDIAccess'])
        Object.defineProperty(navigator,name,{value:undefined})""")
    errors = []
    page.on("pageerror", lambda error: errors.append(str(error)))
    page.goto(sys.argv[1])
    page.locator('a[href="r86.html"]').click()
    el = page.locator

    def click(name):
        el("#" + name).click()

    def check(name, value):
        expect(el("#" + name)).to_have_text(value)

    def frames():
        return int(el("#voices").inner_text().split()[0].replace(",", ""))

    check("heap", "0 B")
    expect(el("#transport")).to_contain_text("Atlas")
    check("params", "Gain 46 · Blend 70 · FX 57")
    click("key")
    check("keys", "B4 held")
    click("space")
    el("#pads button").nth(5).click()
    check("lamp", "Pad 6 active")
    click("voice")
    click("external")
    click("space")
    check("lamp", "Pad 3 active")
    expect(el("#pads button").nth(2)).to_have_attribute("aria-pressed", "true")
    click("voice")
    click("enable")
    check("mode", "Lua live")
    voice_heap = el("#heap").inner_text()
    assert voice_heap != "0 B"
    click("break")
    check("mode", "Direct · timed out")
    check("faults", "1")
    check("heap", voice_heap)
    check("keys", "B4 held")
    el("#k2 button").last.click()
    check("params", "Gain 46 · Blend 32 · FX 58")
    click("key")
    check("keys", "Keys released")
    click("panic")
    check("transport", "Panic · stopped")
    expect(el("#voices")).to_contain_text("0 voices")
    click("panic")
    click("voice")
    el("#editor summary").click()
    el("#code").fill(
        'return {main="gain",motion="blend",pads={0,10,20,30,40,50,60,70},turn=function(v,d) return 101 end}'
    )
    click("live")
    el("#k2 button").last.click()
    check("params", "Gain 46 · Blend 101 · FX 58")
    el("#code").fill("return {")
    click("enable")
    check("heap", "0 B")
    expect(el("#code")).to_have_value("return {")
    click("live")
    check("mode", "Direct · load error")
    el("#pads button").nth(5).click()
    check("params", "Gain 50 · Blend 101 · FX 58")
    click("stock")
    click("restart")
    click("auto")
    check("auto", "Pause replay")
    click("auto")
    check("auto", "Continue")
    click("restart")
    trace = Path(__file__).parent / "results" / "trace.csv"
    for r in csv.DictReader(trace.read_text().splitlines()):
        click("next")
        check("phase", f"Rescue · {int(r['step']) + 1} / 12")
        check("pageName", r["page"] + " / K2")
        check("revision", "Applied " + r["revision"])
        check("params", f"Gain {r['gain']} · Blend {r['blend']} · FX {r['feedback']}")
        check("calls", r["calls"])
        check("faults", r["timeouts"])
        check(
            "keys",
            "B4 sustained"
            if int(r["pedal"])
            else "B4 held"
            if int(r["keys"])
            else "Keys released",
        )
        lamp = int(r["lamp"])
        check("lamp", "Between presets" if lamp < 0 else f"Pad {lamp + 1} active")
        if r["step"] in ("5", "9"):
            check("mode", "Direct · timed out")
        if r["step"] != "11":
            assert frames() == int(r["frame"]) + 9600
        if int(r["stopped"]):
            check("transport", "Panic · stopped")
            expect(el("#voices")).to_contain_text("0 voices")
    check("heap", "0 B")
    check("contexts", "0 B")
    first = frames()
    page.wait_for_timeout(175)
    assert frames() > first
    for width in [1356, 768, 360, 320, 1280]:
        page.set_viewport_size({"width": width, "height": 900})
        assert page.evaluate("document.documentElement.scrollWidth") <= width, width
    expect(el("#results tr")).to_have_count(5)
    expect(el("#arm tr")).to_have_count(2)
    el("#profile").select_option("2")
    click("compare")
    check("mode", "Parked")
    click("panic")
    check("transport", "Panic · stopped")
    check("compareResult", "Replay interrupted.")
    el("#profile").select_option("3")
    click("compare")
    expect(el("#compareResult")).to_have_text(
        "Match · 739dbc3c · 1044 callbacks · 12 switches", timeout=14000
    )
    page.route(
        "**/minimidi", lambda r: r.fulfill(body="index", content_type="text/html")
    )
    el("a.brand svg").click()
    assert page.url.endswith("/minimidi")
    page.goto(sys.argv[1] + "r86.html")
    el("a.brand").press("Enter")
    assert page.url.endswith("/minimidi") and not errors, errors
    browser.close()
    print(
        "R86 live page passed · 12 native checkpoints, editor, Panic, PCM, index and 320–1356 px"
    )
