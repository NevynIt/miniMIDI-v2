from playwright.sync_api import sync_playwright
from pathlib import Path
import sys, hashlib

base = sys.argv[1].rstrip("/") + "/"
hashes = Path("frames.sha256").read_text().splitlines()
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
        p.goto(base + "#r259")
        assert p.locator(".brand").get_attribute("href") == "/minimidi"
        assert p.locator("#r259").evaluate("e=>e.scrollWidth<=e.clientWidth")

        def check(i):
            digest = p.locator("#r259 canvas").evaluate("""c=>{
    const d=c.getContext('2d').getImageData(0,0,240,240).data;
    let s='';
    for(let i=0;i<d.length;i+=4){
      const x=((d[i]>>3)<<11)|((d[i+1]>>2)<<5)|(d[i+2]>>3);
      s+=String.fromCharCode(x>>8,x&255);
    }
    return btoa(s)
   }""")
            import base64

            assert (
                hashlib.sha256(base64.b64decode(digest)).hexdigest() == hashes[i - 1]
            ), (i, errors)

        for i in range(1, 41):
            p.eval_on_selector(
                "#hat-range",
                "(e,n)=>{e.value=n;e.dispatchEvent(new Event('input'))}",
                i,
            )
            check(i)
        p.locator("#hat-jumps button").nth(3).click()
        p.locator("#hat-ops button").first.click()
        check(36)
        p.locator("#hat-ops button").last.click()
        check(37)
        p.locator("#hat-keys button").last.click()
        check(40)
        p.locator("#hat-jumps button").first.click()
        p.locator("#hat-pad button").nth(3).click()
        check(3)
        assert not errors, errors
        print(
            width,
            "40 decoded canvas frames, manual release, apply, panic and navigation passed",
        )
    browser.close()
