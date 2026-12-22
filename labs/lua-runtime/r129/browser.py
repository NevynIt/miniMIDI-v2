"""Muted, isolated browser checks. No node is allowed to feed a real destination."""

import sys
from pathlib import Path
from urllib.parse import urlparse
from zipfile import ZipFile

from playwright.sync_api import expect, sync_playwright

stop = Path("/tmp/minimidi-watch-20261219/STOP")
url = sys.argv[1] if len(sys.argv) > 1 else Path("dist/r129.html").resolve().as_uri()
sandbox = """
for (const name of ["serial","mediaDevices","requestMIDIAccess"])
  Object.defineProperty(navigator,name,{value:undefined});
window.buffers=0;window.rendered=0;window.signal=false;window.disconnected=0;
const original=AudioNode.prototype.connect;
AudioNode.prototype.connect=function(node,...args){
  if(node===this.context.destination)return original.call(this,this.context.createAnalyser());
  return original.call(this,node,...args);
};
const close=AudioContext.prototype.close;
AudioContext.prototype.close=function(){window.disconnected++;return close.call(this)};
const start=AudioBufferSourceNode.prototype.start;
AudioBufferSourceNode.prototype.start=function(...args){
  const b=this.buffer;
  if(b.sampleRate!==48000 || b.numberOfChannels!==2)throw Error("unexpected PCM format");
  window.buffers++;window.rendered+=b.length;
  window.signal ||= b.getChannelData(0).some(x=>x!==0);
  return start.apply(this,args);
};
"""


def guard():
    if stop.exists():
        raise SystemExit("STOP")


