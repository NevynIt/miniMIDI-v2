"""Silent UI and download checks on the live page and its standalone copy."""

from pathlib import Path
import json, socket
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]
src = root / "r39/results"
out = root / "build/r39"
host = "http://" + socket.gethostbyname(socket.gethostname()) + ":8104/"
records = json.loads((src / "replay.json").read_text())
cases = [k for k in records if k.startswith("G")]
with sync_playwright() as pw:
    chrome = pw.chromium.launch(
        args=["--no-sandbox", "--mute-audio", "--no-proxy-server"]
    )
    for width, url in [
        (1460, host),
        (1160, host),
        (740, host),
        (560, host),
        (320, host),
        (390, (root / "build/Switchback.html").as_uri()),
    ]:
        page = chrome.new_page(
            viewport=dict(width=width, height=950), accept_downloads=True
        )
        page.set_default_timeout(4000)
        errors = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        if url == host:
            for name in ("app.js", "style.css"):
                page.route(host + name, lambda r: r.fulfill(body="/* stale */"))
        page.goto(url)
        page.evaluate("document.fonts.ready")
        page.click(".r39-link")
        page.wait_for_url(url + "#r39")
        assert not errors, errors
        assert page.evaluate("document.body.scrollWidth <= innerWidth"), width
        assert page.locator("#turn-strip span").count() == 8
        assert page.locator("#turn-words div").count() == 5
        assert page.locator("#turn-cases button").count() == 6
        page.locator("#r39").screenshot(path=str(out / f"view-{width}.png"))
        if width in [740, 560]:
            page.close()
            continue
        page.click("#turn-idle")
        assert page.locator("#turn-words div").count() == 9
        assert page.eval_on_selector("#turn-words", "e=>e.scrollWidth<=e.clientWidth")
        for idx, key in enumerate(cases):
            page.locator("#turn-cases button").nth(idx).click()
            data = records[key]
            assert ("Committed" in page.inner_text("#turn-grant")) == all(
                data["commit"]
            )
            assert (
                int(page.get_attribute("#turn-index", "max"))
                == len(data["words"]) // 8 - 1
            )
            page.click("#turn-prev")
            pos = len(data["words"]) - 8
            rows = page.locator("#turn-words>div").evaluate_all(
                "items=>items.slice(1).map(d=>Array.from(d.children).slice(1).map(x=>x.textContent))"
            )
            assert rows == [[data["rx"][b][pos + j] for b in "ABC"] for j in range(8)]
            page.click("#turn-next")
            assert page.input_value("#turn-index") == "0"
            assert page.locator("#turn-strip span").evaluate_all(
                "s=>s.map(x=>x.dataset.who)"
            ) == [w[0] if w else "-" for w in data["words"][:8]]
        page.locator("#turn-index").press("ArrowRight")
        assert "Frame 6" in page.inner_text("#turn-frame")
        page.click("#turn-idle")
        for n, b in enumerate("ABC"):
            page.locator("#turn-writers button").nth(n).click()
            for j in [1, 0]:
                page.locator("#turn-ends button").nth(j).click()
                assert b + " ended " + ("high" if j else "low") in page.inner_text(
                    "#turn-pull"
                )
                assert page.locator("#turn-traces path").count() == 2
                assert (
                    len(page.locator("#turn-traces path").first.get_attribute("d"))
                    > 1000
                )
        for key in ["raw", "json"]:
            with page.expect_download() as save:
                page.click("#turn-" + key)
            blob = save.value.path().read_bytes()
            if key == "raw":
                assert blob == (src / "samples.tar.xz").read_bytes()
            else:
                assert json.loads(blob) == records
        page.click('[data-link="R73"]')
        assert "142.718" in page.inner_text("#up-total")
        assert not errors, errors
        if url == host:
            page.route(host + "minimidi", lambda r: r.fulfill(body="Labs"))
            if width == 1460:
                page.locator(".brand svg").click()
            else:
                page.locator(".brand").press("Enter")
            page.wait_for_url(host + "minimidi")
        page.close()
        print("OK", width, url)
    chrome.close()
