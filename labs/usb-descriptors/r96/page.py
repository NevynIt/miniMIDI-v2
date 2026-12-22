"""Check the live static workbench with muted Chromium. Never allow a bench request."""
import json
import sys
from pathlib import Path
from playwright.sync_api import sync_playwright

url = sys.argv[1].rstrip("/") + "/"
out = Path(__file__).resolve().parents[1] / "build/r96"
reference = [json.loads(row) for row in (out / "native.log").read_text().splitlines() if row.startswith("{")]
assert len(reference) == 2
with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--mute-audio"])
    page = browser.new_page()
    page.set_default_timeout(6500)
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))

    def static(route):
        req = route.request
        if req.method == "GET" and req.url.startswith(url) and "/api" not in req.url:
            route.continue_()
        else:
            errors.append(req.url)
            route.abort()

    page.route("**/*", static)
    page.goto(url + "#hub", wait_until="networkidle")
    get = page.locator
    assert get(".brand").get_attribute("href") == "/minimidi"
    assert get("#hub-view").is_visible() and not get("#connect").is_visible()
    assert page.get_by_role("button", name="Enable sound").is_visible()
    assert page.evaluate("""async () => {
      const m = await UsbModel(), run = m.cwrap("r96Replay", "string", ["number"]);
      return [0,1].map(n => JSON.parse(run(n)));
    }""") == reference
    for width in (1366, 780, 390, 320):
        page.set_viewport_size({"width":width, "height":920})
        for i, button in enumerate(("pull","flood")):
            get("#r96-" + button).press("Enter")
            assert get("#r96-notes b").all_text_contents() == ["D4","A4","C5","D5"]
            status = get("#r96-result").inner_text()
            assert f"Blocked {reference[i]['stale']} stale" in status and "55/55 lamps" in status
            assert page.evaluate("document.documentElement.scrollWidth") <= width
            assert get("#h79-clock").inner_text() == "0 ms"
        get(".r96").screenshot(path=out / f"card-{width}.png")
    assert not errors, errors
    browser.close()
    print("R96 live • native and WebAssembly match both scenarios. Muted keyboard replay at 1366, 780, 390 and 320 px. Static GETs only.")
