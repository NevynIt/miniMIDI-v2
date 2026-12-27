"""Decode the pixels actually painted by the hosted C/WASM demonstration."""

from playwright.sync_api import sync_playwright
from pathlib import Path
import sys

base = sys.argv[1].rstrip("/") + "/"
frames = [Path(f"golden/{i}.page").read_bytes() for i in range(5)]
with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--mute-audio", "--no-sandbox"])
    for width in [360, 1280]:
        p = browser.new_page(viewport={"width": width, "height": 920})
        errors = []
        p.on("pageerror", lambda e: errors.append(str(e)))
        p.route(
            "**/*",
            lambda r: r.continue_() if r.request.url.startswith(base) else r.abort(),
        )
        p.goto(base + "#r222")
        assert p.locator(".brand").get_attribute("href") == "/minimidi"
        assert p.locator("#r222").evaluate("e=>e.scrollWidth<=e.clientWidth")

        def pixels(i):
            return bytes(p.locator("#r222 canvas").nth(i).evaluate("""c=>{
    const d=c.getContext('2d').getImageData(0,0,128,64).data;
    const b=new Uint8Array(1024);
    for(let i=0;i<8192;i++)if(d[i*4]>80)b[(i>>10)*128+i%128]|=1<<((i>>7)%8);
    return [...b];
   }"""))

        choose = p.locator("#oled-choice button")
        run = p.locator("#oled-run button")
        for i in range(4):
            choose.nth(i).click()
            assert pixels(0) == frames[i] and pixels(1) == frames[4]
        run.nth(3).click()
        run.nth(2).click()
        assert pixels(0) == frames[0]
        run.first.click()
        assert "256/1024" in p.inner_text("#oled-state")
        run.nth(1).click()
        assert pixels(0) == frames[2] and pixels(1) == frames[4]
        assert not errors, errors
        print(width, "all five frames, reset, burst and manual step passed")
    browser.close()