with sync_playwright() as pw:
    guard()
    browser = pw.chromium.launch(args=["--no-sandbox", "--mute-audio"])
    errors = []
    for width in [1280, 390, 320]:
        guard()
        page = browser.new_page(viewport={"width": width, "height": 920})
        page.set_default_timeout(4800)
        page.add_init_script(sandbox)
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.on(
            "console",
            lambda e: errors.append(e.text[:200]) if e.type == "error" else None,
        )
        page.goto(url)
        loc = page.locator

        def click(s, loc=loc):
            guard()
            loc(s).click()

        def has(s, txt, loc=loc):
            expect(loc(s)).to_contain_text(txt)

        def download(s, page=page, click=click):
            with page.expect_download() as item:
                click(s)
            return item.value.path().read_bytes()

        expect(loc("#play")).to_be_enabled()
        assert page.evaluate("document.documentElement.scrollWidth<=innerWidth")
        assert page.evaluate("buffers===0")
        expect(loc("#curves circle")).to_have_count(34)
        expect(loc("#notes rect")).to_have_count(9)
        expect(loc("header .brand svg")).to_have_count(1)
        assert urlparse(loc("header a.brand").get_attribute("href")).path == "/minimidi"
        has("#listen", "Enable sound")
        example = download("#save")
        assert (
            len(example) == 64
            and example[0] == 20
            and example[32] == 12
            and example.count(255) == 30
        )
        for cue, name, first, tone, send in [
            (1, "Learn", "D4", 20, 12),
            (2, "Replay", "A4", 20, 12),
            (3, "Reverse", "A4", 32, 19),
            (4, "Take over", "A4", 44, 57),
            (5, "Disconnect", "A4", 44, 106),
            (6, "Continue", "A4", 44, 12),
            (7, "Recall", "A4", 20, 12),
        ]:
            click(f"#cues button:nth-child({cue})")
            has("#title", name)
            has("#first", first)
            expect(loc("#tone")).to_have_text(str(tone))
            expect(loc("#send")).to_have_text(str(send))
            if cue == 4:
                has("#toneMode", "Manual")
                has("#sendMode", "Auto")
            if cue == 5:
                has("#link", "offline")
                has("#pedal", "D4 sustained")
                click("#play")
                has("#pedal", "Pedal up")
                click("#play")
                has("#play", "Resume")
        assert page.evaluate("buffers===0")
        click("#stop")
        click("#learn")
        click("#inc1")
        click("#dec6")
        click("#hold")
        has("#pedal", "D4 sustained")
        click("#detach")
        has("#pedal", "D4 sustained")
        has("#link", "offline")
        has("#file", "Example")
        click("#hold")
        has("#pedal", "Pedal up")
        page.keyboard.press("Escape")
        expect(loc("#stop")).to_be_disabled()
        assert example == download("#save")
        click("#listen")
        has("#listen", "Mute sound")
        assert page.evaluate("buffers===0")
        click("#loopD")
        page.wait_for_function("signal&&rendered>1000")
        click("#inc1")
        has("#toneMode", "Manual")
        has("#sendMode", "Auto")
        click("#reverse")
        has("#direction", "Reverse")
        click("#recall")
        has("#toneMode", "Auto")
        click("#listen")
        has("#listen", "Enable sound")
        assert page.evaluate("disconnected>0")
        n = page.evaluate("buffers")
        page.wait_for_timeout(160)
        assert n == page.evaluate("buffers")
        click("#stop")
        if width == 1280:
            click("#learn")
            click("#inc1")
            click("#dec6")
            page.wait_for_timeout(250)
            loc("#k1").focus()
            page.keyboard.press("ArrowRight")
            has("#file", "Your take 1")
            has("#phrase", "Reed D")
            click("#stop")
            saved = download("#save")
            assert (
                len(saved) == 64
                and 77 in saved[:32]
                and 80 in saved[:32]
                and 69 in saved[32:]
            )
            click("#loopA")
            has("#phrase", "Reed A")
            has("#tone", "80")
            click("#guide")
            click("#learn")
            click("#inc6")
            click("#hold")
            has("#pedal", "D4 sustained")
            click("#detach")
            has("#pedal", "D4 sustained")
            has("#link", "offline")
            has("#tone", "80")
            has("#send", "69")
            click("#hold")
            click("#stop")
            assert saved == download("#save")
            click("#reset")
            assert example == download("#save")
            for name, src in (
                ("afterglow-motion.csv", "results/trace.csv"),
                ("learned.hpp", "learned.hpp"),
            ):
                assert (
                    download(f'a[download="{name}"]') == Path("r129", src).read_bytes()
                )
            with page.expect_download() as item:
                click('a[download="afterglow-motion.zip"]')
            with ZipFile(item.value.path()) as kit:
                for name in kit.namelist():
                    assert (
                        kit.read(name)
                        == Path(
                            "../.." if name == "LICENSE" else "r129", name
                        ).read_bytes()
                    )
                assert {
                    "r107.patch",
                    "travel.hpp",
                    "learned.hpp",
                    "gesture.hpp",
                    "knobs.hpp",
                } <= set(kit.namelist())
            print(
                "User take, keyboard edit, A/D, interrupt, last good clip, reset and downloads passed",
                flush=True,
            )
            click("#listen")
            page.reload()
            has("#listen", "Mute sound")
            assert page.evaluate("buffers===0")
            click("#play")
            for label in [
                "Learn",
                "Replay",
                "Reverse",
                "Take over",
                "Disconnect",
                "Continue",
                "Recall",
                "Guide complete",
            ]:
                guard()
                expect(loc("#title")).to_have_text(label, timeout=6500)
            has("#notice", "288 attacks")
            assert page.evaluate("signal&&rendered===1344000")
            click("#listen")
            print(
                "Saved sound preference, complete 28-second guide and 1,344,000 digital frames passed",
                flush=True,
            )
        assert page.evaluate("document.documentElement.scrollWidth<=innerWidth")
        page.route(
            "**/minimidi",
            lambda r: r.fulfill(body="Experiment menu", content_type="text/plain"),
        )
        if width == 390:
            click("header .brand svg")
        else:
            loc("header .brand").focus()
            page.keyboard.press("Enter")
        expect(loc("body")).to_contain_text("Experiment menu")
        print(
            width,
            "px, all seven cues, detach under pedal, manual K1, reverse, recall, opt-in, mute, menu passed",
            flush=True,
        )
        page.close()
    browser.close()
    assert not errors, errors
