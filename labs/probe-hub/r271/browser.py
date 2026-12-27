"""Read-only hosted trace acceptance."""

from playwright.sync_api import sync_playwright
import json, sys
from pathlib import Path

base = sys.argv[1].rstrip("/") + "/"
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
        p.goto(base + "#r271")
        assert p.locator(".brand").get_attribute("href") == "/minimidi"
        assert p.locator("#r271").evaluate("e=>e.scrollWidth<=e.clientWidth")
        for i, s in enumerate([2, 4]):
            data = json.loads(Path(f"p{s}.json").read_text())
            p.select_option("#q-board", index=i)
            for k in range(6):
                p.select_option("#q-path", index=k)
                got = p.eval_on_selector(
                    "#q-slider",
                    """e=>Array.from({length:64},(_,i)=>{
                e.value=i+1;e.dispatchEvent(new Event('input'));
                return parseInt(document.querySelector('#q-value').textContent)})""",
                )
                assert got == [x[k] for x in data["rows"]]
        assert not errors, errors
        print(width, "all 768 readings match")
    browser.close()
