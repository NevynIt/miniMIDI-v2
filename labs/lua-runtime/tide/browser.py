"""Offline serial stub. Never opens a device."""

import sys
from pathlib import Path

from playwright.sync_api import sync_playwright

companion = Path(
    sys.argv[1] if len(sys.argv) > 1 else "build-tide-pico/extracted/START.HTM"
)

with sync_playwright() as pw:
    b = pw.chromium.launch(args=["--no-sandbox", "--mute-audio"])
    for width in [350, 1250]:
        p = b.new_page(viewport={"width": width, "height": 850})
        p.set_default_timeout(3000)
        errors = []
        p.on("pageerror", lambda e, sink=errors: sink.append(str(e)))
        p.add_init_script("""window.writes=[];
    let controller;
    function put(s){controller.enqueue(new TextEncoder().encode(s))}
    const fake={open:async()=>{},close:async()=>{},
      readable:new ReadableStream({start(c){controller=c}}),
      writable:new WritableStream({write(b){
        const s=new TextDecoder().decode(b).trim();writes.push(s);
        if(s==='status'){put('{"duet":[1,2,1,1,0,50000],');put('"engine":[1,1,0,0]}\\r\\n')}
        if(s.startsWith('eval'))put('Tide ended\\n')
      }})};
    Object.defineProperty(navigator,'serial',{value:{requestPort:async()=>fake}});
  """)
        p.goto(companion.resolve().as_uri())
        p.click("#plug")
        p.click('[data-t="run"]')
        p.wait_for_function(
            "document.querySelector('[data-t=out]').textContent.includes('Tide ended')"
        )
        assert p.evaluate("writes.some(s=>s.startsWith('eval local m,d,s'))")
        assert p.evaluate("document.documentElement.scrollWidth <= innerWidth")
        p.screenshot(path=f"build-tide/view-{width}.png", full_page=True)
        p.click("[data-t=stop]")
        p.wait_for_function("writes.includes('quiet')")
        p.click("#plug")
        p.wait_for_function(
            "document.getElementById('plug').textContent==='Connect Pico'"
        )
        assert not errors, errors
        p.close()
    b.close()
    print("Standalone disk page and stub serial passed at 350 and 1250 px")
