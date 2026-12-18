"""Use the Studio shell and real compiler offline. Serial packets terminate at a mock Pico."""
import argparse
import shutil
from pathlib import Path
from playwright.sync_api import sync_playwright, expect

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("usb",type=Path,nargs="?",default="/workspace/labs/usb-descriptors/labs/usb-descriptors")
usb=parser.parse_args().usb.resolve()
here=Path(__file__).resolve().parent
out=here.parent/"build-studio"
out.mkdir(exist_ok=True)
shell=usb/"studio"
js=(shell/"console.js").read_text()
if "![1, 2, 3].includes(slot)" in js:
    print("Pre-Studio shell fixture with fourth upload slot enabled")
    js=js.replace("![1, 2, 3].includes(slot)","![1, 2, 3, 4].includes(slot)")
page=(shell/"stage.html").read_text().replace("/*CONTROL*/",js)
# Observe project callbacks without changing anything inside the fragment.
instrument_register = """<script>
window.draftsProbe={}
const registerDrafts = Ensemble.register
Ensemble.register=(name,save,restore)=>{
  draftsProbe[name]={save,restore}
  if(registerDrafts)registerDrafts.call(Ensemble,name,save,restore)
}
</script>"""
fragment=instrument_register+(here/"page.html").read_text()
page=page.replace("<!--EDITORS-->",'<div class="view" id="synth">'+fragment+'</div>')
(out/"test.html").write_text(page.replace("PAGE_DEFAULT","synth"))
shutil.copyfile(usb/"build/ensemble/BUILD.JS",out/"BUILD.JS")
mock=r"""
window.sent=[]
window.board={rack:[0,2,3],duet:[0,0,0,0,0,0],knobs:[0x732007,0x732008],images:[0,0,0,0],
  seq:Array(15).fill(0),engine:[1,1,0,0],mhz:125,miss:0,drops:0,under:0,over:0,fxKnobs:[111,41,108],
  routes:[1,2,4,4,4,4,2,1,2,1,10],audio:[1,2,11,3,3,8,3],buses:[2,70,0,0],peaks:Array(9).fill(3000),
  show:[0,0,0,0,0],strips:Array(7).fill(16484),master:100,fx:[2,70,1]}
const s=window.board
let receiver,slot,size,bytes,chunks
const port={open:async()=>{},setSignals:async()=>{},close:async()=>{},
  readable:new ReadableStream({start(c){receiver=c}}),
  writable:new WritableStream({write(chunk){
    const line=new TextDecoder().decode(chunk).trim().replace(/^@/,'')
    const [cmd,x,y,z]=line.split(' ')
    if(cmd!=='status')sent.push(line)
    let reply='OK'
    if(cmd==='status')reply=JSON.stringify(s)
    if(cmd==='harmony'){s.seq[9]=+x;s.routes[0]=+x?96:1}
    if(cmd==='minor')s.seq[10]=+x
    if(cmd==='show'||cmd==='bank'){s.rack=+x?[1,6,0]:[0,2,3];s.images[0]=s.images[1]=0;s.show=cmd==='show'?[1,1,0,0,1]:[0,0,0,0,0]}
    if(cmd==='slot')s.images[x-1]=0
    if(cmd==='lead')s.show[1]=0
    if(cmd==='audio')s.audio[x]=+y
    if(cmd==='bus')s.buses.splice(2*x,2,+y,+z)
    if(cmd==='param')s.fxKnobs[[74,71,7].indexOf(+x)]=+y
    if(cmd==='upload'){slot=+x;size=+y;bytes=[];chunks=[]}
    if(cmd==='chunk'){
      chunks.push(line.slice('chunk '.length))
      if(bytes.length!==+x)reply='ERR'
      bytes.push(...y.match(/../g).map(t=>parseInt(t,16)))
    }
    if(cmd==='install'){
      if(bytes.length!==size||window.rejectNext)reply='ERR'
      else{
        window.last={slot,bytes,chunks}
        s.images[slot-1]=new DataView(Uint8Array.from(bytes).buffer).getUint32(bytes.length-4,true)
      }
    }
    receiver.enqueue(new TextEncoder().encode('\x1e'+reply+'\n'))
  }})}
Object.defineProperty(navigator,'serial',{value:{requestPort:async()=>port,addEventListener(){}}})
"""
with sync_playwright() as pw:
    browser=pw.chromium.launch()
    p=browser.new_page(viewport={"width":350,"height":870})
    p.set_default_timeout(3700)
    errors=[]
    p.on("pageerror",lambda e:errors.append(str(e)))
    p.on("console",lambda m:errors.append(m.text) if m.type=="error" else None)
    p.on("dialog",lambda d:d.accept())
    p.add_init_script(mock)
    p.goto((out/"test.html").as_uri()+"#synth")
    loc=p.locator
    if errors: raise RuntimeError(errors)
    p.evaluate("""() => {
      const upload=Ensemble.upload
      Ensemble.upload=(slot,bytes,source)=>{window.source=source;return upload(slot,bytes,source)}
    }""")
    p.click("#svBuild")
    expect(loc("#svMessage")).to_contain_text("Fixed16")
    expect(loc("#svUpload")).to_be_disabled()
    p.click("#plug")
    expect(loc("#svUpload")).to_be_enabled()
    for i,total in enumerate([3,3,5,4,3]):
        if i==4:
            p.click("#svTide")
            expect(loc("#svScore")).to_be_visible()
            expect(loc("#svSlots button").first).to_contain_text("6 voices")
            p.click("#svSlots button:nth-child(2)")
            expect(loc("#svUpload")).to_be_disabled()
        p.click(f"#svSlots button:nth-child({i%4+1})")
        for j in range(total):
            p.select_option("#svBank",str(j))
            p.click("#svLoad")
            p.click("#svBuild")
            expect(loc("#svUpload")).to_be_enabled()
            p.click("#svUpload")
            expect(loc("#svMatch")).to_have_text("Matches Pico")
            info=p.evaluate("last")
            assert info["slot"]==i%4+1
            text=loc("#svCode").input_value()
            assert p.evaluate("window.source")==text
            if i==3: assert text==(here/(["ember","air","velvet","octave"][j]+".dsp")).read_text()
            stem=out/f"{i}-{j}"
            stem.with_suffix(".dsp").write_text(text)
            stem.with_suffix(".dvm").write_bytes(bytes(info["bytes"]))
            stem.with_suffix(".chunks").write_text("\n".join(info["chunks"])+"\n")
            print(stem.name,len(info["bytes"]),bytes(info["bytes"])[-4:][::-1].hex(),flush=True)
            assert p.evaluate("document.documentElement.scrollWidth <= innerWidth")
        if i==3:
            p.click("#svPatch")
            p.wait_for_function("board.audio[2]===15 && board.audio[5]===11 && board.buses[0]===4")
            loc("#svKnobs input").first.press("End")
            p.wait_for_function("sent.includes('param 74 127')")
            p.screenshot(path=out/"phone.png",full_page=True)
    p.set_viewport_size({"width":1190,"height":940})
    p.screenshot(path=out/"desktop.png",full_page=True)
    p.click("#svLead")
    p.click("#svDuo")
    expect(loc("#svSlots button").first).to_contain_text("2 voices")
    p.click("#svSlots button:nth-child(2)")
    p.keyboard.down('a')
    p.click("#svSlots button:nth-child(3)")
    p.keyboard.up('a')
    p.wait_for_function("sent.includes('key 2 60 0')")
    p.click("#svHarmony")
    expect(loc("#svRoute")).to_contain_text("B + USB A")
    loc("#svKnobs input").first.press("Home")
    p.keyboard.press('d')
    p.wait_for_function("sent.includes('key 1 64 0')")
    p.evaluate("window.project=JSON.parse(JSON.stringify(draftsProbe.synth.save()))")
    assert p.evaluate("project.drafts[0].choice===2 && project.drafts[4].choice===2")
    saved=loc("#svCode").input_value()
    p.fill("#svCode","; draft about to be restored")
    p.evaluate("draftsProbe.synth.restore(project)")
    assert loc("#svCode").input_value()==saved
    expect(loc("#svUpload")).to_be_disabled()
    p.fill("#svCode","sample:\n  bad_op\n")
    p.click("#svBuild")
    expect(loc("#svMessage.bad")).to_be_visible()
    expect(loc("#svUpload")).to_be_disabled()
    p.set_input_files("#svFile",str(out/"2-1.dsp"))
    with p.expect_download() as save:
        p.click("#svSave")
    assert save.value.path().read_bytes()==(out/"2-1.dsp").read_bytes()
    p.click("#svBuild")
    p.evaluate("window.rejectNext=true")
    p.click("#svUpload")
    expect(loc("#svMessage.bad")).to_contain_text("failed")
    p.click("#plug")
    expect(loc("#svUpload")).to_be_disabled()
    assert not errors,errors
    browser.close()
    print("All 18 source and binary transfers, keyboard, routing and editor checks passed.")
