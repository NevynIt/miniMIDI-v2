"""Run against the static workbench with Playwright Chromium and synthetic devices."""
import io
import os
import re
import wave
import struct
import tempfile
from pathlib import Path
from playwright.sync_api import sync_playwright, expect

with sync_playwright() as pw, tempfile.TemporaryDirectory() as tmp:
    browser = pw.chromium.launch(args=["--use-fake-device-for-media-stream", "--use-fake-ui-for-media-stream"])
    page = browser.new_page(viewport={"width": 1360, "height": 950})
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.goto(os.getenv("DSP_URL","http://127.0.0.1:8101/"))
    def el(name):
        return page.locator("#" + name)
    def click(name):
        el(name).click()
    def save(kind):
        with page.expect_download() as grab:
            el("save").select_option(kind)
        filename = Path(tmp) / grab.value.suggested_filename
        grab.value.save_as(filename)
        return filename
    def patch(name, marker):
        el("patch").select_option(name)
        expect(el("sourceText")).to_have_value(Path(f"examples/{name}.dsp").read_text())
        expect(el("stats")).to_contain_text(marker, timeout=10000)
    expect(el("status")).to_have_text("Ready")
    expect(el("params")).to_contain_text("pitch")
    click("binaryTab")
    assert "tune r2, r12" in el("sourceText").input_value()
    click("sourceTab")
    click("compare")
    expect(el("results").locator("audio")).to_have_count(4, timeout=15000)
    click("midiToggle")
    el("ccValue").fill("127")
    click("send")
    expect(el("value12")).to_have_text("880 hz")
    click("play")
    expect(el("stats")).to_contain_text("work / block", timeout=15000)
    click("attack")
    click("record")
    click("attack")
    page.wait_for_timeout(300)
    with page.expect_download() as wav:
        click("record")
    raw=wav.value.path().read_bytes()
    with wave.open(io.BytesIO(raw)) as f:
        assert f.getnchannels()==2 and f.getnframes()>128
        pcm=f.readframes(f.getnframes())
        assert max(abs(x[0]) for x in struct.iter_unpack("<h",pcm))>100
    print("AudioWorklet render, CC, WAV and four profiles passed")
    old=el("sourceText").input_value()
    el("sourceText").fill("sample:\n  BAD x")
    click("apply")
    expect(el("notice")).to_contain_text("Unknown instruction")
    expect(el("status")).to_have_text("Draft")
    click("capture")
    expect(el("trace")).to_contain_text("tune")
    click("run")
    expect(el("trace")).to_contain_text("Replay matches")
    el("sourceText").fill(old)
    patch("echo","work / block")
    click("spectrum")
    click("scope")
    click("bypass")
    click("bypass")
    el("sourceText").evaluate("""e=>{e.selectionStart=e.selectionEnd=e.value.indexOf('lkp_arr');e.click()}""")
    click("break")
    expect(el("trace")).to_contain_text("lkp_arr")
    click("step")
    expect(el("trace")).to_contain_text("mov y")
    click("run")
    expect(el("trace")).to_contain_text("Replay matches")
    click("rewind")
    click("step")
    click("retest")
    expect(el("difference")).to_contain_text("difference 0 over")
    session=save("json")
    bytecode=save("dvm")
    el("sourceText").fill(el("sourceText").input_value().replace("add x, y","mov x, 0"))
    click("apply")
    expect(el("position")).to_contain_text("Earlier patch")
    click("retest")
    expect(el("difference")).not_to_contain_text("difference 0 over")
    expect(el("difference")).to_be_visible()
    assert bytecode.read_bytes()[:4]==b"DVM1"
    el("file").set_input_files(session)
    expect(el("notice")).to_contain_text("Session restored")
    click("run")
    expect(el("trace")).to_contain_text("Replay matches")
    el("file").set_input_files(bytecode)
    expect(el("sourceText")).to_have_value(re.compile(r'.*read x, 0.*',re.S))
    print("Invalid edits, live breakpoint, replay and session passed")
    el("source").select_option("wav")
    el("audioFile").set_input_files({"name":"loop.wav","mimeType":"audio/wav","buffer":raw})
    expect(el('source')).to_contain_text("loop.wav")
    click('play')
    expect(el("stats")).to_contain_text("work / block",timeout=12000)
    el("source").select_option("mic")
    click("play")
    expect(el("device")).to_be_visible(timeout=12000)
    expect(el("stats")).to_contain_text("work / block",timeout=12000)
    click("capture")
    expect(el("trace")).to_contain_text("sel i0")
    click("run")
    expect(el("trace")).to_contain_text("Replay matches")
    patch("runaway","work / block")
    expect(el("notice")).to_contain_text("Execution budget")
    patch("drive","work / block")
    expect(el("notice")).to_be_hidden()
    click("stop")
    for mode in ["FIXED16","FIXED32","FLOAT64","FLOAT32"]:
        el("profile").select_option(mode)
        expect(el("stats")).to_contain_text(mode)
    page.set_viewport_size({"width":360,"height":780})
    assert page.evaluate("document.documentElement.scrollWidth <= innerWidth")
    click("help")
    expect(el("reference")).to_contain_text(".param")
    print("Loop input, virtual microphone, recovery and mobile layout passed")
    assert not errors,errors
    browser.close()
