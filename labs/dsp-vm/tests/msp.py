"""Chromium and a loop-free MIDI receiver. The real worklet runs without a sound card."""

import os
import tempfile
from pathlib import Path
from playwright.sync_api import sync_playwright, expect

with sync_playwright() as pw, tempfile.TemporaryDirectory() as tmp:
    browser = pw.chromium.launch(args=["--disable-audio-output"])
    p = browser.new_page(viewport={"width": 1360, "height": 940})
    p.set_default_timeout(9000)
    errors = []
    p.on("pageerror", lambda e: errors.append(str(e)))
    p.on("console", lambda msg: errors.append(msg.text) if msg.type == "error" else None)
    p.add_init_script("""{
      const k = {id:'k',name:'Keys'}, pad={id:'p',name:'Pads'}
      window.sent=[]
      const sink={id:'r',name:'Receiver',send:data=>sent.push([...data])}
      const io={inputs:new Map([['k',k],['p',pad]]),outputs:new Map([['r',sink]])}
      Object.defineProperty(navigator,'requestMIDIAccess',{value:async()=>io})
      window.key=(a,b=100,second=false)=>(second?pad:k).onmidimessage({data:[144,a,b]})
    }""")
    p.goto(os.getenv("DSP_URL","http://127.0.0.1:8101/")+"studio.html?patch=harmony")

    def loc(name):
        return p.locator("#"+name)

    def click(name):
        loc(name).click()

    def fits():
        assert p.evaluate("document.documentElement.scrollWidth <= innerWidth")

    expect(loc("state")).to_have_text("Ready")
    expect(loc("messages").locator("button")).to_have_count(3)
    loc("messages").locator("button").nth(1).click()
    expect(loc("pc")).to_contain_text("emit")
    expect(loc("message")).to_contain_text("On F♯4")
    expect(loc("message")).to_contain_text("On C4")
    click("step")
    expect(loc("delta")).to_contain_text("MIDI out")
    loc("eventLog").locator("button").first.click()
    loc("eventKey").fill("61")
    click("forkEvent")
    expect(loc("messages")).to_contain_text("On D♯4")
    expect(loc("branch")).to_have_value("1")
    click("compare")
    expect(loc("auditions").locator("audio")).to_have_count(2)
    with p.expect_download() as grab:
        loc("save").select_option("json")
    file = Path(tmp) / "trace.json"
    grab.value.save_as(file)
    loc("branch").select_option("0")
    expect(loc("messages")).to_contain_text("On D4")
    loc("file").set_input_files(file)
    expect(loc("branch")).to_have_value("1")
    expect(loc("messages")).to_contain_text("On D♯4")
    print("Captured input, MIDI trace, raw writes, A/B and session round-trip passed")
    p.reload()
    expect(loc("state")).to_have_text("Ready")
    loc("mode").select_option("debug")
    click("musicBreak")
    click("connect")
    expect(loc("state")).to_have_text("Debugging")
    expect(loc("portAssignments").locator("select")).to_have_count(2)
    loc("external").select_option("r")
    p.evaluate("key(60)")
    expect(loc("state")).to_have_text("Paused")
    expect(loc("back")).to_be_disabled()
    expect(loc("sendBatch")).to_be_disabled()
    expect(loc("midiStatus")).to_contain_text("Pending")
    before = loc("position").inner_text()
    click("review")
    expect(loc("back")).to_be_enabled()
    click("back")
    assert loc("position").inner_text()!=before
    click("review")
    assert loc("position").inner_text()==before
    assert p.evaluate("sent")==[]
    click("play")
    expect(loc("state")).to_have_text("Debugging")
    p.wait_for_function("sent.length===3")
    assert p.evaluate("sent")==[[144,k,100] for k in (62,66,69)]
    p.evaluate("key(60,0)")
    p.wait_for_function("sent.length===6")
    assert p.evaluate("sent.slice(3)")==[[128,k,0] for k in (62,66,69)]
    click("capture")
    expect(loc("position")).to_contain_text("Block 1/")
    click("newerMidi")
    expect(loc("messages")).to_contain_text("Off D4")
    click("listen")
    assert p.evaluate("sent.length")==6
    click("sendBatch")
    assert p.evaluate("sent.length")==9
    click("stop")
    print("Live breakpoint, parked PC, velocity-zero release and explicit MIDI audition passed")
    loc("example").select_option("strum")
    expect(loc("midiHint")).to_contain_text("second keyboard")
    expect(loc("external")).to_have_value("")
    loc("portAssignments").locator("select").nth(1).select_option("2")
    click("play")
    expect(loc("state")).to_have_text("Debugging")
    p.evaluate("key(60);key(64);key(67);key(60,100,true)")
    expect(loc("monitor")).to_contain_text("On E4")
    p.evaluate("key(60,0,true)")
    expect(loc("monitor")).to_contain_text("Off G4")
    click("stop")
    for name in ("vocal", "pulse", "highest", "split", "clock", "harmony"):
        loc("example").select_option(name)
        p.wait_for_function("name=>document.querySelector('#code').value.toLowerCase().includes('; '+name)",arg=name)
        for width in (360,768,1360):
            p.set_viewport_size({"width":width,"height":920})
            fits()
    loc("example").select_option("vocal")
    expect(loc("source")).to_have_value("voice")
    expect(loc("midiHint")).to_contain_text("syllables")
    loc("musicValue").fill("36")
    click("musicBreak")
    click("continue")
    expect(loc("position")).to_contain_text("Watchpoint")
    first = loc("position").inner_text()
    click("continue")
    expect(loc("position")).to_contain_text("Watchpoint")
    assert loc("position").inner_text() != first
    loc("messages").get_by_text("On C2", exact=False).first.click()
    expect(loc("pc")).to_contain_text("emit")
    expect(loc("message")).to_contain_text("Vocal")
    click("step")
    expect(loc("delta")).to_contain_text("MIDI out")
    print("Second generated bass attack jumps to the correct EMIT and word writes")
    p.goto(os.getenv("DSP_URL","http://127.0.0.1:8101/")+"studio.html?patch=harmony&sound=glass")
    expect(loc("state")).to_have_text("Ready")
    expect(loc("part")).to_contain_text("Glass")
    expect(loc("messages")).to_contain_text("On F♯4")
    p.keyboard.down("a")
    expect(loc("voice2")).to_have_text("D4")
    expect(loc("voice3")).to_have_text("F♯4")
    expect(loc("voice4")).to_have_text("A4")
    p.keyboard.up("a")
    click("stop")
    assert not errors, errors
    print("Named input assignment, new patches, monitor-only default and narrow screens passed")
    browser.close()
