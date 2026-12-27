"""Muted, static hosted acceptance."""

import sys
from pathlib import Path
from playwright.sync_api import sync_playwright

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
        p.goto(base + "#r218")
        assert p.locator(".brand").get_attribute("href") == "/minimidi"
        assert p.locator("#r218").evaluate("e=>e.scrollWidth<=e.clientWidth")
        buttons = p.locator("#d-actions button")
        buttons.nth(5).click()
        assert "Dropped 1" in p.inner_text("#d-count")
        buttons.nth(2).click()
        assert "Detached" in p.inner_text("#d-status")
        buttons.nth(3).click()
        buttons.nth(4).click()
        for _ in range(2):
            buttons.first.click()
        assert "snapshot" in p.inner_text("#d-log")
        buttons.nth(7).click()
        for i, line in enumerate(Path("golden.csv").read_text().splitlines()):
            a, f, w, log, rr, tag, value, r, t, o, u, irq, d, g, q = map(
                int, line.split(",")
            )
            if i:
                buttons.nth(a).click()
            assert p.inner_text("#d-word") == f"Frame {f} · test {w} · baseline {w}"
            assert "All block words match" in p.inner_text("#d-status")
            assert (
                p.inner_text("#d-count")
                == f"Overruns {o} · Underruns {u} · IRQ {irq} · Dropped {d}"
            )
            assert (
                p.inner_text("#d-r") == f"{r} / 8"
                and p.inner_text("#d-t") == f"{t} / 4"
            )
        buttons.nth(6).click()
        assert "Dropped 7" in p.inner_text("#d-count")
        assert not errors, errors
        print(width, "stalled, detached, snapshot, reset, all 28 blocks match")
    browser.close()
