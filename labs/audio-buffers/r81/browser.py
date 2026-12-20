"""Silent browser checks against both delivered copies of the physical replay."""

import json
from pathlib import Path
import socket
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]
src = root / "r81/results"
out = root / "build/r81"
host = "http://" + socket.gethostbyname(socket.gethostname()) + ":8104/"
records = json.loads((src / "replay.json").read_text())
loads = json.loads((src / "loads.json").read_text())


def simulate(page):
    cap = page.locator("#slot-capacity")
    assert cap.inner_text() == "14 of 14 mono channels"
    assert page.inner_text("#slot-left") == "4 spare bits"
    assert page.locator("#slot-bits [data-kind=gap]").count() == 3
    page.select_option("#slot-gap", "0")
    assert cap.inner_text() == "14 of 15 mono channels"
    page.locator("#slot-fill").press("Enter")
    assert cap.inner_text() == "15 of 15 mono channels"
    assert page.locator("#slot-bits [data-kind=gap]").count() == 0
    assert page.locator("#slot-writers output").all_text_contents() == ["5", "5", "5"]
    page.select_option("#slot-gap", "4")
    assert page.inner_text("#slot-left") == "12 bits over budget"
    assert page.locator("#slot-bits [data-kind=gap]").count() == 0
    page.locator('button[aria-label="Remove channel from B"]').click()
    assert page.locator("#slot-bits [data-kind=gap]").count() == 3
    for _ in range(4):
        page.locator('button[aria-label="Remove channel from B"]').click()
    assert page.locator("#slot-bits [data-kind=gap]").count() == 2
    assert "A → C → A" in page.inner_text("#slot-route")
    page.select_option("#slot-boards", "1")
    assert cap.inner_text() == "15 of 15 mono channels"
    assert "no writer changes" in page.inner_text("#slot-route")
    page.select_option("#slot-boards", "16")
    assert page.locator("#slot-writers output").count() == 16
    assert page.evaluate("document.body.scrollWidth <= innerWidth")
    page.click("#slot-reset")
    assert cap.inner_text() == "14 of 14 mono channels"
    measured = [(k, v) for k, v in loads["runs"].items() if k.startswith("GP")]
    for width in [32, 16]:
        page.click(f'#slot-select button[value="{width}"]')
        subset = [(k, v) for k, v in measured if v["sync"] == width]
        assert page.locator("#slot-tested tr").count() == len(
            {v["gap"] for k, v in subset}
        )
        for case, item in subset:
            page.select_option("#slot-run", case)
            txt = page.inner_text("#slot-receivers")
            assert (
                txt.count("576,000 checked") == 3
                and f'{item["wraps"]} counter wraps' in txt
            )
    assert page.locator("#slot-phase").is_visible()
    assert "14,516" in page.inner_text("#slot-misses")
    assert "25,099" in page.inner_text("#slot-misses")
    assert "522A" in page.inner_text("#slot-misses")
    assert page.locator("#slot-timing tr").count() == 3
    assert page.evaluate("document.body.scrollWidth <= innerWidth")
    assert page.locator("#slot-timing button").count() == 18
    for gap in (0, 1, 2):
        for j, d in enumerate(["AB", "AC", "BA", "BC", "CA", "CB"]):
            button = (
                page.locator("#slot-timing tr").nth(2 - gap).locator("button").nth(j)
            )
            button.click()
            minimum = min(
                v
                for x in loads["timing"]
                if x["gap"] == gap
                for k, pos, v in x["handoffs"]
                if k == d
            )
            assert page.locator("#slot-pulses span").all_text_contents() == [
                d[0],
                str(minimum),
                d[1],
            ]
            assert button.get_attribute("aria-pressed") == "true"
    for kind in (
        "stream",
        "aligned",
        "trigger",
        "pilot",
        "withdrawal",
        "repro",
        "pad-rate",
        "pad-check",
        "json",
    ):
        page.select_option("#slot-archive", kind)
        with page.expect_download() as save:
            page.click("#slot-download")
        blob = save.value.path().read_bytes()
        if kind == "json":
            assert json.loads(blob) == loads
        else:
            assert blob == (src / (kind + ".tar.xz")).read_bytes()


with sync_playwright() as pw:
    chrome = pw.chromium.launch(
        args=["--no-sandbox", "--mute-audio", "--no-proxy-server"]
    )
    for width in [1460, 1640, 1160, 860, 610, 560, 320, 390]:
        url = host if width != 390 else (root / "build/Switchback.html").as_uri()
        page = chrome.new_page(
            viewport=dict(width=width, height=950), accept_downloads=True
        )
        page.set_default_timeout(4500)
        errors = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        if url == host:
            for name in ("app.js", "style.css"):
                page.route(host + name, lambda r: r.fulfill(body="/* stale */"))
        page.goto(url)
        page.evaluate("document.fonts.ready")
        page.click(".r81-link")
        page.wait_for_url(url + "#r81")
        assert not errors, errors
        assert page.evaluate("document.body.scrollWidth <= innerWidth"), width
        assert page.eval_on_selector(
            "header", "e=>e.scrollWidth<=e.clientWidth+1"
        ), width
        page.locator(".slot-panel").screenshot(path=str(out / f"map-{width}.png"))
        page.locator("#r81 summary").click()
        page.locator("#r81").screenshot(path=str(out / f"view-{width}.png"))
        if width in (1160, 320, 390):
            simulate(page)
            for gap in [32, 16, 8, 4]:
                page.click(f'#group-choices button[value="{gap}"]')
                for k, trial in records["trials"].items():
                    if trial["gap"] != gap:
                        continue
                    page.select_option("#group-run", k)
                    page.locator("#group-frame").press("End")
                    page.click("#group-next")
                    assert page.input_value("#group-frame") == "0"
                    for frame in [0, 11]:
                        if frame:
                            page.click("#group-prev")
                        rows = trial["frames"][frame]
                        assert (
                            page.inner_text("#group-count")
                            == f"{sum(x[1]==16 for x in rows)} mono channels"
                        )
                        assert page.locator("#group-samples tr").count() == len(rows)
                        got = page.locator("#group-samples tr").evaluate_all(
                            "arr=>arr.map(r=>Array.from(r.cells).slice(2).map(c=>parseInt(c.textContent,16)))"
                        )
                        assert got == [x[3:] for x in rows]
                        spans = page.locator("#group-bits span").evaluate_all(
                            "arr=>arr.map(x=>[x.dataset.who,parseInt(x.style.gridColumnEnd.slice(5))])"
                        )
                        assert sum(n for _, n in spans) == 256
                        if k[1] == "P":
                            assert [n for b, n in spans if b == "-"] == [gap] * 3
                        assert page.evaluate("document.body.scrollWidth <= innerWidth")
            for kind in ("raw", "json"):
                with page.expect_download() as save:
                    page.click("#group-" + kind)
                blob = save.value.path().read_bytes()
                if kind == "raw":
                    assert blob == (src / "bounded.tar.xz").read_bytes()
                else:
                    assert json.loads(blob) == records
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
