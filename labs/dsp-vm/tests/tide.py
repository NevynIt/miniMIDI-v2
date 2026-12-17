"""Check both Glass Tide drives, the browser instrument and its offline USB controller."""
from pathlib import Path
import subprocess
import wave
from playwright.sync_api import sync_playwright, expect

lab = Path(__file__).resolve().parents[1]
stage = lab / "build-tide"
for board in ("pico", "pico2"):
    elf = stage / board / "mm_usb.elf"
    symbols = subprocess.check_output(["arm-none-eabi-nm", "-C", elf], text=True).splitlines()
    for name in ("engine::process(", "dsp::VM::execute(", "dsp::Rack::run(", "::voice<2>("):
        assert any(line.startswith("200") and name in line for line in symbols), name
    drive = stage / board / "mm_usb_drive/drive_image.img"
    target = stage / board / "extracted"
    subprocess.run(["python3", stage / "pico-drive/check.py", drive, target], check=True)
    for name in ("START.HTM", "TIDE.TXT"):
        expected = lab / "web/tide.html" if name.endswith("HTM") else stage / "demo" / name
        assert (target / name).read_bytes() == expected.read_bytes()

pcm = (stage / "score.raw").read_bytes()
assert len(pcm) == 128 * 96 * 64 * 4
with wave.open(str(stage / "glass-tide.wav"), "wb") as w:
    w.setparams((2, 2, 48000, 0, "NONE", "NONE"))
    w.writeframes(pcm)

# A second full performance with the smaller DSP_CORE_ONLY build in WASM.
# Compare every 16-bit stereo sample with the host USB test, no audio devices.
subprocess.run(["node", "-e", """
const fs=require('fs'), assert=require('assert')
const wasm=fs.readFileSync('build-tide-web/tide.wasm')
const pcm=fs.readFileSync('build-tide/score.raw')
const f = new WebAssembly.Instance(new WebAssembly.Module(wasm)).exports
f._initialize()
assert(f.boot())
assert(f.push(176,119,127))
let steps=0, keys=0
for(let offset=0;offset<pcm.length;offset+=256){
  const pos=f.render()
  assert(pos)
  assert(pcm.subarray(offset,offset+256).equals(Buffer.from(f.memory.buffer,pos,256)),'PCM mismatch '+offset)
  for(let m;m=f.pop();){
    if(m>>16===144)keys++
    if(m>>8===0xbf74)assert.strictEqual(m&127,steps++)
  }
}
assert.strictEqual(steps,128)
assert.strictEqual(keys,114)
console.log('Full loop matches Fixed16 host byte for byte, 128 steps, 114 attacks')
"""], cwd=lab, check=True)

mock = """
window.sent=[]
const port={name:'miniMIDI Glass Tide MIDI 1',state:'connected',open:async()=>{},close:async()=>{}}
window.linkIn={...port}
window.linkOut={...port,send:data=>sent.push(data)}
window.ports={inputs:new Map([[0,linkIn]]),outputs:new Map([[0,linkOut]])}
Object.defineProperty(navigator,'requestMIDIAccess',{value:async()=>ports})
window.usb=(...data)=>linkIn.onmidimessage({data})
window.stops=0
window.streams=[]
const track={stop:()=>stops++}
Object.defineProperty(navigator,'mediaDevices',{value:{
  enumerateDevices:async()=>[{kind:'audioinput',label:'Internal microphone',deviceId:'mic'},
    {kind:'audioinput',label:stops?'miniMIDI Glass Tide':'',deviceId:'tide'}],
  getUserMedia:async opts=>{streams.push(opts.audio);return {getTracks:()=>[track],getAudioTracks:()=>[track]}}
}})
window.Audio=class { play(){} pause(){} }
"""
with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--disable-audio-output"])
    p = browser.new_page(viewport={"width": 1080, "height": 900}, has_touch=True)
    p.set_default_timeout(4000)
    errors = []
    p.on("pageerror", lambda e: errors.append(str(e)))
    p.on("console", lambda msg: print(msg.text[:170]) if msg.type == 'error' else None)
    p.add_init_script(mock)
    p.goto((lab / "dist/tide.html").as_uri())
    with p.expect_download() as downloaded:
        p.click("#source")
    assert downloaded.value.path().read_bytes() == (stage / "demo/TIDE.TXT").read_bytes()
    p.click("#preview")
    expect(p.locator("#mode")).to_have_text("Score")
    expect(p.locator("#bars span.active")).to_have_count(1)
    p.click("#major")
    p.keyboard.down("a")
    expect(p.locator("#notes")).to_have_text("D4 F♯4 A4")
    p.click("#minor")
    expect(p.locator("#notes")).to_have_text("D4 F4 A4")
    p.click("#up")
    p.keyboard.up("a")
    expect(p.locator("#notes")).to_have_text("—")
    p.click("#down")
    p.locator("#c71").focus()
    p.keyboard.press("End")
    expect(p.locator("#v71")).to_have_text("4×")
    p.keyboard.down("a")
    p.evaluate("window.dispatchEvent(new Event('blur'))")
    expect(p.locator("#notes")).to_have_text("—")
    p.keyboard.up("a")
    p.click("#restart")
    expect(p.locator("#notes")).to_have_text("D3 F♯3 A3")
    p.screenshot(path=stage / "desktop.png", full_page=True)
    p.click("#stop")
    expect(p.locator("#notes")).to_have_text("—")
    p.click("#preview")
    p.goto((stage / "pico/extracted/START.HTM").as_uri())
    expect(p.locator("#preview")).to_be_hidden()
    p.set_viewport_size({"width": 350, "height": 810})
    p.click("#link")
    assert p.evaluate("sent") == [[176,119,127]]
    p.evaluate("usb(191,80,127);usb(191,116,70);usb(191,1,127);usb(191,117,0);usb(191,118,62);usb(144,65,90);usb(144,69,90)")
    for cc, val in [(74,32),(71,32),(72,84),(91,76),(7,97)]:
        p.evaluate(f"usb(191,{cc},{val})")
    expect(p.locator("#notes")).to_have_text("D4 F4 A4")
    assert p.evaluate("sent.length===1 && document.documentElement.scrollWidth<=350")
    p.screenshot(path=stage / "phone.png", full_page=True)
    p.click("#listen")
    assert p.evaluate("streams.length===2 && streams[1].deviceId.exact==='tide' && stops===1")
    p.click("#listen")
    assert p.evaluate("stops===2")
    p.locator("#piano button").first.tap()
    assert p.evaluate("sent.slice(-2).map(m=>m.slice(0,2))")==[[144,60],[128,60]]
    p.keyboard.down("a")
    p.keyboard.down("a")
    p.keyboard.up("a")
    assert p.evaluate("sent.length===5")
    p.click("#stop")
    assert p.evaluate("sent.at(-1)")==[176,123,0]
    p.evaluate("linkOut.state='disconnected';ports.onstatechange()")
    expect(p.locator("#restart")).to_be_disabled()
    p.click("#link")
    expect(p.locator("#status")).to_contain_text("unavailable")
    assert not errors, errors
    browser.close()
    print("Offline AudioWorklet, mock USB monitor, telemetry, controls, touch and computer keys passed")
