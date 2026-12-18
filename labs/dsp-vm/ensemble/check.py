"""Use the integrator's real shell, compiler, transfer code and C++ loader with a fake serial port."""
import argparse
from pathlib import Path
import shutil
import subprocess
from playwright.sync_api import sync_playwright, expect

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("usb", type=Path, help="Path to the integration checkout's labs/usb-descriptors")
args = parser.parse_args()
usb = args.usb.resolve()
source = usb / "ensemble"
here = Path(__file__).resolve().parent
out = here.parent / "build-ensemble"
out.mkdir(exist_ok=True)
page = (source / "stage.html").read_text().replace("/*CONTROL*/", (source / "console.js").read_text())
page = page.replace("<!--EDITORS-->", '<div class="view" id="synth">' + (here / "page.html").read_text() + '</div>')
(out / "test.html").write_text(page.replace("PAGE_DEFAULT", "synth"))
shutil.copyfile(source / "pages/BUILD.JS", out / "BUILD.JS")
shutil.copyfile(usb / "build/ensemble/BAND.TXT", out / "BAND.TXT")

mock = r"""
const s=window.board={seq:Array(15).fill(0),engine:[1,1,0,0],images:[0,0,0],mhz:125,
  knobs:[0x732007,0x732008],duet:[0,0,0,0],routes:[1,2],under:0,over:0,miss:0,drops:0}
let receiver,slot,size,bytes
window.sent=[]
const port={open:async()=>{},setSignals:async()=>{},close:async()=>{},
  readable:new ReadableStream({start(c){receiver=c}}),
  writable:new WritableStream({write(chunk){
    const line=new TextDecoder().decode(chunk).trim().replace(/^@/,'')
    const [cmd,x,y]=line.split(' ')
    if(cmd!=='status')sent.push(line)
    let reply='OK'
    if(cmd==='status')reply=JSON.stringify(s)
    if(cmd==='harmony'){s.seq[9]=+x;s.routes[0]=+x?10:1}
    if(cmd==='minor')s.seq[10]=+x
    if(cmd==='upload'){slot=+x;size=+y;bytes=[]}
    if(cmd==='chunk'){
      if(bytes.length!==+x)reply='ERR'
      bytes.push(...y.match(/../g).map(t=>parseInt(t,16)))
    }
    if(cmd==='install'){
      if(bytes.length!==size||window.rejectNext)reply='ERR'
      else {
        window.last={slot,bytes}
        s.images[slot-1]=new DataView(Uint8Array.from(bytes).buffer).getUint32(bytes.length-4,true)
      }
    }
    receiver.enqueue(new TextEncoder().encode('\x1e'+reply+'\n'))
  }})}
Object.defineProperty(navigator,'serial',{value:{requestPort:async()=>port,addEventListener(){}}})
"""
with sync_playwright() as pw:
    browser = pw.chromium.launch()
    p = browser.new_page(viewport={"width": 350, "height": 850})
    p.set_default_timeout(5000)
    errors = []
    p.on("pageerror", lambda e: errors.append(str(e)))
    p.on("console", lambda m: errors.append(m.text) if m.type == "error" else None)
    p.add_init_script(mock)
    p.goto((out / "test.html").as_uri())
    loc = p.locator
    expect(loc("#svUpload")).to_be_disabled()
    p.click("#svBuild")
    expect(loc("#svMessage")).to_contain_text("Fixed16")
    p.click("#plug")
    expect(loc("#svUpload")).to_be_enabled()
    assert p.evaluate("sent.length") == 0
    p.screenshot(path=str(out / "phone.png"), full_page=True)
    for slot in range(1, 4):
        p.click(f"#svSlots button:nth-child({slot})")
        for i in range(3):
            p.select_option("#svBank", str(i))
            p.click("#svLoad")
            p.click("#svBuild")
            expect(loc("#svUpload")).to_be_enabled()
            p.click("#svUpload")
            expect(loc("#svMatch")).to_have_text("Matches Pico")
            info = p.evaluate("last")
            assert info["slot"] == slot
            stem = out / f"{slot}-{i}"
            stem.with_suffix(".dsp").write_text(loc("#svCode").input_value())
            stem.with_suffix(".dvm").write_bytes(bytes(info["bytes"]))
            assert p.evaluate("document.documentElement.scrollWidth <= innerWidth")
    p.set_viewport_size({"width": 1180, "height": 900})
    p.click("#svHarmony")
    expect(loc("#svRoute")).to_contain_text("Reed + USB A")
    p.keyboard.down("a")
    p.locator("#svKnobs input").press("End")
    p.keyboard.up("a")
    p.wait_for_function("sent.includes('key 1 60 0') && sent.includes('minor 127')")
    p.click("#svSlots button:nth-child(2)")
    p.keyboard.down("d")
    p.click("#svSlots button:nth-child(1)")
    p.keyboard.up("d")
    p.wait_for_function("sent.includes('key 2 64 0')")
    p.click("#svPrograms button:nth-child(3)")
    p.keyboard.press("a")
    p.wait_for_function("sent.filter(x=>x==='key 1 60 0').length===2")
    p.screenshot(path=str(out / "desktop.png"), full_page=True)
    p.click("#svCode")
    count = p.evaluate("sent.length")
    p.keyboard.press("a")
    assert p.evaluate("sent.length") == count
    expect(loc("#svUpload")).to_be_disabled()
    p.fill("#svCode", "sample:\n bogus\n ret")
    p.click("#svBuild")
    expect(loc("#svMessage.bad")).to_be_visible()
    p.on("dialog", lambda dialog: dialog.accept())
    p.set_input_files("#svFile", str(out / "1-1.dsp"))
    expect(loc("#svCode")).to_have_value((out / "1-1.dsp").read_text().strip() + "\n")
    with p.expect_download() as save:
        p.click("#svSave")
    assert save.value.path().read_bytes() == (out / "1-1.dsp").read_bytes()
    p.click("#svBuild")
    p.evaluate("window.rejectNext=true")
    p.click("#svUpload")
    expect(loc("#svMessage.bad")).to_contain_text("failed")
    p.click("#plug")
    expect(loc("#svUpload")).to_be_disabled()
    assert not errors, errors
    browser.close()
    print("Offline compiler, upload and status, controls, release, drafts, errors and 350px layout OK")

def run(*cmd):
    subprocess.run(cmd, check=True, cwd=out)

run("cmake", "-S", source/"dsp-vm", "-B", "native", "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
    "-DDSP_CORE_ONLY=ON", "-DDSP_ARITHMETIC=FIXED", "-DDSP_PRECISION=16", "-DDSP_PHASE_BITS=32")
run("cmake", "--build", "native", "--parallel", "5")
run("c++", "-std=c++20", "-O2", "-DDSP_FIXED=1", "-DDSP_PRECISION=16", "-DDSP_PHASE_BITS=32",
    "-DDSP_NATIVE_CHAIN=1", "-DDSP_CORE_ONLY=1", "-I"+str(source/"dsp-vm/include"), "-I"+str(source),
    "-I"+str(usb/"src"), "-I"+str(usb/"build"), "-Inative", here/"check.cpp", "native/libdsp.a", "-o", "loader-check")
run("./loader-check")
