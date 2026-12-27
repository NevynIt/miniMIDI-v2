from playwright.sync_api import sync_playwright
from pathlib import Path
import sys, csv

base = sys.argv[1].rstrip("/") + "/"
rows = [
    list(map(int, r)) for r in csv.reader(Path("golden.csv").read_text().splitlines())
]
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
        p.goto(base + "#r231")
        assert p.locator(".brand").get_attribute("href") == "/minimidi"
        assert p.locator("#r231").evaluate("e=>e.scrollWidth<=e.clientWidth")
        for i in range(6):
            p.select_option("#meter-src", index=i)
            levels, bins = p.evaluate("""()=>{
    function read(input,label,start,n){
      const e=document.getElementById('meter-'+input);
      return Array.from({length:n},(_,i)=>{e.value=start+i;e.dispatchEvent(new Event('input'));return document.getElementById('meter-'+label).textContent})
    }
    return [read('block','level',1,4),read('bin','progress',0,65)]
   }""")
            for k, line in enumerate(levels):
                peak, rms, rails = rows[5 * i + k][2:5]
                assert line == f"Block {k+1} · Peak {peak} · RMS {rms} · Rails {rails}"
            assert [int(b.split("Power ")[1]) for b in bins] == rows[5 * i + 4][2:]
        ops = p.locator("#meter-ops button")
        ops.first.click()
        ops.nth(1).click()
        assert "1 / 520" in p.inner_text("#meter-progress")
        ops.nth(4).click()
        assert "Latest peak 32768" in p.inner_text("#meter-live")
        assert "1 / 520" in p.inner_text("#meter-progress")
        ops.nth(2).click()
        assert "9 / 520" in p.inner_text("#meter-progress")
        ops.nth(3).click()
        assert "520 / 520" in p.inner_text("#meter-progress")
        assert not errors, errors
        print(
            width,
            "24 blocks and 390 bins, partial work, interleaved PB and completion passed",
        )
    browser.close()
