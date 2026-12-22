"""QA inventory for the local score, readback, failure and simulated Web Serial paths.

Check both layouts and the menu, opt-in and mute, source editor and timeout,
manual edits, strip read/write, slot switching, both placement decisions,
missing Web Serial, and a cross-session replay on a fake CDC device.
"""

from pathlib import Path
import sys
from urllib.parse import urljoin
from playwright.sync_api import sync_playwright, expect

stop = Path("/tmp/minimidi-watch-20261219/STOP")
url = sys.argv[1] if len(sys.argv) > 1 else Path("dist/r118.html").resolve().as_uri()
out = Path("build-r118")
# Even an explicit local preview can only feed an unconnected analysis node.
init = """
for(const name of ["mediaDevices","requestMIDIAccess"])
  Object.defineProperty(navigator,name,{value:undefined});
Object.defineProperty(navigator,"serial",{value:undefined,configurable:true});
window.clips=[];
window.connections=0;
const connect=AudioNode.prototype.connect;
AudioNode.prototype.connect=function(node,...args){
  if(node===this.context.destination)return connect.call(this,this.context.createAnalyser());
  return connect.call(this,node,...args);
};
const start=AudioBufferSourceNode.prototype.start;
AudioBufferSourceNode.prototype.start=function(...args){
  const b=this.buffer;
  clips.push({frames:b.length,pcm:b.getChannelData(0).some(x=>x!==0),channels:b.numberOfChannels});
  return start.apply(this,args);
};
"""
serial = """
async () => {
  const local=await AlphaConsole(), tx=local.cwrap('exchange','string',['string']);
  window.writes=[];window.drops=1;window.closeCount=0;
  Object.defineProperty(navigator,"serial",{value:{
    async requestPort(options){
      if(options.filters?.[0]?.usbProductId!==0x4052)throw Error('wrong device family');
      window.connections++;
      let input;
      return {
        readable:new ReadableStream({start(c){input=c}}),
        writable:new WritableStream({write(bytes){
          let record=new TextDecoder().decode(bytes);writes.push(record);
          let out=tx(record);
          if(record[2]==="C"){
            for(let i=0;i<24;i++)local._advance(50);
            if(window.drops){window.drops--;return;}
          }
          if(record[2]==="F")for(let i=0;i<4;i++)local._advance(50);
          const data=new TextEncoder().encode(out);
          for (let i=0;i<data.length;i+=7)input.enqueue(data.slice(i,i+7));
        }}),
        async open(){},
        async setSignals(s){if(!s.dataTerminalReady)throw Error('DTR');local._connected(1)},
        async close(){window.closeCount++;local._connected(0)}
      };
    }
  }});
}
"""
with sync_playwright() as pw:
    assert not stop.exists()
    browser = pw.chromium.launch(args=["--no-sandbox", "--mute-audio"])
    errors = []
    for width in [1280, 390]:
        if stop.exists():
            raise SystemExit("STOP")
        page = browser.new_page(viewport={"width": width, "height": 920})
        page.set_default_timeout(5000)
        page.add_init_script(init)
        page.on("pageerror", lambda error: errors.append(str(error)))
        page.goto(url)
        loc = page.locator
        click = lambda selector: loc(selector).click()
        text = lambda selector, part: expect(loc(selector)).to_contain_text(part)
        expect(loc("#trial")).to_be_enabled()
        expect(loc("#grid button")).to_have_count(32)
        assert page.evaluate("document.documentElement.scrollWidth<=innerWidth")
        assert page.evaluate("connections===0 && clips.length===0")
        text("#target", "Local simulation")
        text('[data-step="24"]', "C5")
        assert loc("header a.brand svg").count() == 1
        assert loc("header a.brand").get_attribute("href") in [
            "/minimidi",
            "https://ai.dweomyr.it/minimidi",
        ]
        click("#connect")
        text("#notice", "unavailable")
        click("#compile")
        text("#cost", "0 B left")
        text("#changes", "1 changed")
        click("#send")
        text("#proof", "Block 4000")
        text('[data-step="24"]', "A4")
        click("#read")
        text("#rev", "Rev 2")
        click('[data-step="3"]')
        text("#changes", "1 changed")
        click('[data-step="3"]')
        text("#changes", "In sync")
        loc("#source").fill("mm.note(7,70,80) while true do end")
        click("#compile")
        text("#cost", "instruction limit")
        text("#changes", "In sync")
        click("#restore")
        loc("#track").select_option("0")
        expect(loc("#send")).to_be_disabled()
        expect(loc("#grid")).to_be_hidden()
        loc("#track").select_option("5")
        loc("#slot").select_option("1")
        text("#trackTitle", "Bell")
        loc("#field").select_option("pan")
        loc("#value").press("End")
        click("#set")
        text("#current", "127 / 127")
        click("#request")
        text("#route", "rev 2 · applied")
        text("#roster", "Long echo")
        loc("#room").select_option("0")
        loc("#miss").check()
        click("#request")
        text("#route", "rev 2 · missing")
        text("#roster", "Long echo")
        click("#trial")
        text("#proof", "Applied once")
        text("#ack", "0 retries")
        text("#notice", "Both passes")
        assert page.evaluate("!LabSound.enabled && !clips.length")
        text("#phase", "Original")
        text('[data-step="24"]', "C5")
        click("#preview")
        click("#listen")
        text("#listen", "Mute sound")
        page.wait_for_function("LabSound.enabled")
        click("#trial")
        page.wait_for_function("clips.length===1")
        assert page.evaluate(
            "clips[0].frames===576000 && clips[0].pcm && clips[0].channels===2"
        )
        click("#listen")
        assert page.evaluate("!LabSound.enabled")
        text("#preview", "Play two bars")
        text('[data-step="24"]', "A4")
        for command, part in [
            ("status", "Tone 74"),
            ("tone 82", "82 / 127"),
            ("receipt", "applied"),
            ("room short", "Placement applied"),
            ("REBOOT", "Unknown"),
            ("tone 256", "Unknown"),
            ("help", "0–127"),
        ]:
            if command == "room short":
                loc("#miss").uncheck()
            loc("#command").fill(command)
            loc("#command").press("Enter")
            text("#answer", part)
        click("#trace summary")
        text("#log", "frame 528000")
        assert page.evaluate("document.documentElement.scrollWidth<=innerWidth")
        page.evaluate("scrollTo(0,0)")
        page.screenshot(path=out / f"workbench-{width}.png", full_page=True)
        if width == 1280:
            page.evaluate(serial)
            click("#connect")
            text("#target", "Alpha · USB CDC")
            assert page.evaluate("connections===1")
            previous = page.evaluate("writes.length")
            loc("#command").fill("BOOTSEL")
            loc("#command").press("Enter")
            text("#answer", "Unknown")
            assert page.evaluate("writes.length") == previous
            expect(loc("#preview")).to_be_hidden()
            click("#compile")
            click("#send")
            text("#connect", "Reconnect Alpha")
            text("#target", "Local simulation")
            click("#connect")
            text("#proof", "Block 1200")
            text("#ack", "applied")
            text('[data-step="24"]', "A4")
            assert page.evaluate(
                'writes.filter(s=>s[2]==="C").length===1 && writes.every(s=>s.startsWith("M1"))'
            )
            click("#request")
            text("#route", "rev 2 · applied")
            click("#connect")
            assert page.evaluate(
                "connections===2 && closeCount===2 && clips.length===1"
            )
            text("#target", "Local simulation")
        brand = loc("header .brand")
        if url.startswith("http"):
            home = urljoin(url, "/minimidi")
            page.route(home, lambda route: route.fulfill(body="menu"))
            if width == 1280:
                brand.press("Enter")
            else:
                loc("header .brand svg").click()
            page.wait_for_url(home)
        print(
            width,
            "px · local edits, opt-in PCM, immediate mute, failed vote, layout and menu passed",
        )
        page.close()
    assert not errors, errors
    browser.close()
    print(
        "Mock serial · two sessions, one commit, lost reply, readback and return to local passed"
    )
