"""Muted, isolated browser checks. No node is allowed to feed a real destination."""

import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory
from urllib.parse import urlparse
from zipfile import ZipFile

from playwright.sync_api import expect, sync_playwright

stop = Path("/tmp/minimidi-watch-20261219/STOP")
url = sys.argv[1] if len(sys.argv) > 1 else Path("dist/r107.html").resolve().as_uri()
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

        def scene(t, s, loc=loc):
            expect(loc("#track" + str(t))).to_have_attribute("data-scene", s)

        expect(loc("#play")).to_be_enabled()
        assert page.evaluate("document.documentElement.scrollWidth<=innerWidth")
        assert page.evaluate("window.buffers===0")
        expect(loc("#grid .box")).to_have_count(160)
        expect(loc("header .brand svg")).to_have_count(1)
        assert urlparse(loc("header a.brand").get_attribute("href")).path == "/minimidi"
        has("#listen", "Enable sound")
        click("#live")
        click(".scenes button:nth-child(2)")
        scene(0, "B")
        scene(1, "B")
        scene(2, "A")
        click("#d4")
        has("#notice", "Holding D4")
        click("#pedal")
        click("#d4")
        has("#notice", "Pedal holds")
        click("#pedal")
        has("#notice", "Pedal up")
        click(".scenes button:nth-child(3)")
        click("#kit")
        click("#bass")
        scene(0, "off")
        scene(1, "off")
        scene(3, "C")
        click(".scenes button:nth-child(4)")
        scene(0, "D")
        scene(1, "D")
        assert page.evaluate(
            "document.documentElement.scrollWidth<=innerWidth && buffers===0"
        )
        page.keyboard.press("Escape")
        expect(loc("#stop")).to_be_disabled()
        click("#listen")
        has("#listen", "Mute sound")
        assert page.evaluate("buffers===0")
        click("#play")
        page.wait_for_function("signal && rendered>1000")
        click("#listen")
        has("#listen", "Enable sound")
        assert page.evaluate("disconnected>0")
        n = page.evaluate("buffers")
        page.wait_for_timeout(160)
        assert n == page.evaluate("buffers")
        click("#stop")
        click("#synth")
        click("#stock")
        click("#play")
        expect(loc("#after")).to_be_disabled()
        expect(loc("#blank")).to_be_disabled()
        has("#notice", "Stock")
        click("#stop")
        click("#after")
        click("#flash")
        if width == 1280:
            for filename in ["afterglow.hpp", "attacks.csv"]:
                with page.expect_download() as item:
                    click('a[download="' + filename + '"]')
                assert (
                    item.value.path().read_bytes()
                    == Path("r107", filename).read_bytes()
                )
            with page.expect_download() as item:
                click('a[download="afterglow-exporter.zip"]')
            with ZipFile(item.value.path()) as archive, TemporaryDirectory() as work:
                # The packet must contain exactly the local exporter before we run it.
                assert set(archive.namelist()) == {
                    "README.txt",
                    "LICENSE",
                    "r07/afterglow.sqc",
                    "r107/export.lua",
                    "r107/adapter.inc",
                    "r107/afterglow.hpp",
                    "r107/attacks.csv",
                    "r107/r105.patch",
                }
                for entry in archive.namelist():
                    if entry.startswith("r"):
                        assert archive.read(entry) == Path(entry).read_bytes()
                archive.extractall(work)
                guard()
                subprocess.run(
                    [
                        Path("build-r107/lua-5.4.8/src/lua").resolve(),
                        "-E",
                        "r107/export.lua",
                        "out.hpp",
                        "out.csv",
                    ],
                    cwd=work,
                    check=True,
                )
                assert (
                    Path(work, "out.hpp").read_bytes()
                    == Path("r107/afterglow.hpp").read_bytes()
                )
                assert (
                    Path(work, "out.csv").read_bytes()
                    == Path("r107/attacks.csv").read_bytes()
                )
            click("#listen")
            page.reload()
            has("#listen", "Mute sound")
            assert page.evaluate("buffers===0")
            for gap, count in [(0, 151), (38, 189)]:
                if gap:
                    click("#blank")
                click("#play")
                for t, s in [
                    (1, "B"),
                    (2, "A"),
                    (5, "C"),
                    (0, "B" if gap else "off"),
                    (0, "D"),
                ]:
                    guard()
                    expect(loc("#track" + str(t))).to_have_attribute(
                        "data-scene", s, timeout=6200
                    )
                guard()
                expect(loc("#stop")).to_be_disabled(timeout=6200)
                has("#count", str(count) + " attacks")
                has("#notice", str(gap) + " Kit and Bass")
                if not gap:
                    assert page.evaluate("signal && rendered===768000")
                    click("#listen")
                else:
                    assert page.evaluate("rendered===768000")
                print(
                    "Timed browser show",
                    count,
                    "attacks,",
                    gap,
                    "Kit/Bass in break",
                    flush=True,
                )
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
            "px, live scenes, pedal, stops, sound, keyboard or symbol menu passed",
            flush=True,
        )
        page.close()
    browser.close()
    assert not errors, errors
