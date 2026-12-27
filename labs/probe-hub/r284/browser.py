from playwright.sync_api import sync_playwright
from pathlib import Path
import sys, json

base = sys.argv[1].rstrip("/") + "/"
d = json.loads(Path("report.json").read_text())
with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--mute-audio", "--no-sandbox"])
    for width in [360, 1280]:
        p = browser.new_page(viewport={"width": width, "height": 920})
        p.route(
            "**/*",
            lambda r: r.continue_() if r.request.url.startswith(base) else r.abort(),
        )
        p.goto(base + "#r284")
        assert p.locator(".brand").get_attribute("href") == "/minimidi"
        p.locator("#r284 summary").click()
        assert d["pilot"]["pc"] in p.inner_text("#gate-fault")
        assert p.locator("#r284").evaluate("e=>e.scrollWidth<=e.clientWidth")
        for name in ['idle','peer','mixed']:
          p.select_option('#gate-load',name)
          rows=json.loads(Path(name+'.json').read_text())['rows']
          for i, r in enumerate(d["trace"]):
            p.eval_on_selector(
                "#gate-slider",
                "(e,n)=>{e.value=n;e.dispatchEvent(new Event('input'))}",
                i,
            )
            assert str(rows[i][3])+" / 96000" in p.inner_text("#gate-read")
            assert format(r["hash"], "x") in p.inner_text("#gate-read")
            assert ("deferred" in p.inner_text("#gate-read")) == r["deferred"]
            assert p.locator("#gate-data rect").count() == 32
        print(width, "pilot and 96 measured blocks verified")
    browser.close()
