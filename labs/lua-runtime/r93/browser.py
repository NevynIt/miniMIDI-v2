"""Muted browser on the served build. Compare visible readback with the C++ trace."""

import csv
import sys
from pathlib import Path

from playwright.sync_api import expect, sync_playwright

results = Path(__file__).parent / "results"
rows = list(csv.DictReader((results / "trace.csv").read_text().splitlines()))
cases = list(dict.fromkeys(r["case"] for r in rows))
with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--no-sandbox", "--mute-audio"])
    page = browser.new_page(viewport={"width": 1300, "height": 975})
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.add_init_script("""for (const name of ["Audio","AudioContext","webkitAudioContext"])
    window[name] = class {constructor(){throw Error("audio requested")}};
    for (const name of ["mediaDevices","serial","requestMIDIAccess"])
      Object.defineProperty(navigator,name,{value:undefined});""")
    page.goto(sys.argv[1])
    el = page.locator
    el('a[href="r93.html"]').click()

    def click(name):
        el("#" + name).click()

    def check(selector, value):
        expect(el(selector)).to_contain_text(value)

    check("#story", "Only the macro opens Cue")
    check("#memory", "0 B")
    for p in ["snapshot", "macro"]:
        expect(el("#" + p)).to_have_value((results / (p + ".lua")).read_text())
    for i, case in enumerate(cases):
        el("#cases button").nth(i).click()
        view = page.evaluate(
            """positions=>positions.map(t=>{
          const input=document.querySelector("#scrub");
          input.value=t;input.dispatchEvent(new Event('input'));
          return [...document.querySelectorAll("article")].map(c=>
            ["rev","owners","signal","last"].map(n=>c.querySelector("."+n).textContent));
        })""",
            list(range(2159, 2242)),
        )
        for r in rows:
            t = int(r["slot"])
            if r["case"] != case or not 2159 <= t <= 2241:
                continue
            rev, owners, signal, feedback = view[t - 2159][r["pad"] == "macro"]
            graph = int(r["graph"])
            assert (
                rev == "Revision " + r["revision"]
                and owners
                == ["Released", "PC 1 held", "PC 2 held", "Both C4s held"][
                    int(r["gates"])
                ]
            ), (
                case,
                t,
                r["pad"],
                r["revision"],
                r["gates"],
                rev,
                owners,
                signal,
                feedback,
                errors[:1],
            )
            assert ["muted", "Main", "Cue", "Main + Cue"][(graph >> 1) & 3] in signal
            assert signal.endswith("on" if graph & 8 else "off")
            assert (
                "r" + r["peer_rev"] + " · " + ("TDM" if int(r["peer"]) & 1 else "USB")
                in feedback
            )
            assert ("Lost reply" in feedback) == (r["reply"] == "lost")
    el("#cases button").nth(2).click()
    check("#story", "missed")
    click("next")
    check("#story", "caught up")
    click("next")
    click("next")
    check("#pad25 .signal", "Keys → muted")
    check("#pad25 .owners", "Both C4s held")
    click("next")
    check("#pad24 .owners", "PC 2 held")
    click("next")
    check("#pad25 .owners", "Released")
    click("back")
    check("#pad25 .owners", "PC 2 held")
    el("#cases button").nth(4).click()
    check("#story", "rejected")
    check("#pad24 .rev", "Revision 1")
    check("#pad25 .rev", "Revision 2")
    click("repair")
    check("#story", "repair")
    el("#pad24 button").click()
    check("#clock", "70,304")
    click("play")
    check("#play", "Pause")
    click("play")
    check("#play", "Continue")
    click("play")
    page.wait_for_timeout(1600)
    check("#clock", "70,304")
    click("play")
    el("#peer summary").click()
    for where in [2195, 2197, 2199, 2201, 2205, 2210, 2240]:
        el("#where").select_option(str(where))
        click("send")
        check("#clock", f"{where * 32:,}")
        check("#story", "missed")
        click("next")
        check("#story", "caught up")
    el("#lose").uncheck()
    el("#request").select_option("1,0")
    el("#where").select_option("2201")
    click("send")
    check("#pad25 .last", "USB")
    el('a[href="#learn"]').click()
    click("new")
    for bit in (8, 4, 1):
        el(f'button[data-field="{bit}"]').click()
    assert "bed = false" in el("#snapshot").input_value()
    assert el("#macro").input_value().endswith('mm.patch.at(256, "link", "TDM")\n')
    click("bind")
    check("#memory", "0 B")
    check("#pad24 .signal", "Backing off")
    check("#pad24 .signal", "Main + Cue")
    check("#pad25 .signal", "Backing off")
    el('button[data-field="2"]').click()
    assert "main = false" in el("#snapshot").input_value()
    click("bind")
    check("#pad24 .signal", "Keys → Cue")
    for text in ["while true do end", "mm.patch.at(0,'link','wrong')", "a" * 2049]:
        el("#macro").fill(text)
        click("bind")
        check("#message", "previous bindings")
        el("#pad24 button").click()
        check("#pad24 .signal", "Keys → Cue")
    click("restore")
    check("#story", "Only the macro")
    el("#log summary").click()
    el("#events button").last.click()
    check("#story", "Both C4s released")
    for width in [1280, 920, 720, 690, 390, 360, 320]:
        page.set_viewport_size({"width": width, "height": 970})
        assert page.evaluate("document.documentElement.scrollWidth") <= width, width
    page.route(
        "**/minimidi", lambda r: r.fulfill(body="index", content_type="text/html")
    )
    el("a.brand svg").click()
    assert page.url.endswith("/minimidi")
    page.goto(sys.argv[1] + "r93.html")
    el("a.brand").press("Enter")
    assert page.url.endswith("/minimidi") and not errors, errors
    browser.close()
    print(
        "R93 published replay passed all cases, editor, seven Studio times, index and 320–1280 px"
    )
